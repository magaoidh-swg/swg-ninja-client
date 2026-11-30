// MilesReplacement.cpp -- see MilesReplacement.h.
#include "MilesReplacement.h"

#include "AudioSink.h"
#include "MilesMixer.h"
#include "MilesSpatial.h"
#include "MilesStream.h"
#include "Mp3Decoder.h"
#include "WavFormat.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

using namespace MilesBackend;

namespace
{
    // ---- the preference table: Mss32.dll 6.5e's defaults as AIL_get_preference returns them after AIL_startup (rows pref_0 .. pref_63 of
    // tests/audioBackend/expected/w64c_05_miles_ab.tsv).  Index 46 holds Mss32's module handle there (0x21100000); without the module it is 0.
    const int32_t cms_defaultPreferences[64] = {
        131, 64, 500, 120, 8, 127, 1, 0, 2, 0, 1536, 49152, 5, 16, 8192, 0,         //  0 .. 15
        32768, 44100, 0, 0, 120, 32, 0, 1, 0, 1, 0, 1, 1, 0, 0, 1,               // 16 .. 31
        0, 0, 8, 96, 0, 0, 0, 32768, 0, 250, 8, 1, 1, 100, 0, 0,                  // 32 .. 47
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };                         // 48 .. 63
    enum { PREF_RESAMPLING_TOLERANCE = 0, PREF_MIXER_CHANNELS = 1 };

    // the levels and rate of an allocated or initialised 2D handle (measured: 0x3f4fefc6 = 0.812252402, 11025 Hz)
    float defaultLevel()
    {
        const uint32_t bits = 0x3f4fefc6u;
        float f;
        std::memcpy(&f, &bits, 4);
        return f;
    }
    const int32_t cms_defaultRate = 11025;

    void unimplementedOnce(bool &alreadyWarned, const char *what)
    {
        if (alreadyWarned) return;
        alreadyWarned = true;
        std::fprintf(stderr, "UNIMPLEMENTED: Miles replacement: %s\n", what);
        OutputDebugStringA("UNIMPLEMENTED: Miles replacement: ");
        OutputDebugStringA(what);
        OutputDebugStringA("\n");
    }
    bool s_warnReverb = false, s_warnFormat = false, s_warnOffset = false;
    bool s_warnEffects3d = false, s_warnDolby = false, s_warnOcclusionBlocks = false;

    // MP3 images as 2D samples: Miles' answers are a byte clock over the compressed image (measured on 15 game files, tests/audioBackend
    // expected/w64d_02_miles_3d.tsv rows d3_mp3s): ms = round((byte - base) * 8 / kbit/s of the first frame), base = the ID3v2 tag's size, less
    // 128 when that size is a multiple of 128 (ui_npe2_quest_step_complete.mp3, a 1024-byte tag: total 1724 ms = (18132 - 896) * 8 / 80; the 256-
    // and 4096-byte tags alike; int_accepted_neutral.mp3, 2107 bytes: 4859 = (79848 - 2107) * 8 / 128; the tags of 2103, 138, 157 and 132372 bytes
    // alike; no tag: 0, an ID3v1 trailer or not).  This covers every kind of tag of the game's MP3 files of at most 64 KiB (the 2D cached ones).
    // The total is the image size on that clock (the playback rate does not change it); before the start the position is the first frame's main
    // data (header and side information read: 15 ms there); at the end it is the image size, and it stays there after AIL_end_sample.
    struct Mp3Clock
    {
        int64_t base = 0;
        uint32_t kbps = 0;
        uint32_t bytes = 0;
        uint32_t startPosition = 0;            // the first frame's main data
        uint32_t samplesPerFrame = 0;
        uint32_t headerAndSide = 0;
        std::vector<Mp3FrameInfo> frames;
        int32_t msAt(int64_t position) const
        {
            if (kbps == 0) return 0;
            const int64_t bits = (position - base) * 8;
            if (bits <= 0) return 0;
            return static_cast<int32_t>((2 * bits + static_cast<int64_t>(kbps)) / (2 * static_cast<int64_t>(kbps)));
        }
    };

    bool mp3ClockOf(const uint8_t *b, size_t size, Mp3Clock &c)
    {
        static const int br1[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
        static const int br2[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
        const uint32_t tag = id3v2Size(b, size);
        for (size_t p = tag; p + 4 <= size; ++p)
        {
            if (b[p] != 0xff || (b[p + 1] & 0xe0) != 0xe0) continue;
            const int version = (b[p + 1] >> 3) & 3, layer = (b[p + 1] >> 1) & 3, bri = b[p + 2] >> 4, sri = (b[p + 2] >> 2) & 3;
            if (layer != 1 || version == 1 || bri == 0 || bri == 15 || sri == 3) continue;
            const bool mpeg1 = version == 3;
            const bool mono = ((b[p + 3] >> 6) & 3) == 3;
            const bool crc = (b[p + 1] & 1) == 0;
            c.kbps = static_cast<uint32_t>(mpeg1 ? br1[bri] : br2[bri]);
            c.headerAndSide = 4u + (mpeg1 ? (mono ? 17u : 32u) : (mono ? 9u : 17u)) + (crc ? 2u : 0u);
            c.startPosition = static_cast<uint32_t>(p) + c.headerAndSide;
            c.samplesPerFrame = mpeg1 ? 1152u : 576u;
            c.base = static_cast<int64_t>(tag) - (tag != 0 && tag % 128 == 0 ? 128 : 0);
            c.bytes = static_cast<uint32_t>(size);
            return true;
        }
        return false;
    }

    enum Kind { K_driver = 1, K_sample, K_stream, K_sample3d, K_provider, K_listener };

    struct Driver;

    struct Sample
    {
        Driver *driver = nullptr;
        bool allocated = false;
        uint32_t status = SMP_DONE;
        int32_t rate = cms_defaultRate;
        float levels[2] = { 0.0f, 0.0f };
        float reverb[2] = { 1.0f, 0.0f };
        int32_t loopCount = 1;
        int32_t loopStart = 0, loopEnd = -1;
        MilesSampleCallback eos = nullptr;
        std::vector<int16_t> pcm;          // the decoded image (WAV data copied, MP3 decoded)
        uint32_t frames = 0;
        int channels = 1;
        uint32_t blockAlign = 2;
        bool hasData = false;
        PcmSource source;
        VoiceMixer voice;
        bool stream = false;               // this slot carries a stream
        bool mp3 = false;                  // an MP3 image (".mp3"): Miles' byte clock answers the ms positions
        Mp3Clock clock;
        bool mp3AtEnd = false;             // played to its end: the position stays at the end of the image
        void initState()
        {
            status = SMP_DONE;
            rate = cms_defaultRate;
            levels[0] = levels[1] = defaultLevel();
            reverb[0] = 1.0f;
            reverb[1] = 0.0f;
            loopCount = 1;
            loopStart = 0;
            loopEnd = -1;
            eos = nullptr;
            pcm.clear();
            frames = 0;
            channels = 1;
            blockAlign = 2;
            hasData = false;
            mp3 = false;
            clock = Mp3Clock();
            mp3AtEnd = false;
            source.set(nullptr, 0, 1);
            voice.reset();
        }
        // the byte position of Miles' MP3 clock for the frame the voice reads
        int64_t mp3Position() const
        {
            if (mp3AtEnd) return clock.bytes;
            const uint32_t cursor = source.cursor();
            if (cursor == 0 || clock.frames.empty() || clock.samplesPerFrame == 0) return clock.startPosition;
            const size_t k = cursor / clock.samplesPerFrame;
            if (k >= clock.frames.size()) return clock.bytes;
            return static_cast<int64_t>(clock.frames[k].offset) + clock.headerAndSide;
        }
    };

    // the source of a 3D voice: its PCM, through the handle's occlusion filter (on the source frames, before the resampler)
    class FilteredSource : public FrameSource
    {
    public:
        FilteredSource() : m_inner(nullptr), m_filter(nullptr) {}
        void bind(FrameSource *inner, OcclusionFilter *filter)
        {
            m_inner = inner;
            m_filter = filter;
        }
        int channels() const override { return m_inner ? m_inner->channels() : 1; }
        bool next(int16_t *frame) override
        {
            if (!m_inner || !m_inner->next(frame)) return false;
            if (m_filter && m_filter->active())
            {
                const int ch = m_inner->channels();
                m_filter->process(frame, ch);
                if (ch == 1) frame[1] = frame[0];
            }
            return true;
        }
    private:
        FrameSource *m_inner;
        OcclusionFilter *m_filter;
    };

    struct Stream
    {
        Driver *driver = nullptr;
        Sample *slot = nullptr;
        uint32_t status = SMP_DONE;
        int32_t rate = 22050;
        float levels[2] = { 0.0f, 0.0f };
        float reverb[2] = { 1.0f, 0.0f };
        MilesStreamCallback callback = nullptr;
        StreamSource source;
        VoiceMixer voice;
        uint64_t startFrame = 0;          // frames mixed when the stream started
    };

    struct Provider;

    struct Sample3d
    {
        uint32_t status = SMP_DONE;
        int32_t rate = 22050;
        float volume = 1.0f;
        float effects = 0.0f;
        float occlusion = 0.0f, obstruction = 0.0f;
        float position[3] = { 0, 0, 0 }, velocity[3] = { 0, 0, 0 };
        float minDistance = 1.0f, maxDistance = 1.0f;
        int32_t loopCount = 1;
        Miles3DSampleCallback eos = nullptr;
        std::vector<int16_t> pcm;
        uint32_t frames = 0;
        int channels = 1;
        uint32_t blockAlign = 2;
        bool hasData = false;
        PcmSource source;
        VoiceMixer voice;
        // the provider that allocated the handle (its listener and rolloff factor), the occlusion low-pass (its state belongs to the
        // handle: kept across set file / start / release and re-allocation), the frame AIL_set_3D_sample_offset set (read back
        // unclamped until the voice moves: 9000 bytes of a 8000-byte sample read 9000)
        Provider *provider = nullptr;
        OcclusionFilter filter;
        FilteredSource filtered;
        int64_t setFrame = -1;
    };

    struct Provider
    {
        const char *name;
        int32_t openResult;          // M3D_NOERR 0, or the error Miles answers on a machine without the hardware (8)
        bool open;
        float rolloff;
        int32_t roomType;
    };

    struct Listener
    {
        Provider *provider = nullptr;
        float position[3] = { 0, 0, 0 }, velocity[3] = { 0, 0, 0 }, orientation[6] = { 0, 0, 1, 0, 1, 0 };
    };

    class Renderer;

    struct Driver
    {
        uint32_t rate = 22050;
        int channels = 2;
        std::vector<std::unique_ptr<Sample>> pool;
        std::vector<std::unique_ptr<Stream>> streams;
        std::vector<std::unique_ptr<Sample3d>> samples3d;
        AudioSink *sink = nullptr;
        std::unique_ptr<AudioSink> ownedSink;
        std::unique_ptr<Renderer> renderer;
        std::vector<int32_t> acc;
        // statistics of the service
        std::chrono::steady_clock::time_point lastRender, openedAt;
        bool haveRender = false;
        double highestGapMs = 0.0;
        double busyMs = 0.0, windowStartMs = 0.0;
        int32_t cpuPercent = 0;
        // the owned sink's thread renders through `renderer` (declared after it, so destroyed before it): stop it first, whatever the way the driver
        // goes away (closeDriver already did; a process exit with the driver still open did not)
        ~Driver();                                              // defined after Renderer (unique_ptr of an incomplete type)
    };

    // ---- the state (all of it guarded by s_lock, the lock AIL_lock takes) --------------------------------------------------------------------------
    std::recursive_mutex s_lock;
    bool s_started = false;
    std::string s_lastError;
    std::string s_redist;
    int32_t s_prefs[64];
    bool s_prefsSet = false;
    FileCallbacks s_files;
    std::map<MilesHandle, Kind> s_handles;
    std::vector<std::unique_ptr<Driver>> s_drivers;
    std::vector<std::unique_ptr<Listener>> s_listeners;
    AudioSink *s_nextSink = nullptr;
    MilesReplacement::Statistics s_stats;

    Provider s_providers[5] = {
        { "Creative Labs EAX 3 (TM)", 8, false, 1.0f, 0 },
        { "Creative Labs EAX 2 (TM)", 8, false, 1.0f, 0 },
        { "Creative Labs EAX (TM)", 8, false, 1.0f, 0 },
        { "Dolby Surround", 0, false, 1.0f, 0 },
        { "Miles Fast 2D Positional Audio", 0, false, 1.0f, 0 },
    };
    // Miles' enumeration cookies as a trace of the original library shows them: 0 -> 3 -> 4 -> 5 -> 6 -> 7 (end)
    const HPROENUM cms_firstCookie = 3;

    void ensurePrefs()
    {
        if (s_prefsSet) return;
        std::memcpy(s_prefs, cms_defaultPreferences, sizeof(s_prefs));
        s_prefsSet = true;
    }

    template <class T> T *lookup(MilesHandle h, Kind kind)
    {
        const std::map<MilesHandle, Kind>::const_iterator it = s_handles.find(h);
        if (it == s_handles.end() || it->second != kind) return nullptr;
        return reinterpret_cast<T *>(h);
    }
    MilesHandle handleOf(const void *p) { return static_cast<MilesHandle>(reinterpret_cast<intptr_t>(p)); }
    void registerHandle(const void *p, Kind kind) { s_handles[handleOf(p)] = kind; }
    void forgetHandle(const void *p) { s_handles.erase(handleOf(p)); }

    // the default file callbacks (Miles uses its own file I/O when the client sets none): stdio
    std::map<uint32_t, FILE *> s_stdioFiles;
    uint32_t s_nextStdio = 1;
    uint32_t MILESCALL stdioOpen(const char *name, uint32_t *handle)
    {
        FILE *f = name ? std::fopen(name, "rb") : nullptr;
        if (!f || !handle)
        {
            if (f) std::fclose(f);
            return 0;
        }
        *handle = s_nextStdio++;
        s_stdioFiles[*handle] = f;
        return 1;
    }
    void MILESCALL stdioClose(uint32_t handle)
    {
        std::map<uint32_t, FILE *>::iterator it = s_stdioFiles.find(handle);
        if (it != s_stdioFiles.end())
        {
            std::fclose(it->second);
            s_stdioFiles.erase(it);
        }
    }
    int32_t MILESCALL stdioSeek(uint32_t handle, int32_t offset, uint32_t type)
    {
        std::map<uint32_t, FILE *>::iterator it = s_stdioFiles.find(handle);
        if (it == s_stdioFiles.end()) return 0;
        std::fseek(it->second, offset, type == 0 ? SEEK_SET : (type == 1 ? SEEK_CUR : SEEK_END));
        return static_cast<int32_t>(std::ftell(it->second));
    }
    uint32_t MILESCALL stdioRead(uint32_t handle, void *buffer, uint32_t bytes)
    {
        std::map<uint32_t, FILE *>::iterator it = s_stdioFiles.find(handle);
        if (it == s_stdioFiles.end()) return 0;
        return static_cast<uint32_t>(std::fread(buffer, 1, bytes, it->second));
    }
    FileCallbacks fileCallbacks()
    {
        if (s_files.open && s_files.close && s_files.seek && s_files.read)
            return s_files;
        FileCallbacks d;
        d.open = &stdioOpen;
        d.close = &stdioClose;
        d.seek = &stdioSeek;
        d.read = &stdioRead;
        return d;
    }

    // ---- the mixing pass (on the sink's thread, or the test's in manual mode) ---------------------------------------------------------------------
    struct PendingCallback
    {
        int kind;                  // 0 2D EOS, 1 stream, 2 3D EOS
        MilesHandle handle;
        void *callback;
    };

    // the listener a 3D sample hears through: the last one opened on its provider (the client opens one)
    const Listener *listenerOfProvider(const Provider *p)
    {
        for (size_t i = s_listeners.size(); i-- > 0;)
            if (s_listeners[i]->provider == p) return s_listeners[i].get();
        return nullptr;
    }

    ChannelLevels levelsOf3d(const Sample3d &t)
    {
        Listener3d l;
        if (const Listener *x = listenerOfProvider(t.provider))
            for (int k = 0; k < 3; ++k)
            {
                l.position[k] = x->position[k];
                l.forward[k] = x->orientation[k];
                l.up[k] = x->orientation[3 + k];
            }
        Emitter3d e;
        for (int k = 0; k < 3; ++k) e.position[k] = t.position[k];
        e.volume = t.volume;
        e.obstruction = t.obstruction;
        e.minDistance = t.minDistance;
        e.maxDistance = t.maxDistance;
        e.rolloff = t.provider ? t.provider->rolloff : 0.0f;
        if (t.provider && std::strcmp(t.provider->name, "Dolby Surround") == 0)
            unimplementedOnce(s_warnDolby, "the Dolby Surround provider's matrix (rear sources phase-inverted) is not "
                                           "reproduced: its 3D samples are mixed with the Fast 2D law");
        return fast2dLevels(l, e);
    }

    void mixDriver(Driver &d, int16_t *out, uint32_t frames)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
        if (d.haveRender)
        {
            const double gap = std::chrono::duration<double, std::milli>(begin - d.lastRender).count();
            if (gap > d.highestGapMs) d.highestGapMs = gap;
        }
        else
        {
            d.highestGapMs = std::chrono::duration<double, std::milli>(begin - d.openedAt).count();
            d.windowStartMs = 0.0;
        }
        d.haveRender = true;
        d.lastRender = begin;

        const int ch = d.channels;
        d.acc.assign(static_cast<size_t>(frames) * static_cast<size_t>(ch), 0);
        const uint32_t tolerance = static_cast<uint32_t>(s_prefs[PREF_RESAMPLING_TOLERANCE] < 0 ? 0 : s_prefs[PREF_RESAMPLING_TOLERANCE]);
        std::vector<PendingCallback> pending;
        uint32_t playing = 0;
        for (size_t i = 0; i < d.pool.size(); ++i)
        {
            Sample &s = *d.pool[i];
            if (!s.allocated || s.stream || s.status != SMP_PLAYING || !s.hasData) continue;
            ++playing;
            if (s.reverb[1] > 0.0f) unimplementedOnce(s_warnReverb, "reverb (wet level > 0) is not mixed");
            const int produced = s.voice.mix(s.source, d.acc.data(), static_cast<int>(frames), ch, s.rate, d.rate, s.levels[0], s.levels[1], tolerance);
            (void)produced;
            if (s.voice.ended())
            {
                s.status = SMP_DONE;
                if (s.mp3) s.mp3AtEnd = true;
                if (s.eos)
                {
                    PendingCallback p = { 0, handleOf(&s), reinterpret_cast<void *>(s.eos) };
                    pending.push_back(p);
                }
            }
        }
        for (size_t i = 0; i < d.streams.size(); ++i)
        {
            Stream &m = *d.streams[i];
            if (m.status != SMP_PLAYING) continue;
            ++playing;
            // Miles reads a started stream's first blocks in the client's next AIL_serve (the client serves right after it starts streams); the
            // mixing thread takes over only when no serve came within 50 ms of output (counted in frames: deterministic with a manual sink)
            if (!m.source.initialReadsDone() && s_stats.framesMixed - m.startFrame < static_cast<uint64_t>(d.rate) / 20u)
                continue;
            m.source.service();
            m.voice.mix(m.source, d.acc.data(), static_cast<int>(frames), ch, m.rate, d.rate, m.levels[0], m.levels[1], tolerance);
            if (m.voice.ended())
            {
                m.status = SMP_DONE;
                if (m.callback)
                {
                    PendingCallback p = { 1, handleOf(&m), reinterpret_cast<void *>(m.callback) };
                    pending.push_back(p);
                }
            }
            else
                m.source.service();
        }
        // 3D samples: 2D voices of the same mixer whose channel levels come from the provider's law (MilesSpatial.h)
        for (size_t i = 0; i < d.samples3d.size(); ++i)
        {
            Sample3d &t = *d.samples3d[i];
            if (t.status != SMP_PLAYING || !t.hasData) continue;
            ++playing;
            const ChannelLevels levels = levelsOf3d(t);
            if (t.effects > 0.0f) unimplementedOnce(s_warnEffects3d, "3D reverb (AIL_set_3D_sample_effects_level > 0, which the client never sends) is not mixed");
            if (t.filter.active())
                unimplementedOnce(s_warnOcclusionBlocks, "an occluded 3D voice plays every source frame through the fitted low-pass; Miles' block processing of "
                                                         "occluded voices (source frames skipped between blocks) is not reproduced");
            t.filtered.bind(&t.source, &t.filter);
            const int produced = t.voice.mixGains(t.filtered, d.acc.data(), static_cast<int>(frames), ch, t.rate, d.rate, levelToGain(levels.left),
                                                  levelToGain(levels.right), tolerance, true);
            if (produced > 0) t.setFrame = -1;
            if (t.voice.ended())
            {
                t.status = SMP_DONE;
                if (t.eos)
                {
                    PendingCallback p = { 2, handleOf(&t), reinterpret_cast<void *>(t.eos) };
                    pending.push_back(p);
                }
            }
        }
        for (size_t i = 0; i < static_cast<size_t>(frames) * static_cast<size_t>(ch); ++i)
            out[i] = VoiceMixer::saturate(d.acc[i]);
        s_stats.renderCalls++;
        s_stats.framesMixed += frames;
        s_stats.voicesPlaying = playing;
        uint64_t cached = 0;
        for (size_t i = 0; i < d.streams.size(); ++i) cached += d.streams[i]->source.cachedBytes();
        s_stats.streamCacheBytes = cached;
        s_stats.streamCacheBytesPeak = std::max(s_stats.streamCacheBytesPeak, cached);
        // the client's callbacks, still under the lock (Miles' contract: the client's sample maps change in them)
        for (size_t i = 0; i < pending.size(); ++i)
        {
            const PendingCallback &p = pending[i];
            if (p.kind == 0)
            {
                ++s_stats.eosCallbacks;
                reinterpret_cast<MilesSampleCallback>(p.callback)(p.handle);
            }
            else if (p.kind == 1)
            {
                ++s_stats.streamCallbacks;
                reinterpret_cast<MilesStreamCallback>(p.callback)(p.handle);
            }
            else
            {
                ++s_stats.eos3dCallbacks;
                reinterpret_cast<Miles3DSampleCallback>(p.callback)(p.handle);
            }
        }
        const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
        d.busyMs += std::chrono::duration<double, std::milli>(end - begin).count();
        const double sinceOpen = std::chrono::duration<double, std::milli>(end - d.openedAt).count();
        if (sinceOpen - d.windowStartMs >= 1000.0)
        {
            d.cpuPercent = static_cast<int32_t>(100.0 * d.busyMs / (sinceOpen - d.windowStartMs));
            d.busyMs = 0.0;
            d.windowStartMs = sinceOpen;
        }
    }

    class Renderer : public AudioRenderer
    {
    public:
        explicit Renderer(Driver *d) : m_driver(d) {}
        void render(int16_t *out, uint32_t frames) override { mixDriver(*m_driver, out, frames); }
    private:
        Driver *m_driver;
    };

    Driver::~Driver()
    {
        if (ownedSink) ownedSink->close();
    }

    Driver *driverOf(HDIGDRIVER h) { return lookup<Driver>(h, K_driver); }
    Sample *sampleOf(HSAMPLE h) { return lookup<Sample>(h, K_sample); }
    Stream *streamOf(HSTREAM h) { return lookup<Stream>(h, K_stream); }
    Sample3d *sample3dOf(H3DSAMPLE h) { return lookup<Sample3d>(h, K_sample3d); }
    Provider *providerOf(HPROVIDER h) { return lookup<Provider>(h, K_provider); }
    Listener *listenerOf(H3DPOBJECT h) { return lookup<Listener>(h, K_listener); }

    // a sound image -> 16-bit PCM (`ext` is the name's extension the client passes: ".mp3" picks the MP3 decoder, as Miles' ASI selection does)
    bool decodeImage(const char *ext, const void *data, size_t size, std::vector<int16_t> &pcm, uint32_t &frames, int &channels, uint32_t &rate,
                     Mp3Clock *clock = nullptr)
    {
        const bool mp3 = ext != nullptr && (_stricmp(ext, ".mp3") == 0 || _stricmp(ext, "mp3") == 0);
        if (mp3)
        {
            int ch = 0, hz = 0;
            std::vector<Mp3FrameInfo> decoded;
            if (!Mp3Decoder::decodeAll(static_cast<const uint8_t *>(data), size, pcm, ch, hz, &decoded))
                return false;
            // The whole last MP3 frame is played.  Known difference: an image whose last MP3 frame ends exactly at its end (no ID3v1 trailer
            // follows) sounds 139 frames shorter with Miles than with that frame and 128 longer than without it; one such file
            // (mus_int_complete_rebel.mp3) is not enough to derive the rule.
            channels = ch;
            rate = static_cast<uint32_t>(hz);
            frames = static_cast<uint32_t>(pcm.size() / static_cast<size_t>(ch));
            if (clock)
            {
                *clock = Mp3Clock();
                mp3ClockOf(static_cast<const uint8_t *>(data), size, *clock);
                clock->frames.swap(decoded);
            }
            return true;
        }
        WavInfo info;
        if (!parseWav(data, size, info))
            return false;
        if (!isPlayablePcm(info))
        {
            unimplementedOnce(s_warnFormat, "a WAV image that is not 16-bit PCM (the game has none)");
            return false;
        }
        channels = info.channels;
        rate = info.rate;
        frames = info.dataBytes / info.blockAlign;
        pcm.resize(static_cast<size_t>(frames) * static_cast<size_t>(channels));
        if (!pcm.empty())
            std::memcpy(pcm.data(), static_cast<const uint8_t *>(data) + info.dataOffset, pcm.size() * 2);
        return true;
    }

    uint32_t roundMs(uint64_t frames, int32_t rate)
    {
        const uint64_t r = rate > 0 ? static_cast<uint64_t>(rate) : 1u;
        return static_cast<uint32_t>((frames * 1000u + r / 2u) / r);
    }

    void fireSampleEnd(Sample &s)
    {
        // a voice that was not done calls its end-of-sample callback synchronously (measured: inside AIL_end_sample, on the caller's thread;
        // also when a playing handle is released)
        if (s.status == SMP_DONE || !s.eos)
        {
            s.status = SMP_DONE;
            return;
        }
        s.status = SMP_DONE;
        ++s_stats.eosCallbacks;
        s.eos(handleOf(&s));
    }

    // ---- driver / system ---------------------------------------------------------------------------------------------------------------------------
    void MILESCALL r_startup()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        // the defaults again (measured: the client's second Audio::install in one process gets AIL_set_preference(42, 16) = 8 back, after the
        // first had set 16 and shut Miles down)
        s_prefsSet = false;
        ensurePrefs();
        s_started = true;
    }

    void closeDriver(Driver *d);

    void MILESCALL r_shutdown()
    {
        std::vector<Driver *> open;
        {
            std::lock_guard<std::recursive_mutex> lock(s_lock);
            for (size_t i = 0; i < s_drivers.size(); ++i) open.push_back(s_drivers[i].get());
        }
        for (size_t i = 0; i < open.size(); ++i) closeDriver(open[i]);
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_started = false;
    }

    const char *MILESCALL r_last_error()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        return s_lastError.c_str();
    }

    const char *MILESCALL r_set_redist_directory(const char *dir)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_redist = dir ? dir : "";
        if (!s_redist.empty() && s_redist.back() != '/' && s_redist.back() != '\\')
            s_redist += '/';                                // Miles answers "miles/" for "miles"
        return s_redist.c_str();
    }

    int32_t MILESCALL r_get_preference(uint32_t index)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        ensurePrefs();
        return index < 64 ? s_prefs[index] : 0;
    }

    int32_t MILESCALL r_set_preference(uint32_t index, int32_t value)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        ensurePrefs();
        if (index >= 64) return 0;
        const int32_t previous = s_prefs[index];
        s_prefs[index] = value;
        return previous;
    }

    void MILESCALL r_lock() { s_lock.lock(); }
    void MILESCALL r_unlock() { s_lock.unlock(); }

    void MILESCALL r_serve()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        for (size_t k = 0; k < s_drivers.size(); ++k)
            for (size_t i = 0; i < s_drivers[k]->streams.size(); ++i)
            {
                Stream &m = *s_drivers[k]->streams[i];
                if (m.status == SMP_PLAYING) m.source.service();
            }
    }

    int32_t MILESCALL r_get_timer_highest_delay()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        double highest = 0.0;
        for (size_t k = 0; k < s_drivers.size(); ++k)
        {
            highest = std::max(highest, s_drivers[k]->highestGapMs);
            s_drivers[k]->highestGapMs = 0.0;
        }
        return static_cast<int32_t>(highest);
    }

    void MILESCALL r_set_file_callbacks(MilesFileOpenCallback o, MilesFileCloseCallback c, MilesFileSeekCallback s, MilesFileReadCallback rd)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_files.open = o;
        s_files.close = c;
        s_files.seek = s;
        s_files.read = rd;
    }

    int32_t MILESCALL r_file_type(const void *data, uint32_t size) { return MilesBackend::fileType(data, size); }
    int32_t MILESCALL r_WAV_info(const void *data, MilesSoundInfo *info) { return MilesBackend::wavInfo(data, info); }

    HDIGDRIVER MILESCALL r_open_digital_driver(uint32_t rate, int32_t bits, int32_t channels, uint32_t flags)
    {
        (void)flags;
        std::unique_ptr<Driver> d(new Driver);
        AudioSink *sink = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(s_lock);
            ensurePrefs();
            if (bits != 16 || (channels != 1 && channels != 2) || rate < 4000 || rate > 192000)
            {
                s_lastError = "Unsupported digital driver format";
                return 0;
            }
            d->rate = rate;
            d->channels = channels;
            const int32_t pool = std::max(1, std::min(256, s_prefs[PREF_MIXER_CHANNELS]));
            for (int32_t i = 0; i < pool; ++i)
            {
                d->pool.push_back(std::unique_ptr<Sample>(new Sample));
                d->pool.back()->driver = d.get();
            }
            if (s_nextSink)
                sink = s_nextSink;
            else
            {
                d->ownedSink.reset(new WasapiSink());
                sink = d->ownedSink.get();
            }
            d->sink = sink;
            d->renderer.reset(new Renderer(d.get()));
            d->openedAt = std::chrono::steady_clock::now();
            s_prefs[15] = 0;                                    // the DirectSound path (Miles' flag-0 open), not waveOut
        }
        std::string error;
        // the sink starts its thread, which mixes under s_lock: open it without holding the lock
        if (!sink->open(rate, static_cast<uint32_t>(channels), d->renderer.get(), &error))
        {
            std::lock_guard<std::recursive_mutex> lock(s_lock);
            s_lastError = error.empty() ? "Unable to open the output device" : error;
            return 0;
        }
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Driver *raw = d.get();
        s_drivers.push_back(std::move(d));
        registerHandle(raw, K_driver);
        return handleOf(raw);
    }

    void closeDriver(Driver *d)
    {
        AudioSink *sink = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(s_lock);
            bool known = false;
            for (size_t i = 0; i < s_drivers.size(); ++i) if (s_drivers[i].get() == d) known = true;
            if (!known) return;
            sink = d->sink;
        }
        // stop the mixing thread first (it takes s_lock)
        if (sink) sink->close();
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        for (size_t i = 0; i < d->streams.size(); ++i)
        {
            d->streams[i]->source.close();
            forgetHandle(d->streams[i].get());
        }
        for (size_t i = 0; i < d->pool.size(); ++i) forgetHandle(d->pool[i].get());
        for (size_t i = 0; i < d->samples3d.size(); ++i) forgetHandle(d->samples3d[i].get());
        forgetHandle(d);
        for (size_t i = 0; i < s_drivers.size(); ++i)
            if (s_drivers[i].get() == d)
            {
                s_drivers.erase(s_drivers.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
    }

    void MILESCALL r_close_digital_driver(HDIGDRIVER h)
    {
        Driver *d = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(s_lock);
            d = driverOf(h);
        }
        if (d) closeDriver(d);
    }

    int32_t MILESCALL r_digital_CPU_percent(HDIGDRIVER h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Driver *d = driverOf(h);
        return d ? d->cpuPercent : 0;
    }

    int32_t MILESCALL r_digital_latency(HDIGDRIVER h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Driver *d = driverOf(h);
        if (!d || !d->sink || d->rate == 0) return 0;
        return static_cast<int32_t>(static_cast<uint64_t>(d->sink->latencyFrames()) * 1000u / d->rate);
    }

    // ---- 3D providers / listener (the list and the state; the levels are computed per voice in levelsOf3d) -----------------------------------------
    int32_t MILESCALL r_enumerate_3D_providers(HPROENUM *next, HPROVIDER *dest, char **name)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!next) return 0;
        const HPROENUM cookie = *next;
        const int index = cookie == 0 ? 0 : static_cast<int>(cookie) - static_cast<int>(cms_firstCookie) + 1;
        if (index < 0 || index >= 5) return 0;
        registerHandle(&s_providers[index], K_provider);
        *next = cms_firstCookie + static_cast<HPROENUM>(index);
        if (dest) *dest = handleOf(&s_providers[index]);
        if (name) *name = const_cast<char *>(s_providers[index].name);
        return 1;
    }

    int32_t MILESCALL r_open_3D_provider(HPROVIDER h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Provider *p = providerOf(h);
        if (!p)
        {
            s_lastError = "Invalid provider";
            return 8;
        }
        if (p->openResult != 0)
        {
            s_lastError = "3D provider not available on this machine";
            return p->openResult;
        }
        p->open = true;
        return 0;
    }

    void MILESCALL r_close_3D_provider(HPROVIDER h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Provider *p = providerOf(h);
        if (p) p->open = false;
    }

    H3DPOBJECT MILESCALL r_open_3D_listener(HPROVIDER h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Provider *p = providerOf(h);
        if (!p || !p->open) return 0;
        s_listeners.push_back(std::unique_ptr<Listener>(new Listener));
        s_listeners.back()->provider = p;
        registerHandle(s_listeners.back().get(), K_listener);
        return handleOf(s_listeners.back().get());
    }

    void MILESCALL r_close_3D_listener(H3DPOBJECT h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Listener *l = listenerOf(h);
        if (!l) return;
        forgetHandle(l);
        for (size_t i = 0; i < s_listeners.size(); ++i)
            if (s_listeners[i].get() == l)
            {
                s_listeners.erase(s_listeners.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
    }

    void set3(float *v, float x, float y, float z)
    {
        v[0] = x;
        v[1] = y;
        v[2] = z;
    }

    void MILESCALL r_set_3D_position(H3DPOBJECT h, float x, float y, float z)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Listener *l = listenerOf(h)) set3(l->position, x, y, z);
        else if (Sample3d *t = sample3dOf(h)) set3(t->position, x, y, z);
    }
    void MILESCALL r_set_3D_velocity_vector(H3DPOBJECT h, float x, float y, float z)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Listener *l = listenerOf(h)) set3(l->velocity, x, y, z);
        else if (Sample3d *t = sample3dOf(h)) set3(t->velocity, x, y, z);
    }
    void MILESCALL r_set_3D_orientation(H3DPOBJECT h, float fx, float fy, float fz, float ux, float uy, float uz)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Listener *l = listenerOf(h))
        {
            l->orientation[0] = fx;
            l->orientation[1] = fy;
            l->orientation[2] = fz;
            l->orientation[3] = ux;
            l->orientation[4] = uy;
            l->orientation[5] = uz;
        }
    }
    void MILESCALL r_set_3D_rolloff_factor(HPROVIDER h, float factor)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Provider *p = providerOf(h)) p->rolloff = factor;
    }
    void MILESCALL r_set_3D_room_type(HPROVIDER h, int32_t type)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Provider *p = providerOf(h)) p->roomType = type;
    }
    int32_t MILESCALL r_3D_room_type(HPROVIDER h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        (void)h;
        return 0;                                               // Miles answers 0 for Fast 2D / Dolby Surround (the client's support query)
    }

    // ---- 2D samples ---------------------------------------------------------------------------------------------------------------------------------
    HSAMPLE MILESCALL r_allocate_sample_handle(HDIGDRIVER h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Driver *d = driverOf(h);
        if (!d)
        {
            s_lastError = "Invalid driver";
            return 0;
        }
        for (size_t i = 0; i < d->pool.size(); ++i)
        {
            Sample &s = *d->pool[i];
            if (s.allocated) continue;
            s.initState();
            s.allocated = true;
            s.stream = false;
            registerHandle(&s, K_sample);
            ++s_stats.samplesAllocated;
            return handleOf(&s);
        }
        s_lastError = "Out of sample handles";
        return 0;
    }

    void MILESCALL r_init_sample(HSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample *s = sampleOf(h)) s->initState();
    }

    void MILESCALL r_release_sample_handle(HSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (!s) return;
        fireSampleEnd(*s);
        s->allocated = false;
        s->initState();
        forgetHandle(s);
        if (s_stats.samplesAllocated) --s_stats.samplesAllocated;
    }

    int32_t MILESCALL r_set_named_sample_file(HSAMPLE h, const char *ext, const void *data, uint32_t size, int32_t offset)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (!s || !data) return 0;
        if (offset != 0) unimplementedOnce(s_warnOffset, "AIL_set_named_sample_file with a non-zero start offset (the client passes 0)");
        std::vector<int16_t> pcm;
        uint32_t frames = 0, rate = 0;
        int channels = 1;
        Mp3Clock clock;
        if (!decodeImage(ext, data, size, pcm, frames, channels, rate, &clock))
        {
            s_lastError = "Unable to set the sample file";
            return 0;
        }
        s->mp3 = clock.kbps != 0;
        s->clock.frames.clear();
        s->clock = clock;
        s->mp3AtEnd = false;
        s->status = SMP_DONE;
        s->pcm.swap(pcm);
        s->frames = frames;
        s->channels = channels;
        s->blockAlign = static_cast<uint32_t>(2 * channels);
        s->rate = static_cast<int32_t>(rate);                  // the file's rate (measured); the levels stay
        s->hasData = true;
        s->source.set(s->pcm.data(), s->frames, s->channels);
        s->voice.reset();
        return 1;
    }

    void prepareVoice(Sample &s)
    {
        s.source.set(s.pcm.data(), s.frames, s.channels);
        s.source.setPlan(LoopPlan::make(s.frames, s.loopCount, s.loopStart, s.loopEnd, s.blockAlign));
        s.voice.reset();
    }

    void MILESCALL r_start_sample(HSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (!s || !s->hasData) return;
        prepareVoice(*s);
        s->mp3AtEnd = false;
        s->status = SMP_PLAYING;
    }

    void MILESCALL r_stop_sample(HSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (s && s->status == SMP_PLAYING) s->status = SMP_STOPPED;
    }

    void MILESCALL r_end_sample(HSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (!s) return;
        fireSampleEnd(*s);
        s->source.rewind(0);                                   // the position reads 0 after the end (measured)
        s->voice.reset();
    }

    uint32_t MILESCALL r_sample_status(HSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        return s ? s->status : static_cast<uint32_t>(SMP_FREE);
    }

    void MILESCALL r_set_sample_loop_count(HSAMPLE h, int32_t count)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (!s) return;
        s->loopCount = count;
        if (s->hasData)
        {
            LoopPlan p = LoopPlan::make(s->frames, s->loopCount, s->loopStart, s->loopEnd, s->blockAlign);
            s->source.setPlan(p);
        }
    }

    void MILESCALL r_set_sample_loop_block(HSAMPLE h, int32_t start, int32_t end)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (!s) return;
        s->loopStart = start;
        s->loopEnd = end;
        if (s->hasData)
        {
            LoopPlan p = LoopPlan::make(s->frames, s->loopCount, s->loopStart, s->loopEnd, s->blockAlign);
            s->source.setPlan(p);
        }
    }

    void MILESCALL r_register_EOS_callback(HSAMPLE h, MilesSampleCallback cb)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample *s = sampleOf(h)) s->eos = cb;
    }

    void MILESCALL r_set_sample_volume_levels(HSAMPLE h, float left, float right)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample *s = sampleOf(h))
        {
            s->levels[0] = left;
            s->levels[1] = right;
        }
    }

    void MILESCALL r_sample_volume_levels(HSAMPLE h, float *left, float *right)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (left) *left = s ? s->levels[0] : 0.0f;
        if (right) *right = s ? s->levels[1] : 0.0f;
    }

    void MILESCALL r_set_sample_reverb_levels(HSAMPLE h, float dry, float wet)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample *s = sampleOf(h))
        {
            s->reverb[0] = dry;
            s->reverb[1] = wet;
        }
    }

    void MILESCALL r_set_sample_playback_rate(HSAMPLE h, int32_t rate)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample *s = sampleOf(h)) s->rate = rate;
    }

    int32_t MILESCALL r_sample_playback_rate(HSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        return s ? s->rate : 0;
    }

    void MILESCALL r_sample_ms_position(HSAMPLE h, int32_t *total, int32_t *current)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (!s || !s->hasData)
        {
            if (total) *total = 0;
            if (current) *current = 0;
            return;
        }
        if (s->mp3)
        {
            // Miles' byte clock over the compressed image (see Mp3Clock): the playback rate does not change it
            if (total) *total = s->clock.msAt(s->clock.bytes);
            if (current) *current = s->clock.msAt(s->mp3Position());
            return;
        }
        if (total) *total = static_cast<int32_t>(roundMs(s->frames, s->rate));
        if (current) *current = static_cast<int32_t>(roundMs(s->source.cursor(), s->rate));
    }

    void MILESCALL r_set_sample_ms_position(HSAMPLE h, int32_t ms)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample *s = sampleOf(h);
        if (!s || !s->hasData) return;
        if (s->mp3)
        {
            // the byte of the clock, then the frame that holds it (not measured: the inverse of the clock the positions are read on)
            const int64_t byte = s->clock.base + static_cast<int64_t>(ms < 0 ? 0 : ms) * static_cast<int64_t>(s->clock.kbps) / 8;
            size_t k = 0;
            while (k + 1 < s->clock.frames.size() && static_cast<int64_t>(s->clock.frames[k + 1].offset) <= byte) ++k;
            s->mp3AtEnd = false;
            s->source.rewind(static_cast<uint32_t>(std::min<uint64_t>(static_cast<uint64_t>(k) * s->clock.samplesPerFrame, s->frames)));
            s->voice.reset();
            return;
        }
        const uint64_t frame = static_cast<uint64_t>(ms < 0 ? 0 : ms) * static_cast<uint64_t>(s->rate > 0 ? s->rate : 1) / 1000u;
        // the voice continues from the new frame; the resampler starts again with its implicit zero frame (not measured)
        s->source.rewind(static_cast<uint32_t>(std::min<uint64_t>(frame, s->frames)));
        s->voice.reset();
    }

    // ---- 3D samples ----------------------------------------------------------------------------------------------------------------------------------
    HSAMPLE MILESCALL r_allocate_3D_sample_handle(HPROVIDER h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Provider *p = providerOf(h);
        if (!p || !p->open || s_drivers.empty())
        {
            s_lastError = "No 3D provider open";
            return 0;
        }
        Driver &d = *s_drivers.back();
        // a released 3D handle is used again first (Miles keeps the previous user's playback rate on it: 3d_state row; and the state of its
        // occlusion low-pass: a new voice on it starts from the previous voice's last filtered output, rows d3_occl step)
        for (size_t i = 0; i < d.samples3d.size(); ++i)
        {
            Sample3d &t = *d.samples3d[i];
            if (s_handles.find(handleOf(&t)) != s_handles.end()) continue;
            const int32_t keepRate = t.rate;
            const OcclusionFilter keepFilter = t.filter;
            t = Sample3d();
            t.rate = keepRate;
            t.filter = keepFilter;
            t.filter.setOcclusion(0.0f);                      // the amount is the new user's (the coefficients only; the state stays)
            t.provider = p;
            registerHandle(&t, K_sample3d);
            ++s_stats.samples3dAllocated;
            return handleOf(&t);
        }
        d.samples3d.push_back(std::unique_ptr<Sample3d>(new Sample3d));
        d.samples3d.back()->provider = p;
        registerHandle(d.samples3d.back().get(), K_sample3d);
        ++s_stats.samples3dAllocated;
        return handleOf(d.samples3d.back().get());
    }

    void fire3dEnd(Sample3d &t)
    {
        if (t.status == SMP_DONE || !t.eos)
        {
            t.status = SMP_DONE;
            return;
        }
        t.status = SMP_DONE;
        ++s_stats.eos3dCallbacks;
        t.eos(handleOf(&t));
    }

    void MILESCALL r_release_3D_sample_handle(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        if (!t) return;
        // no end-of-sample callback, unlike a 2D handle (measured: a playing 3D voice released, the callback count unchanged, also later)
        t->status = SMP_DONE;
        t->pcm.clear();
        t->hasData = false;
        t->setFrame = -1;
        forgetHandle(t);
        if (s_stats.samples3dAllocated) --s_stats.samples3dAllocated;
    }

    int32_t MILESCALL r_set_3D_sample_file(H3DSAMPLE h, const void *file)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        if (!t || !file) return 0;
        std::vector<int16_t> pcm;
        uint32_t frames = 0, rate = 0;
        int channels = 1;
        if (!decodeImage(".wav", file, 0, pcm, frames, channels, rate))
        {
            s_lastError = "Unable to set the 3D sample file";
            return 0;
        }
        t->pcm.swap(pcm);
        t->frames = frames;
        t->channels = channels;
        t->blockAlign = static_cast<uint32_t>(2 * channels);
        t->rate = static_cast<int32_t>(rate);
        t->volume = 1.0f;
        t->effects = 0.0f;
        t->status = SMP_DONE;
        t->hasData = true;
        t->setFrame = -1;
        t->source.set(t->pcm.data(), t->frames, t->channels);
        t->voice.reset();
        return 1;
    }

    void MILESCALL r_start_3D_sample(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        if (!t || !t->hasData) return;
        // from the start, also when an offset was set before (measured: an offset of 2000 bytes set before the start plays from frame 0)
        t->source.set(t->pcm.data(), t->frames, t->channels);
        t->source.setPlan(LoopPlan::make(t->frames, t->loopCount, 0, -1, t->blockAlign));
        t->voice.reset();
        t->setFrame = -1;
        t->status = SMP_PLAYING;
    }

    void MILESCALL r_stop_3D_sample(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        if (t && t->status == SMP_PLAYING) t->status = SMP_STOPPED;
    }

    void MILESCALL r_end_3D_sample(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        if (!t) return;
        // a voice that played to its end keeps its position (measured: offset 44100 of a 22050-frame sample after the end); a playing or stopped
        // one calls its end-of-sample callback here (synchronously) and reads 0 afterwards
        if (t->status == SMP_DONE)
            return;
        fire3dEnd(*t);
        t->source.rewind(0);
        t->voice.reset();
        t->setFrame = -1;
    }

    uint32_t MILESCALL r_3D_sample_status(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        return t ? t->status : static_cast<uint32_t>(SMP_FREE);
    }

    void MILESCALL r_set_3D_sample_loop_count(H3DSAMPLE h, int32_t count)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        if (!t) return;
        t->loopCount = count;
        if (t->hasData) t->source.setPlan(LoopPlan::make(t->frames, t->loopCount, 0, -1, t->blockAlign));
    }

    void MILESCALL r_register_3D_EOS_callback(H3DSAMPLE h, Miles3DSampleCallback cb)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample3d *t = sample3dOf(h)) t->eos = cb;
    }

    void MILESCALL r_set_3D_sample_volume(H3DSAMPLE h, float volume)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample3d *t = sample3dOf(h)) t->volume = volume;
    }
    float MILESCALL r_3D_sample_volume(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        return t ? t->volume : 0.0f;
    }
    void MILESCALL r_set_3D_sample_playback_rate(H3DSAMPLE h, int32_t rate)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample3d *t = sample3dOf(h)) t->rate = rate;
    }
    int32_t MILESCALL r_3D_sample_playback_rate(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        return t ? t->rate : 0;
    }
    void MILESCALL r_set_3D_sample_offset(H3DSAMPLE h, uint32_t offset)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        if (!t || !t->hasData) return;
        // bytes to whole samples, rounded up (measured: 2001 -> 2002, 3 -> 4, 7999 -> 8000); read back as set, past the end too (9000 of 8000)
        const uint32_t align = t->blockAlign == 0 ? 1u : t->blockAlign;
        const uint64_t frame = (static_cast<uint64_t>(offset) + align - 1u) / align;
        t->setFrame = static_cast<int64_t>(frame);
        t->source.rewind(static_cast<uint32_t>(std::min<uint64_t>(frame, t->frames)));
        t->voice.reset();
    }
    int32_t MILESCALL r_3D_sample_offset(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        if (!t || !t->hasData) return 0;
        const uint64_t frame = t->setFrame >= 0 ? static_cast<uint64_t>(t->setFrame) : t->source.cursor();
        return static_cast<int32_t>(frame * t->blockAlign);
    }
    void MILESCALL r_set_3D_sample_distances(H3DSAMPLE h, float maxDist, float minDist)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample3d *t = sample3dOf(h))
        {
            t->maxDistance = maxDist;
            t->minDistance = minDist;
        }
    }
    void MILESCALL r_set_3D_sample_effects_level(H3DSAMPLE h, float level)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample3d *t = sample3dOf(h)) t->effects = level;
    }
    float MILESCALL r_3D_sample_effects_level(H3DSAMPLE h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Sample3d *t = sample3dOf(h);
        return t ? t->effects : 0.0f;
    }
    void MILESCALL r_set_3D_sample_occlusion(H3DSAMPLE h, float occlusion)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample3d *t = sample3dOf(h))
        {
            t->occlusion = occlusion;
            t->filter.setOcclusion(occlusion);
        }
    }
    void MILESCALL r_set_3D_sample_obstruction(H3DSAMPLE h, float obstruction)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Sample3d *t = sample3dOf(h)) t->obstruction = obstruction;
    }

    // ---- streams --------------------------------------------------------------------------------------------------------------------------------------
    HSTREAM MILESCALL r_open_stream(HDIGDRIVER h, const char *name, int32_t streamMem)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        (void)streamMem;                                       // the client passes 0 (Miles' default buffers, which MilesStream.h models)
        Driver *d = driverOf(h);
        if (!d)
        {
            s_lastError = "Invalid driver";
            return 0;
        }
        Sample *slot = nullptr;
        for (size_t i = 0; i < d->pool.size() && !slot; ++i) if (!d->pool[i]->allocated) slot = d->pool[i].get();
        if (!slot)
        {
            s_lastError = "Out of sample handles";
            return 0;
        }
        std::unique_ptr<Stream> m(new Stream);
        std::string error;
        if (!m->source.open(fileCallbacks(), name, error))
        {
            s_lastError = error;
            return 0;
        }
        slot->initState();
        slot->allocated = true;
        slot->stream = true;
        m->driver = d;
        m->slot = slot;
        m->rate = static_cast<int32_t>(m->source.rate());
        m->levels[0] = m->levels[1] = defaultLevel();
        Stream *raw = m.get();
        d->streams.push_back(std::move(m));
        registerHandle(raw, K_stream);
        ++s_stats.streamsOpen;
        return handleOf(raw);
    }

    void MILESCALL r_close_stream(HSTREAM h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Stream *m = streamOf(h);
        if (!m) return;
        // no stream callback on a close (the replayed sessions close looping streams without one)
        m->source.close();
        s_stats.streamBytesRead += m->source.bytesRead();
        if (m->slot)
        {
            m->slot->allocated = false;
            m->slot->stream = false;
            m->slot->initState();
        }
        forgetHandle(m);
        Driver *d = m->driver;
        for (size_t i = 0; i < d->streams.size(); ++i)
            if (d->streams[i].get() == m)
            {
                d->streams.erase(d->streams.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        if (s_stats.streamsOpen) --s_stats.streamsOpen;
    }

    void MILESCALL r_start_stream(HSTREAM h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Stream *m = streamOf(h);
        if (!m) return;
        m->source.restart();
        m->voice.reset();
        m->status = SMP_PLAYING;
        m->startFrame = s_stats.framesMixed;
    }

    uint32_t MILESCALL r_stream_status(HSTREAM h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Stream *m = streamOf(h);
        return m ? m->status : static_cast<uint32_t>(SMP_FREE);
    }

    void MILESCALL r_set_stream_loop_count(HSTREAM h, int32_t count)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Stream *m = streamOf(h)) m->source.setLoops(count);
    }

    void MILESCALL r_set_stream_loop_block(HSTREAM h, int32_t start, int32_t end)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Stream *m = streamOf(h)) m->source.setLoopBlock(start, end);
    }

    void MILESCALL r_register_stream_callback(HSTREAM h, MilesStreamCallback cb)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Stream *m = streamOf(h)) m->callback = cb;
    }

    void MILESCALL r_set_stream_volume_levels(HSTREAM h, float left, float right)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Stream *m = streamOf(h))
        {
            m->levels[0] = left;
            m->levels[1] = right;
        }
    }

    void MILESCALL r_stream_volume_levels(HSTREAM h, float *left, float *right)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Stream *m = streamOf(h);
        if (left) *left = m ? m->levels[0] : 0.0f;
        if (right) *right = m ? m->levels[1] : 0.0f;
    }

    void MILESCALL r_set_stream_reverb_levels(HSTREAM h, float dry, float wet)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Stream *m = streamOf(h))
        {
            m->reverb[0] = dry;
            m->reverb[1] = wet;
            if (wet > 0.0f) unimplementedOnce(s_warnReverb, "reverb (wet level > 0) is not mixed");
        }
    }

    void MILESCALL r_set_stream_playback_rate(HSTREAM h, int32_t rate)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (Stream *m = streamOf(h)) m->rate = rate;
    }

    int32_t MILESCALL r_stream_playback_rate(HSTREAM h)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Stream *m = streamOf(h);
        return m ? m->rate : 0;
    }

    void MILESCALL r_stream_ms_position(HSTREAM h, int32_t *total, int32_t *current)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Stream *m = streamOf(h);
        if (total) *total = m ? static_cast<int32_t>(m->source.isMp3() ? m->source.totalMilliseconds() : m->source.totalMillisecondsAt(m->rate)) : 0;
        if (current)
        {
            int32_t c = m ? static_cast<int32_t>(m->source.currentMilliseconds(m->rate)) : 0;
            if (m && m->status == SMP_DONE && m->source.isMp3()) c = static_cast<int32_t>(m->source.totalMilliseconds());
            *current = c;
        }
    }

    void MILESCALL r_set_stream_ms_position(HSTREAM h, int32_t ms)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        Stream *m = streamOf(h);
        if (!m) return;
        m->source.seekMilliseconds(ms);
        m->voice.reset();
    }

    MilesApi s_table;
    bool s_tableBuilt = false;

    void buildTable()
    {
        if (s_tableBuilt) return;
        s_tableBuilt = true;
        MilesApi &t = s_table;
        t.AIL_startup = &r_startup;
        t.AIL_shutdown = &r_shutdown;
        t.AIL_last_error = &r_last_error;
        t.AIL_set_redist_directory = &r_set_redist_directory;
        t.AIL_get_preference = &r_get_preference;
        t.AIL_set_preference = &r_set_preference;
        t.AIL_lock = &r_lock;
        t.AIL_unlock = &r_unlock;
        t.AIL_serve = &r_serve;
        t.AIL_get_timer_highest_delay = &r_get_timer_highest_delay;
        t.AIL_set_file_callbacks = &r_set_file_callbacks;
        t.AIL_file_type = &r_file_type;
        t.AIL_WAV_info = &r_WAV_info;
        t.AIL_open_digital_driver = &r_open_digital_driver;
        t.AIL_close_digital_driver = &r_close_digital_driver;
        t.AIL_digital_CPU_percent = &r_digital_CPU_percent;
        t.AIL_digital_latency = &r_digital_latency;
        t.AIL_enumerate_3D_providers = &r_enumerate_3D_providers;
        t.AIL_open_3D_provider = &r_open_3D_provider;
        t.AIL_close_3D_provider = &r_close_3D_provider;
        t.AIL_open_3D_listener = &r_open_3D_listener;
        t.AIL_close_3D_listener = &r_close_3D_listener;
        t.AIL_set_3D_position = &r_set_3D_position;
        t.AIL_set_3D_velocity_vector = &r_set_3D_velocity_vector;
        t.AIL_set_3D_orientation = &r_set_3D_orientation;
        t.AIL_set_3D_rolloff_factor = &r_set_3D_rolloff_factor;
        t.AIL_set_3D_room_type = &r_set_3D_room_type;
        t.AIL_3D_room_type = &r_3D_room_type;
        t.AIL_allocate_sample_handle = &r_allocate_sample_handle;
        t.AIL_init_sample = &r_init_sample;
        t.AIL_release_sample_handle = &r_release_sample_handle;
        t.AIL_set_named_sample_file = &r_set_named_sample_file;
        t.AIL_start_sample = &r_start_sample;
        t.AIL_stop_sample = &r_stop_sample;
        t.AIL_end_sample = &r_end_sample;
        t.AIL_sample_status = &r_sample_status;
        t.AIL_set_sample_loop_count = &r_set_sample_loop_count;
        t.AIL_set_sample_loop_block = &r_set_sample_loop_block;
        t.AIL_register_EOS_callback = &r_register_EOS_callback;
        t.AIL_set_sample_volume_levels = &r_set_sample_volume_levels;
        t.AIL_sample_volume_levels = &r_sample_volume_levels;
        t.AIL_set_sample_reverb_levels = &r_set_sample_reverb_levels;
        t.AIL_set_sample_playback_rate = &r_set_sample_playback_rate;
        t.AIL_sample_playback_rate = &r_sample_playback_rate;
        t.AIL_sample_ms_position = &r_sample_ms_position;
        t.AIL_set_sample_ms_position = &r_set_sample_ms_position;
        t.AIL_allocate_3D_sample_handle = &r_allocate_3D_sample_handle;
        t.AIL_release_3D_sample_handle = &r_release_3D_sample_handle;
        t.AIL_set_3D_sample_file = &r_set_3D_sample_file;
        t.AIL_start_3D_sample = &r_start_3D_sample;
        t.AIL_stop_3D_sample = &r_stop_3D_sample;
        t.AIL_end_3D_sample = &r_end_3D_sample;
        t.AIL_3D_sample_status = &r_3D_sample_status;
        t.AIL_set_3D_sample_loop_count = &r_set_3D_sample_loop_count;
        t.AIL_register_3D_EOS_callback = &r_register_3D_EOS_callback;
        t.AIL_set_3D_sample_volume = &r_set_3D_sample_volume;
        t.AIL_3D_sample_volume = &r_3D_sample_volume;
        t.AIL_set_3D_sample_playback_rate = &r_set_3D_sample_playback_rate;
        t.AIL_3D_sample_playback_rate = &r_3D_sample_playback_rate;
        t.AIL_set_3D_sample_offset = &r_set_3D_sample_offset;
        t.AIL_3D_sample_offset = &r_3D_sample_offset;
        t.AIL_set_3D_sample_distances = &r_set_3D_sample_distances;
        t.AIL_set_3D_sample_effects_level = &r_set_3D_sample_effects_level;
        t.AIL_3D_sample_effects_level = &r_3D_sample_effects_level;
        t.AIL_set_3D_sample_occlusion = &r_set_3D_sample_occlusion;
        t.AIL_set_3D_sample_obstruction = &r_set_3D_sample_obstruction;
        t.AIL_open_stream = &r_open_stream;
        t.AIL_close_stream = &r_close_stream;
        t.AIL_start_stream = &r_start_stream;
        t.AIL_stream_status = &r_stream_status;
        t.AIL_set_stream_loop_count = &r_set_stream_loop_count;
        t.AIL_set_stream_loop_block = &r_set_stream_loop_block;
        t.AIL_register_stream_callback = &r_register_stream_callback;
        t.AIL_set_stream_volume_levels = &r_set_stream_volume_levels;
        t.AIL_stream_volume_levels = &r_stream_volume_levels;
        t.AIL_set_stream_reverb_levels = &r_set_stream_reverb_levels;
        t.AIL_set_stream_playback_rate = &r_set_stream_playback_rate;
        t.AIL_stream_playback_rate = &r_stream_playback_rate;
        t.AIL_stream_ms_position = &r_stream_ms_position;
        t.AIL_set_stream_ms_position = &r_set_stream_ms_position;
    }
}

const MilesApi *MilesReplacement::api()
{
    std::lock_guard<std::recursive_mutex> lock(s_lock);
    buildTable();
    ensurePrefs();
    return &s_table;
}

void MilesReplacement::setSink(MilesBackend::AudioSink *sink)
{
    std::lock_guard<std::recursive_mutex> lock(s_lock);
    s_nextSink = sink;
}

MilesBackend::AudioSink *MilesReplacement::currentSink()
{
    std::lock_guard<std::recursive_mutex> lock(s_lock);
    return s_drivers.empty() ? s_nextSink : s_drivers.back()->sink;
}

MilesReplacement::Statistics MilesReplacement::statistics()
{
    std::lock_guard<std::recursive_mutex> lock(s_lock);
    return s_stats;
}

void MilesReplacement::resetForTesting()
{
    r_shutdown();
    std::lock_guard<std::recursive_mutex> lock(s_lock);
    s_handles.clear();
    s_listeners.clear();
    s_prefsSet = false;
    ensurePrefs();
    s_files = FileCallbacks();
    s_lastError.clear();
    s_redist.clear();
    s_stats = Statistics();
    for (int i = 0; i < 5; ++i)
    {
        s_providers[i].open = false;
        s_providers[i].rolloff = 1.0f;
        s_providers[i].roomType = 0;
    }
}

const char *MilesReplacement::description()
{
    return "Miles replacement (2D samples and streams, 3D samples)";
}
