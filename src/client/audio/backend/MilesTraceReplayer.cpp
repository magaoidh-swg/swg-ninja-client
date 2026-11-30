// MilesTraceReplayer.cpp -- see MilesTraceReplayer.h.
#include "MilesTraceReplayer.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <thread>

namespace MilesBackend
{
    // ------------------------------------------------------------------------------------------------ parsing
    namespace
    {
        // splits "a, b, {x y}, "s, t"" at top-level commas
        std::vector<std::string> splitArgs(const std::string &s)
        {
            std::vector<std::string> out;
            std::string cur;
            int depth = 0;
            bool quoted = false;
            for (size_t i = 0; i < s.size(); ++i)
            {
                const char c = s[i];
                if (quoted)
                {
                    cur += c;
                    if (c == '\\' && i + 1 < s.size())
                    {
                        cur += s[++i];
                        continue;
                    }
                    if (c == '"') quoted = false;
                    continue;
                }
                if (c == '"')
                {
                    quoted = true;
                    cur += c;
                    continue;
                }
                if (c == '{') ++depth;
                if (c == '}') --depth;
                if (c == ',' && depth == 0)
                {
                    size_t b = cur.find_first_not_of(' ');
                    out.push_back(b == std::string::npos ? std::string() : cur.substr(b));
                    cur.clear();
                    continue;
                }
                cur += c;
            }
            size_t b = cur.find_first_not_of(' ');
            if (b != std::string::npos || !out.empty()) out.push_back(b == std::string::npos ? std::string() : cur.substr(b));
            return out;
        }

        std::string unquote(const std::string &t)
        {
            if (t.size() < 2 || t[0] != '"') return t;
            std::string out;
            for (size_t i = 1; i + 1 < t.size(); ++i)
            {
                if (t[i] == '\\' && i + 1 < t.size() - 1)
                {
                    const char n = t[++i];
                    if (n == 'x' && i + 2 < t.size())
                    {
                        out += static_cast<char>(std::strtol(t.substr(i + 1, 2).c_str(), nullptr, 16));
                        i += 2;
                    }
                    else out += n;
                }
                else out += t[i];
            }
            return out;
        }

        // the value token that ends at the next " key=" (values may be quoted strings with spaces)
        size_t valueEnd(const std::string &s, size_t from)
        {
            if (from < s.size() && s[from] == '"')
            {
                for (size_t i = from + 1; i < s.size(); ++i)
                {
                    if (s[i] == '\\')
                    {
                        ++i;
                        continue;
                    }
                    if (s[i] == '"') return i + 1;
                }
                return s.size();
            }
            const size_t sp = s.find(' ', from);
            return sp == std::string::npos ? s.size() : sp;
        }

        float toFloat(const std::string &t)
        {
            if (t == "inf") return HUGE_VALF;
            if (t == "-inf") return -HUGE_VALF;
            return std::strtof(t.c_str(), nullptr);
        }
        long long toInt(const std::string &t) { return std::strtoll(t.c_str(), nullptr, 0); }
    }

    uint32_t fnv1a32(const void *data, size_t size)
    {
        uint32_t h = 0x811c9dc5u;
        const uint8_t *p = static_cast<const uint8_t *>(data);
        for (size_t i = 0; i < size; ++i)
        {
            h ^= p[i];
            h *= 0x01000193u;
        }
        return h;
    }

    bool parseCallText(const std::string &text, TraceCall &out)
    {
        out.text = text;
        const size_t open = text.find('(');
        if (open == std::string::npos) return false;
        out.name = text.substr(0, open);
        // the closing parenthesis of the argument list (quotes and braces respected)
        int depth = 0;
        bool quoted = false;
        size_t close = std::string::npos;
        for (size_t i = open + 1; i < text.size(); ++i)
        {
            const char c = text[i];
            if (quoted)
            {
                if (c == '\\')
                {
                    ++i;
                    continue;
                }
                if (c == '"') quoted = false;
                continue;
            }
            if (c == '"')
            {
                quoted = true;
                continue;
            }
            if (c == '{') ++depth;
            else if (c == '}') --depth;
            else if (c == ')' && depth == 0)
            {
                close = i;
                break;
            }
        }
        if (close == std::string::npos) return false;
        out.args = splitArgs(text.substr(open + 1, close - open - 1));
        size_t at = close + 1;
        if (text.compare(at, 3, " = ") == 0)
        {
            const size_t end = valueEnd(text, at + 3);
            out.result = text.substr(at + 3, end - at - 3);
            at = end;
        }
        while (at < text.size() && text[at] == ' ')
        {
            const size_t eq = text.find('=', at + 1);
            if (eq == std::string::npos) break;
            const std::string key = text.substr(at + 1, eq - at - 1);
            const size_t end = valueEnd(text, eq + 1);
            out.outs[key] = text.substr(eq + 1, end - eq - 1);
            at = end;
        }
        return true;
    }

    bool parseTraceLine(const std::string &line, TraceCall &out)
    {
        if (line.empty() || line[0] == '#') return false;
        const size_t t1 = line.find('\t');
        const size_t t2 = t1 == std::string::npos ? t1 : line.find('\t', t1 + 1);
        const size_t t3 = t2 == std::string::npos ? t2 : line.find('\t', t2 + 1);
        if (t3 == std::string::npos) return false;
        out = TraceCall();
        out.sequence = std::strtoull(line.substr(0, t1).c_str(), nullptr, 10);
        out.ms = std::strtod(line.substr(t1 + 1, t2 - t1 - 1).c_str(), nullptr);
        out.thread = line.substr(t2 + 1, t3 - t2 - 1);
        std::string call = line.substr(t3 + 1);
        if (!call.empty() && call.back() == '\r') call.pop_back();
        return parseCallText(call, out);
    }

    bool readTrace(const std::string &path, std::vector<TraceCall> &calls, std::string *error)
    {
        std::ifstream f(path.c_str(), std::ios::binary);
        if (!f)
        {
            if (error) *error = "cannot open " + path;
            return false;
        }
        std::string line;
        while (std::getline(f, line))
        {
            TraceCall c;
            if (parseTraceLine(line, c)) calls.push_back(c);
        }
        return true;
    }

    bool parseImageToken(const std::string &token, uint32_t &length, uint32_t &fnv)
    {
        if (token.empty() || token[0] != '{') return false;
        const size_t l = token.find(" len=");
        const size_t h = token.find(" fnv=");
        if (l == std::string::npos || h == std::string::npos) return false;
        length = static_cast<uint32_t>(std::strtoul(token.c_str() + l + 5, nullptr, 10));
        fnv = static_cast<uint32_t>(std::strtoul(token.c_str() + h + 5, nullptr, 16));
        return true;
    }

    // ------------------------------------------------------------------------------------------------ the replayer's callbacks
    namespace
    {
        std::mutex s_cbMutex;
        TraceReplayer::FileResolver s_resolver;
        TraceReplayer::Result *s_result = nullptr;
        struct OpenFile
        {
            std::vector<uint8_t> bytes;
            int64_t position = 0;
        };
        std::map<uint32_t, OpenFile> s_open;
        uint32_t s_nextFile = 1;

        void MILESCALL cbEos(HSAMPLE)
        {
            std::lock_guard<std::mutex> l(s_cbMutex);
            if (s_result) ++s_result->eos;
        }
        void MILESCALL cbEos3d(H3DSAMPLE)
        {
            std::lock_guard<std::mutex> l(s_cbMutex);
            if (s_result) ++s_result->eos3d;
        }
        void MILESCALL cbStream(HSTREAM)
        {
            std::lock_guard<std::mutex> l(s_cbMutex);
            if (s_result) ++s_result->streamCallbacks;
        }
        uint32_t MILESCALL cbOpen(const char *name, uint32_t *handle)
        {
            std::lock_guard<std::mutex> l(s_cbMutex);
            OpenFile f;
            if (!name || !handle || !s_resolver || !s_resolver(name, f.bytes)) return 0;
            *handle = s_nextFile++;
            s_open[*handle] = f;
            if (s_result) ++s_result->fileOpens;
            return 1;
        }
        void MILESCALL cbClose(uint32_t handle)
        {
            std::lock_guard<std::mutex> l(s_cbMutex);
            s_open.erase(handle);
        }
        int32_t MILESCALL cbSeek(uint32_t handle, int32_t offset, uint32_t type)
        {
            std::lock_guard<std::mutex> l(s_cbMutex);
            std::map<uint32_t, OpenFile>::iterator it = s_open.find(handle);
            if (it == s_open.end()) return 0;
            const int64_t size = static_cast<int64_t>(it->second.bytes.size());
            int64_t p = type == 0 ? offset : (type == 1 ? it->second.position + offset : size + offset);
            p = p < 0 ? 0 : (p > size ? size : p);
            it->second.position = p;
            return static_cast<int32_t>(p);
        }
        uint32_t MILESCALL cbRead(uint32_t handle, void *buffer, uint32_t bytes)
        {
            std::lock_guard<std::mutex> l(s_cbMutex);
            std::map<uint32_t, OpenFile>::iterator it = s_open.find(handle);
            if (it == s_open.end()) return 0;
            const int64_t left = static_cast<int64_t>(it->second.bytes.size()) - it->second.position;
            const uint32_t got = static_cast<uint32_t>(left < 0 ? 0 : (left < bytes ? left : bytes));
            if (got) std::memcpy(buffer, it->second.bytes.data() + it->second.position, got);
            it->second.position += got;
            if (s_result) ++s_result->fileReads;
            return got;
        }
    }

    // ------------------------------------------------------------------------------------------------ replaying
    TraceReplayer::TraceReplayer(const MilesApi *api, ImageResolver images, FileResolver files) : m_api(api), m_images(images), m_files(files) {}

    TraceReplayer::~TraceReplayer()
    {
        std::lock_guard<std::mutex> l(s_cbMutex);
        if (s_result == &m_result)
        {
            s_result = nullptr;
            s_resolver = FileResolver();
        }
    }

    MilesHandle TraceReplayer::handleOf(const std::string &label) const
    {
        const std::map<std::string, MilesHandle>::const_iterator it = m_labels.find(label);
        return it == m_labels.end() ? 0 : it->second;
    }

    bool TraceReplayer::handleArg(const std::string &token, MilesHandle &out)
    {
        if (token == "0")
        {
            out = 0;
            return true;
        }
        const std::map<std::string, MilesHandle>::const_iterator it = m_labels.find(token);
        if (it == m_labels.end()) return false;
        out = it->second;
        return true;
    }

    const std::vector<uint8_t> *TraceReplayer::image(const std::string &token)
    {
        uint32_t length = 0, fnv = 0;
        if (!parseImageToken(token, length, fnv)) return nullptr;
        const uint64_t key = (static_cast<uint64_t>(length) << 32) | fnv;
        std::map<uint64_t, std::unique_ptr<std::vector<uint8_t>>>::const_iterator it = m_imageCache.find(key);
        if (it != m_imageCache.end()) return it->second.get();
        std::unique_ptr<std::vector<uint8_t>> bytes(new std::vector<uint8_t>);
        if (!m_images || !m_images(length, fnv, *bytes) || bytes->size() < length) return nullptr;
        const std::vector<uint8_t> *p = bytes.get();
        m_imageCache[key] = std::move(bytes);
        return p;
    }

    void TraceReplayer::skip(const TraceCall &c, const std::string &why)
    {
        // every skip happens after replayOne counted the call as replayed
        if (m_result.replayed) --m_result.replayed;
        ++m_result.skipped;
        if (m_result.notes.size() < 50) m_result.notes.push_back(why + ": " + c.text);
    }

    bool TraceReplayer::replay(const std::vector<TraceCall> &calls, const Options &options, std::string *error)
    {
        {
            std::lock_guard<std::mutex> l(s_cbMutex);
            s_result = &m_result;
            s_resolver = m_files;
            s_open.clear();
        }
        const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        int lockDepth = 0;
        for (size_t i = 0; i < calls.size(); ++i)
        {
            const TraceCall &c = calls[i];
            if (c.name.compare(0, 4, "AIL_") != 0) continue;
            if (c.thread != "m" && !options.replayOtherThreads) continue;
            // while the replayed client holds AIL_lock the target's mixer cannot run: a caller's clock that renders the audio (a manual sink)
            // is not asked to advance until the matching AIL_unlock
            if (options.waitUntil)
            {
                if (lockDepth == 0)
                    options.waitUntil(c.ms);
            }
            else if (options.speed > 0.0)
            {
                const double target = c.ms / options.speed;
                for (;;)
                {
                    const double now = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
                    if (now >= target) break;
                    const double left = target - now;
                    if (left > 2.0) Sleep(static_cast<DWORD>(left - 1.0));
                    else std::this_thread::yield();
                }
            }
            if (c.name == "AIL_lock") ++lockDepth;
            else if (c.name == "AIL_unlock" && lockDepth > 0) --lockDepth;
            if (!replayOne(c) && error && error->empty())
                *error = "cannot replay: " + c.text;
        }
        return true;
    }

    bool TraceReplayer::replayOne(const TraceCall &c)
    {
        const MilesApi &api = *m_api;
        const std::string &callName = c.name;
        const std::vector<std::string> &args = c.args;
        auto arg = [&](size_t k) -> const std::string &
        {
            static const std::string none;
            return k < args.size() ? args[k] : none;
        };
        auto bindResult = [&](MilesHandle h) { if (!c.result.empty() && c.result != "0" && h != 0) m_labels[c.result] = h; };
        MilesHandle h = 0, h2 = 0;
        // handle-first calls: the first argument must be a label the trace bound
        auto need = [&](size_t k, MilesHandle &out) -> bool {
            if (!handleArg(arg(k), out))
            {
                skip(c, "unknown handle " + arg(k));
                return false;
            }
            return true;
        };
        ++m_result.replayed;
        if (callName == "AIL_startup")
        {
            api.AIL_startup();
            return true;
        }
        if (callName == "AIL_shutdown")
        {
            api.AIL_shutdown();
            return true;
        }
        if (callName == "AIL_last_error")
        {
            api.AIL_last_error();
            return true;
        }
        if (callName == "AIL_set_redist_directory")
        {
            m_strings.push_back(std::unique_ptr<std::string>(new std::string(unquote(arg(0)))));
            api.AIL_set_redist_directory(m_strings.back()->c_str());
            return true;
        }
        if (callName == "AIL_get_preference")
        {
            api.AIL_get_preference(static_cast<uint32_t>(toInt(arg(0))));
            return true;
        }
        if (callName == "AIL_set_preference")
        {
            api.AIL_set_preference(static_cast<uint32_t>(toInt(arg(0))), static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_lock")
        {
            api.AIL_lock();
            return true;
        }
        if (callName == "AIL_unlock")
        {
            api.AIL_unlock();
            return true;
        }
        if (callName == "AIL_serve")
        {
            api.AIL_serve();
            return true;
        }
        if (callName == "AIL_get_timer_highest_delay")
        {
            api.AIL_get_timer_highest_delay();
            return true;
        }
        if (callName == "AIL_set_file_callbacks")
        {
            const bool on = arg(0) == "cb";
            api.AIL_set_file_callbacks(on ? &cbOpen : nullptr, on ? &cbClose : nullptr, on ? &cbSeek : nullptr, on ? &cbRead : nullptr);
            return true;
        }
        if (callName == "AIL_file_type")
        {
            const std::vector<uint8_t> *img = image(arg(0));
            if (!img)
            {
                skip(c, "unresolved image");
                return false;
            }
            api.AIL_file_type(img->data(), static_cast<uint32_t>(img->size()));
            return true;
        }
        if (callName == "AIL_WAV_info")
        {
            const std::vector<uint8_t> *img = image(arg(0));
            if (!img)
            {
                skip(c, "unresolved image");
                return false;
            }
            MilesSoundInfo info;
            api.AIL_WAV_info(img->data(), &info);
            return true;
        }
        if (callName == "AIL_open_digital_driver")
        {
            bindResult(api.AIL_open_digital_driver(static_cast<uint32_t>(toInt(arg(0))), static_cast<int32_t>(toInt(arg(1))), static_cast<int32_t>(toInt(arg(2))),
                                                 static_cast<uint32_t>(toInt(arg(3)))));
            return true;
        }
        if (callName == "AIL_close_digital_driver")
        {
            if (!need(0, h)) return false;
            api.AIL_close_digital_driver(h);
            return true;
        }
        if (callName == "AIL_digital_CPU_percent")
        {
            if (!need(0, h)) return false;
            api.AIL_digital_CPU_percent(h);
            return true;
        }
        if (callName == "AIL_digital_latency")
        {
            if (!need(0, h)) return false;
            api.AIL_digital_latency(h);
            return true;
        }
        if (callName == "AIL_enumerate_3D_providers")
        {
            const uint32_t before = static_cast<uint32_t>(toInt(arg(0)));
            HPROENUM next = 0;
            if (before != 0)
            {
                const std::map<uint32_t, HPROENUM>::const_iterator it = m_cookies.find(before);
                if (it == m_cookies.end())
                {
                    skip(c, "unknown enumeration cookie");
                    return false;
                }
                next = it->second;
            }
            HPROVIDER dest = 0;
            char *name = nullptr;
            const int32_t more = api.AIL_enumerate_3D_providers(&next, &dest, &name);
            if (more && c.outs.count("next")) m_cookies[static_cast<uint32_t>(toInt(c.outs.find("next")->second))] = next;
            if (more && c.outs.count("dest") && dest != 0) m_labels[c.outs.find("dest")->second] = dest;
            return true;
        }
        if (callName == "AIL_open_3D_provider")
        {
            if (!need(0, h)) return false;
            api.AIL_open_3D_provider(h);
            return true;
        }
        if (callName == "AIL_close_3D_provider")
        {
            if (!need(0, h)) return false;
            api.AIL_close_3D_provider(h);
            return true;
        }
        if (callName == "AIL_open_3D_listener")
        {
            if (!need(0, h)) return false;
            bindResult(api.AIL_open_3D_listener(h));
            return true;
        }
        if (callName == "AIL_close_3D_listener")
        {
            if (!need(0, h)) return false;
            api.AIL_close_3D_listener(h);
            return true;
        }
        if (callName == "AIL_set_3D_position")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_position(h, toFloat(arg(1)), toFloat(arg(2)), toFloat(arg(3)));
            return true;
        }
        if (callName == "AIL_set_3D_velocity_vector")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_velocity_vector(h, toFloat(arg(1)), toFloat(arg(2)), toFloat(arg(3)));
            return true;
        }
        if (callName == "AIL_set_3D_orientation")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_orientation(h, toFloat(arg(1)), toFloat(arg(2)), toFloat(arg(3)), toFloat(arg(4)), toFloat(arg(5)), toFloat(arg(6)));
            return true;
        }
        if (callName == "AIL_set_3D_rolloff_factor")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_rolloff_factor(h, toFloat(arg(1)));
            return true;
        }
        if (callName == "AIL_set_3D_room_type")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_room_type(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_3D_room_type")
        {
            if (!need(0, h)) return false;
            api.AIL_3D_room_type(h);
            return true;
        }
        // 2D samples
        if (callName == "AIL_allocate_sample_handle")
        {
            if (!need(0, h)) return false;
            bindResult(api.AIL_allocate_sample_handle(h));
            return true;
        }
        if (callName == "AIL_init_sample")
        {
            if (!need(0, h)) return false;
            api.AIL_init_sample(h);
            return true;
        }
        if (callName == "AIL_release_sample_handle")
        {
            if (!need(0, h)) return false;
            api.AIL_release_sample_handle(h);
            return true;
        }
        if (callName == "AIL_set_named_sample_file")
        {
            if (!need(0, h)) return false;
            const std::vector<uint8_t> *img = image(arg(2));
            if (!img)
            {
                skip(c, "unresolved image");
                return false;
            }
            m_strings.push_back(std::unique_ptr<std::string>(new std::string(unquote(arg(1)))));
            api.AIL_set_named_sample_file(h, m_strings.back()->c_str(), img->data(), static_cast<uint32_t>(toInt(arg(3))), static_cast<int32_t>(toInt(arg(4))));
            return true;
        }
        if (callName == "AIL_start_sample")
        {
            if (!need(0, h)) return false;
            api.AIL_start_sample(h);
            return true;
        }
        if (callName == "AIL_stop_sample")
        {
            if (!need(0, h)) return false;
            api.AIL_stop_sample(h);
            return true;
        }
        if (callName == "AIL_end_sample")
        {
            if (!need(0, h)) return false;
            api.AIL_end_sample(h);
            return true;
        }
        if (callName == "AIL_sample_status")
        {
            if (!need(0, h)) return false;
            api.AIL_sample_status(h);
            return true;
        }
        if (callName == "AIL_set_sample_loop_count")
        {
            if (!need(0, h)) return false;
            api.AIL_set_sample_loop_count(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_set_sample_loop_block")
        {
            if (!need(0, h)) return false;
            api.AIL_set_sample_loop_block(h, static_cast<int32_t>(toInt(arg(1))), static_cast<int32_t>(toInt(arg(2))));
            return true;
        }
        if (callName == "AIL_register_EOS_callback")
        {
            if (!need(0, h)) return false;
            api.AIL_register_EOS_callback(h, arg(1) == "cb" ? &cbEos : nullptr);
            return true;
        }
        if (callName == "AIL_set_sample_volume_levels")
        {
            if (!need(0, h)) return false;
            api.AIL_set_sample_volume_levels(h, toFloat(arg(1)), toFloat(arg(2)));
            return true;
        }
        if (callName == "AIL_sample_volume_levels")
        {
            if (!need(0, h)) return false;
            float l, r;
            api.AIL_sample_volume_levels(h, &l, &r);
            return true;
        }
        if (callName == "AIL_set_sample_reverb_levels")
        {
            if (!need(0, h)) return false;
            api.AIL_set_sample_reverb_levels(h, toFloat(arg(1)), toFloat(arg(2)));
            return true;
        }
        if (callName == "AIL_set_sample_playback_rate")
        {
            if (!need(0, h)) return false;
            api.AIL_set_sample_playback_rate(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_sample_playback_rate")
        {
            if (!need(0, h)) return false;
            api.AIL_sample_playback_rate(h);
            return true;
        }
        if (callName == "AIL_sample_ms_position")
        {
            if (!need(0, h)) return false;
            int32_t t, cur;
            api.AIL_sample_ms_position(h, &t, &cur);
            return true;
        }
        if (callName == "AIL_set_sample_ms_position")
        {
            if (!need(0, h)) return false;
            api.AIL_set_sample_ms_position(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        // 3D samples
        if (callName == "AIL_allocate_3D_sample_handle")
        {
            if (!need(0, h)) return false;
            bindResult(api.AIL_allocate_3D_sample_handle(h));
            return true;
        }
        if (callName == "AIL_release_3D_sample_handle")
        {
            if (!need(0, h)) return false;
            api.AIL_release_3D_sample_handle(h);
            return true;
        }
        if (callName == "AIL_set_3D_sample_file")
        {
            if (!need(0, h)) return false;
            const std::vector<uint8_t> *img = image(arg(1));
            if (!img)
            {
                skip(c, "unresolved image");
                return false;
            }
            api.AIL_set_3D_sample_file(h, img->data());
            return true;
        }
        if (callName == "AIL_start_3D_sample")
        {
            if (!need(0, h)) return false;
            api.AIL_start_3D_sample(h);
            return true;
        }
        if (callName == "AIL_stop_3D_sample")
        {
            if (!need(0, h)) return false;
            api.AIL_stop_3D_sample(h);
            return true;
        }
        if (callName == "AIL_end_3D_sample")
        {
            if (!need(0, h)) return false;
            api.AIL_end_3D_sample(h);
            return true;
        }
        if (callName == "AIL_3D_sample_status")
        {
            if (!need(0, h)) return false;
            api.AIL_3D_sample_status(h);
            return true;
        }
        if (callName == "AIL_set_3D_sample_loop_count")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_sample_loop_count(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_register_3D_EOS_callback")
        {
            if (!need(0, h)) return false;
            api.AIL_register_3D_EOS_callback(h, arg(1) == "cb" ? &cbEos3d : nullptr);
            return true;
        }
        if (callName == "AIL_set_3D_sample_volume")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_sample_volume(h, toFloat(arg(1)));
            return true;
        }
        if (callName == "AIL_3D_sample_volume")
        {
            if (!need(0, h)) return false;
            api.AIL_3D_sample_volume(h);
            return true;
        }
        if (callName == "AIL_set_3D_sample_playback_rate")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_sample_playback_rate(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_3D_sample_playback_rate")
        {
            if (!need(0, h)) return false;
            api.AIL_3D_sample_playback_rate(h);
            return true;
        }
        if (callName == "AIL_set_3D_sample_offset")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_sample_offset(h, static_cast<uint32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_3D_sample_offset")
        {
            if (!need(0, h)) return false;
            api.AIL_3D_sample_offset(h);
            return true;
        }
        if (callName == "AIL_set_3D_sample_distances")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_sample_distances(h, toFloat(arg(1)), toFloat(arg(2)));
            return true;
        }
        if (callName == "AIL_set_3D_sample_effects_level")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_sample_effects_level(h, toFloat(arg(1)));
            return true;
        }
        if (callName == "AIL_3D_sample_effects_level")
        {
            if (!need(0, h)) return false;
            api.AIL_3D_sample_effects_level(h);
            return true;
        }
        if (callName == "AIL_set_3D_sample_occlusion")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_sample_occlusion(h, toFloat(arg(1)));
            return true;
        }
        if (callName == "AIL_set_3D_sample_obstruction")
        {
            if (!need(0, h)) return false;
            api.AIL_set_3D_sample_obstruction(h, toFloat(arg(1)));
            return true;
        }
        // streams
        if (callName == "AIL_open_stream")
        {
            if (!need(0, h)) return false;
            m_strings.push_back(std::unique_ptr<std::string>(new std::string(unquote(arg(1)))));
            bindResult(api.AIL_open_stream(h, m_strings.back()->c_str(), static_cast<int32_t>(toInt(arg(2)))));
            return true;
        }
        if (callName == "AIL_close_stream")
        {
            if (!need(0, h)) return false;
            api.AIL_close_stream(h);
            return true;
        }
        if (callName == "AIL_start_stream")
        {
            if (!need(0, h)) return false;
            api.AIL_start_stream(h);
            return true;
        }
        if (callName == "AIL_stream_status")
        {
            if (!need(0, h)) return false;
            api.AIL_stream_status(h);
            return true;
        }
        if (callName == "AIL_set_stream_loop_count")
        {
            if (!need(0, h)) return false;
            api.AIL_set_stream_loop_count(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_set_stream_loop_block")
        {
            if (!need(0, h)) return false;
            api.AIL_set_stream_loop_block(h, static_cast<int32_t>(toInt(arg(1))), static_cast<int32_t>(toInt(arg(2))));
            return true;
        }
        if (callName == "AIL_register_stream_callback")
        {
            if (!need(0, h)) return false;
            api.AIL_register_stream_callback(h, arg(1) == "cb" ? &cbStream : nullptr);
            return true;
        }
        if (callName == "AIL_set_stream_volume_levels")
        {
            if (!need(0, h)) return false;
            api.AIL_set_stream_volume_levels(h, toFloat(arg(1)), toFloat(arg(2)));
            return true;
        }
        if (callName == "AIL_stream_volume_levels")
        {
            if (!need(0, h)) return false;
            float l, r;
            api.AIL_stream_volume_levels(h, &l, &r);
            return true;
        }
        if (callName == "AIL_set_stream_reverb_levels")
        {
            if (!need(0, h)) return false;
            api.AIL_set_stream_reverb_levels(h, toFloat(arg(1)), toFloat(arg(2)));
            return true;
        }
        if (callName == "AIL_set_stream_playback_rate")
        {
            if (!need(0, h)) return false;
            api.AIL_set_stream_playback_rate(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        if (callName == "AIL_stream_playback_rate")
        {
            if (!need(0, h)) return false;
            api.AIL_stream_playback_rate(h);
            return true;
        }
        if (callName == "AIL_stream_ms_position")
        {
            if (!need(0, h)) return false;
            int32_t t, cur;
            api.AIL_stream_ms_position(h, &t, &cur);
            return true;
        }
        if (callName == "AIL_set_stream_ms_position")
        {
            if (!need(0, h)) return false;
            api.AIL_set_stream_ms_position(h, static_cast<int32_t>(toInt(arg(1))));
            return true;
        }
        (void)h2;
        skip(c, "not an AIL_ call of MilesApi");
        return false;
    }
}
