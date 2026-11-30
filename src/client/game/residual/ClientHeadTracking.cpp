// ClientHeadTracking.cpp -- see ClientHeadTracking.h.
#include "ClientHeadTracking.h"

#include "DebugFlags.h"
#include "ExitChain.h"
#include "InstallTimer.h"

#include <cstring>

namespace
{
    // the two signature literals of the SDK, copied by install to the stack
    const char s_dllSignature[] = "precise head tracking\n put your head into the game\n now go look around\n\n Copyright EyeControl Technologies";
    const char s_appSignature[] = "hardware camera\n software processing data\n track user movement\n\n Copyright EyeControl Technologies";
    const char s_npClientDllSuffix[] = "\\NPClient.dll";
    const unsigned short c_developerId = 6001;                       // 0x1771

    bool s_installed = false;
    bool s_supported = false;
    bool s_enabled = false;
    bool s_debugReport = false;
    void *s_npClientDll = nullptr;
    NPClient::PF_NP_GETDATA s_getData = nullptr;
    unsigned short s_lastFrameSignature = 0;
    ClientHeadTracking::Host *s_host = nullptr;
    bool s_flagsRegistered = false;
}

void ClientHeadTracking::setHost(Host *host) { s_host = host; }
ClientHeadTracking::Host *ClientHeadTracking::getHost() { return s_host; }

void ClientHeadTracking::install()
{
    InstallTimer const installTimer("ClientHeadTracking::install");

    s_installed = true;

    char libraryName[0x200];
    libraryName[0] = '\0';
    unsigned short npClientDllVersion = 0;

    if (s_host && s_host->getNpClientDirectory(libraryName, sizeof(libraryName)))
    {
        std::strcat(libraryName, s_npClientDllSuffix);
        s_npClientDll = s_host->loadLibrary(libraryName);
        if (s_npClientDll)
        {
            NPClient::PF_NP_GETSIGNATURE const getSignature =
                reinterpret_cast<NPClient::PF_NP_GETSIGNATURE>(s_host->getProcAddress(s_npClientDll, "NP_GetSignature"));

            NPClient::SignatureData verifySignature;
            std::memset(&verifySignature, 0, sizeof(verifySignature));
            std::strcpy(verifySignature.DllSignature, s_dllSignature);
            std::strcpy(verifySignature.AppSignature, s_appSignature);

            NPClient::SignatureData signature;
            std::memset(&signature, 0, sizeof(signature));

            // the retail binary calls the export without testing it; a DLL without it is treated as unsupported here
            if (getSignature && getSignature(&signature) == NPClient::NP_OK &&
                std::strcmp(verifySignature.DllSignature, signature.DllSignature) == 0 &&
                std::strcmp(verifySignature.AppSignature, signature.AppSignature) == 0)
            {
                NPClient::PF_NP_REGISTERWINDOWHANDLE const registerWindowHandle =
                    reinterpret_cast<NPClient::PF_NP_REGISTERWINDOWHANDLE>(s_host->getProcAddress(s_npClientDll, "NP_RegisterWindowHandle"));
                if (registerWindowHandle)
                    registerWindowHandle(s_host->getWindowHandle());

                NPClient::PF_NP_REGISTERPROGRAMPROFILEID const registerProfileId =
                    reinterpret_cast<NPClient::PF_NP_REGISTERPROGRAMPROFILEID>(s_host->getProcAddress(s_npClientDll, "NP_RegisterProgramProfileID"));
                if (registerProfileId)
                    registerProfileId(c_developerId);

                NPClient::PF_NP_QUERYVERSION const queryVersion =
                    reinterpret_cast<NPClient::PF_NP_QUERYVERSION>(s_host->getProcAddress(s_npClientDll, "NP_QueryVersion"));
                if (queryVersion)
                    queryVersion(&npClientDllVersion);

                NPClient::PF_NP_REQUESTDATA const requestData =
                    reinterpret_cast<NPClient::PF_NP_REQUESTDATA>(s_host->getProcAddress(s_npClientDll, "NP_RequestData"));
                if (requestData)
                    requestData(NPClient::NPYaw | NPClient::NPPitch);

                NPClient::PF_NP_STOPCURSOR const stopCursor =
                    reinterpret_cast<NPClient::PF_NP_STOPCURSOR>(s_host->getProcAddress(s_npClientDll, "NP_StopCursor"));
                if (stopCursor)
                    stopCursor();

                NPClient::PF_NP_STARTDATATRANSMISSION const startDataTransmission =
                    reinterpret_cast<NPClient::PF_NP_STARTDATATRANSMISSION>(s_host->getProcAddress(s_npClientDll, "NP_StartDataTransmission"));
                if (startDataTransmission)
                    startDataTransmission();

                s_getData = reinterpret_cast<NPClient::PF_NP_GETDATA>(s_host->getProcAddress(s_npClientDll, "NP_GetData"));
                s_supported = s_getData != nullptr;
            }
        }
    }

    if (s_supported)
    {
        DebugFlags::registerFlag(s_enabled, "ClientHeadTracking", "enable");
        DebugFlags::registerFlag(s_debugReport, "ClientHeadTracking", "debugReport");
        s_flagsRegistered = true;
    }

    ExitChain::add(ClientHeadTracking::remove, "ClientHeadTrackingNamespace::remove", 0, false);
}

void ClientHeadTracking::remove()
{
    s_installed = false;
    if (s_npClientDll)
    {
        if (s_host)
            s_host->freeLibrary(s_npClientDll);
        s_npClientDll = nullptr;
    }
}

bool ClientHeadTracking::isSupported()
{
    return s_supported;
}

bool ClientHeadTracking::getEnabled()
{
    return s_supported && s_enabled;
}

void ClientHeadTracking::setEnabled(bool const enabled)
{
    s_enabled = s_supported && enabled;
}

void ClientHeadTracking::getYawAndPitch(float &yaw, float &pitch)
{
    if (getEnabled() && s_getData)
    {
        NPClient::TrackIrData trackIrData;
        std::memset(&trackIrData, 0, sizeof(trackIrData));
        int const result = s_getData(&trackIrData);
        if (result == NPClient::NP_OK && trackIrData.wNPStatus == NPClient::NPSTATUS_REMOTEACTIVE && s_lastFrameSignature != trackIrData.wPFrameSignature)
        {
            // yaw = fNPYaw * -6.1035156e-05f; fcom -1 / test ah, 5 / jp: only v < -1 takes -1 (an unordered v goes on to the second compare)
            // fcom 1 / test ah, 0x41 / jne: only v > 1 takes 1.  A NaN passes through unchanged (it is not clamped to -1).
            float v = trackIrData.fNPYaw * -6.1035156e-05f;
            if (v < -1.0f)
                v = -1.0f;
            else if (1.0f < v)
                v = 1.0f;
            yaw = v;

            float p = trackIrData.fNPPitch * 6.1035156e-05f;
            if (p < -1.0f)
                p = -1.0f;
            else if (1.0f < p)
                p = 1.0f;
            pitch = p;

            s_lastFrameSignature = trackIrData.wPFrameSignature;
            return;
        }
    }

    yaw = 0.0f;
    pitch = 0.0f;
}

bool ClientHeadTracking::isInstalled() { return s_installed; }
bool ClientHeadTracking::isModuleLoaded() { return s_npClientDll != nullptr; }

void ClientHeadTracking::resetForTest()
{
    if (s_flagsRegistered)
    {
        DebugFlags::unregisterFlag(s_enabled);
        DebugFlags::unregisterFlag(s_debugReport);
        s_flagsRegistered = false;
    }
    s_installed = false;
    s_supported = false;
    s_enabled = false;
    s_debugReport = false;
    s_npClientDll = nullptr;
    s_getData = nullptr;
    s_lastFrameSignature = 0;
    s_host = nullptr;
}
