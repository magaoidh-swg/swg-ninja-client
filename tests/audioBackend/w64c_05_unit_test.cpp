// w64c_05_unit_test -- unit tests of the Miles replacement back end's parts: the mixer's arithmetic on values Miles produced, the
// loop block rounding, the WAV header answers, the trace parser, the [ClientAudio] back-end selection, and the handle life of a 2D sample
// and a stream (states, positions, callbacks).  x86 and x64.
#include "AudioTestEnv.h"

#include "AbHarness.h"
#include "AudioBackEnd.h"
#include "ConfigFile.h"
#include "MilesMixer.h"
#include "MilesTraceReplayer.h"
#include "Mp3Decoder.h"
#include "ReplacementBackend.h"
#include "WavFormat.h"

#include <cstdio>
#include <cstring>
#include <map>

using namespace MilesBackend;

namespace
{
    void mixerArithmetic()
    {
        // the gains of the 2d_level rows: 16384 * g >> 11 = the measured level
        const float volumes[] = { 1.0f, 0.9f, 0.75f, 0.5f, 0.25f, 0.1f, 0.05f, 0.01f, 0.001f, 0.0f };
        const int levels[] = { 16384, 14744, 12288, 8192, 4096, 1640, 816, 160, 16, 0 };
        for (int i = 0; i < 10; ++i)
            ACHECK((16384 * VoiceMixer::gainOf(volumes[i])) >> 11 == levels[i], "gain of %g: level %d (Miles %d)", static_cast<double>(volumes[i]),
                   (16384 * VoiceMixer::gainOf(volumes[i])) >> 11, levels[i]);
        ACHECK(VoiceMixer::saturate(-7 * 1024) == -4 && VoiceMixer::saturate(7 * 1024) == 3, "the shift rounds toward minus infinity (2d_input -7 -> -4, 7 -> 3)");
        ACHECK(VoiceMixer::saturate(2 * -7 * 1024) == -7, "two voices of -7 at 0.5 sum before the shift (sum_2 x -7: -7)");
        ACHECK(VoiceMixer::saturate(2 * 16384 * 2048) == 32767 && VoiceMixer::saturate(2 * -32768 * 2048) == -32768, "summed voices saturate");
        // the steps the fit found (rounded 16.16)
        ACHECK(VoiceMixer::stepOf(30000, 22050) == 89165 && VoiceMixer::stepOf(24640, 22050) == 73234 && VoiceMixer::stepOf(48000, 22050) == 142663,
               "steps 30000 / 24640 / 48000 Hz: %d %d %d", VoiceMixer::stepOf(30000, 22050), VoiceMixer::stepOf(24640, 22050), VoiceMixer::stepOf(48000, 22050));
        ACHECK(VoiceMixer::stepOf(44100, 22050) == 131072 && VoiceMixer::stepOf(11025, 22050) == 32768 && VoiceMixer::stepOf(22051, 22050) == 65539, "exact steps");
        // the loop block rounding (2d_loop / loop_stereo rows)
        LoopPlan m = LoopPlan::make(4000, 3, 2001, 6003, 2);
        ACHECK(m.start == 1001 && m.end == 3002, "mono block 2001,6003 -> frames %u,%u (1001,3002)", m.start, m.end);
        LoopPlan s = LoopPlan::make(4000, 2, 4001, 12003, 4);
        ACHECK(s.start == 1000 && s.end == 3001, "stereo block 4001,12003 -> frames %u,%u (1000,3001)", s.start, s.end);
        s = LoopPlan::make(4000, 2, 4002, 12002, 4);
        ACHECK(s.start == 1001 && s.end == 3001, "stereo block 4002,12002 -> frames %u,%u (1001,3001)", s.start, s.end);
        s = LoopPlan::make(4000, 2, 0, -1, 2);
        ACHECK(s.start == 0 && s.end == 4000, "block 0,-1 -> the whole sample");
        // a one-shot ramp at 11025 Hz through the voice: the 2d_rate head 4, 8, 12, 16 and 7999 frames
        std::vector<int16_t> data = AbHarness::ramp(4000);
        PcmSource src;
        src.set(data.data(), 4000, 1);
        VoiceMixer voice;
        std::vector<int32_t> acc(2 * 9000, 0);
        const int produced = voice.mix(src, acc.data(), 9000, 2, 11025, 22050, 1.0f, 1.0f, 131);
        ACHECK(produced == 7999 && voice.ended(), "11025 Hz: %d frames (7999)", produced);
        ACHECK(VoiceMixer::saturate(acc[0]) == 4 && VoiceMixer::saturate(acc[2]) == 8 && VoiceMixer::saturate(acc[4]) == 12, "head 4, 8, 12");
    }

    void wavHeaders()
    {
        const std::vector<uint8_t> mono = AbHarness::wavImage(AbHarness::ramp(4000), 22050, 1);
        ACHECK(fileType(mono.data(), mono.size()) == 1, "AIL_file_type of a PCM WAV = 1");
        const uint8_t junk[64] = { 'h', 'e', 'l', 'l', 'o' };
        ACHECK(fileType(junk, sizeof(junk)) == 0, "AIL_file_type of junk = 0");
        MilesSoundInfo info;
        std::memset(&info, 0, sizeof(info));
        ACHECK(wavInfo(mono.data(), &info) == 1 && info.format == 1 && info.rate == 22050 && info.bits == 16 && info.channels == 1 && info.samples == 4000 &&
               info.data_len == 8000 && info.block_size == 2 && static_cast<const uint8_t *>(info.data_ptr) - mono.data() == 44, "AIL_WAV_info fields (info_WAV_info mono)");
        // an unknown chunk of 0xfffffff8 bytes before the data used to wrap the chunk walk to a zero advance (an endless loop in the parser);
        // the RIFF length claims the whole address range, the image is 44 bytes of fmt plus the chunk header: the walk must end (no data chunk found)
        std::vector<uint8_t> wrap(mono.begin(), mono.begin() + 36);
        const uint8_t bad[8] = { 'j', 'u', 'n', 'k', 0xf8, 0xff, 0xff, 0xff };
        wrap.insert(wrap.end(), bad, bad + 8);
        wrap[4] = wrap[5] = wrap[6] = wrap[7] = 0xff;
        ACHECK(fileType(wrap.data(), 0) == 0, "a RIFF with a chunk size of 0xfffffff8 ends the chunk walk (AIL_file_type 0, no data chunk)");
    }

    void traceParser()
    {
        TraceCall c;
        ACHECK(parseTraceLine("14\t147.565\tm\tAIL_enumerate_3D_providers(6) = 1 next=7 dest=P5 name=\"Miles Fast 2D Positional Audio\"", c), "a trace line parses");
        ACHECK(c.name == "AIL_enumerate_3D_providers" && c.args.size() == 1 && c.args[0] == "6" && c.result == "1" && c.outs["next"] == "7" && c.outs["dest"] == "P5" &&
               c.outs["name"] == "\"Miles Fast 2D Positional Audio\"", "its fields");
        ACHECK(parseCallText("AIL_set_named_sample_file(S1, \".wav\", {wav fmt=1 ch=1 rate=22050 bits=16 data=7424 len=7468 fnv=56f8dea6}, 7468, 0) = 1", c) &&
               c.args.size() == 5 && c.args[2].compare(0, 5, "{wav ") == 0 && c.result == "1", "an image argument stays one token");
        uint32_t length = 0, fnv = 0;
        ACHECK(parseImageToken(c.args[2], length, fnv) && length == 7468 && fnv == 0x56f8dea6u, "image token len / fnv");
        ACHECK(parseCallText("AIL_sample_ms_position(S4) total=168 current=41", c) && c.outs["total"] == "168" && c.outs["current"] == "41", "out values");
    }

    void backEndSelection()
    {
        ConfigFile empty;
        empty.loadString("[ClientAudio]\n", ".");
        std::string note;
#if defined(_M_IX86)
        ACHECK(AudioBackEnd::configured(empty, &note) == AudioBackEnd::BE_miles, "x86 default: miles");
#else
        ACHECK(AudioBackEnd::configured(empty, &note) == AudioBackEnd::BE_replacement, "x64 default: the replacement");
#endif
        ConfigFile r;
        r.loadString("[ClientAudio]\n\taudioBackEnd=replacement\n", ".");
        ACHECK(AudioBackEnd::configured(r, &note) == AudioBackEnd::BE_replacement, "audioBackEnd=replacement");
        ConfigFile m;
        m.loadString("[ClientAudio]\n\taudioBackEnd=Miles\n", ".");
        note.clear();
#if defined(_M_IX86)
        ACHECK(AudioBackEnd::configured(m, &note) == AudioBackEnd::BE_miles && note.empty(), "audioBackEnd=Miles (any case)");
#else
        ACHECK(AudioBackEnd::configured(m, &note) == AudioBackEnd::BE_replacement && !note.empty(), "x64 ignores audioBackEnd=miles with a note: %s", note.c_str());
#endif
        ConfigFile d;
        d.loadString("[ClientAudio]\n\tdisableMiles=true\n\taudioBackEnd=replacement\n", ".");
        std::string log;
        ACHECK(AudioBackEnd::bind(d, "Mss32.dll", &log) == AudioBackEnd::BE_none && Miles::api() == nullptr, "disableMiles binds nothing (%s)", log.c_str());
        ACHECK(AudioBackEnd::bind(r, "Mss32.dll", &log) == AudioBackEnd::BE_replacement && Miles::api() == MilesReplacement::api(), "bind: the replacement (%s)", log.c_str());
        AudioBackEnd::unbind();
        ACHECK(Miles::api() == nullptr && AudioBackEnd::bound() == AudioBackEnd::BE_none, "unbind");
    }

    // a 2D handle and a stream through their lives, on the manual sink
    int s_eos = 0, s_streamEos = 0;
    void MILESCALL onEos(HSAMPLE) { ++s_eos; }
    void MILESCALL onStream(HSTREAM) { ++s_streamEos; }

    void handleLife()
    {
        ReplacementBackend b;
        const MilesApi *a = b.api();
        a->AIL_startup();
        ACHECK(std::string(a->AIL_set_redist_directory("miles")) == "miles/", "redist directory \"miles\" -> \"miles/\"");
        ACHECK(a->AIL_get_preference(1) == 64 && a->AIL_get_preference(42) == 8 && a->AIL_set_preference(42, 16) == 8 && a->AIL_get_preference(42) == 16,
               "preferences: defaults, set returns the previous value");
        const HDIGDRIVER d = a->AIL_open_digital_driver(22050, 16, 2, 0);
        ACHECK(d != 0, "driver");
        std::vector<HSAMPLE> all;
        for (int i = 0; i < 70; ++i) { const HSAMPLE s = a->AIL_allocate_sample_handle(d); if (s) all.push_back(s); }
        ACHECK(all.size() == 64, "64 sample handles (preference 1), then none (%zu)", all.size());
        for (size_t i = 0; i < all.size(); ++i) a->AIL_release_sample_handle(all[i]);
        const std::vector<uint8_t> image = AbHarness::wavImage(AbHarness::ramp(4000), 22050, 1);
        const HSAMPLE s = a->AIL_allocate_sample_handle(d);
        a->AIL_set_named_sample_file(s, ".wav", image.data(), static_cast<uint32_t>(image.size()), 0);
        a->AIL_register_EOS_callback(s, &onEos);
        a->AIL_start_sample(s);
        ACHECK(a->AIL_sample_status(s) == SMP_PLAYING, "playing");
        b.waitFrames(1000);
        int total = 0, current = 0;
        a->AIL_sample_ms_position(s, &total, &current);
        ACHECK(total == 181 && current == 45, "after 1000 frames: %d / %d ms (181 / 45)", total, current);
        b.waitFrames(4000);
        ACHECK(a->AIL_sample_status(s) == SMP_DONE && s_eos == 1, "done after its 4000 frames, one end-of-sample callback (%d)", s_eos);
        a->AIL_start_sample(s);
        a->AIL_stop_sample(s);
        ACHECK(a->AIL_sample_status(s) == SMP_STOPPED && s_eos == 1, "stopped, no callback");
        a->AIL_end_sample(s);
        ACHECK(a->AIL_sample_status(s) == SMP_DONE && s_eos == 2, "AIL_end_sample of a stopped voice calls back (measured)");
        a->AIL_release_sample_handle(s);
        ACHECK(a->AIL_sample_status(s) == SMP_FREE, "a released handle reads SMP_FREE");
        // a stream: open (the header I/O), start, the first serve reads, done, the callback
        AbHarness::addFile("unit/ramp.wav", AbHarness::wavImage(AbHarness::ramp(30000, 1, 0), 22050, 1));
        AbHarness::installFileCallbacks(a);
        AbHarness::clearFileLog();
        const HSTREAM m = a->AIL_open_stream(d, "unit/ramp.wav", 0);
        ACHECK(m != 0 && a->AIL_stream_status(m) == SMP_DONE, "stream opened, status done");
        const std::vector<std::string> openLog = AbHarness::fileLog();
        ACHECK(openLog.size() == 15 && openLog[6] == "seek F1 0 1 = 20" && openLog[11] == "seek F1 36 0 = 36" && openLog.back() == "seek F1 0 1 = 44",
               "WAV open I/O as Miles (%zu operations)", openLog.size());
        a->AIL_register_stream_callback(m, &onStream);
        a->AIL_start_stream(m);
        AbHarness::clearFileLog();
        a->AIL_serve();
        const std::vector<std::string> serveLog = AbHarness::fileLog();
        ACHECK(serveLog.size() == 5 && serveLog[0] == "read F1 10240 = 10240", "the first serve reads 5 blocks of 10240 bytes (%zu: %s)", serveLog.size(),
               serveLog.empty() ? "" : serveLog[0].c_str());
        b.waitFrames(31000);
        ACHECK(a->AIL_stream_status(m) == SMP_DONE && s_streamEos == 1, "stream done, its callback once");
        a->AIL_stream_ms_position(m, &total, &current);
        ACHECK(total == 1361 && current == 1361, "stream ms %d / %d (1361)", total, current);
        AbHarness::clearFileLog();
        a->AIL_close_stream(m);
        ACHECK(AbHarness::fileLog().size() == 1 && AbHarness::fileLog()[0] == "close F1", "the close closes the file");
        a->AIL_close_digital_driver(d);
        a->AIL_shutdown();
    }
}

int main(int, char **)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    AudioTest::initFoundation();
    mixerArithmetic();
    wavHeaders();
    traceParser();
    backEndSelection();
    handleLife();
    std::printf("w64c_05_unit_test: %d checks, %d failed\n", AudioTest::checks(), AudioTest::failures());
    return AudioTest::failures() ? 1 : 0;
}
