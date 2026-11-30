// AudioSink.h -- where the Miles replacement back end's mixer output goes: the WASAPI shared-mode stream (the game) or memory (tests).
//
// A sink owns the thread that pulls mixed audio: it calls AudioRenderer::render for every block it needs, so the mixer, the end-of-sample
// callbacks and the stream file reads run on that thread (Miles' contract: its own service thread mixes and calls the client).  A memory sink
// in manual mode has no thread: the test renders on its own thread, deterministically.
#ifndef SWG_CLIENT_AUDIO_BACKEND_AUDIOSINK_H
#define SWG_CLIENT_AUDIO_BACKEND_AUDIOSINK_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace MilesBackend
{
    class AudioRenderer
    {
    public:
        virtual ~AudioRenderer() {}
        // fills `frames` interleaved 16-bit frames (the format the sink was opened with)
        virtual void render(int16_t *out, uint32_t frames) = 0;
    };

    class AudioSink
    {
    public:
        virtual ~AudioSink() {}
        virtual const char *name() const = 0;
        // starts pulling from `renderer` (rate in Hz, 16-bit, 1 or 2 channels); false with `error` when no output can be opened
        virtual bool open(uint32_t rate, uint32_t channels, AudioRenderer *renderer, std::string *error) = 0;
        // stops pulling; render is not called after close returns
        virtual void close() = 0;
        virtual bool isOpen() const = 0;
        // the frames between a render and the moment they are heard (the sink's own buffering)
        virtual uint32_t latencyFrames() const = 0;
    };

    // Memory: the mixed PCM is kept (optionally) and counted.
    //   manual (default)   no thread; render(frames) mixes `frames` on the calling thread
    //   real time          a thread renders blocks of `blockFrames` paced by the performance counter at the sink rate (like a sound card;
    //                      nothing is played)
    class MemorySink : public AudioSink
    {
    public:
        explicit MemorySink(bool realTime = false, uint32_t blockFrames = 220);
        ~MemorySink() override;
        const char *name() const override { return m_realTime ? "memory (real time)" : "memory"; }
        bool open(uint32_t rate, uint32_t channels, AudioRenderer *renderer, std::string *error) override;
        void close() override;
        bool isOpen() const override { return m_open; }
        uint32_t latencyFrames() const override { return m_realTime ? m_blockFrames : 0; }

        // manual mode: mixes `frames` frames now (in blocks of at most blockFrames)
        void render(uint32_t frames);
        void setKeep(bool keep)
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_keep = keep;
        }
        uint64_t frameCount() const;                          // frames rendered since the last clear
        std::vector<int16_t> frames(uint64_t first, uint64_t count) const;
        void clear();
        uint32_t channels() const { return m_channels; }
        uint32_t rate() const { return m_rate; }

    private:
        void renderBlock(uint32_t frames);
        void threadMain();

        bool m_realTime;
        uint32_t m_blockFrames;
        bool m_open;
        uint32_t m_rate;
        uint32_t m_channels;
        AudioRenderer *m_renderer;
        mutable std::mutex m_mutex;          // the captured PCM
        std::vector<int16_t> m_pcm;
        uint64_t m_frames;
        bool m_keep;
        std::vector<int16_t> m_block;
        std::thread m_thread;
        std::atomic<bool> m_stop;
    };

    // WASAPI shared mode, event driven: AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUTOCONVERTPCM | SRC_DEFAULT_QUALITY on the default render
    // endpoint, in the driver's format (22050 Hz 16-bit stereo for the client), so the Windows audio engine resamples and mixes it exactly as it
    // does the DirectSound buffer Miles writes on Vista and later.  All COM work happens on the sink's own thread.
    class WasapiSink : public AudioSink
    {
    public:
        explicit WasapiSink(uint32_t bufferMilliseconds = 40);
        ~WasapiSink() override;
        const char *name() const override { return "wasapi"; }
        bool open(uint32_t rate, uint32_t channels, AudioRenderer *renderer, std::string *error) override;
        void close() override;
        bool isOpen() const override { return m_open; }
        uint32_t latencyFrames() const override { return m_latencyFrames; }
        uint64_t framesRendered() const { return m_rendered.load(); }
        const std::string &deviceDescription() const { return m_device; }

    private:
        void threadMain();

        uint32_t m_bufferMilliseconds;
        bool m_open;
        uint32_t m_rate;
        uint32_t m_channels;
        AudioRenderer *m_renderer;
        std::thread m_thread;
        std::atomic<bool> m_stop;
        std::atomic<uint64_t> m_rendered;
        uint32_t m_latencyFrames;
        std::string m_device;
        // the open handshake with the thread
        std::mutex m_startMutex;
        std::condition_variable m_started;
        int m_startState;                    // 0 pending, 1 running, -1 failed
        std::string m_startError;
    };
}

#endif
