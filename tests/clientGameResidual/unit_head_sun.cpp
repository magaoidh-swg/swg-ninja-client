// unit_head_sun.cpp -- ClientHeadTracking and SunTrackingObject known-answer tests.
#include "ResidualTest.h"

#include "AlterResult.h"
#include "ClientHeadTracking.h"
#include "DebugFlags.h"
#include "Object.h"
#include "SunTrackingObject.h"
#include "Transform.h"
#include "Vector.h"

#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    // ---- a fake NPClient.dll (the functions are __stdcall like the SDK's) ----------------------------------------------------------------------
    struct FakeNp
    {
        int signatureResult;
        const char *dllSignature;
        const char *appSignature;
        void *registeredWindow;
        int registerWindowCalls;
        int profileId;
        int queryVersionCalls;
        int requestedData;
        int stopCursorCalls;
        int startTransmissionCalls;
        int getDataResult;
        NPClient::TrackIrData data;
        FakeNp() { reset(); }
        void reset()
        {
            signatureResult = NPClient::NP_OK;
            dllSignature = "precise head tracking\n put your head into the game\n now go look around\n\n Copyright EyeControl Technologies";
            appSignature = "hardware camera\n software processing data\n track user movement\n\n Copyright EyeControl Technologies";
            registeredWindow = nullptr;
            registerWindowCalls = profileId = queryVersionCalls = requestedData = stopCursorCalls = startTransmissionCalls = 0;
            getDataResult = NPClient::NP_OK;
            std::memset(&data, 0, sizeof(data));
        }
    } g_np;

    int __stdcall npGetSignature(NPClient::SignatureData *s)
    {
        std::memset(s, 0, sizeof(*s));
        std::strcpy(s->DllSignature, g_np.dllSignature);
        std::strcpy(s->AppSignature, g_np.appSignature);
        return g_np.signatureResult;
    }
    int __stdcall npRegisterWindowHandle(void *w) { ++g_np.registerWindowCalls; g_np.registeredWindow = w; return 0; }
    int __stdcall npRegisterProgramProfileID(unsigned short id) { g_np.profileId = id; return 0; }
    int __stdcall npQueryVersion(unsigned short *v) { ++g_np.queryVersionCalls; *v = 0x0102; return 0; }
    int __stdcall npRequestData(unsigned short d) { g_np.requestedData = d; return 0; }
    int __stdcall npStopCursor() { ++g_np.stopCursorCalls; return 0; }
    int __stdcall npStartDataTransmission() { ++g_np.startTransmissionCalls; return 0; }
    int __stdcall npGetData(NPClient::TrackIrData *d) { *d = g_np.data; return g_np.getDataResult; }

    struct FakeNpHost : ClientHeadTracking::Host
    {
        bool hasRegistryKey;
        bool dllLoads;
        std::map<std::string, void *> exports;
        std::string loadedPath;
        int freeCalls;
        FakeNpHost() : hasRegistryKey(true), dllLoads(true), freeCalls(0) { allExports(); }
        void allExports()
        {
            exports.clear();
            exports["NP_GetSignature"] = reinterpret_cast<void *>(&npGetSignature);
            exports["NP_RegisterWindowHandle"] = reinterpret_cast<void *>(&npRegisterWindowHandle);
            exports["NP_RegisterProgramProfileID"] = reinterpret_cast<void *>(&npRegisterProgramProfileID);
            exports["NP_QueryVersion"] = reinterpret_cast<void *>(&npQueryVersion);
            exports["NP_RequestData"] = reinterpret_cast<void *>(&npRequestData);
            exports["NP_StopCursor"] = reinterpret_cast<void *>(&npStopCursor);
            exports["NP_StartDataTransmission"] = reinterpret_cast<void *>(&npStartDataTransmission);
            exports["NP_GetData"] = reinterpret_cast<void *>(&npGetData);
        }
        bool getNpClientDirectory(char *buffer, int bufferSize) override
        {
            if (!hasRegistryKey)
                return false;
            std::strncpy(buffer, "C:\\Program Files\\NaturalPoint\\TrackIR5", static_cast<size_t>(bufferSize) - 1);
            buffer[bufferSize - 1] = '\0';
            return true;
        }
        void *loadLibrary(const char *path) override { loadedPath = path; return dllLoads ? reinterpret_cast<void *>(0x1000) : nullptr; }
        void *getProcAddress(void *, const char *name) override
        {
            std::map<std::string, void *>::const_iterator it = exports.find(name);
            return it == exports.end() ? nullptr : it->second;
        }
        void freeLibrary(void *) override { ++freeCalls; }
        void *getWindowHandle() override { return reinterpret_cast<void *>(0xBEEF); }
    };

    void feed(unsigned short status, unsigned short signature, float yaw, float pitch)
    {
        std::memset(&g_np.data, 0, sizeof(g_np.data));
        g_np.data.wNPStatus = status;
        g_np.data.wPFrameSignature = signature;
        g_np.data.fNPYaw = yaw;
        g_np.data.fNPPitch = pitch;
    }
}

void testClientHeadTracking()
{
    std::printf("-- ClientHeadTracking\n");

    // 1. no NaturalPoint registry key: unsupported, nothing registered
    {
        ClientHeadTracking::resetForTest();
        g_np.reset();
        FakeNpHost host;
        host.hasRegistryKey = false;
        ClientHeadTracking::setHost(&host);
        ClientHeadTracking::install();
        CHK(ClientHeadTracking::isInstalled(), "install sets the installed flag");
        CHK(!ClientHeadTracking::isSupported(), "no registry key -> unsupported");
        CHK(host.loadedPath.empty(), "no library load attempted");
        CHK(DebugFlags::findFlag("ClientHeadTracking", "enable") == nullptr, "no debug flags when unsupported");
        ClientHeadTracking::setEnabled(true);
        CHK(!ClientHeadTracking::getEnabled(), "enabled requires support");
        float yaw = 9.0f, pitch = 9.0f;
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == 0.0f && pitch == 0.0f, "unsupported -> 0, 0");
        ClientHeadTracking::remove();
        CHK(!ClientHeadTracking::isInstalled(), "remove clears the installed flag");
    }

    // 2. the DLL does not load
    {
        ClientHeadTracking::resetForTest();
        g_np.reset();
        FakeNpHost host;
        host.dllLoads = false;
        ClientHeadTracking::setHost(&host);
        ClientHeadTracking::install();
        CHK(host.loadedPath == "C:\\Program Files\\NaturalPoint\\TrackIR5\\NPClient.dll", "path + \\NPClient.dll");
        CHK(!ClientHeadTracking::isSupported() && !ClientHeadTracking::isModuleLoaded(), "no module -> unsupported");
    }

    // 3. wrong signatures
    {
        for (int variant = 0; variant < 3; ++variant)
        {
            ClientHeadTracking::resetForTest();
            g_np.reset();
            FakeNpHost host;
            if (variant == 0) g_np.dllSignature = "not the dll signature";
            if (variant == 1) g_np.appSignature = "not the app signature";
            if (variant == 2) g_np.signatureResult = NPClient::NP_ERR_DEVICE_NOT_PRESENT;
            ClientHeadTracking::setHost(&host);
            ClientHeadTracking::install();
            CHK(!ClientHeadTracking::isSupported(), "signature mismatch -> unsupported");
            CHK(g_np.registerWindowCalls == 0 && g_np.requestedData == 0 && g_np.startTransmissionCalls == 0, "nothing registered on a mismatch");
            CHK(ClientHeadTracking::isModuleLoaded(), "the module stays loaded until remove");
            ClientHeadTracking::remove();
            CHK(!ClientHeadTracking::isModuleLoaded() && host.freeCalls == 1, "remove frees the library");
        }
    }

    // 4. the real thing
    {
        ClientHeadTracking::resetForTest();
        g_np.reset();
        FakeNpHost host;
        ClientHeadTracking::setHost(&host);
        ClientHeadTracking::install();
        CHK(ClientHeadTracking::isSupported(), "supported");
        CHK(g_np.registerWindowCalls == 1 && g_np.registeredWindow == reinterpret_cast<void *>(0xBEEF), "window handle registered");
        CHK(g_np.profileId == 6001, "developer id 6001");
        CHK(g_np.queryVersionCalls == 1, "version queried");
        CHK(g_np.requestedData == 6, "NPYaw | NPPitch requested");
        CHK(g_np.stopCursorCalls == 1 && g_np.startTransmissionCalls == 1, "cursor stopped, transmission started");
        bool *enable = DebugFlags::findFlag("ClientHeadTracking", "enable");
        CHK(enable != nullptr && DebugFlags::findFlag("ClientHeadTracking", "debugReport") != nullptr, "debug flags registered");
        CHK(!ClientHeadTracking::getEnabled(), "disabled by default");

        float yaw = 5.0f, pitch = 5.0f;
        feed(NPClient::NPSTATUS_REMOTEACTIVE, 1, 8192.0f, -4096.0f);
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == 0.0f && pitch == 0.0f, "disabled -> 0, 0 (no poll)");

        ClientHeadTracking::setEnabled(true);
        CHK(ClientHeadTracking::getEnabled(), "enabled");
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == -0.5f && pitch == -0.25f, "yaw is negated: -8192/16384, pitch -4096/16384");
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == 0.0f && pitch == 0.0f, "same frame signature -> not polled -> 0, 0");

        feed(NPClient::NPSTATUS_REMOTEACTIVE, 2, -40000.0f, 40000.0f);
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == 1.0f && pitch == 1.0f, "both clamped to +1");
        feed(NPClient::NPSTATUS_REMOTEACTIVE, 3, 40000.0f, -40000.0f);
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == -1.0f && pitch == -1.0f, "both clamped to -1");
        feed(NPClient::NPSTATUS_REMOTEDISABLED, 4, 100.0f, 100.0f);
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == 0.0f && pitch == 0.0f, "status != REMOTEACTIVE -> 0, 0");
        feed(NPClient::NPSTATUS_REMOTEACTIVE, 4, 100.0f, 100.0f);
        g_np.getDataResult = NPClient::NP_ERR_NO_DATA;
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == 0.0f && pitch == 0.0f, "result != NP_OK -> 0, 0");
        g_np.getDataResult = NPClient::NP_OK;
        ClientHeadTracking::getYawAndPitch(yaw, pitch);
        CHK(yaw == -100.0f * (1.0f / 16384.0f) && pitch == 100.0f * (1.0f / 16384.0f), "signature 4 was not consumed by the failed polls");

        // the debug flag is the enable switch
        *enable = false;
        CHK(!ClientHeadTracking::getEnabled(), "the DebugFlags 'enable' switch controls getEnabled");
        ClientHeadTracking::setEnabled(false);
        ClientHeadTracking::resetForTest();
    }

    // 5. missing optional exports still give a working tracker as long as NP_GetData exists
    {
        ClientHeadTracking::resetForTest();
        g_np.reset();
        FakeNpHost host;
        host.exports.erase("NP_RegisterWindowHandle");
        host.exports.erase("NP_StopCursor");
        ClientHeadTracking::setHost(&host);
        ClientHeadTracking::install();
        CHK(ClientHeadTracking::isSupported() && g_np.registerWindowCalls == 0 && g_np.stopCursorCalls == 0 && g_np.startTransmissionCalls == 1, "optional exports are optional");
        ClientHeadTracking::resetForTest();

        g_np.reset();
        FakeNpHost host2;
        host2.exports.erase("NP_GetData");
        ClientHeadTracking::setHost(&host2);
        ClientHeadTracking::install();
        CHK(!ClientHeadTracking::isSupported(), "no NP_GetData -> unsupported");
        ClientHeadTracking::resetForTest();
    }
}

// ======================================================================================================================================================

namespace
{
    const Vector *g_sunDirection = nullptr;
    const Vector &sunDirection() { return *g_sunDirection; }

    bool nearTransform(const Transform &a, const Transform &b, float eps)
    {
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c)
                if (std::fabs(a.matrix[r][c] - b.matrix[r][c]) > eps)
                    return false;
        return true;
    }
}

void testSunTrackingObject()
{
    std::printf("-- SunTrackingObject\n");
    SunTrackingObject::setDirectionSource(&sunDirection);

    // layout: members at +0xa0..+0xb4
    {
        SunTrackingObject sun(1.5f);
        CHK(sun.getYawMaximumRadiansPerSecond() == 1.5f && sun.getBarrel() == nullptr && sun.getState(), "constructor state");
        CHK(sun.getPitchMinimumRadians() == 0.0f && sun.getPitchMaximumRadians() == 0.0f && sun.getPitchMaximumRadiansPerSecond() == 0.0f, "pitch limits start at 0");
        sun.setState(false);
        CHK(!sun.getState(), "setState");
    }

    // a yaw towards (1, 0, 1) is limited to yawMax * elapsed
    {
        Vector direction(1.0f, 0.0f, 1.0f);
        g_sunDirection = &direction;
        SunTrackingObject sun(1.0f);
        float const result = sun.alter(0.5f);
        CHK(result == 0.0f, "alter returns 0.0 (cms_alterNextFrame)");
        Transform expected;
        expected.yaw_l(0.5f);
        CHK(nearTransform(sun.getTransform_o2p(), expected, 1.0e-6f), "yawed by yawMax * elapsed = 0.5");

        // second call: 0.5 more, the remaining angle is pi/4 - 0.5 = 0.2854 (< 0.5, reached exactly)
        float const result2 = sun.alter(0.5f);
        CHK(result2 == 0.0f, "second alter");
        Transform expected2;
        expected2.yaw_l(static_cast<float>(std::atan2(1.0, 1.0)));
        CHK(nearTransform(sun.getTransform_o2p(), expected2, 2.0e-6f), "the object faces the direction after the second call");
    }

    // a negative angle yaws the other way and the direction (0,0,0) leaves the object alone
    {
        Vector direction(-1.0f, 0.0f, 1.0f);
        g_sunDirection = &direction;
        SunTrackingObject sun(10.0f);
        sun.alter(0.01f);
        Transform expected;
        expected.yaw_l(-0.1f);
        CHK(nearTransform(sun.getTransform_o2p(), expected, 1.0e-6f), "negative direction -> negative yaw, clamped to -0.1");

        Vector zero(0.0f, 0.0f, 0.0f);
        g_sunDirection = &zero;
        SunTrackingObject quiet(10.0f);
        quiet.alter(1.0f);
        CHK(nearTransform(quiet.getTransform_o2p(), Transform(), 0.0f), "zero direction -> untouched");
    }

    // switched off: nothing moves and the result is 0.0
    {
        Vector direction(1.0f, 0.0f, 1.0f);
        g_sunDirection = &direction;
        SunTrackingObject sun(10.0f);
        sun.setState(false);
        CHK(sun.alter(1.0f) == 0.0f, "off -> 0.0");
        CHK(nearTransform(sun.getTransform_o2p(), Transform(), 0.0f), "off -> untouched");
        sun.setState(true);
        sun.alter(0.01f);
        CHK(!nearTransform(sun.getTransform_o2p(), Transform(), 0.0f), "on again -> moves");
    }

    // a killed object returns cms_kill and does not move
    {
        Vector direction(1.0f, 0.0f, 1.0f);
        g_sunDirection = &direction;
        SunTrackingObject sun(10.0f);
        sun.kill();
        float const result = sun.alter(1.0f);
        CHK(result == AlterResult::cms_kill, "killed -> cms_kill");
        CHK(nearTransform(sun.getTransform_o2p(), Transform(), 0.0f), "killed -> untouched");
    }

    // the barrel pitches towards phi = atan2(-y, sqrt(x^2 + z^2)) limited to pitchMaxPerSecond * elapsed; the base yaw is independent
    {
        Vector direction(0.0f, 1.0f, 1.0f);
        g_sunDirection = &direction;
        SunTrackingObject sun(1.0f);
        Object *barrel = new Object();
        sun.addChildObject_o(barrel);      // the barrel is a child of the tracking object (the destructor detaches it before deleting it)
        sun.setBarrel(barrel, -0.5f, 0.5f, 1.0f);
        CHK(sun.getBarrel() == barrel && sun.getPitchMinimumRadians() == -0.5f && sun.getPitchMaximumRadians() == 0.5f && sun.getPitchMaximumRadiansPerSecond() == 1.0f, "setBarrel stores the limits");
        sun.alter(0.25f);
        Transform expected;
        expected.pitch_l(-0.25f);
        CHK(nearTransform(barrel->getTransform_o2p(), expected, 1.0e-6f), "barrel pitched by -0.25");
        CHK(nearTransform(sun.getTransform_o2p(), Transform(), 0.0f), "base: theta == 0 -> no yaw");
        // replacing the barrel deletes the old one (no crash) and keeps the new limits
        Object *second = new Object();
        sun.addChildObject_o(second);
        sun.setBarrel(second, 0.0f, 0.0f, 0.0f);
        CHK(sun.getPitchMaximumRadiansPerSecond() == 0.0f, "second barrel");
        sun.alter(1.0f);
        CHK(nearTransform(sun.getBarrel()->getTransform_o2p(), Transform(), 0.0f), "pitch rate 0 -> barrel untouched");
    }

    // x87 helpers: theta and phi follow fpatan
    {
        CHK(SunTrackingObject::x87Theta(1.0f, 1.0f) == static_cast<float>(std::atan2(1.0, 1.0)), "theta(1,1) = pi/4");
        CHK(SunTrackingObject::x87Theta(0.0f, -1.0f) == static_cast<float>(std::atan2(0.0, -1.0)), "theta(0,-1) = pi");
        CHK(std::fabs(SunTrackingObject::x87Phi(3.0f, 1.0f, 4.0f) - static_cast<float>(std::atan2(-1.0, 5.0))) < 1.0e-7f, "phi uses sqrt(x^2 + z^2) = 5");
    }

    SunTrackingObject::setDirectionSource(nullptr);
}
