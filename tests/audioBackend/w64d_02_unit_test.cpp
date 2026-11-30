// w64d_02_unit_test -- the parts of the Miles replacement's part 2, each on values Miles produced
//   * the Fast 2D law (MilesSpatial.h) on rows Miles produced: the yawed and skewed listener, the rear step
//     next to +-90 degrees, the distance in double precision, the rolloff law, v^(5/3), obstruction and volume combined;
//   * the occlusion low-pass: the bypass (o = 0.001 plays unfiltered, 0.0625 does not), the cut-off, a settled DC level, and its state kept on a
//     reused 3D handle (Miles: a new voice starts from the previous voice's last output);
//   * a 3D handle's life through the API: no end-of-sample callback on a release (unlike 2D), the offset rounded up to a sample and read back
//     unclamped, an offset set before the start ignored, a finished voice's offset kept by AIL_end_3D_sample, a stopped one's callback there;
//   * two robustness cases: a long WAV stream holds a bounded window of its file (and plays every frame, the loop's frames read
//     again), and a RIFF header that claims more than the buffer holds (AIL_set_3D_sample_file passes no size) is bounded by the readable memory.
// Runs on x86 and x64; needs no install.
#include "Ab3dScenarios.h"
#include "AbHarness.h"
#include "AudioTestEnv.h"
#include "MilesSpatial.h"
#include "ReplacementBackend.h"
#include "WavFormat.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace AbHarness;
using namespace MilesBackend;

namespace
{
    std::atomic<int> s_eos3d(0);
    void MILESCALL onEos3d(H3DSAMPLE) { ++s_eos3d; }

    void gains(const Listener3d &l, const Emitter3d &e, int &left, int &right)
    {
        const ChannelLevels c = fast2dLevels(l, e);
        left = levelToGain(c.left);
        right = levelToGain(c.right);
    }

    void law()
    {
        std::puts("the Fast 2D law on recorded rows:");
        struct Case { const char *row; float fwd[3]; float up[3]; float p[3]; float volume, obstruction, rolloff, maxD, minD; int left, right; };
        const Case cases[] = {
            { "d3_orient yaw s=1,0,0", { 0.6f, 0, 0.8f }, { 0, 1, 0 }, { 1, 0, 0 }, 1, 0, 0, 16, 2, 419, 1629 },
            { "d3_orient skew s=1,0,0", { 0, 0, 1 }, { 0.5f, 1, 0 }, { 1, 0, 0 }, 1, 0, 0, 16, 2, 302, 1746 },
            { "d3_orient pitch s=0,-1,0 (behind)", { 0, 0.6f, 0.8f }, { 0, 0.8f, -0.6f }, { 0, -1, 0 }, 1, 0, 0, 16, 2, 768, 768 },
            { "d3_pan p=1,0,0.000976562 (just in front)", { 0, 0, 1 }, { 0, 1, 0 }, { 1, 0, 0.0009765625f }, 1, 0, 0, 16, 2, 1, 2047 },
            { "d3_pan p=1,0,-0.000976562 (just behind)", { 0, 0, 1 }, { 0, 1, 0 }, { 1, 0, -0.0009765625f }, 1, 0, 0, 16, 2, 0, 1536 },
            { "d3_pan p=6,0,-2", { 0, 0, 1 }, { 0, 1, 0 }, { 6, 0, -2 }, 1, 0, 0, 16, 2, 157, 1379 },
            { "d3_pan p=0,0,0 (at the listener)", { 0, 0, 1 }, { 0, 1, 0 }, { 0, 0, 0 }, 1, 0, 0, 16, 2, 1024, 1024 },
            { "d3_dist r=0 max=8 min=2 p=4.8,0,6.4 (beyond max in double)", { 0, 0, 1 }, { 0, 1, 0 }, { 4.8f, 0, 6.4f }, 1, 0, 0, 8, 2, 0, 0 },
            { "d3_dist r=0 max=2 min=8 p=0,0,3 (the cut-off is max(max, min))", { 0, 0, 1 }, { 0, 1, 0 }, { 0, 0, 3 }, 1, 0, 0, 2, 8, 1024, 1024 },
            { "d3_dist r=3.75 max=8 min=2 p=2.5,0,0", { 0, 0, 1 }, { 0, 1, 0 }, { 2.5f, 0, 0 }, 1, 0, 3.75f, 8, 2, 0, 1057 },
            { "d3_vol p=1,0,0 v=0.73", { 0, 0, 1 }, { 0, 1, 0 }, { 1, 0, 0 }, 0.73f, 0, 0, 16, 2, 0, 1212 },
            { "d3_vol p=1,0,0 v=1.25 (clamped)", { 0, 0, 1 }, { 0, 1, 0 }, { 1, 0, 0 }, 1.25f, 0, 0, 16, 2, 0, 2048 },
            { "d3_obst p=0.5,0,0.875 v=0.37 o=0.95", { 0, 0, 1 }, { 0, 1, 0 }, { 0.5f, 0, 0.875f }, 0.37f, 0.95f, 0, 8, 2, 7, 13 },
            { "d3_obst p=3,0,0 v=0.73 o=0.6 r=2", { 0, 0, 1 }, { 0, 1, 0 }, { 3, 0, 0 }, 0.73f, 0.6f, 2, 8, 2, 0, 242 },
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            const Case &k = cases[i];
            Listener3d l;
            for (int c = 0; c < 3; ++c) { l.forward[c] = k.fwd[c]; l.up[c] = k.up[c]; }
            Emitter3d e;
            for (int c = 0; c < 3; ++c) e.position[c] = k.p[c];
            e.volume = k.volume; e.obstruction = k.obstruction; e.rolloff = k.rolloff; e.maxDistance = k.maxD; e.minDistance = k.minD;
            int left = 0, right = 0;
            gains(l, e, left, right);
            ACHECK(left == k.left && right == k.right, "%s: gains %d / %d (Miles %d / %d)", k.row, left, right, k.left, k.right);
        }
    }

    void filter()
    {
        std::puts("the occlusion low-pass:");
        OcclusionFilter f;
        f.setOcclusion(0.001f);
        ACHECK(!f.active(), "o = 0.001 is bypassed (Miles plays it unfiltered: row d3_occlen ... o=0.001)");
        f.setOcclusion(0.0625f);
        ACHECK(f.active(), "o = 0.0625 is filtered (row d3_occlen ... o=0.0625)");
        ACHECK(std::fabs(OcclusionFilter::cutoffHz(0.95f) - 661.5) < 0.01, "the cut-off at the client's 0.95: %.3f Hz", OcclusionFilter::cutoffHz(0.95f));
        f.setOcclusion(0.95f);
        ACHECK(std::fabs(4.0 * f.b0() / (1.0 + f.a1() + f.a2()) - 1.0) < 1e-9, "unity gain at DC (numerator 1, 2, 1)");
        int16_t frame[2] = { 0, 0 };
        for (int i = 0; i < 20000; ++i) { frame[0] = 16384; f.process(frame, 1); }
        ACHECK(std::abs(frame[0] - 16384) <= 40, "a DC 16384 settles near its level at 0.95 (%d; Miles 16232, its stalls)", frame[0]);
        // an impulse: the response's first values (Miles at 0.95 from a baseline of -7: 121, 471, 852, 1117, 1284, 1371, 1394)
        OcclusionFilter g;
        g.setOcclusion(0.95f);
        const int miles[] = { 128, 478, 859, 1124, 1291, 1378, 1401 };     // the same, the baseline removed
        int worst = 0;
        for (int i = 0; i < 7; ++i)
        {
            int16_t x[2] = { static_cast<int16_t>(i == 0 ? 16384 : 0), 0 };
            g.process(x, 1);
            worst = std::max(worst, std::abs(x[0] - miles[i]));
        }
        ACHECK(worst <= 12, "the impulse response at 0.95 within 12 LSB of Miles' first 7 values (worst %d)", worst);
    }

    // a 3D handle through the API of the replacement
    void handle3d()
    {
        std::puts("a 3D handle's life:");
        ReplacementBackend backend;
        const MilesApi *a = backend.api();
        a->AIL_startup();
        const HDIGDRIVER driver = a->AIL_open_digital_driver(22050, 16, 2, 0);
        const HPROVIDER provider = Ab3dScenarios::findProvider(a, "Miles Fast 2D Positional Audio");
        ACHECK(driver != 0 && provider != 0 && a->AIL_open_3D_provider(provider) == 0, "driver and provider");
        const H3DPOBJECT listener = a->AIL_open_3D_listener(provider);
        a->AIL_set_3D_rolloff_factor(provider, 0.0f);
        const std::vector<uint8_t> ramp4000 = wavImage(ramp(4000), 22050);
        const H3DSAMPLE t = a->AIL_allocate_3D_sample_handle(provider);
        a->AIL_set_3D_sample_file(t, ramp4000.data());
        a->AIL_set_3D_sample_offset(t, 2001);
        ACHECK(a->AIL_3D_sample_offset(t) == 2002, "an offset is rounded up to a whole sample (2001 -> %d, Miles 2002)", a->AIL_3D_sample_offset(t));
        a->AIL_set_3D_sample_offset(t, 9000);
        ACHECK(a->AIL_3D_sample_offset(t) == 9000, "an offset past the end reads back as set (%d, Miles 9000)", a->AIL_3D_sample_offset(t));
        s_eos3d = 0;
        a->AIL_register_3D_EOS_callback(t, &onEos3d);
        a->AIL_set_3D_position(t, -1.0f, 0.0f, 0.0f);
        a->AIL_set_3D_sample_distances(t, 8.0f, 2.0f);
        a->AIL_start_3D_sample(t);
        ACHECK(a->AIL_3D_sample_offset(t) == 0, "the start plays from frame 0 although an offset was set before (%d)", a->AIL_3D_sample_offset(t));
        backend.waitFrames(5000);
        ACHECK(a->AIL_3D_sample_status(t) == SMP_DONE && s_eos3d == 1, "the one shot ends with one callback (status %u, %d)", a->AIL_3D_sample_status(t), s_eos3d.load());
        ACHECK(a->AIL_3D_sample_offset(t) == 8000, "the offset at the end is the data's end (%d, Miles 8000)", a->AIL_3D_sample_offset(t));
        a->AIL_end_3D_sample(t);
        ACHECK(a->AIL_3D_sample_offset(t) == 8000 && s_eos3d == 1, "AIL_end_3D_sample of a finished voice keeps its offset, no callback (%d, %d)", a->AIL_3D_sample_offset(t),
               s_eos3d.load());
        a->AIL_start_3D_sample(t);
        a->AIL_stop_3D_sample(t);
        ACHECK(a->AIL_3D_sample_status(t) == SMP_STOPPED, "stopped (%u)", a->AIL_3D_sample_status(t));
        a->AIL_end_3D_sample(t);
        ACHECK(s_eos3d == 2 && a->AIL_3D_sample_offset(t) == 0, "AIL_end_3D_sample of a stopped voice calls back inside the call and reads 0 (%d, %d)", s_eos3d.load(),
               a->AIL_3D_sample_offset(t));
        a->AIL_start_3D_sample(t);
        backend.waitFrames(100);
        a->AIL_release_3D_sample_handle(t);
        backend.waitFrames(5000);
        ACHECK(s_eos3d == 2, "a playing 3D voice released: no callback, also later (%d; Miles 3 = 3)", s_eos3d.load());

        // the occlusion filter's state stays with the handle: a DC voice, released; a silent voice on the same handle starts from its level
        const std::vector<uint8_t> dc4000 = wavImage(dc(4000, 16384), 22050), zero4000 = wavImage(dc(4000, 0), 22050);
        Ab3dScenarios::Voice3d v;
        v.data = dc4000.data(); v.occlusion = 0.95f; v.position[0] = 1.0f; v.position[1] = 0.0f; v.position[2] = 0.0f;
        const H3DSAMPLE u = Ab3dScenarios::start3d(a, provider, v, nullptr);
        backend.waitFrames(6000);
        a->AIL_end_3D_sample(u);
        a->AIL_release_3D_sample_handle(u);
        v.data = zero4000.data();
        backend.clear();
        const H3DSAMPLE w = Ab3dScenarios::start3d(a, provider, v, nullptr);
        ACHECK(w == u, "the released handle is allocated again");
        backend.waitFrames(64);
        const std::vector<int16_t> pcm = backend.frames(0, backend.frameCount());
        ACHECK(pcm.size() >= 2 && pcm[1] > 15000, "a voice on the reused handle starts from the filter's last output (first frame R %d; Miles 16290 after 16250)",
               pcm.size() >= 2 ? pcm[1] : 0);
        a->AIL_end_3D_sample(w);
        a->AIL_release_3D_sample_handle(w);
        a->AIL_close_3D_listener(listener);
        a->AIL_close_3D_provider(provider);
        a->AIL_close_digital_driver(driver);
        a->AIL_shutdown();
    }

    // robustness case 1: a long WAV stream holds a window, not the file; every frame is played, the loop's frames read again
    void streamWindow()
    {
        std::puts("a long WAV stream:");
        ReplacementBackend backend;
        const MilesApi *a = backend.api();
        a->AIL_startup();
        const HDIGDRIVER driver = a->AIL_open_digital_driver(22050, 16, 2, 0);
        installFileCallbacks(a);
        const int frames = 300000;                              // 600000 bytes of data, 10240-byte blocks
        std::vector<int16_t> data(static_cast<size_t>(frames));
        for (int i = 0; i < frames; ++i) data[static_cast<size_t>(i)] = static_cast<int16_t>((i * 7) % 30011 - 15000);
        addFile("probe/long.wav", wavImage(data, 22050));
        struct Case { int loops; int start; int end; };
        const Case cases[] = { { 2, 0, -1 }, { 3, 200000, 400000 } };
        for (size_t k = 0; k < 2; ++k)
        {
            clearFileLog();
            backend.clear();
            const HSTREAM s = a->AIL_open_stream(driver, "probe/long.wav", 0);
            ACHECK(s != 0, "open");
            if (!s) continue;
            if (cases[k].end != -1 || cases[k].start != 0) a->AIL_set_stream_loop_block(s, cases[k].start, cases[k].end);
            a->AIL_set_stream_loop_count(s, cases[k].loops);
            a->AIL_set_stream_volume_levels(s, 1.0f, 1.0f);
            a->AIL_start_stream(s);
            a->AIL_serve();
            for (int guard = 0; guard < 4000 && a->AIL_stream_status(s) != SMP_DONE; ++guard) backend.waitFrames(1024);
            const std::vector<int16_t> pcm = backend.frames(0, backend.frameCount());
            const MilesReplacement::Statistics st = MilesReplacement::statistics();
            a->AIL_close_stream(s);
            // the expected sequence: the passes of the loop plan, frame for frame (the levels 1: the copy is exact)
            std::vector<int16_t> want;
            const int startFrame = cases[k].start / 2, endFrame = cases[k].end == -1 ? frames : cases[k].end / 2;
            for (int i = 0; i < endFrame; ++i) want.push_back(data[static_cast<size_t>(i)]);
            for (int p = 1; p < cases[k].loops; ++p)
                for (int i = startFrame; i < (p == cases[k].loops - 1 ? frames : endFrame); ++i) want.push_back(data[static_cast<size_t>(i)]);
            size_t mismatch = want.size();
            for (size_t i = 0; i < want.size(); ++i)
                if (2 * i + 1 >= pcm.size() || pcm[2 * i] != want[i] || pcm[2 * i + 1] != want[i]) { mismatch = i; break; }
            ACHECK(mismatch == want.size(), "loops %d block %d,%d: all %zu frames played in order (first difference at %zu)", cases[k].loops, cases[k].start, cases[k].end,
                   want.size(), mismatch);
            // absolute seeks into the data chunk (the open's are tells and one to the end of the fmt chunk, offset 36)
            size_t seeks = 0;
            const std::vector<std::string> log = fileLog();
            for (size_t i = 0; i < log.size(); ++i)
            {
                unsigned handle = 0, type = 9;
                int offset = 0, position = 0;
                if (std::sscanf(log[i].c_str(), "seek F%u %d %u = %d", &handle, &offset, &type, &position) == 4 && type == 0 && position >= 44) ++seeks;
            }
            std::printf("  loops %d: %zu frames, the streams held at most %llu bytes (file 600044), %zu seeks\n", cases[k].loops, want.size(),
                        static_cast<unsigned long long>(st.streamCacheBytesPeak), seeks);
            ACHECK(st.streamCacheBytesPeak <= 12u * 10240u, "a bounded window: at most %llu bytes held (<= 12 blocks of 10240)",
                   static_cast<unsigned long long>(st.streamCacheBytesPeak));
            ACHECK(seeks >= static_cast<size_t>(cases[k].loops - 1), "each loop seeked back into the data (%zu absolute seeks into the data chunk)", seeks);
        }
        a->AIL_close_digital_driver(driver);
        a->AIL_shutdown();
    }

    // robustness case 2: a RIFF header that claims more than the buffer (no size passed) is bounded by the readable memory
    void riffBound()
    {
        std::puts("a RIFF length beyond the buffer:");
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        const size_t page = si.dwPageSize;
        uint8_t *mem = static_cast<uint8_t *>(VirtualAlloc(nullptr, 2 * page, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        ACHECK(mem != nullptr, "two pages");
        if (!mem) return;
        DWORD old = 0;
        VirtualProtect(mem + page, page, PAGE_NOACCESS, &old);
        // a header 44 + 100 bytes before the inaccessible page, claiming 100000 bytes of data
        std::vector<int16_t> fifty(50, 1000);
        std::vector<uint8_t> image = wavImage(fifty, 22050);
        const uint32_t claim = 100000, riff = claim + 36;
        std::memcpy(&image[4], &riff, 4);
        std::memcpy(&image[40], &claim, 4);
        uint8_t *at = mem + page - image.size();
        std::memcpy(at, image.data(), image.size());
        WavInfo info;
        const bool ok = parseWav(at, 0, info);
        ACHECK(ok && info.dataBytes == 100, "parseWav(size 0) bounds the data by the readable memory: %u bytes (the header claims %u)", info.dataBytes, claim);
        ACHECK(readableBytes(mem + page, 16) == 0, "an inaccessible page is not readable");
        // the 3D sample of it plays its 50 frames and no more
        ReplacementBackend backend;
        const MilesApi *a = backend.api();
        a->AIL_startup();
        const HDIGDRIVER driver = a->AIL_open_digital_driver(22050, 16, 2, 0);
        const HPROVIDER provider = Ab3dScenarios::findProvider(a, "Miles Fast 2D Positional Audio");
        a->AIL_open_3D_provider(provider);
        const H3DPOBJECT listener = a->AIL_open_3D_listener(provider);
        a->AIL_set_3D_rolloff_factor(provider, 0.0f);
        const H3DSAMPLE t = a->AIL_allocate_3D_sample_handle(provider);
        const int set = a->AIL_set_3D_sample_file(t, at);
        a->AIL_set_3D_position(t, 1.0f, 0.0f, 0.0f);
        a->AIL_set_3D_sample_distances(t, 8.0f, 2.0f);
        a->AIL_start_3D_sample(t);
        backend.waitFrames(1000);
        const Measure m = analyseOneShot(backend.frames(0, backend.frameCount()));
        ACHECK(set == 1 && m.frames == 50 && m.right == 1000, "AIL_set_3D_sample_file on it: %d, %d frames of %d (50 of 1000)", set, m.frames, m.right);
        a->AIL_release_3D_sample_handle(t);
        a->AIL_close_3D_listener(listener);
        a->AIL_close_3D_provider(provider);
        a->AIL_close_digital_driver(driver);
        a->AIL_shutdown();
        VirtualFree(mem, 0, MEM_RELEASE);
    }
}

int main(int, char **)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    AudioTest::initFoundation();
    law();
    filter();
    handle3d();
    streamWindow();
    riffBound();
    std::printf("w64d_02_unit_test: %d checks, %d failed\n", AudioTest::checks(), AudioTest::failures());
    return AudioTest::failures() ? 1 : 0;
}
