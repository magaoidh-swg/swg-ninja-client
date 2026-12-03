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
//   [ClientImprovements] renderer -> useVulkan = (value is "vulkan", any case; the key absent = Vulkan, the default)
//                        anisotropicFiltering, renderScale, renderScaleFilter, msaa, smaa, aa (=smaa: smaa on), shadowSoftness, hdr, hdrHighlights,
//                        hdrPaperWhite, hdrPeak, uiScale -> visualQuality, read as the client reads them (VisualQuality::fromFileValue; these keys without case, as
//                        ConfigFile); a key the file has is written back; every other key of the section is kept and written back verbatim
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
#include <vector>

#include "VisualQuality.h"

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
        bool useVulkan = true;                // x64 only, no original counterpart: [ClientImprovements] renderer (absent / vulkan = Vulkan, the default since; any other word = Direct3D 9)
        bool rendererChosen = false;          // the file has the key, or the user changed the choice: save writes renderer=vulkan | d3d9; an untouched default writes nothing (the client's own default)
        VisualQuality::Settings visualQuality;   // the "Visual quality" page ([ClientImprovements], the plugin's defaults)
        bool visualInFile[VisualQuality::K_count] = {};   // options.cfg had the key (aa=smaa counts as smaa): save() writes it back even at its default
        bool improvementsEnabled = true;                 // [ClientImprovements] enabled (the last value, read as getKeyBool): false = the client improves nothing; the key itself is kept in otherImprovements
        std::vector<std::wstring> otherImprovements;     // the file's other [ClientImprovements] lines (enabled, msaaAlphaToCoverage, ...), written back as they were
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
    long long getGameMemorySizeMb();                      // the figure the Advanced page shows: x86 = getGameMemorySize() / 1 MB; x64 = 75 % of the physical memory, 250 MB .. the address space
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

    // x64 only; the x86 setup has no renderer choice: the renderer the client starts with.  Written by save as
    // "[ClientImprovements] renderer=vulkan | d3d9" into options.cfg (the file swgemu.cfg includes); only once a choice is made (the file had the key
    // or the user changed it): an absent key is Vulkan, the client's default.  load() reads the key (vulkan / d3d9, case-insensitive; any other
    // word is Direct3D 9, as the client treats it).
    bool getUseVulkan();
    void setUseVulkan(bool value);
    // Vulkan cannot run on this machine (the Graphics page greys it out): Direct3D 9 is what the page shows, and a "vulkan" (the file's, or the
    // untouched default) is dropped WITHOUT becoming a choice -- save() then writes no renderer key, so the client's default and its automatic fallback decide
    // (a Vulkan driver installed later is used without a visit to the setup); a file that said d3d9 keeps it.
    void dropUnavailableVulkan();

    // the picture upgrades and the UI scale of the "Visual quality" page (VisualQuality.h).  save() writes a key into [ClientImprovements] when its value
    // is not the plugin's default or options.cfg had the key; an untouched page writes nothing.  The setter stores the values as the plugin would read them
    // (VisualQuality::normalize), so nothing outside the plugin's ranges is ever written.
    bool getImprovementsEnabled();   // options.cfg's [ClientImprovements] enabled (absent = true); the page greys everything out with enabled=0
    const VisualQuality::Settings &getVisualQuality();
    void setVisualQuality(const VisualQuality::Settings &value);
    void setVisualQuality(VisualQuality::Key key, int value);
}

#endif
