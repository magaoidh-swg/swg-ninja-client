// MilesCapture.cpp -- see MilesCapture.h.
#include "MilesCapture.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>

#include <io.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>

namespace
{
    typedef std::chrono::steady_clock Clock;

    struct Pending
    {
        WAVEHDR *header;
        uint64_t endFrame;           // device position just after the fragment's last frame
    };

    // ---- device state, guarded by s_mutex -------------------------------------------------------------------------------
    std::mutex            s_mutex;
    bool                  s_open = false;
    MilesCapture::Format  s_format = { 0, 0, 0 };
    uint32_t              s_blockAlign = 0;
    DWORD                 s_callbackType = 0;
    DWORD_PTR             s_callback = 0;
    DWORD_PTR             s_instance = 0;
    std::deque<Pending>   s_queue;
    // the device model: like a sound card driver, a written fragment is DONE as soon as its data is in the device's own buffer
    // (cms_deviceFrames), and the device plays that buffer at the sample rate.  Miles' open probe (0x2112e8d8..0x2112ea8f) writes a
    // 4 byte fragment and requires WHDR_DONE before its millisecond clock ticks (else "Broken waveOut driver - 'buffer done' flag never
    // set."), then measures the completion time of a second one (clamped to 20..75 ms).
    uint64_t              cms_deviceFrames = 256;
    std::vector<const WAVEHDR *> s_headers;        // distinct fragments seen
    std::vector<std::string> s_events;
    Clock::time_point     s_openTime;
    uint64_t              s_writtenFrames = 0;     // frames written since the device opened (or was reset)
    uint64_t              s_playedFrames = 0;      // frames the device has played
    Clock::time_point     s_playClock;             // when s_playedFrames was last advanced
    // Miles stops writing (and resets the device) a moment after its last voice ended, and starts again with the next voice.  The
    // speakers are silent meanwhile: that silence is added to the capture when the output resumes, so the capture's timeline is
    // the wall clock's.
    bool                  s_dry = false;
    Clock::time_point     s_dryTime;               // when the device ran out of data
    bool                  s_fillIdle = true;
    // elastic: the device never plays the last frames of the last fragment it holds, so it waits for a late mixer instead of
    // running dry (a real card would play silence and Miles would restart the device: a glitch that is a property of the load on
    // the machine, not of Miles)
    bool                  s_elastic = true;

    void eventLocked(const char *what)
    {
        if (s_events.size() >= 1000)
            return;
        char line[160];
        std::snprintf(line, sizeof(line), "%.1f %s written=%llu played=%llu queued=%u", std::chrono::duration<double, std::milli>(Clock::now() - s_openTime).count(),
                      what, static_cast<unsigned long long>(s_writtenFrames), static_cast<unsigned long long>(s_playedFrames), static_cast<unsigned>(s_queue.size()));
        s_events.push_back(line);
    }
    bool                  s_realTime = true;
    bool                  s_keepInMemory = true;
    MilesCapture::Statistics s_stats = {};
    std::vector<uint8_t>  s_pcm;
    std::vector<WAVEHDR *> s_notify;               // fragments done in waveOutWrite whose WOM_DONE the device thread still sends
    HANDLE                s_thread = nullptr;
    HANDLE                s_wake = nullptr;
    bool                  s_stop = false;
    int                   s_deviceToken = 0;      // the HWAVEOUT handed out is &s_deviceToken

    // WAV file
    FILE                 *s_file = nullptr;
    std::string           s_filePath;
    bool                  s_fileHeaderWritten = false;
    uint64_t              s_fileDataBytes = 0;
    uint32_t              s_fileWritesSinceHeader = 0;
    bool                  s_atExitRegistered = false;

    // IAT patching
    struct Import
    {
        const char *name;
        void       *replacement;
        void      **slot;
        void       *original;
    };
    bool    s_installed = false;

    // wrap()
    MilesApi        s_wrapped;
    const MilesApi *s_wrappedInner = nullptr;

    HWAVEOUT deviceHandle() { return reinterpret_cast<HWAVEOUT>(&s_deviceToken); }
    bool isDevice(HWAVEOUT h) { return h == deviceHandle(); }

    void putLe32(uint8_t *p, uint32_t v)
    {
        p[0] = static_cast<uint8_t>(v);
        p[1] = static_cast<uint8_t>(v >> 8);
        p[2] = static_cast<uint8_t>(v >> 16);
        p[3] = static_cast<uint8_t>(v >> 24);
    }
    void putLe16(uint8_t *p, uint16_t v)
    {
        p[0] = static_cast<uint8_t>(v);
        p[1] = static_cast<uint8_t>(v >> 8);
    }

    // 44 byte canonical PCM header for `dataBytes` of the current format (caller holds s_mutex)
    void writeWavHeaderLocked()
    {
        if (s_file == nullptr || s_format.rate == 0)
            return;
        uint8_t h[44];
        std::memcpy(h, "RIFF", 4);
        const uint64_t data = s_fileDataBytes > 0xffffffd0ull ? 0xffffffd0ull : s_fileDataBytes;
        putLe32(h + 4, static_cast<uint32_t>(36 + data));
        std::memcpy(h + 8, "WAVEfmt ", 8);
        putLe32(h + 16, 16);
        putLe16(h + 20, 1);
        putLe16(h + 22, s_format.channels);
        putLe32(h + 24, s_format.rate);
        putLe32(h + 28, s_format.rate * s_blockAlign);
        putLe16(h + 32, static_cast<uint16_t>(s_blockAlign));
        putLe16(h + 34, s_format.bits);
        std::memcpy(h + 36, "data", 4);
        putLe32(h + 40, static_cast<uint32_t>(data));
        const long end = std::ftell(s_file);
        std::fseek(s_file, 0, SEEK_SET);
        std::fwrite(h, 1, sizeof(h), s_file);
        if (end > 44)
            std::fseek(s_file, end, SEEK_SET);
        s_fileHeaderWritten = true;
        s_fileWritesSinceHeader = 0;
    }

    void closeFileLocked()
    {
        if (s_file == nullptr)
            return;
        writeWavHeaderLocked();
        std::fflush(s_file);
        _chsize_s(_fileno(s_file), static_cast<long long>(44 + s_fileDataBytes));     // frames dropped by a reset at the end
        std::fclose(s_file);
        s_file = nullptr;
    }

    void atExitClose()
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        closeFileLocked();
    }

    void markDone(WAVEHDR *header)
    {
        volatile LONG *flags = reinterpret_cast<volatile LONG *>(&header->dwFlags);
        LONG old = *flags;
        for (;;)
        {
            const LONG next = static_cast<LONG>((static_cast<DWORD>(old) & ~static_cast<DWORD>(WHDR_INQUEUE)) | WHDR_DONE);
            const LONG seen = InterlockedCompareExchange(flags, next, old);
            if (seen == old)
                break;
            old = seen;
        }
    }

    void notify(UINT message, WAVEHDR *header, DWORD type, DWORD_PTR callback, DWORD_PTR instance)
    {
        switch (type & CALLBACK_TYPEMASK)
        {
        case CALLBACK_FUNCTION:
            if (callback)
                reinterpret_cast<LPWAVECALLBACK>(callback)(reinterpret_cast<HDRVR>(deviceHandle()), message, instance, reinterpret_cast<DWORD_PTR>(header), 0);
            break;
        case CALLBACK_EVENT:
            if (callback)
                SetEvent(reinterpret_cast<HANDLE>(callback));
            break;
        case CALLBACK_THREAD:
            PostThreadMessageA(static_cast<DWORD>(callback), message == WOM_DONE ? MM_WOM_DONE : (message == WOM_OPEN ? MM_WOM_OPEN : MM_WOM_CLOSE),
                               reinterpret_cast<WPARAM>(deviceHandle()), reinterpret_cast<LPARAM>(header));
            break;
        case CALLBACK_WINDOW:
            PostMessageA(reinterpret_cast<HWND>(callback), message == WOM_DONE ? MM_WOM_DONE : (message == WOM_OPEN ? MM_WOM_OPEN : MM_WOM_CLOSE),
                         reinterpret_cast<WPARAM>(deviceHandle()), reinterpret_cast<LPARAM>(header));
            break;
        default:
            break;
        }
    }

    // advance the play position to `now` (caller holds s_mutex); the device never plays past the data it was given, a starved
    // device restarts its clock when data arrives
    void advancePlayLocked(Clock::time_point now)
    {
        if (s_format.rate == 0 || now <= s_playClock)
            return;
        const uint64_t ns = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now - s_playClock).count());
        uint64_t frames = ns * s_format.rate / 1000000000ull;
        if (frames == 0)
            return;
        if (s_elastic && !s_queue.empty())
        {
            // hold the last cms_deviceFrames + 1 frames of the data: the last fragment stays queued until the next one arrives
            const uint64_t limit = s_writtenFrames > cms_deviceFrames + 1 ? s_writtenFrames - cms_deviceFrames - 1 : 0;
            if (s_playedFrames >= limit)
            {
                s_playClock = now;
                return;
            }
            if (s_playedFrames + frames > limit)
            {
                s_playedFrames = limit;
                s_playClock = now;
                return;
            }
        }
        if (s_playedFrames + frames >= s_writtenFrames)
        {
            if (!s_dry)
            {
                s_dry = true;
                s_dryTime = s_playClock + std::chrono::duration_cast<Clock::duration>(
                    std::chrono::nanoseconds(static_cast<long long>((s_writtenFrames - s_playedFrames) * 1000000000ull / s_format.rate)));
            }
            s_playedFrames = s_writtenFrames;
            s_playClock = now;
            return;
        }
        s_playedFrames += frames;
        s_playClock += std::chrono::duration_cast<Clock::duration>(std::chrono::nanoseconds(static_cast<long long>(frames * 1000000000ull / s_format.rate)));
    }

    // a fragment is done when the device buffer has room for its last frame (caller holds s_mutex)
    bool fitsLocked(uint64_t endFrame) { return !s_realTime || endFrame <= s_playedFrames + cms_deviceFrames; }

    // the "sound card": completes queued fragments as the device plays (by the real time clock)
    DWORD WINAPI deviceThread(LPVOID)
    {
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
        if (timer == nullptr)
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        std::vector<WAVEHDR *> done;
        for (;;)
        {
            DWORD type = 0;
            DWORD_PTR callback = 0;
            DWORD_PTR instance = 0;
            bool waitForever = true;
            Clock::time_point nextDue;
            {
                std::lock_guard<std::mutex> lock(s_mutex);
                if (s_stop)
                    break;
                const Clock::time_point now = Clock::now();
                advancePlayLocked(now);
                done.swap(s_notify);
                while (!s_queue.empty() && fitsLocked(s_queue.front().endFrame))
                {
                    markDone(s_queue.front().header);
                    done.push_back(s_queue.front().header);
                    s_queue.pop_front();
                }
                const uint64_t elasticLimit = s_writtenFrames > cms_deviceFrames + 1 ? s_writtenFrames - cms_deviceFrames - 1 : 0;
                if (!s_queue.empty() && !(s_elastic && s_queue.front().endFrame - cms_deviceFrames > elasticLimit))
                {
                    // (elastic: a fragment the held-back frames keep queued waits for the next write, which wakes this thread)
                    waitForever = false;
                    const uint64_t missing = s_queue.front().endFrame - cms_deviceFrames - s_playedFrames;
                    nextDue = s_playClock + std::chrono::duration_cast<Clock::duration>(
                        std::chrono::nanoseconds(static_cast<long long>(missing * 1000000000ull / (s_format.rate ? s_format.rate : 1))));
                }
                type = s_callbackType;
                callback = s_callback;
                instance = s_instance;
            }
            for (size_t i = 0; i < done.size(); ++i)
                notify(WOM_DONE, done[i], type, callback, instance);
            done.clear();
            if (waitForever)
            {
                WaitForSingleObject(s_wake, INFINITE);
                continue;
            }
            const Clock::duration left = nextDue - Clock::now();
            const long long hundredNs = std::chrono::duration_cast<std::chrono::nanoseconds>(left).count() / 100;
            if (hundredNs <= 0)
                continue;
            if (timer != nullptr)
            {
                LARGE_INTEGER due;
                due.QuadPart = -hundredNs;
                SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
                HANDLE handles[2] = { s_wake, timer };
                WaitForMultipleObjects(2, handles, FALSE, INFINITE);
            }
            else
            {
                WaitForSingleObject(s_wake, static_cast<DWORD>(hundredNs / 10000 + 1));
            }
        }
        if (timer != nullptr)
            CloseHandle(timer);
        return 0;
    }

    // ---- the virtual waveOut functions (the signatures of WINMM's) ---------------------------------------------------------
    MMRESULT WINAPI v_waveOutGetDevCapsA(UINT_PTR, LPWAVEOUTCAPSA caps, UINT size)
    {
        if (caps == nullptr || size < sizeof(WAVEOUTCAPSA))
            return MMSYSERR_INVALPARAM;
        std::memset(caps, 0, size);
        caps->wMid = 1;
        caps->wPid = 1;
        caps->vDriverVersion = 0x0100;
        std::strncpy(caps->szPname, "SWG Miles capture", sizeof(caps->szPname) - 1);
        caps->dwFormats = 0x000fffff;              // every WAVE_FORMAT_* rate / bits / channels combination
        caps->wChannels = 2;
        caps->dwSupport = WAVECAPS_VOLUME | WAVECAPS_LRVOLUME;
        return MMSYSERR_NOERROR;
    }

    MMRESULT WINAPI v_waveOutGetID(HWAVEOUT h, LPUINT id)
    {
        if (!isDevice(h) || id == nullptr)
            return MMSYSERR_INVALHANDLE;
        *id = 0;
        return MMSYSERR_NOERROR;
    }

    MMRESULT WINAPI v_waveOutOpen(LPHWAVEOUT handle, UINT, LPCWAVEFORMATEX format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags)
    {
        if (format == nullptr || format->wFormatTag != WAVE_FORMAT_PCM || format->nChannels == 0 || format->nSamplesPerSec == 0
            || (format->wBitsPerSample != 8 && format->wBitsPerSample != 16))
            return WAVERR_BADFORMAT;
        std::unique_lock<std::mutex> lock(s_mutex);
        if (flags & WAVE_FORMAT_QUERY)
        {
            ++s_stats.queries;
            return MMSYSERR_NOERROR;
        }
        if (s_open)
            return MMSYSERR_ALLOCATED;
        if (handle == nullptr)
            return MMSYSERR_INVALPARAM;
        s_format.rate = format->nSamplesPerSec;
        s_format.bits = format->wBitsPerSample;
        s_format.channels = format->nChannels;
        s_blockAlign = static_cast<uint32_t>(format->nChannels) * (format->wBitsPerSample / 8u);
        s_callbackType = flags & CALLBACK_TYPEMASK;
        s_callback = callback;
        s_instance = instance;
        s_queue.clear();
        s_notify.clear();
        s_headers.clear();
        s_events.clear();
        s_openTime = Clock::now();
        s_writtenFrames = 0;
        s_playedFrames = 0;
        s_playClock = Clock::now();
        s_dry = false;
        s_open = true;
        s_stop = false;
        ++s_stats.opens;
        s_stats.openFlags = flags;
        if (s_file != nullptr && !s_fileHeaderWritten)
            writeWavHeaderLocked();
        if (s_wake == nullptr)
            s_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        s_thread = CreateThread(nullptr, 0, &deviceThread, nullptr, 0, nullptr);
        if (s_thread != nullptr)
            SetThreadPriority(s_thread, THREAD_PRIORITY_TIME_CRITICAL);
        *handle = deviceHandle();
        const DWORD type = s_callbackType;
        lock.unlock();
        notify(WOM_OPEN, nullptr, type, callback, instance);
        return MMSYSERR_NOERROR;
    }

    MMRESULT WINAPI v_waveOutPrepareHeader(HWAVEOUT h, LPWAVEHDR header, UINT size)
    {
        if (!isDevice(h))
            return MMSYSERR_INVALHANDLE;
        if (header == nullptr || size < sizeof(WAVEHDR))
            return MMSYSERR_INVALPARAM;
        header->dwFlags |= WHDR_PREPARED;
        return MMSYSERR_NOERROR;
    }

    MMRESULT WINAPI v_waveOutUnprepareHeader(HWAVEOUT h, LPWAVEHDR header, UINT size)
    {
        if (!isDevice(h))
            return MMSYSERR_INVALHANDLE;
        if (header == nullptr || size < sizeof(WAVEHDR))
            return MMSYSERR_INVALPARAM;
        if (header->dwFlags & WHDR_INQUEUE)
            return WAVERR_STILLPLAYING;
        header->dwFlags &= ~static_cast<DWORD>(WHDR_PREPARED);
        return MMSYSERR_NOERROR;
    }

    MMRESULT WINAPI v_waveOutWrite(HWAVEOUT h, LPWAVEHDR header, UINT size)
    {
        if (!isDevice(h))
            return MMSYSERR_INVALHANDLE;
        if (header == nullptr || size < sizeof(WAVEHDR))
            return MMSYSERR_INVALPARAM;
        if ((header->dwFlags & WHDR_PREPARED) == 0)
            return WAVERR_UNPREPARED;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            header->dwFlags = (header->dwFlags & ~static_cast<DWORD>(WHDR_DONE)) | WHDR_INQUEUE;
            const uint8_t *bytes = reinterpret_cast<const uint8_t *>(header->lpData);
            const uint32_t length = header->dwBufferLength;
            ++s_stats.buffersWritten;
            s_stats.fragmentBytes = length;
            s_stats.bytesWritten += length;
            const Clock::time_point now = Clock::now();
            advancePlayLocked(now);
            if (s_playedFrames == s_writtenFrames)
            {
                if (s_stats.buffersWritten > 8)
                {
                    ++s_stats.underruns;                 // the device had played everything (the first fragments of an open excluded)
                    eventLocked("underrun");
                    if (s_fillIdle && s_dry && s_blockAlign != 0 && now > s_dryTime)
                    {
                        const uint64_t ns = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now - s_dryTime).count());
                        const uint64_t idle = ns * s_format.rate / 1000000000ull;
                        const std::vector<uint8_t> silence(static_cast<size_t>(idle * s_blockAlign), 0);
                        if (s_keepInMemory)
                            s_pcm.insert(s_pcm.end(), silence.begin(), silence.end());
                        if (s_file != nullptr && !silence.empty())
                        {
                            std::fwrite(silence.data(), 1, silence.size(), s_file);
                            s_fileDataBytes += silence.size();
                        }
                        s_stats.idleFrames += idle;
                        s_writtenFrames += idle;
                        s_playedFrames += idle;
                    }
                }
                s_playClock = now;
            }
            s_dry = false;
            // the fragment follows the silence of an idle period
            if (bytes != nullptr && length != 0)
            {
                if (s_keepInMemory)
                    s_pcm.insert(s_pcm.end(), bytes, bytes + length);
                if (s_file != nullptr)
                {
                    std::fwrite(bytes, 1, length, s_file);
                    s_fileDataBytes += length;
                    if (++s_fileWritesSinceHeader >= 64)
                    {
                        writeWavHeaderLocked();
                        std::fflush(s_file);
                    }
                }
            }
            s_writtenFrames += s_blockAlign ? length / s_blockAlign : 0;
            Pending pending;
            pending.header = header;
            pending.endFrame = s_writtenFrames;
            if (std::find(s_headers.begin(), s_headers.end(), header) == s_headers.end())
            {
                s_headers.push_back(header);
                s_stats.headers = static_cast<uint32_t>(s_headers.size());
            }
            if (s_queue.empty() && fitsLocked(pending.endFrame))
            {
                markDone(header);                         // the data went straight into the device buffer
                s_notify.push_back(header);
            }
            else
            {
                s_queue.push_back(pending);
                if (s_queue.size() > s_stats.maxQueued)
                    s_stats.maxQueued = static_cast<uint32_t>(s_queue.size());
            }
        }
        SetEvent(s_wake);
        return MMSYSERR_NOERROR;
    }

    MMRESULT WINAPI v_waveOutReset(HWAVEOUT h)
    {
        if (!isDevice(h))
            return MMSYSERR_INVALHANDLE;
        std::vector<WAVEHDR *> done;
        DWORD type;
        DWORD_PTR callback;
        DWORD_PTR instance;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            for (size_t i = 0; i < s_queue.size(); ++i)
                done.push_back(s_queue[i].header);
            s_queue.clear();
            for (size_t i = 0; i < done.size(); ++i)
                markDone(done[i]);
            // a sound card never plays what was still in it: those frames leave the capture (and the file) as well
            advancePlayLocked(Clock::now());
            eventLocked("reset");
            const uint64_t droppedBytes = (s_writtenFrames - s_playedFrames) * s_blockAlign;
            const uint64_t memoryDrop = droppedBytes < s_pcm.size() ? droppedBytes : s_pcm.size();
            if (s_keepInMemory)
                s_pcm.resize(static_cast<size_t>(s_pcm.size() - memoryDrop));
            if (s_file != nullptr)
            {
                const uint64_t fileDrop = droppedBytes < s_fileDataBytes ? droppedBytes : s_fileDataBytes;
                s_fileDataBytes -= fileDrop;
                std::fseek(s_file, static_cast<long>(44 + s_fileDataBytes), SEEK_SET);
            }
            s_stats.bytesDropped += droppedBytes;
            s_writtenFrames = s_playedFrames;
            s_playClock = Clock::now();
            s_dry = true;                                 // silent from here until the next fragment
            s_dryTime = s_playClock;
            ++s_stats.resets;
            type = s_callbackType;
            callback = s_callback;
            instance = s_instance;
        }
        for (size_t i = 0; i < done.size(); ++i)
            notify(WOM_DONE, done[i], type, callback, instance);
        return MMSYSERR_NOERROR;
    }

    MMRESULT WINAPI v_waveOutClose(HWAVEOUT h)
    {
        if (!isDevice(h))
            return MMSYSERR_INVALHANDLE;
        HANDLE thread;
        DWORD type;
        DWORD_PTR callback;
        DWORD_PTR instance;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            if (!s_queue.empty())
                return WAVERR_STILLPLAYING;
            s_stop = true;
            thread = s_thread;
            s_thread = nullptr;
            type = s_callbackType;
            callback = s_callback;
            instance = s_instance;
        }
        SetEvent(s_wake);
        if (thread != nullptr)
        {
            WaitForSingleObject(thread, 5000);
            CloseHandle(thread);
        }
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_open = false;
            if (s_file != nullptr)
            {
                writeWavHeaderLocked();
                std::fflush(s_file);
            }
        }
        notify(WOM_CLOSE, nullptr, type, callback, instance);
        return MMSYSERR_NOERROR;
    }

    Import s_imports[] =
    {
        { "waveOutClose",           reinterpret_cast<void *>(&v_waveOutClose),           nullptr, nullptr },
        { "waveOutWrite",           reinterpret_cast<void *>(&v_waveOutWrite),           nullptr, nullptr },
        { "waveOutReset",           reinterpret_cast<void *>(&v_waveOutReset),           nullptr, nullptr },
        { "waveOutGetDevCapsA",     reinterpret_cast<void *>(&v_waveOutGetDevCapsA),     nullptr, nullptr },
        { "waveOutUnprepareHeader", reinterpret_cast<void *>(&v_waveOutUnprepareHeader), nullptr, nullptr },
        { "waveOutOpen",            reinterpret_cast<void *>(&v_waveOutOpen),            nullptr, nullptr },
        { "waveOutGetID",           reinterpret_cast<void *>(&v_waveOutGetID),           nullptr, nullptr },
        { "waveOutPrepareHeader",   reinterpret_cast<void *>(&v_waveOutPrepareHeader),   nullptr, nullptr },
    };
    const size_t cms_importCount = sizeof(s_imports) / sizeof(s_imports[0]);

    bool writeSlot(void **slot, void *value)
    {
        DWORD old = 0;
        if (!VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old))
            return false;
        *slot = value;
        DWORD ignored = 0;
        VirtualProtect(slot, sizeof(void *), old, &ignored);
        FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void *));
        return true;
    }

    // find the IAT slots of WINMM's waveOut functions in `module`
    bool findSlots(HMODULE module, std::string *error)
    {
        uint8_t *base = reinterpret_cast<uint8_t *>(module);
        const IMAGE_DOS_HEADER *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE)
        {
            if (error) *error = "not a PE image";
            return false;
        }
        const IMAGE_NT_HEADERS *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE)
        {
            if (error) *error = "not a PE image";
            return false;
        }
        const IMAGE_DATA_DIRECTORY &directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (directory.VirtualAddress == 0)
        {
            if (error) *error = "the module has no import table";
            return false;
        }
        for (size_t i = 0; i < cms_importCount; ++i)
            s_imports[i].slot = nullptr;
        for (const IMAGE_IMPORT_DESCRIPTOR *d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(base + directory.VirtualAddress); d->Name != 0; ++d)
        {
            const char *dll = reinterpret_cast<const char *>(base + d->Name);
            if (_stricmp(dll, "WINMM.dll") != 0 || d->OriginalFirstThunk == 0)
                continue;
            const IMAGE_THUNK_DATA *names = reinterpret_cast<const IMAGE_THUNK_DATA *>(base + d->OriginalFirstThunk);
            IMAGE_THUNK_DATA *iat = reinterpret_cast<IMAGE_THUNK_DATA *>(base + d->FirstThunk);
            for (; names->u1.AddressOfData != 0; ++names, ++iat)
            {
                if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
                    continue;
                const IMAGE_IMPORT_BY_NAME *byName = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData);
                for (size_t i = 0; i < cms_importCount; ++i)
                    if (std::strcmp(reinterpret_cast<const char *>(byName->Name), s_imports[i].name) == 0)
                        s_imports[i].slot = reinterpret_cast<void **>(&iat->u1.Function);
            }
        }
        for (size_t i = 0; i < cms_importCount; ++i)
        {
            if (s_imports[i].slot == nullptr)
            {
                if (error) *error = std::string("the module does not import WINMM!") + s_imports[i].name;
                return false;
            }
        }
        return true;
    }

    HDIGDRIVER MILESCALL c_open_digital_driver(uint32_t rate, int32_t bits, int32_t channels, uint32_t flags)
    {
        s_wrappedInner->AIL_set_preference(MilesCapture::WAVEOUT_PREFERENCE, 1);
        return s_wrappedInner->AIL_open_digital_driver(rate, bits, channels, flags | 1u);
    }
}

const char *MilesCapture::environmentVariable() { return "SWG_MILES_CAPTURE"; }

bool MilesCapture::install(void *milesModule, std::string *error)
{
    if (s_installed)
        return true;
    (void)milesModule;
    if (error) *error = "the Miles capture needs the 32 bit Mss32.dll (x86 build)";
    return false;
}

void MilesCapture::uninstall()
{
    if (!s_installed)
        return;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_open)
            return;                       // Miles still owns the device: leave the virtual one in place
        closeFileLocked();
    }
    for (size_t i = 0; i < cms_importCount; ++i)
        if (s_imports[i].slot != nullptr)
            writeSlot(s_imports[i].slot, s_imports[i].original);
    s_installed = false;
}

bool MilesCapture::isInstalled() { return s_installed; }

const MilesApi *MilesCapture::wrap(const MilesApi *inner)
{
    if (inner == nullptr)
        return nullptr;
    s_wrappedInner = inner;
    s_wrapped = *inner;
    s_wrapped.AIL_open_digital_driver = &c_open_digital_driver;
    return &s_wrapped;
}

bool MilesCapture::openFile(const char *path)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    closeFileLocked();
    if (path == nullptr || *path == '\0')
        return true;
    std::string name;
    for (const char *p = path; *p != '\0'; ++p)
    {
        if (p[0] == '%' && p[1] == 'p')
        {
            char pid[16];
            std::snprintf(pid, sizeof(pid), "%lu", static_cast<unsigned long>(GetCurrentProcessId()));
            name += pid;
            ++p;
        }
        else
            name += *p;
    }
    s_file = std::fopen(name.c_str(), "wb");
    if (s_file == nullptr)
        return false;
    s_filePath = name;
    s_fileDataBytes = 0;
    s_fileHeaderWritten = false;
    const uint8_t zero[44] = {};
    std::fwrite(zero, 1, sizeof(zero), s_file);         // the header is written when the format is known
    if (s_open)
        writeWavHeaderLocked();
    if (!s_atExitRegistered)
    {
        s_atExitRegistered = true;
        std::atexit(&atExitClose);
    }
    return true;
}

void MilesCapture::closeFile()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    closeFileLocked();
}

void MilesCapture::setElastic(bool elastic)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_elastic = elastic;
}

void MilesCapture::setFillIdle(bool fill)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_fillIdle = fill;
}

void MilesCapture::setDeviceFrames(uint32_t frames)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    cms_deviceFrames = frames ? frames : 1;
}

void MilesCapture::setMemoryCapture(bool keep)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_keepInMemory = keep;
}

void MilesCapture::setRealTime(bool realTime)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_realTime = realTime;
}

bool MilesCapture::isDeviceOpen()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_open;
}

MilesCapture::Format MilesCapture::format()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_format;
}

MilesCapture::Statistics MilesCapture::statistics()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_stats;
}

std::vector<std::string> MilesCapture::events()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_events;
}

double MilesCapture::deviceMilliseconds()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return std::chrono::duration<double, std::milli>(Clock::now() - s_openTime).count();
}

uint64_t MilesCapture::frameCount()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_blockAlign ? s_pcm.size() / s_blockAlign : 0;
}

std::vector<int16_t> MilesCapture::frames16(uint64_t firstFrame, uint64_t count)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    std::vector<int16_t> out;
    if (s_format.bits != 16 || s_blockAlign == 0)
        return out;
    const uint64_t total = s_pcm.size() / s_blockAlign;
    if (firstFrame >= total)
        return out;
    if (count > total - firstFrame)
        count = total - firstFrame;
    out.resize(static_cast<size_t>(count * s_format.channels));
    std::memcpy(out.data(), s_pcm.data() + firstFrame * s_blockAlign, static_cast<size_t>(count * s_blockAlign));
    return out;
}

void MilesCapture::clear()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_pcm.clear();
}
