// ClientImprovements.h -- the [ClientImprovements] section of the improved client.
//
//
// One reader for the keys the exe-side improvements share.  `enabled` (default 1) switches them all: 0 turns every improvement off.  Each improvement also has
// its own key (default 1):
//   gpuSkinning                 SoftwareBlendSkeletalShaderPrimitive::configureGpuSkinning
//   parallelLoading             ParallelLoadingOptions::fromConfig (AsynchronousLoaderTreeFile::install)
//   boundedCaches               BoundedCaches::isEnabledIn (DllExportBridge::getKeyInt, Game::install)
//   safeTeardown                ClientProceduralTerrainAppearance::configureSafeTeardown (SetupClientTerrain::install): the terrain chunk worker stops before its
//                               terrain object is torn down
//   d3d9Ex                      read by the graphics plugin (recon_s207_r.dll) through the exe's ConfigFile::getKeyBool export: the DLL cannot link this library,
//   d3d9ExFlipModel             so Direct3d9Ex.cpp reads `enabled` and its keys itself, with the same defaults
//   d3d9ExKeepSwapChain         (plugin, sub-key of d3d9Ex): no ResetEx for an S_PRESENT_MODE_CHANGED whose display mode did not change
//   d3d9ExNoDirectDraw          (plugin, sub-key of d3d9Ex): the video memory size from DXGI, no DirectDraw object (ddraw's trim callback crash)
//   d3d9ExRetryCreate           (plugin, sub-key of d3d9Ex): CreateDeviceEx failed for every format (a Direct3D object made while the display was gone): a new object
//                               once the display is there and the device search again (bounded), instead of the plain device for the session
//   framePacing                 HighFrameRate::readSettings (src/shared/foundation): the high resolution waitable timer of Clock::limitFrameRate
//   dpiAware                    ClientMain (DpiAwareness::apply, src/shared/foundation): a per monitor DPI aware process, so the window is not stretched on a scaled display;
//                               the plugin reads `enabled` and `dpiAware` itself through the exe's ConfigFile::getKeyBool export (Direct3d9Device.cpp positionWindow's frame)
//   shaderCache                 read by the graphics plugin (Direct3d9ShaderBuild.cpp readConfig, through the exe's ConfigFile::getKeyBool export, like d3d9Ex): the
//                               compiled vertex programs kept in %LOCALAPPDATA%\SwgClientReconstructed\ShaderCache
//   fastRendering               read by the graphics plugin through the exe's ConfigFile::getKeyBool export (Direct3d9StateCache.cpp readConfig): the device calls that
//                               would set the value the device already holds are left out
//   smoothPlay                  Game::install (installSmoothPlay, src/client/game/core/Game.cpp): fewer long frames during play -- the "[perf]" samples read the process
//                               on the probe's thread, the asynchronous loader's callbacks of a frame of play stop after 8 ms, the UI string keys' thread cache
//   fastLoadingScreen           LoadingScreenPace::install (src/client/game/loadingScreenPace, from Game::install): the loading frames are not paced by the frame rate limit
//   fastAlters                  Game::install (installFastAlters -> FastAlters::setOn, src/shared/fastAlters): the objects' per-frame alters cost less CPU (the next
//                               frame's alters in a list instead of the schedule map, cached slot lookups and flags); the same objects, order and results
//   gpuBatchSkinning            FullGeometrySkeletalAppearanceBatchRenderer::configureGpuBatchSkinning (SetupClientSkeletalAnimationFull::install): the batch renderer's
//                               distant characters skinned on the GPU (the palette path of gpuSkinning, which it needs) instead of the CPU skinning and world space fill
//   cachedShadowVolumes         ShadowVolume::configureCache (ShadowVolume::install, the process-wide ConfigFile): the extruded shadow volumes kept while the face tests
//                               of the light direction do not change
//   fastAppearances             SkeletalAppearance2::configureFastAppearances (SetupClientSkeletalAnimationFull::install): the level of detail kept as long in real time as
//                               at 30 frames a second, the sorter's draws leave out the light list / alpha fade calls the plugin already holds (clientGraphics/FastAppearances.h)
//   fastMessagePump             FrameStartImprovements::install (src/shared/foundation, from ClientMain): Os::update's pump takes a message with one
//                               PeekMessage(PM_REMOVE) instead of PeekMessage(PM_NOREMOVE) + GetMessage; the same messages in the same frame (an empty queue: the same
//                               single PeekMessage as v1.0)
//   fastFpuControl              FrameStartImprovements::install -> X87ControlWordShadow: X87::controlWord answers the main thread's reads from an exact shadow instead of
//                               an fnstcw call; an fldcw of the word in force is left out
//   fastGroundLoad              FastGroundLoad::install (src/client/game/fastGroundLoad, from Game::install; GroundLoadWork::setOn for the shared libraries): the work of a
//                               ground scene's loading -- the cache list walked on a thread of its own from the scene's set up, the collision buckets' triangle tests
//                               on worker threads; the same calls and results in the same order
//   fastObjectWork              Game::install (installFastAlters -> FastAlters::setObjectWorkOn, src/shared/fastAlters): the work each object's alter really does,
//                               left out where it gives the answer it gave before (a creature's ground height reused on the same chunk geometry, inline DPVS matrix checks;
//                               the DPVS matrix updates themselves are not coalesced: that would change the order of the dpvs.dll calls)
//   fastCollision               ShaderPrimitiveSetTemplate::install -> FastCollision::configure (src/shared/collision/fastCollision): the mesh collision tests run the
//                               original triangle test only on the triangles a conservative bounding volume tree cannot rule out (the same results, bit for bit)
//   fastCharacterSheet          ClientMain -> SwgCuiCharacterSheet::setShowOnAnswer (src/client/swgUserInterface/character): the character sheet's first opening of a
//                               session is shown once the server's CharacterSheetResponseMessage has filled it, instead of after the original's fixed 2 s wait (the 2 s
//                               still show it when no answer comes)
// and four keys that hold a number:
//   frameRateLimit              getFrameRateLimit below (HighFrameRate::readSettings): the frame rate limit; absent / auto = the display's refresh rate (at most
//                               144); 30 = the original's (the high frame rate improvement off)
//   maxFrameLatency             read by the graphics plugin (Direct3d9Ex.cpp readConfig, through the exe's ConfigFile::getKeyInt export) with d3d9Ex: the 9Ex device's
//                               maximum frame latency (default 1; 0 = the driver's default); getMaxFrameLatency below answers what the plugin does with it
//   fastLoadingScreenFrameRate  getFastLoadingScreenFrameRate below: the limit of the loading screen's frames while fastLoadingScreen is on (default 240)
//   anisotropicFiltering        (plugin: Direct3d9Anisotropic.cpp reads `enabled` and the key itself through the exe's ConfigFile::getKeyBool / getKeyInt
//                               exports, with the same defaults): the D3DSAMP_MAXANISOTROPY of the textures of 3D world surfaces; default 16, 0 or 1 = the original
//                               filters; the plugin clamps it to the device's MaxAnisotropy
// Every function here only reads the ConfigFile (applyEnvironmentSwitch / applyEnvironmentValue add one entry).
// and uiScale (not in describe(): UiScale logs its own line, "UiScale: ..."):
//   uiScale                     getUiScale below (ClientMain -> UiScale::setRequestedPercent, src/client/userInterface/UiScale.h): the size of the 2D interface in
//                               percent, default 100 (the original's look); the setup program's "Visual quality" page writes it
#ifndef SWG_SHARED_CLIENTIMPROVEMENTS_CLIENTIMPROVEMENTS_H
#define SWG_SHARED_CLIENTIMPROVEMENTS_CLIENTIMPROVEMENTS_H

#include <string>

class ConfigFile;

namespace ClientImprovements
{
    inline constexpr const char *cms_section = "ClientImprovements";
    inline constexpr const char *cms_environmentSwitch = "SWG_CLIENT_IMPROVEMENTS";
    // the test switch of [ClientImprovements] frameRateLimit (applyEnvironmentValue)
    inline constexpr const char *cms_frameRateLimitSwitch = "SWG_CLIENT_FRAME_RATE_LIMIT";
    inline constexpr float cms_maximumFrameRateLimit = 1000.0f;

    // [ClientImprovements] enabled (default 1)
    bool isEnabled(const ConfigFile &config);

    // [ClientImprovements] enabled && <key>, both default 1; <key> is not read when enabled=0
    bool isOn(const ConfigFile &config, const char *key);

    // [ClientImprovements] frameRateLimit.  True when the key holds a number >= 0 (`limit` gets it, at most cms_maximumFrameRateLimit; 0 = no limit);
    // false -- the default, the display's refresh rate -- when it is absent, "auto" / "refresh", negative or not a number (ConfigFile::getKeyFloat's atof would make
    // a word 0, an unlimited client), and when enabled=0 (not read).  The value is ConfigFile::getKeyFloat's.
    bool getFrameRateLimit(const ConfigFile &config, float &limit);

    // [ClientImprovements] maxFrameLatency (default 1), the maximum frame latency the graphics plugin sets on its Direct3D 9Ex device: 0 when enabled=0
    // or d3d9Ex=0 (the plain device: nothing set) or when the key is 0, negative or not a number (ConfigFile::getKeyInt's atoi: the driver's default); at most
    // cms_maximumFrameLatency.  The plugin applies the same rule to the same ConfigFile::getKeyInt value (w31_final_client_improvements_test checks they agree).
    inline constexpr int cms_maximumFrameLatency = 16;
    int getMaxFrameLatency(const ConfigFile &config);

    // [ClientImprovements] fastLoadingScreenFrameRate, the frame rate limit of a loading scene's frames while fastLoadingScreen is on (LoadingScreenPace):
    // default cms_defaultLoadingFrameRate; 0 = none; at most cms_maximumFrameRateLimit; a value that is absent, negative or not a number keeps the default.  -1 when
    // fastLoadingScreen is off (or enabled=0: not read)
    inline constexpr int cms_defaultLoadingFrameRate = 240;
    int getFastLoadingScreenFrameRate(const ConfigFile &config);

    // [ClientImprovements] anisotropicFiltering (default cms_defaultAnisotropicFiltering).  The requested level: 0 when enabled=0 (not read) or when the
    // key is 1 or less (0 / 1 are the original filters; ConfigFile::getKeyInt's strtol makes a word 0 and keeps a negative number, both off), else the key's
    // value.  The plugin reads the same entries (Direct3d9Anisotropic.cpp) and uses min(this, the device's MaxAnisotropy).
    inline constexpr int cms_defaultAnisotropicFiltering = 16;
    int getAnisotropicFiltering(const ConfigFile &config);
    // [ClientImprovements] uiScale (default cms_defaultUiScale = 100, the original's look), the size of the 2D interface in percent: 100 when enabled=0 (not read),
    // when the key is absent, 0, negative or not a number (ConfigFile::getKeyInt's strtol makes a word 0); else clamped to cms_minimumUiScale .. cms_maximumUiScale.
    // The setup program's VisualQuality::normalize(K_uiScale) is the same rule.  UiScale::effectivePercent then keeps the interface's screen at 800 x 600 or more.
    inline constexpr int cms_defaultUiScale = 100;
    inline constexpr int cms_minimumUiScale = 50;
    inline constexpr int cms_maximumUiScale = 200;
    int getUiScale(const ConfigFile &config);


    // Test support: SWG_CLIENT_IMPROVEMENTS=0 or =1 in the environment sets [ClientImprovements] enabled for this run (the switch of the test suite's
    // improvements-off pass, which cannot add -s to every test).  The client calls it right after swgemu.cfg is loaded, so a -s ClientImprovements override on the
    // command line, loaded after it, still decides.  Returns '0' / '1' when it applied the switch, 0 when the variable is unset or not exactly "0" / "1".
    char applyEnvironmentSwitch(ConfigFile &config);

    // Test support: <variable>=<value> in the environment sets [ClientImprovements] <key>=<value> for this run, the same way (after swgemu.cfg, before
    // the command line's -s): SWG_CLIENT_FRAME_RATE_LIMIT=30 runs every client a test suite starts with frameRateLimit=30.  The value must be 1 to 16 letters,
    // digits or dots (no section, line or comment can be injected); returns it when applied, "" when the variable is unset or not such a value.
    std::string applyEnvironmentValue(ConfigFile &config, const char *variable, const char *key);

    // the requested state of every improvement, for the log: "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on,
    // retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on,
    // fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on,
    // fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on".  The maximum frame latency is "off" for 0; frameRateLimit is
    // "off" with enabled=0, else the number or "auto"; fastLoadingScreen has its frame rate in brackets when it is not the default; anisotropicFiltering is <n> or
    // "off".  This is the requested state: an improvement can still fall back at run time, e.g. without a Direct3D 9Ex device or a high resolution timer; each one
    // logs its own outcome.
    std::string describe(const ConfigFile &config);
}

#endif
