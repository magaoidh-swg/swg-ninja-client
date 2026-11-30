// LaunchChecks.h -- the decisions InitInstance makes before it starts the client, split out of the function so that they can be
// tested without windows. Every function documents the part of it was taken from.
#ifndef SWG_CLIENT_SETUP_LAUNCH_CHECKS_H
#define SWG_CLIENT_SETUP_LAUNCH_CHECKS_H

#include <string>

namespace LaunchChecks
{
    // DirectX: major < 9, or the version letter is below 'c' (signed char compare; a blank letter counts as too old)
    bool isDirectXTooOld(int directXMajor, char directXLetter);
    std::wstring getDirectXTooOldMessage(const std::wstring &directXVersion);

    // known bad video drivers (each warning can be suppressed with its registry value, see MessageBox2)
    enum DriverWarning
    {
        DW_none,
        DW_atiOld,           // vendor 0x1002 and driver build < 6468: "ATI Catalyst 4.8"
        DW_nvidiaVeryOld,    // vendor 0x10DE and build 2700..2799: "NVidia 2700"
        DW_nvidiaCombination // vendor 0x10DE, device 0x0200..0x020F (GeForce 3) and build 5216: "NVidia 5216"
    };
    DriverWarning getDriverWarning(unsigned vendorId, unsigned deviceId, int driverBuild);

    struct DriverWarningText
    {
        const char *message;
        const char *url;
        const char *registryValue;   // "do not show again" value name
    };
    DriverWarningText getDriverWarningText(DriverWarning warning);

    // minimum requirements (512 MB / 900 MHz / 32 MB video memory, tested as < 500 / < 900 / < 28)
    bool isBelowRecommended(int physicalMemoryMb, int cpuSpeedMhz, int videoMemoryMb);
    // the stricter test that picks the "may not meet the minimum" text; gameFeaturesBit4 raises the memory limit from 250 to 500 MB
    bool isBelowMinimum(bool gameFeaturesBit4, int physicalMemoryMb, int cpuSpeedMhz, int videoMemoryMb);
    // the message box text; displayCount is the MachineRequirementsDisplayCount read before the box is shown (the box is shown while < 3)
    std::wstring getRequirementsMessage(bool belowMinimum, int physicalMemoryMb, int cpuSpeedMhz, int videoMemoryMb, unsigned long displayCount);
}

#endif
