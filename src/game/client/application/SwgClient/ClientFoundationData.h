// ClientFoundationData.h -- the slice of WinMain that fills SetupSharedFoundation::Data before SetupSharedFoundation::install.
#ifndef SWG_SWGCLIENT_CLIENTFOUNDATIONDATA_H
#define SWG_SWGCLIENT_CLIENTFOUNDATIONDATA_H

#include "SetupSharedFoundation.h"

#include <cstddef>

namespace ClientFoundationData
{
    const float kFrameRateLimit = 30.0f;                       // bit pattern 0x41f00000

    // WinMain: the fields it sets after Data(D_game) (the window name, clock sleep, frame rate limit, demo mode); hInstance is the caller's
    inline void fillWinMainData(SetupSharedFoundation::Data &data)
    {
        data.windowName = "SwgClient";
        data.clockUsesSleep = true;
        data.frameRateLimit = kFrameRateLimit;
        data.demoMode = true;
    }
}

#if defined(_M_IX86) || defined(__i386__)
static_assert(offsetof(SetupSharedFoundation::Data, windowName) == 0x04, "WinMain writes ebp-0x9c = Data +0x04");
static_assert(offsetof(SetupSharedFoundation::Data, hInstance) == 0x10, "WinMain writes ebp-0x90 = Data +0x10");
static_assert(offsetof(SetupSharedFoundation::Data, clockUsesSleep) == 0x1d, "WinMain writes ebp-0x83 = Data +0x1d");
static_assert(offsetof(SetupSharedFoundation::Data, frameRateLimit) == 0x34, "WinMain writes ebp-0x6c = Data +0x34");
static_assert(offsetof(SetupSharedFoundation::Data, demoMode) == 0x38, "WinMain writes ebp-0x68 = Data +0x38");
#endif

#endif
