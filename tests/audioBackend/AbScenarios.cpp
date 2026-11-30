// AbScenarios.cpp -- see AbScenarios.h.
#include "AbScenarios.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>

using namespace AbHarness;

namespace AbScenarios
{
    namespace
    {
        std::atomic<int> s_eosCount(0);
        std::atomic<int> s_streamEosCount(0);
        std::atomic<unsigned long> s_eosThread(0);
        void MILESCALL onEos(HSAMPLE) { ++s_eosCount; s_eosThread = GetCurrentThreadId(); }
        void MILESCALL onStreamEos(HSTREAM) { ++s_streamEosCount; }

        std::string pcmText(const std::vector<int16_t> &pcm)
        {
            char b[64];
            std::snprintf(b, sizeof(b), "fnv=%08x n=%zu", pcmHash(pcm), pcm.size() / 2);
            return b;
        }

        void add(std::vector<Row> &rows, const std::string &id, const Measure &m, const std::string &extra, bool pcm)
        {
            Row r;
            r.id = id; r.left = m.left; r.right = m.right; r.frames = m.frames;
            r.extra = extra;
            if (pcm)
            {
                r.extra += (r.extra.empty() ? "" : " ") + pcmText(m.pcm);
                r.pcm = m.pcm;
                r.comparePcm = true;
            }
            std::printf("  %-44s L %6d R %6d frames %6d  %s\n", r.id.c_str(), r.left, r.right, r.frames, r.extra.c_str());
            rows.push_back(r);
        }
        void addText(std::vector<Row> &rows, const std::string &id, const std::string &extra)
        {
            Measure none;
            add(rows, id, none, extra, false);
        }

        const GameFile *findFile(const Options &o, const std::string &name)
        {
            for (size_t i = 0; i < o.mp3Files.size(); ++i) if (o.mp3Files[i].name == name && !o.mp3Files[i].bytes.empty()) return &o.mp3Files[i];
            return nullptr;
        }

        std::string statusText(uint32_t s) { return std::to_string(s); }

        // ---------------------------------------------------------------------------------------------- the defaults, the info calls
        void preferences(Runner &r, std::vector<Row> &rows)
        {
            const MilesApi *a = r.backend().api();
            for (uint32_t i = 0; i < 64; ++i)
            {
                Measure m;
                m.left = a->AIL_get_preference(i);
                add(rows, "pref_" + std::to_string(i), m, "", false);
            }
        }

        void info(Runner &r, const Options &o, std::vector<Row> &rows)
        {
            const MilesApi *a = r.backend().api();
            const std::vector<uint8_t> mono = wavImage(ramp(4000), 22050, 1);
            const std::vector<uint8_t> stereo = wavImage(interleave(ramp(1000), dc(1000, 5)), 44100, 2);
            addText(rows, "info_file_type wav_mono", std::to_string(a->AIL_file_type(mono.data(), static_cast<uint32_t>(mono.size()))));
            addText(rows, "info_file_type wav_stereo", std::to_string(a->AIL_file_type(stereo.data(), static_cast<uint32_t>(stereo.size()))));
            const uint8_t junk[64] = { 'h', 'e', 'l', 'l', 'o' };
            addText(rows, "info_file_type junk", std::to_string(a->AIL_file_type(junk, sizeof(junk))));
            const GameFile *mp3 = findFile(o, "sample/voc_wookiee_med_2sec_01.mp3");
            if (mp3)
                addText(rows, "info_file_type mp3", std::to_string(a->AIL_file_type(mp3->bytes.data(), static_cast<uint32_t>(mp3->bytes.size()))));
            const std::vector<uint8_t> *images[2] = { &mono, &stereo };
            const char *names[2] = { "mono", "stereo" };
            for (int k = 0; k < 2; ++k)
            {
                MilesSoundInfo info;
                std::memset(&info, 0, sizeof(info));
                const int ok = a->AIL_WAV_info(images[k]->data(), &info);
                char b[200];
                std::snprintf(b, sizeof(b), "ok=%d format=%d rate=%u bits=%d channels=%d samples=%u data_len=%u block_size=%u data_off=%d initial_off=%d", ok,
                              info.format, info.rate, info.bits, info.channels, info.samples, info.data_len, info.block_size,
                              info.data_ptr ? static_cast<int>(static_cast<const uint8_t *>(info.data_ptr) - images[k]->data()) : -1,
                              info.initial_ptr ? static_cast<int>(static_cast<const uint8_t *>(info.initial_ptr) - images[k]->data()) : -1);
                addText(rows, std::string("info_WAV_info ") + names[k], b);
            }
        }

        // ---------------------------------------------------------------------------------------------- handle state
        void state(Runner &r, std::vector<Row> &rows)
        {
            const MilesApi *a = r.backend().api();
            const std::vector<uint8_t> image = wavImage(ramp(4000), 22050, 1);
            std::string t;
            float l = -1.0f, rr = -1.0f;
            int total = -1, current = -1;
            const HSAMPLE s = a->AIL_allocate_sample_handle(r.driver());
            a->AIL_sample_volume_levels(s, &l, &rr);
            t += "allocate: status=" + statusText(a->AIL_sample_status(s)) + " rate=" + std::to_string(a->AIL_sample_playback_rate(s)) + " levels=" + fmtFloatBits(l) + "," + fmtFloatBits(rr);
            a->AIL_init_sample(s);
            t += " init: status=" + statusText(a->AIL_sample_status(s));
            const int ok = a->AIL_set_named_sample_file(s, ".wav", image.data(), static_cast<uint32_t>(image.size()), 0);
            a->AIL_sample_ms_position(s, &total, &current);
            t += " file: ok=" + std::to_string(ok) + " status=" + statusText(a->AIL_sample_status(s)) + " rate=" + std::to_string(a->AIL_sample_playback_rate(s))
                 + " ms=" + std::to_string(total) + "/" + std::to_string(current);
            a->AIL_set_sample_playback_rate(s, 44100);
            a->AIL_sample_ms_position(s, &total, &current);
            t += " at44100: ms=" + std::to_string(total) + "/" + std::to_string(current);
            a->AIL_set_sample_playback_rate(s, 22050);
            a->AIL_set_sample_volume_levels(s, 0.3f, 0.7f);
            a->AIL_sample_volume_levels(s, &l, &rr);
            t += " levels(0.3,0.7)=" + fmtFloatBits(l) + "," + fmtFloatBits(rr);
            a->AIL_set_sample_volume_levels(s, 1.5f, -0.25f);
            a->AIL_sample_volume_levels(s, &l, &rr);
            t += " levels(1.5,-0.25)=" + fmtFloatBits(l) + "," + fmtFloatBits(rr);
            a->AIL_set_sample_volume_levels(s, 1.0f, 1.0f);
            a->AIL_set_sample_playback_rate(s, 100);
            t += " rate(100)=" + std::to_string(a->AIL_sample_playback_rate(s));
            a->AIL_set_sample_playback_rate(s, 22050);
            s_eosCount = 0;
            a->AIL_register_EOS_callback(s, &onEos);
            a->AIL_set_sample_loop_count(s, 1);
            a->AIL_start_sample(s);
            t += " start: status=" + statusText(a->AIL_sample_status(s));
            a->AIL_set_sample_ms_position(s, 100);
            a->AIL_sample_ms_position(s, &total, &current);
            t += " set_ms(100): ms=" + std::to_string(total) + "/" + std::to_string(current);
            for (int guard = 0; guard < 20000 && a->AIL_sample_status(s) != SMP_DONE; ++guard) r.backend().idle();
            a->AIL_sample_ms_position(s, &total, &current);
            t += " done: status=" + statusText(a->AIL_sample_status(s)) + " ms=" + std::to_string(total) + "/" + std::to_string(current) + " eos=" + std::to_string(s_eosCount.load())
                 + " eos_on_caller=" + std::to_string(s_eosThread.load() == GetCurrentThreadId() ? 1 : 0);
            a->AIL_start_sample(s);
            const uint32_t restarted = a->AIL_sample_status(s);
            a->AIL_stop_sample(s);
            a->AIL_sample_ms_position(s, &total, &current);
            t += " restart: status=" + statusText(restarted) + " stop: status=" + statusText(a->AIL_sample_status(s));
            a->AIL_end_sample(s);
            a->AIL_sample_ms_position(s, &total, &current);
            t += " end: status=" + statusText(a->AIL_sample_status(s)) + " ms=" + std::to_string(total) + "/" + std::to_string(current) + " eos=" + std::to_string(s_eosCount.load());
            a->AIL_register_EOS_callback(s, nullptr);
            a->AIL_release_sample_handle(s);
            r.backend().waitFrames(r.backend().pipelineFrames());
            addText(rows, "state_2d", t);

            // the stream life
            addFile("probe/ramp20000.wav", wavImage(ramp(20000, 1, 0), 22050, 1));
            std::string u;
            const HSTREAM m = a->AIL_open_stream(r.driver(), "probe/ramp20000.wav", 0);
            if (m != 0)
            {
                a->AIL_stream_ms_position(m, &total, &current);
                u += "open: status=" + statusText(a->AIL_stream_status(m)) + " rate=" + std::to_string(a->AIL_stream_playback_rate(m)) + " ms=" + std::to_string(total) + "/" + std::to_string(current);
                a->AIL_stream_volume_levels(m, &l, &rr);
                u += " levels=" + fmtFloatBits(l) + "," + fmtFloatBits(rr);
                s_streamEosCount = 0;
                a->AIL_register_stream_callback(m, &onStreamEos);
                a->AIL_set_stream_volume_levels(m, 0.0f, 0.0f);
                a->AIL_start_stream(m);
                u += " start: status=" + statusText(a->AIL_stream_status(m));
                for (int guard = 0; guard < 200000 && a->AIL_stream_status(m) != SMP_DONE; ++guard) r.backend().idle();
                a->AIL_stream_ms_position(m, &total, &current);
                u += " done: status=" + statusText(a->AIL_stream_status(m)) + " ms=" + std::to_string(total) + "/" + std::to_string(current) + " eos=" + std::to_string(s_streamEosCount.load());
                a->AIL_close_stream(m);
            }
            else
                u = "open failed";
            addText(rows, "state_stream", u);
            r.backend().waitFrames(r.backend().pipelineFrames());
        }

        // ---------------------------------------------------------------------------------------------- the resampler
        const int cms_rates[] = { 5000, 8000, 11025, 11111, 16000, 20000, 22050, 22051, 22255, 24640, 30000, 32000, 33333, 40000, 44100, 48000, 60000 };

        void resampler(Runner &r, std::vector<Row> &rows)
        {
            const std::vector<uint8_t> marker = wavImage(dc(4000, 16000), 22050, 1);
            const std::vector<uint8_t> rampWav = wavImage(ramp(4000), 22050, 1);
            const std::vector<uint8_t> altWav = wavImage(alternating(4000, 30000), 22050, 1);
            const std::vector<uint8_t> stereoWav = wavImage(interleave(ramp(4000), alternating(4000, 30000)), 22050, 2);
            for (size_t k = 0; k < sizeof(cms_rates) / sizeof(cms_rates[0]); ++k)
            {
                const int rate = cms_rates[k];
                for (int sig = 0; sig < 3; ++sig)
                {
                    std::vector<Voice> voices;
                    if (sig < 2)
                    {
                        Voice m; m.image = marker; m.rate = rate; m.left = 1.0f; m.right = 0.0f;
                        Voice p; p.image = sig == 0 ? rampWav : altWav; p.rate = rate; p.left = 0.0f; p.right = 1.0f;
                        voices.push_back(m); voices.push_back(p);
                    }
                    else
                    {
                        Voice p; p.image = stereoWav; p.rate = rate;
                        voices.push_back(p);
                    }
                    const Measure m = r.oneShot(voices);
                    const char *names[3] = { "ramp_m", "alt_m", "stereo" };
                    add(rows, "rs_" + std::to_string(rate) + " " + names[sig], m, "", true);
                }
            }
            const int vrates[] = { 11025, 30000, 44100 };
            const float volumes[] = { 0.5f, 0.1f };
            for (size_t k = 0; k < 3; ++k)
                for (size_t v = 0; v < 2; ++v)
                {
                    Voice m; m.image = marker; m.rate = vrates[k]; m.left = 1.0f; m.right = 0.0f;
                    Voice p; p.image = altWav; p.rate = vrates[k]; p.left = 0.0f; p.right = volumes[v];
                    std::vector<Voice> voices; voices.push_back(m); voices.push_back(p);
                    add(rows, "rsv_" + std::to_string(vrates[k]) + " alt_m v=" + fmt("%g", volumes[v]), r.oneShot(voices), "", true);
                }
        }

        void loops(Runner &r, std::vector<Row> &rows)
        {
            const std::vector<uint8_t> marker = wavImage(dc(4000, 16000), 22050, 1);
            const std::vector<uint8_t> rampWav = wavImage(ramp(4000), 22050, 1);
            struct Case { int rate; int loops; int start; int end; bool block; };
            const Case cases[] = { { 11025, 2, 2000, 6000, true }, { 30000, 2, 2000, 6000, true }, { 44100, 2, 2000, 6000, true }, { 30000, 3, 0, -1, false },
                                   { 22050, 2, 7999, 8000, true }, { 22050, 2, 0, 1, true }, { 22050, 2, 6000, 2000, true }, { 22050, 2, 3, 9000, true } };
            for (size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); ++k)
            {
                const Case &c = cases[k];
                Voice m; m.image = marker; m.rate = c.rate; m.left = 1.0f; m.right = 0.0f; m.loops = c.loops; m.loopStart = c.start; m.loopEnd = c.end; m.setBlock = c.block;
                Voice p = m; p.image = rampWav; p.left = 0.0f; p.right = 1.0f;
                std::vector<Voice> voices; voices.push_back(m); voices.push_back(p);
                char id[96];
                std::snprintf(id, sizeof(id), "loop_%d count=%d block=%d,%d%s", c.rate, c.loops, c.start, c.end, c.block ? "" : " (none)");
                add(rows, id, r.oneShot(voices), "", true);
            }
            // stereo: byte offsets of 4-byte frames (and odd ones)
            const std::vector<uint8_t> stereoWav = wavImage(interleave(ramp(4000), ramp(4000, -8, 0)), 22050, 2);
            const int blocks[][2] = { { 4000, 12000 }, { 4001, 12003 }, { 4002, 12002 } };
            for (int k = 0; k < 3; ++k)
            {
                Voice p; p.image = stereoWav; p.loops = 2; p.loopStart = blocks[k][0]; p.loopEnd = blocks[k][1];
                std::vector<Voice> voices; voices.push_back(p);
                char id[96];
                std::snprintf(id, sizeof(id), "loop_stereo count=2 block=%d,%d", blocks[k][0], blocks[k][1]);
                add(rows, id, r.oneShot(voices), "", true);
            }
        }

        // ---------------------------------------------------------------------------------------------- sums, stereo levels
        void sums(Runner &r, std::vector<Row> &rows)
        {
            struct Case { int16_t value; float volume; int voices; };
            const Case cases[] = { { 16384, 1.0f, 2 }, { 32767, 1.0f, 2 }, { -32768, 1.0f, 2 }, { -7, 0.5f, 2 }, { 7, 0.5f, 2 }, { 3, 0.5f, 2 }, { -1, 0.5f, 2 },
                                   { 1, 0.5f, 2 }, { 16384, 1.0f, 3 }, { 20000, 0.9f, 2 }, { -20000, 0.9f, 2 }, { 12345, 0.333f, 3 } };
            for (size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); ++k)
            {
                const std::vector<uint8_t> image = wavImage(dc(2205, cases[k].value), 22050, 1);
                std::vector<HSAMPLE> live;
                const Measure m = r.steady([&]() {
                    r.backend().api()->AIL_lock();
                    for (int v = 0; v < cases[k].voices; ++v) live.push_back(r.startLoop(image, cases[k].volume, cases[k].volume));
                    r.backend().api()->AIL_unlock();
                });
                for (size_t i = 0; i < live.size(); ++i) r.endLoop(live[i]);
                char id[96];
                std::snprintf(id, sizeof(id), "sum_%d x %d v=%g", cases[k].voices, cases[k].value, static_cast<double>(cases[k].volume));
                add(rows, id, m, "steady=" + fmt("%.3f", m.steady), false);
            }
            // a voice and its negative: the sum of the shifted products (exact cancellation or not)
            {
                const std::vector<uint8_t> plus = wavImage(dc(2205, 7), 22050, 1);
                const std::vector<uint8_t> minus = wavImage(dc(2205, -7), 22050, 1);
                std::vector<HSAMPLE> live;
                const Measure m = r.steady([&]() {
                    r.backend().api()->AIL_lock();
                    live.push_back(r.startLoop(plus, 0.5f, 0.5f));
                    live.push_back(r.startLoop(minus, 0.5f, 0.5f));
                    r.backend().api()->AIL_unlock();
                });
                for (size_t i = 0; i < live.size(); ++i) r.endLoop(live[i]);
                add(rows, "sum_7 + -7 v=0.5", m, "steady=" + fmt("%.3f", m.steady), false);
            }
        }

        void stereo(Runner &r, std::vector<Row> &rows)
        {
            const std::vector<uint8_t> image = wavImage(interleave(dc(2205, 16384), dc(2205, 8192)), 22050, 2);
            const HSAMPLE s = r.startLoop(image, 1.0f, 1.0f);
            const float levels[][2] = { { 1.0f, 1.0f }, { 0.5f, 0.5f }, { 1.0f, 0.0f }, { 0.0f, 1.0f }, { 0.25f, 0.75f }, { 0.812252402f, 0.812252402f } };
            for (int k = 0; k < 6; ++k)
            {
                const Measure m = r.steady([&]() { r.backend().api()->AIL_set_sample_volume_levels(s, levels[k][0], levels[k][1]); });
                add(rows, "st_16384,8192 l=" + fmt("%g", levels[k][0]) + " r=" + fmt("%g", levels[k][1]), m, "steady=" + fmt("%.3f", m.steady), false);
            }
            r.endLoop(s);
            const int16_t pairs[][2] = { { -7, 7 }, { 32767, -32768 }, { 1, -1 } };
            for (int k = 0; k < 3; ++k)
            {
                const std::vector<uint8_t> img = wavImage(interleave(dc(2205, pairs[k][0]), dc(2205, pairs[k][1])), 22050, 2);
                HSAMPLE v = 0;
                const Measure m = r.steady([&]() { v = r.startLoop(img, 0.5f, 0.5f); });
                r.endLoop(v);
                add(rows, "st_" + std::to_string(pairs[k][0]) + "," + std::to_string(pairs[k][1]) + " v=0.5", m, "steady=" + fmt("%.3f", m.steady), false);
            }
            // a stereo voice at another rate (the stereo interpolation), one shot
            const std::vector<uint8_t> ramps = wavImage(interleave(ramp(2000), ramp(2000, -8, 0)), 11025, 2);
            Voice p; p.image = ramps; p.rate = 11025;
            std::vector<Voice> voices; voices.push_back(p);
            add(rows, "st_ramp 11025", r.oneShot(voices), "", true);
        }

        // ---------------------------------------------------------------------------------------------- streams
        std::string openLog(const std::vector<std::string> &log)
        {
            std::string t;
            for (size_t i = 0; i < log.size() && i < 40; ++i) t += (t.empty() ? "" : ";") + log[i];
            return t;
        }

        void streams(Runner &r, const Options &o, std::vector<Row> &rows)
        {
            const MilesApi *a = r.backend().api();
            addFile("probe/ramp20000.wav", wavImage(ramp(20000, 1, 0), 22050, 1));
            addFile("probe/ramp4000.wav", wavImage(ramp(4000), 22050, 1));
            addFile("probe/ramp4000_30000.wav", wavImage(ramp(4000), 30000, 1));
            addFile("probe/stereo_ramp.wav", wavImage(interleave(ramp(4000), ramp(4000, -8, 0)), 22050, 2));
            addFile("probe/dc16384.wav", wavImage(dc(22050, 16384), 22050, 1));
            addFile("probe/stereo_dc.wav", wavImage(interleave(dc(22050, 16384), dc(22050, 8192)), 22050, 2));

            // the file I/O of an open, and of the first service
            {
                clearFileLog();
                a->AIL_lock();
                const HSTREAM s = a->AIL_open_stream(r.driver(), "probe/ramp20000.wav", 0);
                const std::vector<std::string> atOpen = fileLog();
                a->AIL_unlock();
                addText(rows, "stream_io open wav", openLog(atOpen));
                if (s != 0) a->AIL_close_stream(s);
                const GameFile *mp3 = findFile(o, "music/mus_int_complete_rebel.mp3");
                if (mp3)
                {
                    addFile(mp3->name, mp3->bytes);
                    clearFileLog();
                    a->AIL_lock();
                    const HSTREAM t = a->AIL_open_stream(r.driver(), mp3->name.c_str(), 0);
                    const std::vector<std::string> log = fileLog();
                    a->AIL_unlock();
                    addText(rows, "stream_io open mp3", openLog(log));
                    if (t != 0) a->AIL_close_stream(t);
                }
                clearFileLog();
            }

            Measure m = r.streamOneShot("probe/ramp20000.wav", 1, 0, -1, false, 400000);
            add(rows, "stream_wav ramp20000", m, "", true);
            {
                const std::vector<std::string> log = fileLog();
                std::string reads;
                size_t count = 0;
                for (size_t i = 0; i < log.size(); ++i) if (log[i].compare(0, 5, "read ") == 0 && ++count <= 12) reads += (reads.empty() ? "" : ";") + log[i].substr(log[i].find(' ', 5) + 1);
                addText(rows, "stream_io reads ramp20000", std::to_string(count) + " reads: " + reads);
            }
            add(rows, "stream_wav loop count=2 block=2000,6000", r.streamOneShot("probe/ramp4000.wav", 2, 2000, 6000, true, 400000), "", true);
            add(rows, "stream_wav loop count=3", r.streamOneShot("probe/ramp4000.wav", 3, 0, -1, false, 400000), "", true);
            add(rows, "stream_wav rate 30000", r.streamOneShot("probe/ramp4000_30000.wav", 1, 0, -1, false, 400000), "", true);
            add(rows, "stream_wav stereo ramp", r.streamOneShot("probe/stereo_ramp.wav", 1, 0, -1, false, 400000), "", true);
            add(rows, "stream_wav stereo loop count=2 block=4002,12002", r.streamOneShot("probe/stereo_ramp.wav", 2, 4002, 12002, true, 400000), "", true);

            // levels of streams (steady): a mono and a stereo DC stream looping for ever
            const char *files[2] = { "probe/dc16384.wav", "probe/stereo_dc.wav" };
            for (int k = 0; k < 2; ++k)
            {
                a->AIL_lock();
                const HSTREAM s = r.openStream(files[k], 1.0f, 1.0f, 0, 0, -1, false);
                a->AIL_unlock();
                if (s == 0) { addText(rows, std::string("stream_level ") + files[k], "open failed"); continue; }
                const float levels[][2] = { { 1.0f, 1.0f }, { 0.5f, 0.25f }, { 1.0f, 0.0f } };
                for (int l = 0; l < 3; ++l)
                {
                    const Measure st = r.steady([&]() { a->AIL_set_stream_volume_levels(s, levels[l][0], levels[l][1]); });
                    add(rows, std::string("stream_level ") + (k ? "stereo" : "mono") + " l=" + fmt("%g", levels[l][0]) + " r=" + fmt("%g", levels[l][1]), st,
                        "steady=" + fmt("%.3f", st.steady), false);
                }
                a->AIL_close_stream(s);
            }
        }

        void mp3(Runner &r, const Options &o, std::vector<Row> &rows)
        {
            struct Case { const char *name; int loops; int start; int end; bool block; uint64_t maxFrames; const char *id; };
            const Case cases[] = {
                { "sample/voc_wookiee_med_2sec_01.mp3", 1, 0, -1, false, 400000, "stream_mp3 22050 mono" },
                { "music/mus_int_complete_rebel.mp3", 1, 0, -1, false, 3 * 22050, "stream_mp3 22050 stereo 3s" },
                { "music/amb_alarm_air_raid.mp3", 1, 0, -1, false, 400000, "stream_mp3 44100 stereo" },
                { "sample/voc_wookiee_med_2sec_01.mp3", 2, 4000, 12000, true, 400000, "stream_mp3 22050 mono loop count=2 block=4000,12000" },
                { "music/mus_int_complete_rebel.mp3", 2, 20000, 40000, true, 400000, "stream_mp3 22050 stereo loop count=2 block=20000,40000" },
            };
            for (size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); ++k)
            {
                const GameFile *f = findFile(o, cases[k].name);
                if (!f) { addText(rows, cases[k].id, std::string("missing ") + cases[k].name); continue; }
                addFile(f->name, f->bytes);
                add(rows, cases[k].id, r.streamOneShot(f->name, cases[k].loops, cases[k].start, cases[k].end, cases[k].block, cases[k].maxFrames), "", true);
            }
            const GameFile *f = findFile(o, "sample/ui_npe2_quest_step_complete.mp3");
            if (f)
            {
                const MilesApi *a = r.backend().api();
                r.backend().waitFrames(r.backend().pipelineFrames());
                r.backend().clear();
                const HSAMPLE s = a->AIL_allocate_sample_handle(r.driver());
                a->AIL_init_sample(s);
                const int ok = a->AIL_set_named_sample_file(s, ".mp3", f->bytes.data(), static_cast<uint32_t>(f->bytes.size()), 0);
                int total = -1, current = -1;
                a->AIL_sample_ms_position(s, &total, &current);
                const int rate = a->AIL_sample_playback_rate(s);
                a->AIL_set_sample_volume_levels(s, 1.0f, 1.0f);
                a->AIL_set_sample_loop_count(s, 1);
                a->AIL_start_sample(s);
                for (int guard = 0; guard < 40000 && a->AIL_sample_status(s) != SMP_DONE; ++guard) r.backend().idle();
                r.backend().waitFrames(r.backend().pipelineFrames() + 64);
                const Measure m = analyseOneShot(r.backend().frames(0, r.backend().frameCount()));
                a->AIL_end_sample(s);
                a->AIL_release_sample_handle(s);
                add(rows, "mp3s_ ui_npe2_quest_step_complete", m, "ok=" + std::to_string(ok) + " rate=" + std::to_string(rate) + " ms=" + std::to_string(total), true);
            }
        }
    }

    std::vector<std::string> mp3FileNames()
    {
        std::vector<std::string> v;
        v.push_back("sample/voc_wookiee_med_2sec_01.mp3");
        v.push_back("music/mus_int_complete_rebel.mp3");
        v.push_back("music/amb_alarm_air_raid.mp3");
        v.push_back("sample/ui_npe2_quest_step_complete.mp3");
        return v;
    }

    void run(Runner &runner, const Options &options, std::vector<Row> &rows)
    {
        installFileCallbacks(runner.backend().api());
        if (options.state)
        {
            std::puts("preferences, info, state:");
            preferences(runner, rows);
            info(runner, options, rows);
        }
        // a silent looping voice keeps the output running, as the game's ambience does
        const std::vector<uint8_t> zeros = wavImage(dc(2205, 0), 22050, 1);
        const HSAMPLE keepAlive = runner.startLoop(zeros, 1.0f, 1.0f);
        if (options.state) state(runner, rows);
        if (options.resampler) { std::puts("resampler:"); resampler(runner, rows); }
        if (options.loops) { std::puts("loops:"); loops(runner, rows); }
        if (options.sums) { std::puts("sums:"); sums(runner, rows); }
        if (options.stereo) { std::puts("stereo:"); stereo(runner, rows); }
        if (options.streams) { std::puts("streams:"); streams(runner, options, rows); }
        if (options.mp3) { std::puts("mp3:"); mp3(runner, options, rows); }
        runner.endLoop(keepAlive);
    }

    uint32_t pcmHash(const std::vector<int16_t> &pcm)
    {
        uint32_t h = 0x811c9dc5u;
        const uint8_t *p = reinterpret_cast<const uint8_t *>(pcm.data());
        for (size_t i = 0; i < pcm.size() * 2; ++i) { h ^= p[i]; h *= 0x01000193u; }
        return h;
    }

    double snrDb(const std::vector<int16_t> &reference, const std::vector<int16_t> &test, int maxShift, int &shift)
    {
        const long long nr = static_cast<long long>(reference.size() / 2), nt = static_cast<long long>(test.size() / 2);
        double best = -1e9;
        shift = 0;
        for (int s = -maxShift; s <= maxShift; ++s)
        {
            double signal = 0.0, noise = 0.0;
            long long n = 0;
            for (long long f = 0; f < nr; ++f)
            {
                const long long g = f + s;
                if (g < 0 || g >= nt) continue;
                for (int c = 0; c < 2; ++c)
                {
                    const double a = reference[static_cast<size_t>(2 * f + c)], b = test[static_cast<size_t>(2 * g + c)];
                    signal += a * a; noise += (a - b) * (a - b);
                }
                ++n;
            }
            if (n < nr / 2 || signal <= 0.0) continue;
            const double snr = noise <= 0.0 ? 200.0 : 10.0 * std::log10(signal / noise);
            if (snr > best) { best = snr; shift = s; }
        }
        return best;
    }
}
