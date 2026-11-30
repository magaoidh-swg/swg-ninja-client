// Options.cpp -- see Options.h.
#include "Options.h"

#include "HardwareInfo.h"
#include "SetupText.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstring>
#include <cwchar>

namespace
{
    Options::State s_state;

    enum Section
    {
        S_none = 0,
        S_clientAudio = 1,
        S_clientDirectInput = 2,
        S_clientGame = 3,
        S_clientGraphics = 4,
        S_clientObject = 5,
        S_clientObjectDetailAppearanceTemplate = 6,
        S_clientSkeletalAnimation = 7,
        S_clientUserInterface = 8,
        S_clientTerrain = 9,
        S_clientTextureRenderer = 10,
        S_direct3d9 = 11,
        S_sharedFile = 12,
        S_sharedFoundation = 13,
        S_sharedGame = 14,
        S_sharedUtility = 15
        ,
        S_clientImprovements = 16
    };

    Section sectionFromName(const std::wstring &name)
    {
        static const struct
        {
            const wchar_t *name;
            Section section;
        } sections[] = {
            { L"ClientAudio", S_clientAudio },
            { L"ClientDirectInput", S_clientDirectInput },
            { L"ClientGame", S_clientGame },
            { L"ClientGraphics", S_clientGraphics },
            { L"ClientImprovements", S_clientImprovements },
            { L"ClientObject", S_clientObject },
            { L"ClientObject/DetailAppearanceTemplate", S_clientObjectDetailAppearanceTemplate },
            { L"ClientSkeletalAnimation", S_clientSkeletalAnimation },
            { L"ClientTerrain", S_clientTerrain },
            { L"ClientTextureRenderer", S_clientTextureRenderer },
            { L"ClientUserInterface", S_clientUserInterface },
            { L"Direct3d9", S_direct3d9 },
            { L"SharedFile", S_sharedFile },
            { L"SharedFoundation", S_sharedFoundation },
            { L"SharedGame", S_sharedGame },
            { L"SharedUtility", S_sharedUtility },
        };
        for (const auto &entry : sections)
            if (name == entry.name)   // CStringT::Compare: case sensitive
                return entry.section;
        return S_none;
    }

    // the reader's two boolean conversions: "(v == 1)" for most keys, "(v == 0)" for the keys the tool stores inverted
    bool isOne(const std::wstring &value) { return SetupText::toInt(value) == 1; }
    bool isZero(const std::wstring &value) { return SetupText::toInt(value) == 0; }

    // [ClientGame] keys (also reached from [ClientDirectInput], see Options.h)
    void readClientGame(Options::State &s, const std::wstring &key, const std::wstring &value)
    {
        if (key == L"preloadWorldSnapshot")
            s.disableWorldPreloading = isZero(value);
        else if (key == L"disableFileCaching")
            s.disableFileCaching = isOne(value);
        else if (key == L"skipIntro")
            s.skipIntro = isOne(value);
        else if (key == L"anonymousCrashReports")
            s.includeStationId = isZero(value);
        else if (key == L"allowCustomerContact")
            s.allowCustomerContact = isOne(value);
    }
}

namespace Options
{

State &state()
{
    return s_state;
}

void reset()
{
    s_state = State();
}

const wchar_t *getFileName()
{
    return L"options.cfg";
}

void setDefaultLocaleIndex(int localeIndex)
{
    if (localeIndex == 0)
    {
        s_state.defaultLocale = L"en";
        s_state.fontLocale = L"en";
    }
    else if (localeIndex == 1)
    {
        s_state.defaultLocale = L"ja";
        s_state.fontLocale = L"j5";
    }
}

void setDefaultLocale(const std::wstring &locale)
{
    s_state.localeSet = true;
    s_state.defaultLocale = locale;
}

void setFontLocale(const std::wstring &locale)
{
    s_state.localeSet = true;
    s_state.fontLocale = locale;
}

void setSoundProvider(const wchar_t *provider)
{
    s_state.soundProvider = provider;
}

void load(int localeIndex, const std::wstring &fileName)
{
    State &s = s_state;
    const wchar_t *const os = HardwareInfo::getOperatingSystem();
    s.disableHardwareMouseCursor = _wcsicmp(L"Windows 98", os) == 0 || _wcsicmp(L"Windows Me", os) == 0;

    SetupText::TextFile file;
    if (!file.open(fileName, SetupText::TextFile::Read))
    {
        setDefaultLocaleIndex(localeIndex);
        return;
    }

    Section section = S_none;
    std::wstring aaWord;   // [ClientImprovements] aa
    std::wstring line;
    while (file.readString(line))
    {
        line = SetupText::trimRight(SetupText::trimLeft(line));
        if (line.empty() || SetupText::find(line, L"#") == 0)
            continue;
        if (SetupText::find(line, L"[") == 0)
        {
            section = sectionFromName(SetupText::mid(line, 1, static_cast<int>(line.size()) - 2));
            continue;
        }
        const int equals = SetupText::find(line, L"=");
        if (equals == -1)
            continue;
        const std::wstring key = SetupText::left(line, equals);
        const std::wstring value = SetupText::right(line, static_cast<int>(line.size()) - equals - 1);

        switch (section)
        {
        case S_clientAudio:
            if (key == L"disable" || key == L"disableMiles")
                s.disableMiles = isOne(value);
            else if (key == L"soundProvider")
                s.soundProvider = SetupText::removeChar(value, L'"');
            break;
        case S_clientDirectInput:
            if (key == L"useJoysticks")
                s.useJoysticks = isOne(value);
            if (key == L"enableForceFeedback")
                s.enableForceFeedback = isOne(value);
            if (key == L"useJoystick")
                s.useJoystick = SetupText::toInt(value);
            // (the original also tests the address of the joystick-count accessor against 0 here; that test is always false)
            if (s.useJoystick >= HardwareInfo::getNumberOfJoysticks())
                s.useJoystick = 0;
            readClientGame(s, key, value);   // no break in the original
            break;
        case S_clientGame:
            readClientGame(s, key, value);
            break;
        case S_clientGraphics:
            if (key == L"disableOptionTag")
            {
                if (value == L"DOT3")
                    s.disableBumpMapping = true;
                else if (value == L"HIQL")
                    s.disableMultiPass = true;
            }
            else if (key == L"useHardwareMouseCursor")
                s.disableHardwareMouseCursor = isZero(value);
            else if (key == L"discardHighestMipMapLevels")
                s.lowDetailTextures = isOne(value);
            else if (key == L"discardHighestNormalMipMapLevels")
                s.lowDetailNormalMaps = isOne(value);
            else if (key == L"screenWidth")
                s.screenWidth = SetupText::toInt(value);
            else if (key == L"screenHeight")
                s.screenHeight = SetupText::toInt(value);
            else if (key == L"windowed")
                s.windowed = isOne(value);
            else if (key == L"borderlessWindow")
                s.borderlessWindow = isOne(value);
            else if (key == L"alwaysSetMouseCursor")
                s.disableFastMouseCursor = isZero(value);
            else if (key == L"useSafeRenderer")
                s.useSafeRenderer = isOne(value);
            break;
        case S_clientObjectDetailAppearanceTemplate:
            if (key == L"skipL0")
                s.lowDetailMeshes = isOne(value);
            break;
        case S_clientSkeletalAnimation:
            if (key == L"skipL0")
                s.lowDetailCharacters = isOne(value);
            else if (key == L"lodManagerEnable")
                s.disableLodManager = isZero(value);
            break;
        case S_clientUserInterface:
            if (key == L"alwaysSetMouseCursor")
                s.disableFastMouseCursor = isOne(value);
            break;
        case S_clientTerrain:
            if (key == L"dot3Terrain")
                s.disableBumpMapping = isZero(value);
            break;
        case S_clientTextureRenderer:
            if (key == L"disableTextureBaking")
                s.disableTextureBaking = isOne(value);
            break;
        case S_direct3d9:
            if (key == L"maxPixelShaderVersion")
            {
                if (value == L"0")
                {
                    s.maxShaderMajor = 0;
                    s.maxShaderMinor = 0;
                }
                else if (value == L"0x0101")
                {
                    s.maxShaderMajor = 1;
                    s.maxShaderMinor = 1;
                }
                else if (value == L"0x0104")
                {
                    s.maxShaderMajor = 1;
                    s.maxShaderMinor = 4;
                }
                else if (value == L"0x0200")
                {
                    s.maxShaderMajor = 2;
                    s.maxShaderMinor = 0;
                }
            }
            else if (key == L"disableVertexAndPixelShaders")
            {
                s.maxShaderMajor = 0;
                s.maxShaderMinor = 0;
            }
            else if (key == L"allowTearing")
                s.allowTearing = isOne(value);
            else if (key == L"fullscreenRefreshRate")
                s.fullscreenRefreshRate = SetupText::toInt(value);
            break;
        case S_sharedFile:
            if (key == L"enableAsynchronousLoader")
                s.disableAsynchronousLoader = isZero(value);
            break;
        case S_sharedFoundation:
            if (key == L"screenWidth")
                s.screenWidth = SetupText::toInt(value);
            else if (key == L"screenHeight")
                s.screenHeight = SetupText::toInt(value);
            else if (key == L"windowed")
                s.windowed = isOne(value);
            break;
        case S_sharedGame:
            if (key == L"defaultLocale")
            {
                s.defaultLocale = value;
                if (s.defaultLocale != L"en" && s.defaultLocale != L"ja")
                    s.defaultLocale = L"en";
            }
            else if (key == L"fontLocale")
            {
                s.fontLocale = value;
                if (s.fontLocale != L"en" && s.fontLocale != L"j5")
                    s.fontLocale = L"en";
            }
            else
                break;
            s.localeSet = true;
            break;
        case S_sharedUtility:
            if (key == L"disableFileCaching")
                s.disableFileCaching = isOne(value);
            break;
        case S_clientImprovements:
            if (key == L"renderer")
            {
                const std::wstring word = SetupText::trimRight(SetupText::trimLeft(value));
                s.useVulkan = _wcsicmp(word.c_str(), L"vulkan") == 0 || _wcsicmp(word.c_str(), L"dxvk") == 0;   // "dxvk": another word for vulkan
                s.rendererChosen = true;   // the file says which; save writes it back
            }
            else if (VisualQuality::isKey(key, L"aa"))
                aaWord = VisualQuality::fileWord(value);   // the alias of smaa, applied after the file (below)
            else if (VisualQuality::isKnownKey(key))
            {
                // the keys of the "Visual quality" page, read as the client reads them
                for (int k = 0; k < VisualQuality::K_count; ++k)
                {
                    const VisualQuality::Key vk = static_cast<VisualQuality::Key>(k);
                    if (VisualQuality::isKey(key, VisualQuality::keyName(vk)))
                    {
                        s.visualQuality[vk] = VisualQuality::fromFileValue(vk, value);
                        s.visualInFile[vk] = true;
                        break;
                    }
                }
            }
            else if (!VisualQuality::isKey(key, L"renderer"))
            {
                if (VisualQuality::isKey(key, L"enabled"))
                    s.improvementsEnabled = VisualQuality::fileBool(value);
                s.otherImprovements.push_back(line);   // not the setup's key -- kept as it was (enabled=0, msaaAlphaToCoverage, ...)
            }
            break;
        case S_none:
        case S_clientObject:
            break;
        }
    }
    // aa=smaa (its last value, any case) switches SMAA on whatever smaa says, as in the plugin (Direct3d9SceneSettings.cpp reads smaa, then aa); another word is
    // ignored there and dropped here.  Written back as smaa=1
    if (_wcsicmp(aaWord.c_str(), L"smaa") == 0)
    {
        s.visualQuality[VisualQuality::K_smaa] = 1;
        s.visualInFile[VisualQuality::K_smaa] = true;
    }
}

bool save(const std::wstring &fileName)
{
    const State &s = s_state;
    SetupText::TextFile file;
    if (!file.open(fileName, SetupText::TextFile::Write))
        return false;
    using SetupText::format;

    file.writeString(L"# options.cfg - Please do not edit this auto-generated file.\n");
    file.writeString(L"\n[ClientAudio]\n");
    if (s.disableMiles)
        file.writeString(L"\tdisableMiles=1\n");
    file.writeString(format(L"\tsoundProvider=\"%s\"\n", s.soundProvider.c_str()));

    if (HardwareInfo::getNumberOfJoysticks() != 0
        && (!s.useJoysticks || (HardwareInfo::joystickSupportsForceFeedback(s.useJoystick) && !s.enableForceFeedback) || s.useJoystick != 0))
    {
        file.writeString(L"\n[ClientDirectInput]\n");
        if (!s.useJoysticks)
            file.writeString(L"\tuseJoysticks=0\n");
        if (HardwareInfo::joystickSupportsForceFeedback(s.useJoystick) && !s.enableForceFeedback)
            file.writeString(L"\tenableForceFeedback=0\n");
        if (s.useJoystick != 0)
            file.writeString(format(L"\tuseJoystick=%i\n", s.useJoystick));
    }

    if (s.disableWorldPreloading || s.skipIntro || s.allowCustomerContact || s.includeStationId)
    {
        file.writeString(L"\n[ClientGame]\n");
        if (s.allowCustomerContact)
            file.writeString(L"\tallowCustomerContact=1\n");
        if (s.includeStationId)
            file.writeString(L"\tanonymousCrashReports=0\n");
        if (s.disableWorldPreloading)
            file.writeString(L"\tpreloadWorldSnapshot=0\n");
        if (s.skipIntro)
            file.writeString(L"\tskipIntro=1\n");
    }

    file.writeString(L"\n[ClientGraphics]\n");
    if (s.borderlessWindow)
        file.writeString(L"\tborderlessWindow=1\n");
    file.writeString(format(L"\tuseHardwareMouseCursor=%i\n", s.disableHardwareMouseCursor ? 0 : 1));
    if (s.disableBumpMapping)
        file.writeString(L"\tdisableOptionTag=DOT3\n");
    if (s.disableMultiPass)
        file.writeString(L"\tdisableOptionTag=HIQL\n");
    if (s.lowDetailTextures)
        file.writeString(L"\tdiscardHighestMipMapLevels=1\n");
    if (s.lowDetailNormalMaps)
        file.writeString(L"\tdiscardHighestNormalMipMapLevels=1\n");
    file.writeString(format(L"\tscreenWidth=%i\n", s.screenWidth));
    file.writeString(format(L"\tscreenHeight=%i\n", s.screenHeight));
    if (s.windowed)
        file.writeString(L"\twindowed=1\n");
    if (!s.useSafeRenderer)
    {
        file.writeString(L"\tuseSafeRenderer=0\n");
        file.writeString(HardwareInfo::supportsPixelShaders() && s.maxShaderMajor != 0 ? L"\trasterMajor=7\n" : L"\trasterMajor=6\n");
    }
    else
    {
        file.writeString(L"\tuseSafeRenderer=1\n");
        file.writeString(L"\trasterMajor=5\n");
    }

    if (s.lowDetailMeshes)
        file.writeString(L"\n[ClientObject/DetailAppearanceTemplate]\n\tskipL0=1\n");
    if (s.lowDetailCharacters || s.disableLodManager)
    {
        file.writeString(L"\n[ClientSkeletalAnimation]\n");
        if (s.disableLodManager)
            file.writeString(L"\tlodManagerEnable=0\n");
        if (s.lowDetailCharacters)
            file.writeString(L"\tskipL0=1\n");
    }
    if (s.disableBumpMapping)
        file.writeString(L"\n[ClientTerrain]\n\tdot3Terrain=0\n");
    if (s.disableTextureBaking)
        file.writeString(L"\n[ClientTextureRenderer]\n\tdisableTextureBaking=1\n");
    if (s.disableFastMouseCursor)
        file.writeString(L"\n[ClientUserInterface]\n\talwaysSetMouseCursor=1\n");

    if (s.allowTearing || s.maxShaderMajor != -1 || s.fullscreenRefreshRate > 0)
    {
        file.writeString(L"\n[Direct3d9]\n");
        if (s.allowTearing)
            file.writeString(L"\tallowTearing=1\n");
        if (s.fullscreenRefreshRate > 0)
            file.writeString(format(L"\tfullscreenRefreshRate=%i\n", s.fullscreenRefreshRate));
        if (s.maxShaderMajor != -1)
        {
            if (s.maxShaderMajor == 2)
            {
                file.writeString(L"\tmaxVertexShaderVersion=0x0200\n");
                file.writeString(L"\tmaxPixelShaderVersion=0x0200\n");
            }
            else if (s.maxShaderMajor == 1 && s.maxShaderMinor == 4)
            {
                file.writeString(L"\tmaxVertexShaderVersion=0x0101\n");
                file.writeString(L"\tmaxPixelShaderVersion=0x0104\n");
            }
            else if (s.maxShaderMajor == 1 && s.maxShaderMinor == 1)
            {
                file.writeString(L"\tmaxVertexShaderVersion=0x0101\n");
                file.writeString(L"\tmaxPixelShaderVersion=0x0101\n");
            }
            else
            {
                file.writeString(L"\tmaxVertexShaderVersion=0\n");
                file.writeString(L"\tmaxPixelShaderVersion=0\n");
            }
        }
    }

    // Vulkan is the client's default (key absent).  The choice is written explicitly (renderer=vulkan | d3d9) once the file had the key or the user changed the
    // radio button; a default nobody touched writes nothing, so the file stays what the original setup writes
    // the "Visual quality" keys in the same section, after renderer: a key whose value is not the plugin's default, or that options.cfg had
    std::wstring improvements;
    if (s.rendererChosen)
        improvements += s.useVulkan ? L"\trenderer=vulkan\n" : L"\trenderer=d3d9\n";
    for (int k = 0; k < VisualQuality::K_count; ++k)
    {
        const VisualQuality::Key vk = static_cast<VisualQuality::Key>(k);
        const int v = VisualQuality::normalize(vk, s.visualQuality[vk]);
        if (s.visualInFile[vk] || v != VisualQuality::defaultValue(vk))
            improvements += std::wstring(L"\t") + VisualQuality::keyName(vk) + L"=" + VisualQuality::toFileValue(vk, v) + L"\n";
    }
    for (const std::wstring &other : s.otherImprovements)   // the section's keys the setup does not edit, as the file had them
        improvements += L"\t" + other + L"\n";
    if (!improvements.empty())
    {
        file.writeString(L"\n[ClientImprovements]\n");
        file.writeString(improvements);
    }
    if (s.disableAsynchronousLoader)
        file.writeString(L"\n[SharedFile]\n\tenableAsynchronousLoader=0\n");
    file.writeString(L"\n[SharedUtility]\n");
    if (s.disableFileCaching)
        file.writeString(L"\tdisableFileCaching=1\n");
    if (HardwareInfo::getPhysicalMemorySize() < 0x100)
        file.writeString(L"\tcache=misc/cache_small.iff\n");
    else if (HardwareInfo::getPhysicalMemorySize() < 0x200)
        file.writeString(L"\tcache=misc/cache_medium.iff\n");
    else
        file.writeString(L"\tcache=misc/cache_large.iff\n");

    if (s.localeSet)
    {
        file.writeString(L"\n[SharedGame]\n");
        file.writeString(L"\tdefaultLocale=");
        file.writeString(s.defaultLocale);
        file.writeString(L"\n");
        file.writeString(L"\tfontLocale=");
        file.writeString(s.fontLocale);
        file.writeString(L"\n");
    }
    return true;
}

std::wstring getUserInformationText()
{
    const State &s = s_state;
    using SetupText::format;
    const wchar_t *const enabled = L"enabled";
    const wchar_t *const disabled = L"disabled";
    const wchar_t *const yes = L"yes";
    const wchar_t *const no = L"no";
    std::wstring text = L"User Info Version: 1\n";
    text += format(L"Audio: %s", s.disableMiles ? disabled : enabled) + L'\n';
    text += format(L"DOT3: %s", s.disableBumpMapping ? disabled : enabled) + L'\n';
    text += format(L"HW mouse cursor: %s", s.disableHardwareMouseCursor ? disabled : enabled) + L'\n';
    text += format(L"HIQL: %s", s.disableMultiPass ? disabled : enabled) + L'\n';
    text += format(L"Safe renderer: %s", s.useSafeRenderer ? yes : no) + L'\n';
    text += format(L"Screen width: %d", s.screenWidth) + L'\n';
    text += format(L"Screen height: %d", s.screenHeight) + L'\n';
    text += format(L"Windowed: %s", s.windowed ? yes : no) + L'\n';
    text += format(L"Borderless windowed: %s", s.borderlessWindow ? yes : no) + L'\n';
    text += format(L"Texture baking: %s", s.disableTextureBaking ? disabled : enabled) + L'\n';
    text += format(L"UseJoysticks: %s", s.useJoysticks ? enabled : disabled) + L'\n';
    if (s.useJoysticks && s.useJoystick < HardwareInfo::getNumberOfJoysticks())
        text += format(L"UseForceFeedback: %s", s.enableForceFeedback ? enabled : disabled) + L'\n';
    return text;
}

int getGameMemorySize()
{
    MEMORYSTATUS memory;
    memory.dwLength = sizeof(memory);
    GlobalMemoryStatus(&memory);
    const int threeQuarters = static_cast<int>((memory.dwTotalPhys >> 2) * 3);
    if (threeQuarters > 0x7d000000)
        return 0x7d000000;
    if (threeQuarters < 0xfa00000)
        return 0xfa00000;
    return threeQuarters;
}

// the Game Memory Size of the Advanced page, in MB.  x86: the original's value (75 % of GlobalMemoryStatus' dwTotalPhys, 250 MB .. 2000 MB: the 32-bit
// address space).  x64: the same 75 % of the real physical memory (GlobalMemoryStatusEx), the lower limit 250 MB, the upper limit the process's real
// address space (ullTotalVirtual) instead of the 32-bit 2000 MB
long long getGameMemorySizeMb()
{
    MEMORYSTATUSEX memory;
    std::memset(&memory, 0, sizeof(memory));
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory))
    {
        long long mb = static_cast<long long>((memory.ullTotalPhys >> 20) * 3 / 4);
        const long long addressSpaceMb = static_cast<long long>(memory.ullTotalVirtual >> 20);
        if (mb > addressSpaceMb)
            mb = addressSpaceMb;
        return mb < 250 ? 250 : mb;
    }
    return getGameMemorySize() / (1024 * 1024);
}

int getScreenWidth() { return s_state.screenWidth; }
void setScreenWidth(int value) { s_state.screenWidth = value; }
int getScreenHeight() { return s_state.screenHeight; }
void setScreenHeight(int value) { s_state.screenHeight = value; }
int getFullscreenRefreshRate() { return s_state.fullscreenRefreshRate; }
void setFullscreenRefreshRate(int value) { s_state.fullscreenRefreshRate = value; }
bool getDisableHardwareMouseCursor() { return s_state.disableHardwareMouseCursor; }
void setDisableHardwareMouseCursor(bool value) { s_state.disableHardwareMouseCursor = value; }
bool getDisableBumpMapping() { return s_state.disableBumpMapping; }
void setDisableBumpMapping(bool value) { s_state.disableBumpMapping = value; }
int getMaxShaderMajorVersion() { return s_state.maxShaderMajor; }
int getMaxShaderMinorVersion() { return s_state.maxShaderMinor; }
void setMaxShaderVersion(int major, int minor)
{
    s_state.maxShaderMajor = major;
    s_state.maxShaderMinor = minor;
}
bool getLowDetailTextures() { return s_state.lowDetailTextures; }
void setLowDetailTextures(bool value) { s_state.lowDetailTextures = value; }
bool getLowDetailNormalMaps() { return s_state.lowDetailNormalMaps; }
void setLowDetailNormalMaps(bool value) { s_state.lowDetailNormalMaps = value; }
bool getWindowed() { return s_state.windowed; }
void setWindowed(bool value) { s_state.windowed = value; }
bool getBorderlessWindow() { return s_state.borderlessWindow; }
void setBorderlessWindow(bool value) { s_state.borderlessWindow = value; }
bool getDisableMultiPass() { return s_state.disableMultiPass; }
void setDisableMultiPass(bool value) { s_state.disableMultiPass = value; }
bool getAllowTearing() { return s_state.allowTearing; }
void setAllowTearing(bool value) { s_state.allowTearing = value; }
bool getDisableFastMouseCursor() { return s_state.disableFastMouseCursor; }
void setDisableFastMouseCursor(bool value) { s_state.disableFastMouseCursor = value; }
bool getUseSafeRenderer() { return s_state.useSafeRenderer; }
void setUseSafeRenderer(bool value) { s_state.useSafeRenderer = value; }
bool getDisableMiles() { return s_state.disableMiles; }
void setDisableMiles(bool value) { s_state.disableMiles = value; }
bool getDisableWorldPreloading() { return s_state.disableWorldPreloading; }
void setDisableWorldPreloading(bool value) { s_state.disableWorldPreloading = value; }
bool getLowDetailCharacters() { return s_state.lowDetailCharacters; }
void setLowDetailCharacters(bool value) { s_state.lowDetailCharacters = value; }
bool getLowDetailMeshes() { return s_state.lowDetailMeshes; }
void setLowDetailMeshes(bool value) { s_state.lowDetailMeshes = value; }
bool getDisableFileCaching() { return s_state.disableFileCaching; }
void setDisableFileCaching(bool value) { s_state.disableFileCaching = value; }
bool getDisableAsynchronousLoader() { return s_state.disableAsynchronousLoader; }
void setDisableAsynchronousLoader(bool value) { s_state.disableAsynchronousLoader = value; }
bool getDisableTextureBaking() { return s_state.disableTextureBaking; }
void setDisableTextureBaking(bool value) { s_state.disableTextureBaking = value; }
bool getDisableLodManager() { return s_state.disableLodManager; }
void setDisableLodManager(bool value) { s_state.disableLodManager = value; }
bool getSkipIntro() { return s_state.skipIntro; }
void setSkipIntro(bool value) { s_state.skipIntro = value; }
bool getUseJoysticks() { return s_state.useJoysticks; }
void setUseJoysticks(bool value) { s_state.useJoysticks = value; }
bool getEnableForceFeedback() { return s_state.enableForceFeedback; }
void setEnableForceFeedback(bool value) { s_state.enableForceFeedback = value; }
int getUseJoystick() { return s_state.useJoystick; }
void setUseJoystick(int value) { s_state.useJoystick = value; }
bool getIncludeStationId() { return s_state.includeStationId; }
void setIncludeStationId(bool value) { s_state.includeStationId = value; }
bool getAllowCustomerContact() { return s_state.allowCustomerContact; }
void setAllowCustomerContact(bool value) { s_state.allowCustomerContact = value; }
const wchar_t *getDefaultLocale() { return s_state.defaultLocale.c_str(); }
const wchar_t *getSoundProvider() { return s_state.soundProvider.c_str(); }
bool getUseVulkan() { return s_state.useVulkan; }
void setUseVulkan(bool value)
{
    if (value != s_state.useVulkan)
        s_state.rendererChosen = true;   // a change is a choice (and stays one if it is changed back)
    s_state.useVulkan = value;
}
void dropUnavailableVulkan()
{
    if (!s_state.useVulkan) return;   // d3d9 (the file's or the user's): kept
    s_state.useVulkan = false;
    s_state.rendererChosen = false;   // no key written (dropped a stale "vulkan" by writing nothing as well)
}
bool getImprovementsEnabled() { return s_state.improvementsEnabled; }
const VisualQuality::Settings &getVisualQuality() { return s_state.visualQuality; }
void setVisualQuality(const VisualQuality::Settings &value)
{
    for (int k = 0; k < VisualQuality::K_count; ++k)
        setVisualQuality(static_cast<VisualQuality::Key>(k), value[static_cast<VisualQuality::Key>(k)]);
}
void setVisualQuality(VisualQuality::Key key, int value)
{
    if (key >= 0 && key < VisualQuality::K_count)
        s_state.visualQuality[key] = VisualQuality::normalize(key, value);
}

}
