// HardwareDetect.cpp -- HardwareInfo::detect and the helpers it calls. See HardwareInfo.h.
#include "HardwareInfo.h"

#include "SetupText.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <winioctl.h>
#include <d3d9.h>
#include <ddraw.h>
#include <dinput.h>
#include <dxgi.h>
#include <dxdiag.h>
#include <intrin.h>
#include <oleauto.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------
    // CPUID helpers (Intel's 2002 hyper-threading sample code, compiled into the original)

    unsigned isHyperThreadingCapable()
    {
        int vendor[4];
        int version[4];
        __cpuid(vendor, 0);
        __cpuid(version, 1);
        const unsigned eax = static_cast<unsigned>(version[0]);
        const bool pentium4 = (eax & 0xf00) == 0xf00 || (eax & 0xf00000) != 0;
        if (pentium4 && vendor[1] == 0x756e6547 && vendor[3] == 0x49656e69 && vendor[2] == 0x6c65746e)   // "GenuineIntel"
            return static_cast<unsigned>(version[3]) & 0x10000000;
        return 0;
    }

    uint8_t logicalProcessorsPerPackage()
    {
        if (isHyperThreadingCapable())
        {
            int version[4];
            __cpuid(version, 1);
            return static_cast<uint8_t>(static_cast<unsigned>(version[1]) >> 16);
        }
        return 1;
    }

    unsigned initialApicId()
    {
        if (isHyperThreadingCapable())
        {
            int version[4];
            __cpuid(version, 1);
            return static_cast<unsigned>(version[1]) >> 24;
        }
        return 0xff;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    // DxDiag access
    class DxDiagHelper
    {
    public:
        DxDiagHelper() : m_provider(nullptr), m_root(nullptr), m_current(nullptr), m_comInitialized(false) {}
        ~DxDiagHelper() { cleanup(); }

        bool init(bool allowWhqlChecks)
        {
            if (m_comInitialized)
                return false;
            m_comInitialized = SUCCEEDED(CoInitialize(nullptr));
            if (FAILED(CoCreateInstance(CLSID_DxDiagProvider, nullptr, CLSCTX_INPROC_SERVER, IID_IDxDiagProvider, reinterpret_cast<void **>(&m_provider))) || !m_provider)
                return false;
            DXDIAG_INIT_PARAMS params;
            std::memset(&params, 0, sizeof(params));
            params.dwSize = sizeof(params);
            params.dwDxDiagHeaderVersion = 111;   // DXDIAG_DX9_SDK_VERSION
            params.bAllowWHQLChecks = allowWhqlChecks ? TRUE : FALSE;
            params.pReserved = nullptr;
            if (FAILED(m_provider->Initialize(&params)))
                return false;
            const HRESULT hr = m_provider->GetRootContainer(&m_root);
            if (SUCCEEDED(hr))
                m_current = m_root;
            return SUCCEEDED(hr);
        }

        bool selectChild(const wchar_t *name)
        {
            if (!m_provider)
                return false;
            IDxDiagContainer *child = nullptr;
            const HRESULT hr = m_current->GetChildContainer(name, &child);
            if (SUCCEEDED(hr))
                m_current = child;   // the original drops the previous container reference without releasing it
            return SUCCEEDED(hr);
        }

        bool getDword(const wchar_t *name, DWORD &value)
        {
            VARIANT v;
            VariantInit(&v);
            const HRESULT hr = m_current->GetProp(name, &v);
            if (FAILED(hr) || v.vt != VT_UI4)
                return false;
            value = v.ulVal;
            VariantClear(&v);
            return true;
        }

        bool getString(const wchar_t *name, char *buffer, size_t size)
        {
            VARIANT v;
            VariantInit(&v);
            const HRESULT hr = m_current->GetProp(name, &v);
            if (FAILED(hr) || v.vt != VT_BSTR)
                return false;
            size_t converted = 0;
            wcstombs_s(&converted, buffer, size, v.bstrVal, _TRUNCATE);
            buffer[size - 1] = 0;
            VariantClear(&v);
            return true;
        }

        void cleanup()
        {
            if (m_provider)
            {
                m_provider->Release();
                m_provider = nullptr;
            }
            if (m_root)
            {
                m_root->Release();
                if (m_root == m_current)
                    m_current = nullptr;
                m_root = nullptr;
            }
            if (m_current)
            {
                m_current->Release();
                m_current = nullptr;
            }
            if (m_comInitialized)
            {
                CoUninitialize();
                m_comInitialized = false;
            }
        }

    private:
        IDxDiagProvider *m_provider;
        IDxDiagContainer *m_root;
        IDxDiagContainer *m_current;
        bool m_comInitialized;
    };

    IDirectInput8W *s_directInput = nullptr;

    // DIEnumDevicesCallback for DI8DEVCLASS_GAMECTRL
    BOOL CALLBACK enumJoystickCallback(LPCDIDEVICEINSTANCEW instance, LPVOID)
    {
        IDirectInputDevice8W *device = nullptr;
        if (FAILED(s_directInput->CreateDevice(instance->guidInstance, &device, nullptr)))
            return DIENUM_CONTINUE;
        const DWORD axes[6] = { DIJOFS_X, DIJOFS_Y, DIJOFS_Z, DIJOFS_RX, DIJOFS_RY, DIJOFS_RZ };
        int axisCount = 0;
        device->SetDataFormat(&c_dfDIJoystick);
        for (int i = 0; i < 6; ++i)
        {
            DIPROPRANGE range;
            std::memset(&range, 0, sizeof(range));
            range.diph.dwSize = sizeof(range);
            range.diph.dwHeaderSize = sizeof(range.diph);
            range.diph.dwObj = axes[i];
            range.diph.dwHow = DIPH_BYOFFSET;
            if (SUCCEEDED(device->GetProperty(DIPROP_RANGE, &range.diph)))
                ++axisCount;
        }
        if (axisCount > 1)
        {
            HardwareInfo::Data &d = HardwareInfo::data();
            d.joystickNames.push_back(instance->tszInstanceName);
            DIDEVCAPS caps;
            std::memset(&caps, 0, sizeof(caps));
            caps.dwSize = sizeof(caps);
            int forceFeedback = 0;
            if (SUCCEEDED(device->GetCapabilities(&caps)) && (caps.dwFlags & DIDC_FORCEFEEDBACK) != 0)
                forceFeedback = 1;
            d.joystickForceFeedback.push_back(forceFeedback);
            ++d.numberOfJoysticks;
        }
        device->Release();
        return DIENUM_CONTINUE;
    }

    std::wstring trimmed(const wchar_t *text)
    {
        return SetupText::trimRight(SetupText::trimLeft(text));
    }
}

namespace HardwareInfo
{

bool getProcessorCounts(uint8_t &logicalPerPackage, uint8_t &numberOfProcessors, int &status)
{
    numberOfProcessors = 0;
    status = 0;
    logicalPerPackage = 0;
    SYSTEM_INFO info;
    std::memset(&info, 0, sizeof(info));
    GetSystemInfo(&info);
    numberOfProcessors = static_cast<uint8_t>(info.dwNumberOfProcessors);
    if (!isHyperThreadingCapable())
    {
        status = 0;
        logicalPerPackage = 1;
        return false;
    }
    bool apicIdsDiffer = false;
    logicalPerPackage = logicalProcessorsPerPackage();
    if (logicalPerPackage == 0)
        return false;
    uint8_t mask = 0xff;
    uint8_t width = 1;
    if (logicalPerPackage > 1)
    {
        do
        {
            mask = static_cast<uint8_t>(mask << 1);
            width = static_cast<uint8_t>(width * 2);
        } while (width < logicalPerPackage);
    }
    const HANDLE process = GetCurrentProcess();
    DWORD_PTR processMask = 0;
    DWORD_PTR systemMask = 0;
    GetProcessAffinityMask(process, &processMask, &systemMask);
    if (processMask != systemMask)
    {
        numberOfProcessors = 0xff;
        status = 4;
        return true;
    }
    for (DWORD_PTR bit = 1; bit != 0 && bit <= processMask; bit <<= 1)
    {
        if ((bit & processMask) != 0 && SetProcessAffinityMask(process, bit))
        {
            Sleep(0);
            if ((static_cast<uint8_t>(~mask) & static_cast<uint8_t>(initialApicId())) != 0)
                apicIdsDiffer = true;
        }
    }
    SetProcessAffinityMask(process, processMask);
    if (logicalPerPackage == 1)
        status = 2;
    else if (apicIdsDiffer)
    {
        status = 1;
        numberOfProcessors = static_cast<uint8_t>(numberOfProcessors / logicalPerPackage);
    }
    else
        status = 3;
    return true;
}

std::wstring getMilesVersion()
{
    wchar_t buffer[0x104];
    buffer[0] = 0;
    HMODULE miles = LoadLibraryW(L"MSS32.DLL");
    // the install's MSS32.DLL is a 32-bit image (ERROR_BAD_EXE_FORMAT here): its version string is a resource, readable without executing it
    if (!miles && GetLastError() == ERROR_BAD_EXE_FORMAT)
        miles = LoadLibraryExW(L"MSS32.DLL", nullptr, LOAD_LIBRARY_AS_DATAFILE);
    if (reinterpret_cast<ULONG_PTR>(miles) <= 0x20)
        return std::wstring();
    LoadStringW(miles, 1, buffer, 0x104);
    FreeLibrary(miles);
    return std::wstring(buffer);
}

// the physical memory in MB.  x86: GlobalMemoryStatus as the original (dwTotalPhys is capped at 4 GB); x64: GlobalMemoryStatusEx, no cap
int detectPhysicalMemoryMb()
{
    MEMORYSTATUSEX memory;
    std::memset(&memory, 0, sizeof(memory));
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory))
    {
        const unsigned long long mb = memory.ullTotalPhys >> 20;
        return mb > 0x7fffffffull ? 0x7fffffff : static_cast<int>(mb);
    }
    MEMORYSTATUS legacy;
    std::memset(&legacy, 0, sizeof(legacy));
    GlobalMemoryStatus(&legacy);
    return static_cast<int>(legacy.dwTotalPhys >> 20);
}

// x64 only (0 on x86 and when DXGI fails): DedicatedVideoMemory of the first adapter, in MB
int detectDedicatedVideoMemoryMb()
{
    int result = 0;
    IDXGIFactory *factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory(__uuidof(IDXGIFactory), reinterpret_cast<void **>(&factory))) && factory)
    {
        IDXGIAdapter *adapter = nullptr;
        if (SUCCEEDED(factory->EnumAdapters(0, &adapter)) && adapter)
        {
            DXGI_ADAPTER_DESC desc;
            std::memset(&desc, 0, sizeof(desc));
            if (SUCCEEDED(adapter->GetDesc(&desc)))
            {
                const unsigned long long mb = static_cast<unsigned long long>(desc.DedicatedVideoMemory) >> 20;
                result = mb > 0x7fffffffull ? 0x7fffffff : static_cast<int>(mb);
            }
            adapter->Release();
        }
        factory->Release();
    }
    return result;
}

void detect()
{
    Data &d = data();

    d.physicalMemoryMb = detectPhysicalMemoryMb();

    uint8_t logicalPerPackage = 0;
    uint8_t processors = 0;
    int status = 0;
    getProcessorCounts(logicalPerPackage, processors, status);
    if (status == 0)
    {
        SYSTEM_INFO info;
        std::memset(&info, 0, sizeof(info));
        GetSystemInfo(&info);
        d.numberOfPhysicalProcessors = static_cast<int>(info.dwNumberOfProcessors);
        d.numberOfLogicalProcessors = static_cast<int>(info.dwNumberOfProcessors);
    }
    else
    {
        d.numberOfPhysicalProcessors = processors;
        d.numberOfLogicalProcessors = logicalPerPackage;
    }

    HKEY cpuKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &cpuKey) == ERROR_SUCCESS)
    {
        wchar_t buffer[50];
        DWORD type = REG_SZ;
        DWORD size = 100;
        std::memset(buffer, 0, sizeof(buffer));
        if (RegQueryValueExW(cpuKey, L"Identifier", nullptr, &type, reinterpret_cast<BYTE *>(buffer), &size) == ERROR_SUCCESS && size != 0)
            d.cpuIdentifier = trimmed(buffer);
        type = REG_SZ;
        size = 100;
        std::memset(buffer, 0, sizeof(buffer));
        if (RegQueryValueExW(cpuKey, L"VendorIdentifier", nullptr, &type, reinterpret_cast<BYTE *>(buffer), &size) == ERROR_SUCCESS && size != 0)
            d.cpuVendor = trimmed(buffer);
        DWORD mhz = 0;
        type = REG_DWORD;
        size = 4;
        if (RegQueryValueExW(cpuKey, L"~MHz", nullptr, &type, reinterpret_cast<BYTE *>(&mhz), &size) == ERROR_SUCCESS && size != 0)
            d.cpuSpeedMhz = static_cast<int>(mhz);
        RegCloseKey(cpuKey);
    }

    OSVERSIONINFOW version;
    std::memset(&version, 0, sizeof(version));
    version.dwOSVersionInfoSize = sizeof(version);
#pragma warning(push)
#pragma warning(disable : 4996)   // GetVersionExW is deprecated; the original calls it (through MSLU)
    GetVersionExW(&version);
#pragma warning(pop)
    d.operatingSystem = L"Unsupported";
    if (version.dwMajorVersion == 4 && version.dwMinorVersion == 10)
        d.operatingSystem = L"Windows 98";
    else if (version.dwMajorVersion == 4 && version.dwMinorVersion == 90)
        d.operatingSystem = L"Windows Me";
    else if (version.dwMajorVersion == 5 && version.dwMinorVersion == 0)
        d.operatingSystem = L"Windows 2000";
    else if (version.dwMajorVersion == 5 && version.dwMinorVersion == 1)
        d.operatingSystem = L"Windows XP";
    else if (version.dwMajorVersion == 5 && version.dwMinorVersion == 2)
        d.operatingSystem = L"Windows Server 2003";
    else if (version.dwMajorVersion == 6 && version.dwMinorVersion == 0)
        d.operatingSystem = L"Windows Vista";
    if (d.operatingSystem != L"Unsupported")
    {
        d.operatingSystem += L" ";
        d.operatingSystem += version.szCSDVersion;
    }

    IDirectDraw *directDraw = nullptr;
    if (SUCCEEDED(DirectDrawCreate(nullptr, &directDraw, nullptr)) && directDraw)
    {
        DDCAPS caps;
        std::memset(&caps, 0, sizeof(caps));
        caps.dwSize = sizeof(caps);
        if (SUCCEEDED(directDraw->GetCaps(&caps, nullptr)))
            d.videoMemoryMb = static_cast<int>(caps.dwVidMemTotal >> 20);
        directDraw->Release();
    }

    {
        // x64 only: DirectDraw's dwVidMemTotal is a DWORD (4095 MB at most); the adapter's real dedicated memory comes from DXGI
        const int dedicated = detectDedicatedVideoMemoryMb();
        if (dedicated > 0)
            d.videoMemoryMb = dedicated;
    }

    IDirect3D9 *direct3d = Direct3DCreate9(31);   // D3D_SDK_VERSION of the DirectX 9.0c SDK the original was built with
    if (direct3d)
    {
        D3DCAPS9 caps;
        std::memset(&caps, 0, sizeof(caps));
        direct3d->GetDeviceCaps(0, D3DDEVTYPE_HAL, &caps);
        d.hardwareMouseCursor = (caps.CursorCaps & D3DCURSORCAPS_COLOR) != 0;
        d.vertexShaderMajor = static_cast<int>((caps.VertexShaderVersion >> 8) & 0xff);
        d.vertexShaderMinor = static_cast<int>(caps.VertexShaderVersion & 0xff);
        d.pixelShaderMajor = static_cast<int>((caps.PixelShaderVersion >> 8) & 0xff);
        d.pixelShaderMinor = static_cast<int>(caps.PixelShaderVersion & 0xff);

        D3DADAPTER_IDENTIFIER9 identifier;
        std::memset(&identifier, 0, sizeof(identifier));
        direct3d->GetAdapterIdentifier(0, 0, &identifier);
        d.videoDescription = SetupText::fromUtf8(identifier.Description);
        d.videoDeviceId = static_cast<uint16_t>(identifier.DeviceId);
        d.videoVendorId = static_cast<uint16_t>(identifier.VendorId);
        d.driverProduct = static_cast<int>(static_cast<DWORD>(identifier.DriverVersion.HighPart) >> 16);
        d.driverVersion = static_cast<int>(static_cast<DWORD>(identifier.DriverVersion.HighPart) & 0xffff);
        d.driverSubVersion = static_cast<int>(identifier.DriverVersion.LowPart >> 16);
        d.driverBuild = static_cast<int>(identifier.DriverVersion.LowPart & 0xffff);
        d.videoDriverVersion = SetupText::format(L"%d.%d.%04d.%04d", d.driverProduct, d.driverVersion, d.driverSubVersion, d.driverBuild);

        const int modeCount = static_cast<int>(direct3d->GetAdapterModeCount(0, D3DFMT_X8R8G8B8));
        for (int i = 0; i < modeCount; ++i)
        {
            D3DDISPLAYMODE mode;
            std::memset(&mode, 0, sizeof(mode));
            direct3d->EnumAdapterModes(0, D3DFMT_X8R8G8B8, static_cast<UINT>(i), &mode);
            const DisplayMode candidate = { static_cast<int>(mode.Width), static_cast<int>(mode.Height), static_cast<int>(mode.RefreshRate), static_cast<int>(mode.Format) };
            if (keepDisplayMode(d.videoMemoryMb, candidate))
                d.displayModes.push_back(candidate);
        }
        if (d.displayModes.empty())
        {
            const DisplayMode fallback = { 0x400, 0x300, 0x3c, static_cast<int>(D3DFMT_X8R8G8B8) };
            d.displayModes.push_back(fallback);
        }
        d.direct3dPresent = true;
        direct3d->Release();
    }

    d.milesVersion = getMilesVersion();
    addSpeakerConfigurations(d.soundProviders);

    // the original passes 0x2000 characters for a 0x1000-character buffer; the reconstruction makes the buffer as large as it claims
    static wchar_t drives[0x2000];
    const DWORD length = GetLogicalDriveStringsW(0x2000, drives);
    if (length > 0 && length <= 0x2000)
    {
        for (const wchar_t *drive = drives; *drive; drive += std::wcslen(drive) + 1)
        {
            if (GetDriveTypeW(drive) != DRIVE_CDROM)
                continue;
            wchar_t devicePath[56];
            swprintf_s(devicePath, L"\\\\.\\%c:", drive[0]);
            const HANDLE device = CreateFileW(devicePath, 0, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (device == INVALID_HANDLE_VALUE)
                continue;
            static unsigned char mediaTypes[0x10000];
            DWORD bytes = 0;
            if (DeviceIoControl(device, IOCTL_STORAGE_GET_MEDIA_TYPES_EX, nullptr, 0, mediaTypes, sizeof(mediaTypes), &bytes, nullptr) && bytes - 1 < 0x10000)
            {
                const DWORD deviceType = reinterpret_cast<const GET_MEDIA_TYPES *>(mediaTypes)->DeviceType;
                if (deviceType == FILE_DEVICE_CD_ROM)
                    ++d.numberOfCdDrives;
                else if (deviceType == FILE_DEVICE_DVD)
                    ++d.numberOfDvdDrives;
            }
            CloseHandle(device);
        }
    }

    // SoeBits: the access mask is the original's (KEY_READ | KEY_SET_VALUE | KEY_CREATE_SUB_KEY); nothing is written
    HKEY appPaths = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\microsoft\\windows\\currentversion\\app paths\\StarWarsGalaxies", 0, 0x2001f, &appPaths) == ERROR_SUCCESS)
    {
        DWORD value = 0;
        DWORD type = 0;
        DWORD size = sizeof(value);
        const LONG result = RegQueryValueExW(appPaths, L"SoeBits", nullptr, &type, reinterpret_cast<BYTE *>(&value), &size);
        if (result == ERROR_SUCCESS && type == REG_DWORD)
        {
            if (value == 0)
                d.soeBits = L"unavailable";
            else if (value == 1)
                d.soeBits = L"enabled";
            else if (value == 2)
                d.soeBits = L"disabled";
            else
                d.soeBits = L"invalid";
        }
        RegCloseKey(appPaths);
    }

    if (SUCCEEDED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void **>(&s_directInput), nullptr)) && s_directInput)
    {
        s_directInput->EnumDevices(DI8DEVCLASS_GAMECTRL, enumJoystickCallback, nullptr, DIEDFL_ATTACHEDONLY);
        s_directInput->Release();
        s_directInput = nullptr;
    }

    {
        DxDiagHelper dxDiag;
        if (dxDiag.init(false))
        {
            if (dxDiag.selectChild(L"DxDiag_SystemInfo"))
            {
                d.directXVersion = L"";
                // the original reads the two DWORDs into locals that hold 0 when the property is missing
                DWORD major = 0;
                DWORD minor = 0;
                dxDiag.getDword(L"dwDirectXVersionMajor", major);
                dxDiag.getDword(L"dwDirectXVersionMinor", minor);
                char number[34];
                _itoa_s(static_cast<int>(major), number, 10);
                d.directXVersion = SetupText::fromUtf8(number);
                d.directXVersion += L".";
                _itoa_s(static_cast<int>(minor), number, 10);
                d.directXVersion += SetupText::fromUtf8(number);
                char letter[5] = { 0 };
                std::memcpy(letter, number, 4);   // the letter buffer is the itoa buffer: stale digits stay when the property is missing
                dxDiag.getString(L"szDirectXVersionLetter", letter, sizeof(letter));
                d.directXVersion += SetupText::fromUtf8(letter);
                d.directXMajor = static_cast<int>(major);
                d.directXMinor = static_cast<int>(minor);
                d.directXLetter = letter[0];
            }
            dxDiag.cleanup();
        }
    }

    HKEY trackIR = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\NaturalPoint\\NATURALPOINT\\NPClient Location", 0, 0x2001f, &trackIR) == ERROR_SUCCESS)
    {
        wchar_t path[512];
        DWORD size = sizeof(path);
        DWORD type = 0;
        if (RegQueryValueExW(trackIR, L"Path", nullptr, &type, reinterpret_cast<BYTE *>(path), &size) == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ))
        {
            path[511] = 0;
            wcscat_s(path, L"\\NPClient64.dll");   // NaturalPoint ships the 64-bit client library under this name
            const HMODULE client = LoadLibraryW(path);
            if (client)
            {
                typedef int(__stdcall * GetSignature)(void *);
                typedef int(__stdcall * QueryVersion)(unsigned short *);
                const GetSignature getSignature = reinterpret_cast<GetSignature>(reinterpret_cast<void *>(GetProcAddress(client, "NP_GetSignature")));
                unsigned char signature[400];
                if (getSignature && getSignature(signature) == 0)
                {
                    const QueryVersion queryVersion = reinterpret_cast<QueryVersion>(reinterpret_cast<void *>(GetProcAddress(client, "NP_QueryVersion")));
                    if (queryVersion)
                        queryVersion(&d.trackIRVersion);
                }
                FreeLibrary(client);
            }
        }
        RegCloseKey(trackIR);
    }
}

}
