// HardwareInfo.h -- the machine description of SwgClientSetup (SWGEmu_Setup.exe 0.0.171.845).
//
// The original keeps the detected hardware in file-scope globals (strings, numbers and vectors)
// filled once by detect and read through one-line accessors. Here they are one Data object; the
// accessor functions keep the original's names, addresses and semantics (the vector accessors are range checked like the original's
// checked std::vector::at and end the process on a bad index).
//
// Detection (HardwareDetect.cpp) queries: GlobalMemoryStatus, CPUID + affinity masks (hyper-threading), HKLM CentralProcessor\0, GetVersionExW,
// DirectDraw (video memory), Direct3D 9 (adapter identifier, caps, X8R8G8B8 display modes), MSS32.DLL (string 1 = Miles version),
// CD/DVD drives (IOCTL_STORAGE_GET_MEDIA_TYPES_EX), HKLM App Paths\StarWarsGalaxies\SoeBits, DirectInput 8 game controllers,
// DxDiag (DirectX version) and the NaturalPoint TrackIR client (HKCU NPClient Location).
#ifndef SWG_CLIENT_SETUP_HARDWARE_INFO_H
#define SWG_CLIENT_SETUP_HARDWARE_INFO_H

#include <cstdint>
#include <string>
#include <vector>

namespace HardwareInfo
{
    struct DisplayMode   // D3DDISPLAYMODE
    {
        int width;
        int height;
        int refreshRate;
        int format;
    };

    struct Data
    {
        int physicalMemoryMb = 0;
        int numberOfPhysicalProcessors = 0;
        int numberOfLogicalProcessors = 0;
        int cpuSpeedMhz = 0;
        int numberOfCdDrives = 0;
        int numberOfDvdDrives = 0;
        int videoMemoryMb = 0;
        uint16_t videoDeviceId = 0;
        bool direct3dPresent = false;          // Direct3DCreate9 succeeded
        bool hardwareMouseCursor = false;      // D3DCAPS9::CursorCaps & D3DCURSORCAPS_COLOR
        uint16_t videoVendorId = 0;
        int driverProduct = 0;
        int driverVersion = 0;                 // DriverVersion.HighPart & 0xffff
        int driverSubVersion = 0;
        int driverBuild = 0;                   // DriverVersion.LowPart & 0xffff
        int vertexShaderMajor = 0;
        int vertexShaderMinor = 0;
        int pixelShaderMajor = 0;
        int pixelShaderMinor = 0;
        int directXMajor = 0;
        int directXMinor = 0;
        char directXLetter = 0;
        uint16_t trackIRVersion = 0;           // NP_QueryVersion: major in the high byte
        int numberOfJoysticks = 0;
        int numberOfFlightSticks = 0;          // never set by the original
        int numberOfGamePads = 0;              // never set by the original
        std::wstring soeBits = L"unknown";     // points at "unknown"/"unavailable"/"enabled"/"disabled"/"invalid"
        std::wstring cpuIdentifier;
        std::wstring cpuVendor;
        std::wstring operatingSystem;
        std::wstring videoDescription;
        std::wstring videoDriverVersion;
        std::wstring directXVersion;
        std::wstring milesVersion;
        std::vector<DisplayMode> displayModes;
        std::vector<std::wstring> soundProviders;
        std::vector<std::wstring> joystickNames;
        std::vector<int> joystickForceFeedback;
    };

    Data &data();
    void reset();    // back to the state before detect() (tests)

    // detection -----------------------------------------------------------------------------------------------------------------------
    int detectPhysicalMemoryMb();           // x86: GlobalMemoryStatus (4 GB cap, as the original); x64: GlobalMemoryStatusEx (no cap)
    int detectDedicatedVideoMemoryMb();     // x64: DXGI DedicatedVideoMemory of adapter 0 in MB (0 when unavailable); x86: always 0
    void detect();
    bool getProcessorCounts(uint8_t &logicalPerPackage, uint8_t &numberOfProcessors, int &status);   // status = its return value
    std::wstring getMilesVersion();                                      // LoadStringW(MSS32.DLL, 1)
    void addSpeakerConfigurations(std::vector<std::wstring> &providers);
    bool keepDisplayMode(int videoMemoryMb, const DisplayMode &mode);    // the mode filter inside detect

    // accessors ------------------------------------------------------------------------------------------------------------------------
    int getPhysicalMemorySize();
    int getNumberOfLogicalProcessors();
    int getNumberOfPhysicalProcessors();
    int getNumberOfCdDrives();
    int getNumberOfDvdDrives();
    int getCpuSpeed();
    bool isDirect3dPresent();
    bool supportsHardwareMouseCursor();
    uint16_t getVideoDeviceId();
    uint16_t getVideoVendorId();
    int getVideoDriverProduct();
    int getVideoDriverVersion();
    int getVideoDriverSubVersion();
    int getVideoDriverBuild();
    int getVideoMemorySize();
    int getVertexShaderMajorVersion();
    int getVertexShaderMinorVersion();
    int getPixelShaderMajorVersion();
    int getPixelShaderMinorVersion();
    int getDirectXMajorVersion();
    char getDirectXVersionLetter();
    bool supportsPixelShaders();          // pixel shader major != 0
    const wchar_t *getSoeBits();
    int getNumberOfJoysticks();
    int getNumberOfDisplayModes();
    int getDisplayModeWidth(int index);
    int getDisplayModeHeight(int index);
    int getDisplayModeRefreshRate(int index);
    int getNumberOfSoundProviders();
    const wchar_t *getCpuVendor();
    const wchar_t *getCpuIdentifier();
    const wchar_t *getOperatingSystem();
    const wchar_t *getVideoDescription();
    const wchar_t *getVideoDriverVersionString();
    const wchar_t *getDirectXVersion();
    const wchar_t *getMilesVersionString();
    const wchar_t *getSoundProvider(int index);
    const wchar_t *getJoystickName(int index);
    bool joystickSupportsForceFeedback(int index);

    // reports --------------------------------------------------------------------------------------------------------------------------
    // "Hardware Info Version: 5" text: shown nowhere, copied to the clipboard (with the user info) and checksummed for the hardware survey
    std::wstring getHardwareInformationText();
    // trackIR column of the Information page / hardware text: "%d.%d" or string 91 ("Not supported")
    std::wstring getTrackIRVersionString();
    // CRC-32 (MSB first, polynomial 0x04C11DB7, init 0xFFFFFFFF, final complement; table) over a NUL-terminated byte string
    uint32_t crc32(const char *text);
}

#endif
