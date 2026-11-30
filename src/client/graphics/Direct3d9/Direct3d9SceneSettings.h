// Direct3d9SceneSettings.h -- the [ClientImprovements] keys of the plugin's visual upgrades, read in one place (improvement, no counterpart in the original).
//
// One struct holds every key of every visual upgrade of the Direct3D 9 plugin (the scene target, MSAA and its switches, SMAA, soft shadows, HDR).  It is
// read once at install (installDevice, Direct3d9Device.cpp) through the plugin's config access, and the upgrades read it through sceneSettings().
//
//   key                    values (what the struct holds)                                                         default
//   renderScale            50 .. 200 percent of the window's size; below 50: 50, above 200: 200; 0 or less (also a word, which reads as 0): 100;
//                          each logged                                                                            100 (off)
//   renderScaleFilter      the word bilinear or bicubic (any case); another word: bicubic, logged.  Read only when the scene target is wanted
//                          (renderScale, msaa, smaa or shadowSoftness not at the default)                         bicubic
//   msaa                   1, 2, 4, 8; another number: the next lower of these (0 and below: 1, above 8: 8), logged   1
//   msaaAlphaToCoverage    0 | 1, read only with msaa above 1                                                     0
//   msaaCentroid           0 | 1, read only with msaa above 1; centroid sampling is not available on this renderer: a request is kept in
//                          centroidRequested and logged as unavailable, nothing else follows from it              0
//   smaa                   not 0: on.  aa=smaa is the same (a word, read only when the key is set; another word is logged and ignored)   0
//   shadowSoftness         0 .. 4 window pixels; outside clamped, logged                                          0
//   hdr                    not 0: on.  The three keys below are read only with hdr on                             0
//   hdrPaperWhite          nits: 0 = the Windows SDR white level; below 0: 0; 1 .. 79: 80; above 400: 400; each logged   0
//   hdrHighlights          not 0: on                                                                              0
//   hdrPeak                nits: 0 = the display's MaxLuminance; below 0: 0; 1 .. 79: 80; above 10000: 10000; each logged   0
//
// Nothing is read with [ClientImprovements] enabled=0 (the original's path), and nothing is logged with every key at its default.  `enabled` carries that
// key itself (false also when the exe's exports are missing): the environment's test switches of the upgrades obey it (Direct3d9TestSwitches.h).
// The log lines read "Direct3d9 [ClientImprovements] <key>: <text>".
//
// The module itself has no plugin state (no svc, no device): the plugin hands it its config access, a test hands it a configuration of its own
// (tests/dxvk_visuals/k1).
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_SCENESETTINGS_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_SCENESETTINGS_H

#include <cstdarg>
#include <string>

namespace Direct3d9Hdr
{
    struct HdrRequest;   // HdrDisplay.h
}

namespace Direct3d9
{
    struct SceneSettings
    {
        bool enabled = true;              // [ClientImprovements] enabled (default 1); false: nothing else was read, and no test switch is read either
        int scalePercent = 100;
        enum Filter { Bicubic, Bilinear } filter = Bicubic;
        int samples = 1;
        bool alphaToCoverage = false;
        bool centroidRequested = false;   // asked for and logged as unavailable; nothing on this renderer uses it
        bool smaa = false;
        int shadowSoftness = 0;
        bool hdr = false;
        int hdrPaperWhite = 0;
        bool hdrHighlights = false;
        int hdrPeak = 0;

        // true when any upgrade is asked for: renderScale != 100, msaa above 1, smaa, shadowSoftness above 0 or hdr.  False: every upgrade is off
        // and the plugin draws the frame as before.
        bool anyActive() const;
    };

    // the settings read by the last readSceneSettings (all defaults before the first)
    const SceneSettings &sceneSettings();

    // How the settings are read.  getKeyBool / getKeyInt are the exe's ConfigFile exports (a key that is not set answers the default; a word reads as
    // 0 / false).  getWord answers the word of [ClientImprovements] <key> from the configuration the exe read (empty: not set) and names that
    // configuration in `source`.  report writes one log line for <key>.  A NULL getKeyBool or getKeyInt reads nothing (all defaults).
    struct SceneConfigAccess
    {
        bool (__cdecl *getKeyBool)(const char *section, const char *key, bool defaultValue);
        int (__cdecl *getKeyInt)(const char *section, const char *key, int defaultValue);
        std::string (*getWord)(const char *key, std::string &source);
        void (*report)(const char *key, const char *format, va_list ap);
    };

    // reads every key into sceneSettings() (the previous values are dropped first), writing the log lines through access.report
    void readSceneSettings(const SceneConfigAccess &access);

    // The HDR output's request (HdrDisplay.h) of these settings: on = hdr, and paper white, peak and highlights as read and clamped above.  With
    // enabled=0 or hdr=0 every HDR field is at its default, so the request is off with no numbers.  installDevice hands it to Hdr::setRequest
    // (Direct3d9Hdr.h) at every install, before the device is made; nothing else turns the keys into the request.
    Direct3d9Hdr::HdrRequest hdrRequest(const SceneSettings &settings);

    const char *sceneFilterName(SceneSettings::Filter filter);   // "bicubic" / "bilinear"
}

#endif
