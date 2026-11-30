// SetupSharedFoundation.h -- engine-startup sequencing for the sharedFoundation services.
#ifndef SWG_FOUNDATION_SETUPSHAREDFOUNDATION_H
#define SWG_FOUNDATION_SETUPSHAREDFOUNDATION_H

#include <cstdint>
#include "LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ConfigFile;

class SetupSharedFoundation
{
public:
    struct Data
    {
        enum Defaults { D_console = 0, D_game = 1, D_mfc = 2 };

        explicit Data(Defaults defaults);

        bool         createWindow;              // +0x00
        const char  *windowName;                // +0x04
        void        *windowNormalIcon;          // +0x08
        void        *windowSmallIcon;           // +0x0c
        void        *hInstance;                 // +0x10
        bool         useWindowHandle;           // +0x14
        bool         processMessagePump;        // +0x15
        void        *windowHandle;              // +0x18
        bool         writeMiniDumps;            // +0x1c
        bool         clockUsesSleep;            // +0x1d
        bool         clockUsesRecalibrationThread;  // +0x1e
        const char  *commandLine;               // +0x20
        int          argc;                      // +0x24
        char       **argv;                      // +0x28
        const char  *configFile;                // +0x2c
        const char  *productRegistryKey;        // +0x30
        float        frameRateLimit;            // +0x34
        bool         demoMode;                  // +0x38
        bool         verboseWarnings;           // +0x39
        void        *lostFocusCallback;         // +0x3c
    };

    // `config` supplies the [SharedDebug]/[SharedFoundation] keys (nullptr = defaults only).
    static void install(const Data &data, const ConfigFile *config);
    static void remove();
    static bool isInstalled();

    static const char *getApplicationVersion();
    static const char *getApplicationVersionNumber();

    // In the original the step at calls CrashReportInformation::install (sharedDebug) directly.  The reconstruction keeps
    // swg_shared_crash_report above swg_shared_foundation_core (it uses ExitChain), so the application registers that install here before install(); it runs at
    // the original position (after Clock::install).  Not set: the step is skipped (tools and tests that link only the foundation core).
    static void setCrashReportInformationInstall(void (*installFunction)());
};

SWG_ORIGINAL_LAYOUT(sizeof(SetupSharedFoundation::Data) == 0x40, "SetupSharedFoundation::Data is 0x40 bytes (zeroes 0x10 dwords)");

#endif
