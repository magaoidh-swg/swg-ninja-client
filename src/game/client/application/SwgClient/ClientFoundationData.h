// ClientFoundationData.h -- the slice of WinMain that fills SetupSharedFoundation::Data before SetupSharedFoundation::install.
#ifndef SWG_SWGCLIENT_CLIENTFOUNDATIONDATA_H
#define SWG_SWGCLIENT_CLIENTFOUNDATIONDATA_H

#include "SetupSharedFoundation.h"

#include <cstddef>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace ClientFoundationData
{
    const float kFrameRateLimit = 30.0f;

    // WinMain: the fields it sets after Data(D_game) (the window name, clock sleep, frame rate limit, demo mode); hInstance is the caller's
    inline void fillWinMainData(SetupSharedFoundation::Data &data)
    {
        data.windowName = "SwgClient";
        data.clockUsesSleep = true;
        data.frameRateLimit = kFrameRateLimit;
        data.demoMode = true;
    }
}

SWG_ORIGINAL_LAYOUT(offsetof(SetupSharedFoundation::Data, windowName) == 0x04, "WinMain writes ebp-0x9c = Data +0x04");
SWG_ORIGINAL_LAYOUT(offsetof(SetupSharedFoundation::Data, hInstance) == 0x10, "WinMain writes ebp-0x90 = Data +0x10");
SWG_ORIGINAL_LAYOUT(offsetof(SetupSharedFoundation::Data, clockUsesSleep) == 0x1d, "WinMain writes ebp-0x83 = Data +0x1d");
SWG_ORIGINAL_LAYOUT(offsetof(SetupSharedFoundation::Data, frameRateLimit) == 0x34, "WinMain writes ebp-0x6c = Data +0x34");
SWG_ORIGINAL_LAYOUT(offsetof(SetupSharedFoundation::Data, demoMode) == 0x38, "WinMain writes ebp-0x68 = Data +0x38");

#endif
