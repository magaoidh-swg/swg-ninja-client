// ClientHeadTracking.h -- clientGame ClientHeadTracking: NaturalPoint TrackIR (NPClient.dll) head tracking for the camera.
//
#ifndef SWG_CLIENT_GAME_RESIDUAL_CLIENTHEADTRACKING_H
#define SWG_CLIENT_GAME_RESIDUAL_CLIENTHEADTRACKING_H

#include "NPClientTypes.h"

class ClientHeadTracking
{
public:
    class Host
    {
    public:
        virtual ~Host() {}
        // RegistryKey::getCurrentUserKey()->subKeyExists / openSubkey / getStringValue("Path", ...) on "Software\NaturalPoint\NATURALPOINT\NPClient Location"
        virtual bool getNpClientDirectory(char *buffer, int bufferSize) = 0;
        virtual void *loadLibrary(const char *path) = 0;                   // LoadLibraryA
        virtual void *getProcAddress(void *module, const char *name) = 0;  // GetProcAddress
        virtual void freeLibrary(void *module) = 0;                        // FreeLibrary
        virtual void *getWindowHandle() = 0;                               // Os::getWindowHandle
    };

    static void setHost(Host *host);
    static Host *getHost();
    static Host *getWin32Host();            // the registry / LoadLibrary implementation (ClientHeadTrackingWin32.cpp)

    static void install();
    static bool isSupported();
    static bool getEnabled();
    static void setEnabled(bool enabled);
    static void getYawAndPitch(float &yaw, float &pitch);

    // reconstruction-only
    static bool isInstalled();
    static bool isModuleLoaded();
    static void resetForTest();             // the process state of the image at startup (unregisters the debug flags)
    static void remove();                   // the ExitChain callback; public so the tests can run it without running the whole chain

private:
    ClientHeadTracking();
};

#endif
