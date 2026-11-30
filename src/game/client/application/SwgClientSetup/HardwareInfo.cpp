// HardwareInfo.cpp -- accessors, the machine description text and its checksum. See HardwareInfo.h; detection is in HardwareDetect.cpp.
#include "HardwareInfo.h"

#include "SetupLog.h"
#include "SetupStrings.h"
#include "SetupText.h"

namespace
{
    HardwareInfo::Data s_data;

    // the original's checked std::vector element access
    template <class T> const T &checkedAt(const std::vector<T> &v, int index, const char *where)
    {
        if (index < 0 || static_cast<size_t>(index) >= v.size())
            SetupLog::invalidParameter(where);
        return v[static_cast<size_t>(index)];
    }

    // the names of the speaker configurations table (9 entries of { std::wstring name; int milesSpeakerType }) built by the
    // static initialiser; the Miles speaker type column is not used by the program
    const wchar_t *const s_speakerConfigurations[] = {
        L"Windows Speaker Configuration",
        L"Headphones",
        L"2 Speakers",
        L"4 Speakers",
        L"5.1 Speakers",
        L"6.1 Speakers",
        L"7.1 Speakers",
        L"8.1 Speakers",
        L"Dolby Surround",
    };

    struct CrcTable
    {
        uint32_t entries[256];
        CrcTable()
        {
            // identical to the original's table (0x00000000, 0x04C11DB7, 0x09823B6E, 0x0D4326D9, ...)
            for (uint32_t i = 0; i < 256; ++i)
            {
                uint32_t c = i << 24;
                for (int bit = 0; bit < 8; ++bit)
                    c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : (c << 1);
                entries[i] = c;
            }
        }
    };
}

namespace HardwareInfo
{

Data &data()
{
    return s_data;
}

void reset()
{
    s_data = Data();
}

void addSpeakerConfigurations(std::vector<std::wstring> &providers)
{
    for (const wchar_t *name : s_speakerConfigurations)
        providers.push_back(name);
}

bool keepDisplayMode(int videoMemoryMb, const DisplayMode &mode)
{
    // inside: small cards only get small modes; 1024..2560 x 720..1600 at 60..75 Hz
    const unsigned width = static_cast<unsigned>(mode.width);
    const unsigned height = static_cast<unsigned>(mode.height);
    if (videoMemoryMb < 0x20 && (width > 0x400 || height > 0x300))
        return false;
    if (videoMemoryMb < 0x40 && (width > 0x500 || height > 0x400))
        return false;
    if (width - 0x400u > 0x600u)
        return false;
    if (height - 0x2d0u > 0x370u)
        return false;
    if (static_cast<unsigned>(mode.refreshRate) - 0x3cu > 0xfu)
        return false;
    return true;
}

int getPhysicalMemorySize() { return s_data.physicalMemoryMb; }
int getNumberOfPhysicalProcessors() { return s_data.numberOfPhysicalProcessors; }
int getNumberOfLogicalProcessors() { return s_data.numberOfLogicalProcessors; }
int getNumberOfCdDrives() { return s_data.numberOfCdDrives; }
int getNumberOfDvdDrives() { return s_data.numberOfDvdDrives; }
int getCpuSpeed() { return s_data.cpuSpeedMhz; }
bool isDirect3dPresent() { return s_data.direct3dPresent; }
bool supportsHardwareMouseCursor() { return s_data.hardwareMouseCursor; }
uint16_t getVideoDeviceId() { return s_data.videoDeviceId; }
uint16_t getVideoVendorId() { return s_data.videoVendorId; }
int getVideoDriverProduct() { return s_data.driverProduct; }
int getVideoDriverVersion() { return s_data.driverVersion; }
int getVideoDriverSubVersion() { return s_data.driverSubVersion; }
int getVideoDriverBuild() { return s_data.driverBuild; }
int getVideoMemorySize() { return s_data.videoMemoryMb; }
int getVertexShaderMajorVersion() { return s_data.vertexShaderMajor; }
int getVertexShaderMinorVersion() { return s_data.vertexShaderMinor; }
int getPixelShaderMajorVersion() { return s_data.pixelShaderMajor; }
int getPixelShaderMinorVersion() { return s_data.pixelShaderMinor; }
int getDirectXMajorVersion() { return s_data.directXMajor; }
char getDirectXVersionLetter() { return s_data.directXLetter; }
bool supportsPixelShaders() { return getPixelShaderMajorVersion() != 0; }
const wchar_t *getSoeBits() { return s_data.soeBits.c_str(); }
int getNumberOfJoysticks() { return s_data.numberOfJoysticks; }
int getNumberOfDisplayModes() { return static_cast<int>(s_data.displayModes.size()); }
int getDisplayModeWidth(int index) { return checkedAt(s_data.displayModes, index, "getDisplayModeWidth").width; }
int getDisplayModeHeight(int index) { return checkedAt(s_data.displayModes, index, "getDisplayModeHeight").height; }
int getDisplayModeRefreshRate(int index) { return checkedAt(s_data.displayModes, index, "getDisplayModeRefreshRate").refreshRate; }
int getNumberOfSoundProviders() { return static_cast<int>(s_data.soundProviders.size()); }
const wchar_t *getCpuVendor() { return s_data.cpuVendor.c_str(); }
const wchar_t *getCpuIdentifier() { return s_data.cpuIdentifier.c_str(); }
const wchar_t *getOperatingSystem() { return s_data.operatingSystem.c_str(); }
const wchar_t *getVideoDescription() { return s_data.videoDescription.c_str(); }
const wchar_t *getVideoDriverVersionString() { return s_data.videoDriverVersion.c_str(); }
const wchar_t *getDirectXVersion() { return s_data.directXVersion.c_str(); }
const wchar_t *getMilesVersionString() { return s_data.milesVersion.c_str(); }
const wchar_t *getSoundProvider(int index) { return checkedAt(s_data.soundProviders, index, "getSoundProvider").c_str(); }
const wchar_t *getJoystickName(int index) { return checkedAt(s_data.joystickNames, index, "getJoystickName").c_str(); }
bool joystickSupportsForceFeedback(int index) { return checkedAt(s_data.joystickForceFeedback, index, "joystickSupportsForceFeedback") != 0; }

std::wstring getTrackIRVersionString()
{
    std::wstring result = SetupStrings::load(91);   // "Not supported"
    const unsigned version = s_data.trackIRVersion;
    if (version > 0)
        result = SetupText::format(L"%d.%d", static_cast<int>(version >> 8), static_cast<int>(version & 0xff));
    return result;
}

std::wstring getHardwareInformationText()
{
    using SetupText::format;
    std::wstring text = L"Hardware Info Version: 5\n";
    text += format(L"Number of Processors: %i physical, %i logical", getNumberOfPhysicalProcessors(), getNumberOfLogicalProcessors()) + L'\n';
    text += L"Cpu Vendor: ";
    text += getCpuVendor();
    text += L'\n';
    text += L"Cpu Identifier: ";
    text += getCpuIdentifier();
    text += L'\n';
    text += format(L"Cpu Speed: %i Mhz", getCpuSpeed()) + L'\n';
    text += format(L"Physical Memory Size: %i MB", getPhysicalMemorySize()) + L'\n';
    text += format(L"CD: %i", getNumberOfCdDrives()) + L'\n';
    text += format(L"DVD: %i", getNumberOfDvdDrives()) + L'\n';
    // the original prints the joystick count twice (the second line was meant to be another counter); flight sticks and game pads are
    // never counted
    text += format(L"Joysticks: %i", s_data.numberOfJoysticks) + L'\n';
    text += format(L"Joysticks: %i", s_data.numberOfJoysticks) + L'\n';
    text += format(L"FlightSticks: %i", s_data.numberOfFlightSticks) + L'\n';
    text += format(L"GamePads: %i", s_data.numberOfGamePads) + L'\n';
    text += L"Video Description: ";
    text += getVideoDescription();
    text += L'\n';
    text += format(L"Video Identifier: 0x%04X[v], 0x%04X[d]", static_cast<unsigned>(getVideoVendorId()), static_cast<unsigned>(getVideoDeviceId())) + L'\n';
    text += L"Video Driver Version: ";
    text += getVideoDriverVersionString();
    text += L'\n';
    text += format(L"Video Memory Size: %i MB", getVideoMemorySize()) + L'\n';
    if (getVertexShaderMajorVersion() == 0)
        text += std::wstring(L"Vertex Shader Version: Not supported") + L'\n';
    else
        text += format(L"Vertex Shader Version: %i.%i", getVertexShaderMajorVersion(), getVertexShaderMinorVersion()) + L'\n';
    if (getPixelShaderMajorVersion() == 0)
        text += std::wstring(L"Pixel Shader Version: Not supported") + L'\n';
    else
        text += format(L"Pixel Shader Version: %i.%i", getPixelShaderMajorVersion(), getPixelShaderMinorVersion()) + L'\n';
    text += L"DirectX Version: ";
    text += getDirectXVersion();
    text += L'\n';
    text += L"Operating System: ";
    text += getOperatingSystem();
    text += L'\n';
    text += L"BITS: ";
    text += getSoeBits();
    text += L'\n';
    text += L"trackIR Version: ";
    text += getTrackIRVersionString();
    text += L'\n';
    return text;
}

uint32_t crc32(const char *text)
{
    if (!text)
        return 0;
    static const CrcTable table;
    uint32_t crc = 0xFFFFFFFFu;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(text); *p; ++p)
        crc = (crc << 8) ^ table.entries[(crc >> 24) ^ *p];
    return ~crc;
}

}
