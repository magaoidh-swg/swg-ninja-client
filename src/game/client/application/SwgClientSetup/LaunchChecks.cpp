// LaunchChecks.cpp -- see LaunchChecks.h. All functions are parts of SwgClientSetupApp::InitInstance.
#include "LaunchChecks.h"

#include "SetupStrings.h"
#include "SetupText.h"

namespace LaunchChecks
{

// HardwareInfo::getDirectXMajorVersion < 9 || getDirectXVersionLetter < 'c'
bool isDirectXTooOld(int directXMajor, char directXLetter)
{
    return directXMajor < 9 || directXLetter < 'c';
}

std::wstring getDirectXTooOldMessage(const std::wstring &directXVersion)
{
    return std::wstring(L"You have DirectX ") + directXVersion +
           L" installed but DirectX 9.0c is currently required to play Star Wars Galaxies.  For upgrade information, please see:\n\n\t"
           L"http://starwarsgalaxies.station.sony.com/content.jsp?page=Directx%20Upgrade";
}

DriverWarning getDriverWarning(unsigned vendorId, unsigned deviceId, int driverBuild)
{
    if (vendorId == 0x10de)
    {
        if (static_cast<unsigned>(driverBuild) - 0xa8cu < 100u)
            return DW_nvidiaVeryOld;
        if (static_cast<unsigned short>(deviceId - 0x200u) <= 0xf && driverBuild == 0x1460)
            return DW_nvidiaCombination;
        return DW_none;
    }
    if (vendorId == 0x1002 && driverBuild < 0x1944)
        return DW_atiOld;
    return DW_none;
}

DriverWarningText getDriverWarningText(DriverWarning warning)
{
    switch (warning)
    {
    case DW_atiOld:
        return { "The application has detected old ATI video card drivers which have known issues that will cause a crash.\nFor more information, please see:\n\n\t"
                 "http://starwarsgalaxies.station.sony.com/content.jsp?page=ATI%20Video%20Card%20Driver\n\nWould you like to continue running anyway?",
                 "http://starwarsgalaxies.station.sony.com/content.jsp?page=ATI%20Video%20Card%20Driver", "ATI Catalyst 4.8" };
    case DW_nvidiaVeryOld:
        return { "The application has detected very old NVidia video card drivers that have known issues that will cause a crash.\nPlease upgrade your video drivers.  "
                 "They may be downloaded from:\n\n\thttp://www.nvidia.com.\n\nWould you like to continue running anyway?",
                 "http://www.nvidia.com", "NVidia 2700" };
    case DW_nvidiaCombination:
        return { "The application has detected a card/driver combination that has known issues that cause a crash.\nPlease upgrade your video drivers.  "
                 "They may be downloaded from:\n\n\thttp://www.nvidia.com.\n\nWould you like to continue running anyway?",
                 "http://www.nvidia.com", "NVidia 5216" };
    case DW_none:
        break;
    }
    return { "", "", "" };
}

bool isBelowRecommended(int physicalMemoryMb, int cpuSpeedMhz, int videoMemoryMb)
{
    return physicalMemoryMb < 500 || cpuSpeedMhz < 900 || videoMemoryMb < 0x1c;
}

bool isBelowMinimum(bool gameFeaturesBit4, int physicalMemoryMb, int cpuSpeedMhz, int videoMemoryMb)
{
    if (gameFeaturesBit4 ? physicalMemoryMb < 500 : physicalMemoryMb < 0xfa)
        return true;
    return cpuSpeedMhz < 900 || videoMemoryMb < 0x1c;
}

std::wstring getRequirementsMessage(bool belowMinimum, int physicalMemoryMb, int cpuSpeedMhz, int videoMemoryMb, unsigned long displayCount)
{
    // the operating-system line is a constant compared against "unsupported" (never equal) in the original
    std::wstring operatingSystem = L"- Windows 98SE/ME/2000/XP";
    operatingSystem += operatingSystem == L"unsupported" ? L" (detected unsupported)\n" : L"\n";

    std::wstring memory = SetupStrings::load(1122);
    if (physicalMemoryMb < 500)
        memory = SetupText::format(SetupStrings::load(1159).c_str(), physicalMemoryMb);

    std::wstring processor = SetupStrings::load(1161);
    if (cpuSpeedMhz < 900)
    {
        if (cpuSpeedMhz == 0)
            processor = SetupStrings::load(1163);
        else
            processor = SetupText::format(SetupStrings::load(1165).c_str(), cpuSpeedMhz);
    }

    std::wstring video = SetupStrings::load(1167);
    if (videoMemoryMb < 0x1c)
        video = SetupText::format(SetupStrings::load(1170).c_str(), videoMemoryMb);

    std::wstring message = belowMinimum ? SetupStrings::load(1104) : SetupStrings::load(1117);
    message += operatingSystem;
    message += memory;
    message += processor;
    message += video;
    message += SetupStrings::load(1120);
    if (displayCount == 2)
        message += SetupStrings::load(1173);
    return message;
}

}
