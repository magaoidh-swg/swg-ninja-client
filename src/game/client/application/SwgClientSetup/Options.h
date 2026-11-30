// Options.h -- the game options SwgClientSetup edits and writes to options.cfg (SWGEmu_Setup.exe 0.0.171.845).
//
// options.cfg is a ConfigFile fragment the client includes from its main cfg (".include "options.cfg"" in swgemu.cfg). The tool owns it:
// load() parses the file it wrote before, save() rewrites it completely ("Please do not edit this auto-generated file"). The file is opened
// relative to the current directory (the client directory: LaunchPad starts the tool there).
//
// Keys read (section: key -> option; v = wcstol(value, 0, 10)):
//   [ClientAudio]       disable, disableMiles -> disableMiles = (v == 1); soundProvider -> value without '"'
//   [ClientDirectInput] useJoysticks (v == 1), enableForceFeedback (v == 1), useJoystick = v (reset to 0 when >= number of joysticks),
//                       then -- missing break in the original -- every [ClientGame] key below is also accepted here
//   [ClientGame]        preloadWorldSnapshot -> disableWorldPreloading = (v == 0); disableFileCaching (v == 1); skipIntro (v == 1);
//                       anonymousCrashReports -> includeStationId = (v == 0); allowCustomerContact (v == 1)
//   [ClientGraphics]    disableOptionTag=DOT3 / =HIQL -> disableBumpMapping / disableMultiPass = true; useHardwareMouseCursor ->
//                       disableHardwareMouseCursor = (v == 0); discardHighestMipMapLevels -> lowDetailTextures (v == 1);
//                       discardHighestNormalMipMapLevels -> lowDetailNormalMaps (v == 1); screenWidth / screenHeight = v; windowed (v == 1);
//                       borderlessWindow (v == 1); alwaysSetMouseCursor -> disableFastMouseCursor = (v == 0) [sic, see ClientUserInterface];
//                       useSafeRenderer (v == 1)
//   [ClientObject/DetailAppearanceTemplate] skipL0 -> lowDetailMeshes (v == 1)
//   [ClientSkeletalAnimation] skipL0 -> lowDetailCharacters (v == 1); lodManagerEnable -> disableLodManager = (v == 0)
//   [ClientUserInterface] alwaysSetMouseCursor -> disableFastMouseCursor = (v == 1)
//   [ClientTerrain]     dot3Terrain -> disableBumpMapping = (v == 0)
//   [ClientTextureRenderer] disableTextureBaking (v == 1)
//   [Direct3d9]         maxPixelShaderVersion = 0 / 0x0101 / 0x0104 / 0x0200 -> shader override (0,0) (1,1) (1,4) (2,0);
//                       disableVertexAndPixelShaders -> (0,0); allowTearing (v == 1); fullscreenRefreshRate = v
//   [SharedFile]        enableAsynchronousLoader -> disableAsynchronousLoader = (v == 0)
//   [SharedFoundation]  screenWidth, screenHeight, windowed (as in ClientGraphics)
//   [SharedGame]        defaultLocale (en|ja, else en), fontLocale (en|j5, else en); either key marks the locale as set
//   [SharedUtility]     disableFileCaching (v == 1)
// Section [ClientObject] is recognised and ignored; unknown sections and keys are ignored. Lines are trimmed, '#' at the start is a comment,
// key and value are split at the first '=' and not trimmed.
//
// Keys written by save: see Options.cpp. The values that depend on the machine come from HardwareInfo: rasterMajor (7 with a
// pixel-shader override and pixel shaders, else 6; 5 for the safe renderer), cache=misc/cache_small|medium|large.iff (< 256 MB, < 512 MB,
// else) and the [ClientDirectInput] block (only with joysticks).
#ifndef SWG_CLIENT_SETUP_OPTIONS_H
#define SWG_CLIENT_SETUP_OPTIONS_H

#include <string>

namespace Options
{
    struct State
    {
        int screenWidth = 1024;
        int screenHeight = 768;
        int maxShaderMajor = -1;
        int maxShaderMinor = -1;
        bool useJoysticks = true;
        bool enableForceFeedback = true;
        bool disableMiles = false;
        bool disableWorldPreloading = false;
        bool disableBumpMapping = false;
        bool disableHardwareMouseCursor = false;
        bool lowDetailTextures = false;
        bool lowDetailNormalMaps = false;
        bool disableMultiPass = false;
        bool allowTearing = false;
        bool disableFastMouseCursor = false;
        bool useSafeRenderer = false;
        bool lowDetailMeshes = false;
        bool lowDetailCharacters = false;
        bool disableFileCaching = false;
        bool disableAsynchronousLoader = false;
        bool windowed = false;
        bool borderlessWindow = false;
        int fullscreenRefreshRate = 0;
        bool disableTextureBaking = false;
        bool disableLodManager = false;
        bool skipIntro = false;
        bool allowCustomerContact = false;
        bool includeStationId = false;
        bool localeSet = false;
        int useJoystick = 0;
        std::wstring soundProvider = L"Windows Speaker Configuration";
        std::wstring defaultLocale = L"en";
        std::wstring fontLocale = L"en";
    };

    State &state();
    void reset();   // the state of a freshly started program (tests)

    const wchar_t *getFileName();                         // "options.cfg"
    void load(int localeIndex, const std::wstring &fileName = getFileName());   // localeIndex: 0 = English, 1 = Japanese
    bool save(const std::wstring &fileName = getFileName());
    std::wstring getUserInformationText();                // "User Info Version: 1"
    void setDefaultLocaleIndex(int localeIndex);
    void setDefaultLocale(const std::wstring &locale);
    void setFontLocale(const std::wstring &locale);
    void setSoundProvider(const wchar_t *provider);
    int getGameMemorySize();                              // bytes: 75 % of physical memory, clamped to 250 MB .. 2000 MB

    // accessors of the original
    int getScreenWidth();
    void setScreenWidth(int value);
    int getScreenHeight();
    void setScreenHeight(int value);
    int getFullscreenRefreshRate();
    void setFullscreenRefreshRate(int value);
    bool getDisableHardwareMouseCursor();
    void setDisableHardwareMouseCursor(bool value);
    bool getDisableBumpMapping();
    void setDisableBumpMapping(bool value);
    int getMaxShaderMajorVersion();
    int getMaxShaderMinorVersion();
    void setMaxShaderVersion(int major, int minor);
    bool getLowDetailTextures();
    void setLowDetailTextures(bool value);
    bool getLowDetailNormalMaps();
    void setLowDetailNormalMaps(bool value);
    bool getWindowed();
    void setWindowed(bool value);
    bool getBorderlessWindow();
    void setBorderlessWindow(bool value);
    bool getDisableMultiPass();
    void setDisableMultiPass(bool value);
    bool getAllowTearing();
    void setAllowTearing(bool value);
    bool getDisableFastMouseCursor();
    void setDisableFastMouseCursor(bool value);
    bool getUseSafeRenderer();
    void setUseSafeRenderer(bool value);
    bool getDisableMiles();
    void setDisableMiles(bool value);
    bool getDisableWorldPreloading();
    void setDisableWorldPreloading(bool value);
    bool getLowDetailCharacters();
    void setLowDetailCharacters(bool value);
    bool getLowDetailMeshes();
    void setLowDetailMeshes(bool value);
    bool getDisableFileCaching();
    void setDisableFileCaching(bool value);
    bool getDisableAsynchronousLoader();
    void setDisableAsynchronousLoader(bool value);
    bool getDisableTextureBaking();
    void setDisableTextureBaking(bool value);
    bool getDisableLodManager();
    void setDisableLodManager(bool value);
    bool getSkipIntro();
    void setSkipIntro(bool value);
    bool getUseJoysticks();
    void setUseJoysticks(bool value);
    bool getEnableForceFeedback();
    void setEnableForceFeedback(bool value);
    int getUseJoystick();
    void setUseJoystick(int value);
    bool getIncludeStationId();
    void setIncludeStationId(bool value);
    bool getAllowCustomerContact();
    void setAllowCustomerContact(bool value);
    const wchar_t *getDefaultLocale();
    const wchar_t *getSoundProvider();
}

#endif
