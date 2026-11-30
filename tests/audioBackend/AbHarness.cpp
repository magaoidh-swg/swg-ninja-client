// AbHarness.cpp -- see AbHarness.h.
#include "AbHarness.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <sstream>

namespace AbHarness
{
    // ------------------------------------------------------------------------------------------------ signals
    std::vector<uint8_t> wavImage(const std::vector<int16_t> &samples, int rate, int channels)
    {
        const uint32_t dataBytes = static_cast<uint32_t>(samples.size() * 2);
        std::vector<uint8_t> w(44 + dataBytes);
        auto put32 = [&](size_t o, uint32_t v) { w[o] = static_cast<uint8_t>(v); w[o + 1] = static_cast<uint8_t>(v >> 8); w[o + 2] = static_cast<uint8_t>(v >> 16); w[o + 3] = static_cast<uint8_t>(v >> 24); };
        auto put16 = [&](size_t o, uint16_t v) { w[o] = static_cast<uint8_t>(v); w[o + 1] = static_cast<uint8_t>(v >> 8); };
        std::memcpy(&w[0], "RIFF", 4); put32(4, 36 + dataBytes); std::memcpy(&w[8], "WAVEfmt ", 8);
        put32(16, 16); put16(20, 1); put16(22, static_cast<uint16_t>(channels)); put32(24, static_cast<uint32_t>(rate));
        put32(28, static_cast<uint32_t>(rate * 2 * channels)); put16(32, static_cast<uint16_t>(2 * channels)); put16(34, 16);
        std::memcpy(&w[36], "data", 4); put32(40, dataBytes);
        if (dataBytes != 0)
            std::memcpy(&w[44], samples.data(), dataBytes);
        return w;
    }
    std::vector<int16_t> dc(int frames, int16_t value) { return std::vector<int16_t>(static_cast<size_t>(frames), value); }
    std::vector<int16_t> ramp(int frames, int step, int base)
    {
        std::vector<int16_t> v(static_cast<size_t>(frames));
        for (int i = 0; i < frames; ++i) v[static_cast<size_t>(i)] = static_cast<int16_t>(base + step * (i + 1));
        return v;
    }
    std::vector<int16_t> alternating(int frames, int16_t amplitude)
    {
        std::vector<int16_t> v(static_cast<size_t>(frames));
        for (int i = 0; i < frames; ++i) v[static_cast<size_t>(i)] = static_cast<int16_t>((i & 1) ? amplitude : -amplitude);
        return v;
    }
    std::vector<int16_t> sine(int frames, double hz, double amplitude, int rate)
    {
        std::vector<int16_t> v(static_cast<size_t>(frames));
        for (int i = 0; i < frames; ++i) v[static_cast<size_t>(i)] = static_cast<int16_t>(std::lround(amplitude * std::sin(6.283185307179586 * hz * i / rate)));
        return v;
    }
    std::vector<int16_t> interleave(const std::vector<int16_t> &left, const std::vector<int16_t> &right)
    {
        std::vector<int16_t> v(2 * std::min(left.size(), right.size()));
        for (size_t i = 0; i < v.size() / 2; ++i) { v[2 * i] = left[i]; v[2 * i + 1] = right[i]; }
        return v;
    }

    // ------------------------------------------------------------------------------------------------ files
    namespace
    {
        std::mutex s_fileMutex;
        std::map<std::string, std::vector<uint8_t>> s_files;
        struct Open { std::string name; int64_t position; };
        std::map<uint32_t, Open> s_open;
        uint32_t s_nextHandle = 1;
        std::vector<std::string> s_fileLog;

        void logLine(const std::string &line) { s_fileLog.push_back(line); }

        uint32_t MILESCALL cbOpen(const char *name, uint32_t *handle)
        {
            std::lock_guard<std::mutex> lock(s_fileMutex);
            const std::map<std::string, std::vector<uint8_t>>::const_iterator it = s_files.find(name ? name : "");
            if (it == s_files.end() || handle == nullptr)
            {
                logLine(std::string("open ") + (name ? name : "null") + " = 0");
                return 0;
            }
            const uint32_t h = s_nextHandle++;
            Open o; o.name = it->first; o.position = 0;
            s_open[h] = o;
            *handle = h;
            logLine("open " + it->first + " = F" + std::to_string(h));
            return 1;
        }
        void MILESCALL cbClose(uint32_t handle)
        {
            std::lock_guard<std::mutex> lock(s_fileMutex);
            s_open.erase(handle);
            logLine("close F" + std::to_string(handle));
        }
        int32_t MILESCALL cbSeek(uint32_t handle, int32_t offset, uint32_t type)
        {
            std::lock_guard<std::mutex> lock(s_fileMutex);
            std::map<uint32_t, Open>::iterator it = s_open.find(handle);
            if (it == s_open.end()) return 0;
            const int64_t size = static_cast<int64_t>(s_files[it->second.name].size());
            int64_t p = type == 0 ? offset : (type == 1 ? it->second.position + offset : size + offset);
            p = std::max<int64_t>(0, std::min(p, size));
            it->second.position = p;
            logLine("seek F" + std::to_string(handle) + " " + std::to_string(offset) + " " + std::to_string(type) + " = " + std::to_string(p));
            return static_cast<int32_t>(p);
        }
        uint32_t MILESCALL cbRead(uint32_t handle, void *buffer, uint32_t bytes)
        {
            std::lock_guard<std::mutex> lock(s_fileMutex);
            std::map<uint32_t, Open>::iterator it = s_open.find(handle);
            if (it == s_open.end()) return 0;
            const std::vector<uint8_t> &data = s_files[it->second.name];
            const int64_t left = static_cast<int64_t>(data.size()) - it->second.position;
            const uint32_t got = static_cast<uint32_t>(std::max<int64_t>(0, std::min<int64_t>(left, bytes)));
            if (got != 0)
                std::memcpy(buffer, data.data() + it->second.position, got);
            it->second.position += got;
            logLine("read F" + std::to_string(handle) + " " + std::to_string(bytes) + " = " + std::to_string(got));
            return got;
        }
    }
    void addFile(const std::string &name, const std::vector<uint8_t> &bytes) { std::lock_guard<std::mutex> lock(s_fileMutex); s_files[name] = bytes; }
    void clearFiles() { std::lock_guard<std::mutex> lock(s_fileMutex); s_files.clear(); }
    std::vector<std::string> fileLog() { std::lock_guard<std::mutex> lock(s_fileMutex); return s_fileLog; }
    void clearFileLog() { std::lock_guard<std::mutex> lock(s_fileMutex); s_fileLog.clear(); }
    void installFileCallbacks(const MilesApi *api) { api->AIL_set_file_callbacks(&cbOpen, &cbClose, &cbSeek, &cbRead); }

    // ------------------------------------------------------------------------------------------------ analysis
    int modeOf(const std::vector<int16_t> &pcm, int channel, bool skipZero)
    {
        std::map<int, int> counts;
        for (size_t i = static_cast<size_t>(channel); i < pcm.size(); i += 2) if (!skipZero || pcm[i] != 0) ++counts[pcm[i]];
        int best = 0, bestCount = 0;
        for (std::map<int, int>::const_iterator it = counts.begin(); it != counts.end(); ++it) if (it->second > bestCount) { best = it->first; bestCount = it->second; }
        return best;
    }

    Measure analyseOneShot(const std::vector<int16_t> &all)
    {
        Measure m;
        const size_t frames = all.size() / 2;
        size_t first = frames, last = 0;
        for (size_t f = 0; f < frames; ++f)
            if (all[2 * f] != 0 || all[2 * f + 1] != 0) { if (first == frames) first = f; last = f; }
        if (first == frames) return m;
        m.pcm.assign(all.begin() + static_cast<std::ptrdiff_t>(2 * first), all.begin() + static_cast<std::ptrdiff_t>(2 * (last + 1)));
        m.frames = static_cast<int>(last - first + 1);
        m.left = modeOf(m.pcm, 0, true);
        m.right = modeOf(m.pcm, 1, true);
        return m;
    }

    Measure analyseSteady(const std::vector<int16_t> &all)
    {
        Measure m;
        m.pcm = all;
        m.left = modeOf(all, 0, false);
        m.right = modeOf(all, 1, false);
        size_t same = 0;
        for (size_t i = 0; i + 1 < all.size(); i += 2) if (all[i] == m.left && all[i + 1] == m.right) ++same;
        m.steady = all.size() >= 2 ? static_cast<double>(same) / static_cast<double>(all.size() / 2) : 0.0;
        return m;
    }

    std::string rampJumps(const Measure &m, int &firstIndex, int &lastIndex)
    {
        std::string jumps;
        firstIndex = -1; lastIndex = -1;
        int previous = -1;
        int count = 0;
        for (size_t i = 0; i + 1 < m.pcm.size(); i += 2)
        {
            const int index = static_cast<int>(std::lround(m.pcm[i] / 8.0)) - 1;
            if (firstIndex < 0) firstIndex = index;
            if (previous >= 0 && index != previous + 1 && count < 8)
            {
                jumps += (jumps.empty() ? "" : ",") + std::to_string(previous) + ">" + std::to_string(index);
                ++count;
            }
            previous = index;
        }
        lastIndex = previous;
        return jumps;
    }

    std::string head(const Measure &m, size_t n)
    {
        std::string h;
        for (size_t i = 0; i < 2 * n && i < m.pcm.size(); i += 2) h += (h.empty() ? "" : ",") + std::to_string(m.pcm[i]);
        return h;
    }

    // ------------------------------------------------------------------------------------------------ playing
    Measure Runner::oneShot(const std::vector<Voice> &voices, bool drainFirst)
    {
        const MilesApi *a = m_b.api();
        if (drainFirst)
            m_b.waitFrames(m_b.pipelineFrames());
        m_b.clear();
        std::vector<HSAMPLE> handles;
        a->AIL_lock();
        for (size_t i = 0; i < voices.size(); ++i)
        {
            const Voice &v = voices[i];
            const HSAMPLE s = a->AIL_allocate_sample_handle(m_driver);
            a->AIL_init_sample(s);
            a->AIL_set_named_sample_file(s, ".wav", v.image.data(), static_cast<uint32_t>(v.image.size()), 0);
            a->AIL_set_sample_volume_levels(s, v.left, v.right);
            a->AIL_set_sample_reverb_levels(s, 1.0f, 0.0f);
            a->AIL_set_sample_playback_rate(s, v.rate);
            if (v.setBlock)
                a->AIL_set_sample_loop_block(s, v.loopStart, v.loopEnd);
            a->AIL_set_sample_loop_count(s, v.loops);
            a->AIL_start_sample(s);
            handles.push_back(s);
        }
        a->AIL_unlock();
        for (int guard = 0; guard < 20000; ++guard)
        {
            bool done = true;
            for (size_t i = 0; i < handles.size(); ++i) if (a->AIL_sample_status(handles[i]) != SMP_DONE) done = false;
            if (done) break;
            m_b.idle();
        }
        m_b.waitFrames(m_b.pipelineFrames() + 64);
        const Measure m = analyseOneShot(m_b.frames(0, m_b.frameCount()));
        for (size_t i = 0; i < handles.size(); ++i)
        {
            a->AIL_end_sample(handles[i]);
            a->AIL_release_sample_handle(handles[i]);
        }
        return m;
    }

    Measure Runner::steady(const std::function<void()> &apply, bool constantSignal, uint64_t windowFrames)
    {
        apply();
        for (int attempt = 1; ; ++attempt)
        {
            m_b.waitFrames(m_b.pipelineFrames() + 2 * 2096);
            m_b.clear();
            m_b.waitFrames(windowFrames);
            const Measure m = analyseSteady(m_b.frames(0, m_b.frameCount()));
            if (!constantSignal || m.steady >= 0.98 || attempt == 3)
                return m;
            std::printf("    (window not steady yet: %.3f; measured again)\n", m.steady);
        }
    }

    HSAMPLE Runner::startLoop(const std::vector<uint8_t> &image, float left, float right, int rate)
    {
        const MilesApi *a = m_b.api();
        const HSAMPLE s = a->AIL_allocate_sample_handle(m_driver);
        a->AIL_init_sample(s);
        a->AIL_set_named_sample_file(s, ".wav", image.data(), static_cast<uint32_t>(image.size()), 0);
        a->AIL_set_sample_volume_levels(s, left, right);
        a->AIL_set_sample_reverb_levels(s, 1.0f, 0.0f);
        a->AIL_set_sample_playback_rate(s, rate);
        a->AIL_set_sample_loop_block(s, 0, -1);
        a->AIL_set_sample_loop_count(s, 0);
        a->AIL_start_sample(s);
        return s;
    }

    void Runner::endLoop(HSAMPLE s)
    {
        m_b.api()->AIL_end_sample(s);
        m_b.api()->AIL_release_sample_handle(s);
    }

    HSTREAM Runner::openStream(const std::string &name, float left, float right, int loops, int loopStart, int loopEnd, bool setBlock)
    {
        const MilesApi *a = m_b.api();
        const HSTREAM s = a->AIL_open_stream(m_driver, name.c_str(), 0);
        if (s == 0) return 0;
        if (setBlock) a->AIL_set_stream_loop_block(s, loopStart, loopEnd);
        a->AIL_set_stream_loop_count(s, loops);
        a->AIL_set_stream_volume_levels(s, left, right);
        a->AIL_set_stream_reverb_levels(s, 1.0f, 0.0f);
        a->AIL_start_stream(s);
        return s;
    }

    Measure Runner::streamOneShot(const std::string &name, int loops, int loopStart, int loopEnd, bool setBlock, uint64_t maxFrames, float volume)
    {
        const MilesApi *a = m_b.api();
        m_b.waitFrames(m_b.pipelineFrames());
        m_b.clear();
        a->AIL_lock();
        const HSTREAM s = openStream(name, volume, volume, loops, loopStart, loopEnd, setBlock);
        a->AIL_unlock();
        if (s == 0) return Measure();
        for (int guard = 0; guard < 200000 && a->AIL_stream_status(s) != SMP_DONE && m_b.frameCount() < maxFrames; ++guard)
            m_b.idle();
        const bool done = a->AIL_stream_status(s) == SMP_DONE;
        if (done)
            m_b.waitFrames(m_b.pipelineFrames() + 64);
        a->AIL_close_stream(s);
        if (!done)
            m_b.waitFrames(m_b.pipelineFrames() + 64);
        std::vector<int16_t> all = m_b.frames(0, std::min<uint64_t>(m_b.frameCount(), maxFrames));
        Measure m = analyseOneShot(all);
        if (!done) m.extra = "stopped";
        return m;
    }

    // ------------------------------------------------------------------------------------------------ rows
    std::string fmt(const char *format, double value) { char b[64]; std::snprintf(b, sizeof(b), format, value); return b; }
    std::string fmtFloatBits(float value)
    {
        uint32_t bits; std::memcpy(&bits, &value, 4);
        char b[64]; std::snprintf(b, sizeof(b), "%.9g(0x%08x)", static_cast<double>(value), bits);
        return b;
    }
    bool writeRows(const std::string &path, const std::vector<Row> &rows, const std::string &header)
    {
        std::ofstream f(path.c_str(), std::ios::binary);
        if (!f) return false;
        f << header;
        for (size_t i = 0; i < rows.size(); ++i)
            f << rows[i].id << '\t' << rows[i].left << '\t' << rows[i].right << '\t' << rows[i].frames << '\t' << rows[i].extra << '\n';
        return f.good();
    }
    bool readRows(const std::string &path, std::vector<Row> &rows)
    {
        std::ifstream f(path.c_str(), std::ios::binary);
        if (!f) return false;
        std::string line;
        while (std::getline(f, line))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            std::vector<std::string> c;
            std::stringstream ss(line);
            std::string cell;
            while (std::getline(ss, cell, '\t')) c.push_back(cell);
            if (c.size() < 4) continue;
            Row r;
            r.id = c[0]; r.left = std::atoi(c[1].c_str()); r.right = std::atoi(c[2].c_str()); r.frames = std::atoi(c[3].c_str());
            r.extra = c.size() > 4 ? c[4] : std::string();
            rows.push_back(r);
        }
        return true;
    }
    bool writePcm(const std::string &path, const std::vector<int16_t> &pcm)
    {
        std::ofstream f(path.c_str(), std::ios::binary);
        if (!f) return false;
        if (!pcm.empty())
            f.write(reinterpret_cast<const char *>(pcm.data()), static_cast<std::streamsize>(pcm.size() * 2));
        return f.good();
    }
}
