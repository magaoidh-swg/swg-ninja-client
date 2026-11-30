// MilesReplacement.h -- a MilesApi implementation without Mss32.dll: the Miles replacement back end (2D samples, streams and 3D samples).
#ifndef SWG_CLIENT_AUDIO_BACKEND_MILESREPLACEMENT_H
#define SWG_CLIENT_AUDIO_BACKEND_MILESREPLACEMENT_H

#include "Miles.h"

#include <cstdint>
#include <string>

namespace MilesBackend
{
    class AudioSink;
}

namespace MilesReplacement
{
    // the table (always valid; the back end initialises on first use)
    const MilesApi *api();

    // The sink the next AIL_open_digital_driver opens (owned by the caller, must outlive the driver); nullptr = the default, a WasapiSink the
    // back end owns.
    void setSink(MilesBackend::AudioSink *sink);
    MilesBackend::AudioSink *currentSink();

    struct Statistics
    {
        uint64_t renderCalls = 0;
        uint64_t framesMixed = 0;
        uint32_t voicesPlaying = 0;           // 2D samples + streams + 3D samples playing at the last render
        uint32_t samplesAllocated = 0;
        uint32_t streamsOpen = 0;
        uint32_t samples3dAllocated = 0;
        uint64_t streamBytesRead = 0;
        uint64_t streamCacheBytes = 0;        // the file bytes the open streams hold at the last render (a WAV stream keeps a window)
        uint64_t streamCacheBytesPeak = 0;    // the most they held at a render since the reset
        uint32_t eosCallbacks = 0;
        uint32_t streamCallbacks = 0;
        uint32_t eos3dCallbacks = 0;
    };
    Statistics statistics();

    // Tests: forget every driver, handle, preference and callback (as a fresh process).  Closes an open driver first.
    void resetForTesting();

    // the one-line name of this back end, which AudioBackEnd logs
    const char *description();
}

#endif
