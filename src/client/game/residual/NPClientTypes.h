// NPClientTypes.h -- the NaturalPoint TrackIR SDK types used by ClientHeadTracking (layout of external/3rd/library/trackIR/include/NPClient.h,
// #pragma pack(1), exports are __stdcall; verified against the accesses of ClientHeadTracking::install / getYawAndPitch in SwgClient_r.exe).
#ifndef SWG_CLIENT_GAME_RESIDUAL_NPCLIENTTYPES_H
#define SWG_CLIENT_GAME_RESIDUAL_NPCLIENTTYPES_H

#include <cstddef>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace NPClient
{
#pragma pack(push, 1)
    enum NPResult
    {
        NP_OK = 0,
        NP_ERR_DEVICE_NOT_PRESENT,
        NP_ERR_UNSUPPORTED_OS,
        NP_ERR_INVALID_ARG,
        NP_ERR_DLL_NOT_FOUND,
        NP_ERR_NO_DATA,
        NP_ERR_INTERNAL_DATA
    };

    enum
    {
        NPSTATUS_REMOTEACTIVE = 0,
        NPSTATUS_REMOTEDISABLED = 1,
        NPRoll = 1,
        NPPitch = 2,
        NPYaw = 4
    };

    struct SignatureData
    {
        char DllSignature[200];
        char AppSignature[200];
    };

    struct TrackIrData
    {
        unsigned short wNPStatus;          // +0x00
        unsigned short wPFrameSignature;   // +0x02
        unsigned long dwNPIOData;          // +0x04
        float fNPRoll;                     // +0x08
        float fNPPitch;                    // +0x0c
        float fNPYaw;                      // +0x10
        float fNPX, fNPY, fNPZ;
        float fNPRawX, fNPRawY, fNPRawZ;
        float fNPDeltaX, fNPDeltaY, fNPDeltaZ;
        float fNPSmoothX, fNPSmoothY, fNPSmoothZ;
    };
#pragma pack(pop)

    SWG_PORTABLE_LAYOUT(sizeof(SignatureData) == 400, "SIGNATUREDATA");
    SWG_PORTABLE_LAYOUT(offsetof(TrackIrData, wPFrameSignature) == 2, "TRACKIRDATA");
    SWG_PORTABLE_LAYOUT(offsetof(TrackIrData, fNPPitch) == 0x0c, "TRACKIRDATA");
    SWG_PORTABLE_LAYOUT(offsetof(TrackIrData, fNPYaw) == 0x10, "TRACKIRDATA");
    SWG_PORTABLE_LAYOUT(sizeof(TrackIrData) == 68, "TRACKIRDATA size");

    typedef int(__stdcall *PF_NP_GETSIGNATURE)(SignatureData *);
    typedef int(__stdcall *PF_NP_REGISTERWINDOWHANDLE)(void *);
    typedef int(__stdcall *PF_NP_REGISTERPROGRAMPROFILEID)(unsigned short);
    typedef int(__stdcall *PF_NP_QUERYVERSION)(unsigned short *);
    typedef int(__stdcall *PF_NP_REQUESTDATA)(unsigned short);
    typedef int(__stdcall *PF_NP_STOPCURSOR)();
    typedef int(__stdcall *PF_NP_STARTDATATRANSMISSION)();
    typedef int(__stdcall *PF_NP_GETDATA)(TrackIrData *);
}

#endif
