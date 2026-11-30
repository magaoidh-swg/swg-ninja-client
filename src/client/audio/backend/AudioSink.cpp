// AudioSink.cpp -- the memory and WASAPI sinks (see AudioSink.h).
#include "AudioSink.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>

#include <algorithm>
#include <chrono>
#include <cstring>

#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000
#endif
#ifndef AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000
#endif

namespace MilesBackend
{
    // ================================================================================================ memory
    MemorySink::MemorySink(bool realTime, uint32_t blockFrames)
        : m_realTime(realTime), m_blockFrames(blockFrames == 0 ? 220 : blockFrames), m_open(false), m_rate(0), m_channels(0), m_renderer(nullptr),
          m_frames(0), m_keep(true), m_stop(false)
    {
    }

    MemorySink::~MemorySink()
    {
        close();
    }

    bool MemorySink::open(uint32_t rate, uint32_t channels, AudioRenderer *renderer, std::string *error)
    {
        close();
        if (renderer == nullptr || rate == 0 || channels == 0 || channels > 2)
        {
            if (error) *error = "memory sink: bad format";
            return false;
        }
        m_rate = rate;
        m_channels = channels;
        m_renderer = renderer;
        m_open = true;
        if (m_realTime)
        {
            m_stop = false;
            m_thread = std::thread(&MemorySink::threadMain, this);
        }
        return true;
    }

    void MemorySink::close()
    {
        if (!m_open)
            return;
        if (m_thread.joinable())
        {
            m_stop = true;
            m_thread.join();
        }
        m_open = false;
        m_renderer = nullptr;
    }

    void MemorySink::renderBlock(uint32_t frames)
    {
        m_block.assign(static_cast<size_t>(frames) * m_channels, 0);
        m_renderer->render(m_block.data(), frames);
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_keep)
            m_pcm.insert(m_pcm.end(), m_block.begin(), m_block.end());
        m_frames += frames;
    }

    void MemorySink::render(uint32_t frames)
    {
        if (!m_open || m_realTime)
            return;
        while (frames > 0)
        {
            const uint32_t n = std::min(frames, m_blockFrames);
            renderBlock(n);
            frames -= n;
        }
    }

    void MemorySink::threadMain()
    {
        const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        uint64_t rendered = 0;
        while (!m_stop)
        {
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            const uint64_t due = static_cast<uint64_t>(seconds * m_rate) + m_blockFrames;     // one block ahead of the clock, like a card's buffer
            while (rendered + m_blockFrames <= due && !m_stop)
            {
                renderBlock(m_blockFrames);
                rendered += m_blockFrames;
            }
            Sleep(2);
        }
    }

    uint64_t MemorySink::frameCount() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_frames;
    }

    std::vector<int16_t> MemorySink::frames(uint64_t first, uint64_t count) const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::vector<int16_t> out;
        const uint64_t have = m_pcm.size() / (m_channels == 0 ? 1 : m_channels);
        if (first >= have)
            return out;
        const uint64_t n = std::min<uint64_t>(count, have - first);
        out.assign(m_pcm.begin() + static_cast<std::ptrdiff_t>(first * m_channels), m_pcm.begin() + static_cast<std::ptrdiff_t>((first + n) * m_channels));
        return out;
    }

    void MemorySink::clear()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pcm.clear();
        m_frames = 0;
    }

    // ================================================================================================ WASAPI
    namespace
    {
        template <class T> void releaseCom(T *&p)
        {
            if (p)
            {
                p->Release();
                p = nullptr;
            }
        }

        struct Endpoint
        {
            IMMDeviceEnumerator *enumerator = nullptr;
            IMMDevice *device = nullptr;
            IAudioClient *client = nullptr;
            IAudioRenderClient *render = nullptr;
            HANDLE event = nullptr;
            UINT32 bufferFrames = 0;
            REFERENCE_TIME latency = 0;

            void release()
            {
                if (client) client->Stop();
                releaseCom(render);
                releaseCom(client);
                releaseCom(device);
                releaseCom(enumerator);
                if (event)
                {
                    CloseHandle(event);
                    event = nullptr;
                }
            }

            bool open(uint32_t rate, uint32_t channels, uint32_t bufferMilliseconds, std::string &error)
            {
                HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void **>(&enumerator));
                if (FAILED(hr))
                {
                    error = "wasapi: no device enumerator";
                    return false;
                }
                hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
                if (FAILED(hr))
                {
                    error = "wasapi: no default render device";
                    return false;
                }
                hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(&client));
                if (FAILED(hr))
                {
                    error = "wasapi: IAudioClient not available";
                    return false;
                }
                WAVEFORMATEX format;
                std::memset(&format, 0, sizeof(format));
                format.wFormatTag = WAVE_FORMAT_PCM;
                format.nChannels = static_cast<WORD>(channels);
                format.nSamplesPerSec = rate;
                format.wBitsPerSample = 16;
                format.nBlockAlign = static_cast<WORD>(2 * channels);
                format.nAvgBytesPerSec = rate * format.nBlockAlign;
                const REFERENCE_TIME duration = static_cast<REFERENCE_TIME>(bufferMilliseconds) * 10000;
                hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                        AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                        duration, 0, &format, nullptr);
                if (FAILED(hr))
                {
                    error = "wasapi: Initialize failed (0x" + std::to_string(static_cast<unsigned long>(hr)) + ")";
                    return false;
                }
                event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
                if (event == nullptr || FAILED(client->SetEventHandle(event)))
                {
                    error = "wasapi: no event";
                    return false;
                }
                if (FAILED(client->GetBufferSize(&bufferFrames)) || bufferFrames == 0)
                {
                    error = "wasapi: no buffer";
                    return false;
                }
                client->GetStreamLatency(&latency);
                hr = client->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void **>(&render));
                if (FAILED(hr))
                {
                    error = "wasapi: no render client";
                    return false;
                }
                return true;
            }
        };
    }

    WasapiSink::WasapiSink(uint32_t bufferMilliseconds)
        : m_bufferMilliseconds(bufferMilliseconds), m_open(false), m_rate(0), m_channels(0), m_renderer(nullptr), m_stop(false), m_rendered(0),
          m_latencyFrames(0), m_startState(0)
    {
    }

    WasapiSink::~WasapiSink()
    {
        close();
    }

    bool WasapiSink::open(uint32_t rate, uint32_t channels, AudioRenderer *renderer, std::string *error)
    {
        close();
        if (renderer == nullptr || rate == 0 || channels == 0 || channels > 2)
        {
            if (error) *error = "wasapi: bad format";
            return false;
        }
        m_rate = rate;
        m_channels = channels;
        m_renderer = renderer;
        m_stop = false;
        m_rendered = 0;
        m_startState = 0;
        m_startError.clear();
        m_thread = std::thread(&WasapiSink::threadMain, this);
        std::unique_lock<std::mutex> lock(m_startMutex);
        m_started.wait(lock, [this]() { return m_startState != 0; });
        if (m_startState < 0)
        {
            lock.unlock();
            m_thread.join();
            if (error) *error = m_startError;
            m_renderer = nullptr;
            return false;
        }
        m_open = true;
        return true;
    }

    void WasapiSink::close()
    {
        if (m_thread.joinable())
        {
            m_stop = true;
            m_thread.join();
        }
        m_open = false;
        m_renderer = nullptr;
    }

    void WasapiSink::threadMain()
    {
        const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        Endpoint endpoint;
        std::string error;
        const bool ok = endpoint.open(m_rate, m_channels, m_bufferMilliseconds, error);
        {
            std::lock_guard<std::mutex> lock(m_startMutex);
            if (ok)
            {
                m_latencyFrames = endpoint.bufferFrames + static_cast<uint32_t>(endpoint.latency * m_rate / 10000000);
                m_device = "default render endpoint, " + std::to_string(endpoint.bufferFrames) + " frames";
                m_startState = 1;
            }
            else
            {
                m_startError = error;
                m_startState = -1;
            }
        }
        m_started.notify_all();
        if (!ok)
        {
            endpoint.release();
            if (SUCCEEDED(co)) CoUninitialize();
            return;
        }
        // the first buffer, then the device runs
        BYTE *data = nullptr;
        if (SUCCEEDED(endpoint.render->GetBuffer(endpoint.bufferFrames, &data)))
        {
            m_renderer->render(reinterpret_cast<int16_t *>(data), endpoint.bufferFrames);
            endpoint.render->ReleaseBuffer(endpoint.bufferFrames, 0);
            m_rendered += endpoint.bufferFrames;
        }
        endpoint.client->Start();
        // when the device goes away (unplugged, default changed) the mixer keeps running on the clock -- the client's sounds still end and
        // call back -- and the endpoint is opened again every two seconds
        std::vector<int16_t> scratch;
        bool lost = false;
        std::chrono::steady_clock::time_point lostAt, clockStart;
        uint64_t clockFrames = 0;
        while (!m_stop)
        {
            if (!lost)
            {
                WaitForSingleObject(endpoint.event, 200);
                if (m_stop) break;
                UINT32 padding = 0;
                HRESULT hr = endpoint.client->GetCurrentPadding(&padding);
                if (SUCCEEDED(hr))
                {
                    const UINT32 frames = endpoint.bufferFrames - padding;
                    if (frames == 0) continue;
                    hr = endpoint.render->GetBuffer(frames, &data);
                    if (SUCCEEDED(hr))
                    {
                        m_renderer->render(reinterpret_cast<int16_t *>(data), frames);
                        hr = endpoint.render->ReleaseBuffer(frames, 0);
                        m_rendered += frames;
                    }
                }
                if (FAILED(hr))
                {
                    endpoint.release();
                    lost = true;
                    lostAt = clockStart = std::chrono::steady_clock::now();
                    clockFrames = 0;
                }
                continue;
            }
            // lost: render on the clock into a scratch buffer
            Sleep(10);
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - clockStart).count();
            const uint64_t due = static_cast<uint64_t>(seconds * m_rate);
            while (clockFrames + 220 <= due)
            {
                scratch.assign(220 * m_channels, 0);
                m_renderer->render(scratch.data(), 220);
                clockFrames += 220;
                m_rendered += 220;
            }
            if (std::chrono::steady_clock::now() - lostAt > std::chrono::seconds(2))
            {
                lostAt = std::chrono::steady_clock::now();
                std::string again;
                if (endpoint.open(m_rate, m_channels, m_bufferMilliseconds, again))
                {
                    endpoint.client->Start();
                    lost = false;
                }
                else
                    endpoint.release();
            }
        }
        endpoint.release();
        if (SUCCEEDED(co)) CoUninitialize();
    }
}
