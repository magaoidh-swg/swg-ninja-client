// VisualQuality.h -- improvement, no original counterpart: the picture upgrades of the x64 client that
// the setup's "Visual quality" page edits.
//
// The keys are the plugin's [ClientImprovements] keys; their meanings, defaults and ranges are those the plugin reads in one place
// (Direct3d9SceneSettings), and of anisotropicFiltering
// (Direct3d9Anisotropic.cpp + AnisotropicFiltering.h levelFor):
//
//   key                   default    the plugin's reading (what normalize() returns)
//   anisotropicFiltering  16         <= 1: off (written 0); above 16: 16 (the most any Direct3D 9 device allows; the plugin clamps to the device)
//   renderScale           100        <= 0 (or a word): 100; below 50: 50; above 200: 200
//   renderScaleFilter     bicubic    the word "bilinear" (any case), else bicubic; read only with the scene target on
//   msaa                  1          the next lower of 1 / 2 / 4 / 8 (0 and below: 1; above 8: 8)
//   smaa (or aa=smaa)     0          not 0: on
//   shadowSoftness        0          0 .. 4, clamped
//   hdr                   0          not 0: on (an HDR swapchain where Windows HDR is on for the window's monitor)           (DXVK only)
//   hdrHighlights         0          not 0: on; read only with hdr                                                           (DXVK only)
//   hdrPaperWhite         0          0 = the Windows SDR white level; below 0: 0; 1 .. 79: 80; above 400: 400 (nits)        (DXVK only)
//   hdrPeak               0          0 = the display's MaxLuminance; below 0: 0; 1 .. 79: 80; above 10000: 10000 (nits)      (DXVK only)
//   uiScale               100        <= 0 (or a word): 100; below 50: 50; above 200: 200 (percent; read by the exe, ClientImprovements::getUiScale)
//
// The first rule of these upgrades: every upgrade stays at its default (off; anisotropic filtering at its shipped 16x) unless the player chooses otherwise, and an
// untouched page writes nothing (Options::save writes a key only when it differs from the default or the file already had it).
#ifndef SWG_CLIENT_SETUP_VISUAL_QUALITY_H
#define SWG_CLIENT_SETUP_VISUAL_QUALITY_H

#include <string>
#include <vector>

namespace VisualQuality
{
    enum Key
    {
        K_anisotropicFiltering,
        K_renderScale,
        K_renderScaleFilter,   // value: 0 = bicubic, 1 = bilinear
        K_msaa,
        K_smaa,                // value: 0 | 1
        K_shadowSoftness,
        K_hdr,                 // value: 0 | 1
        K_hdrHighlights,       // value: 0 | 1
        K_hdrPaperWhite,
        K_hdrPeak,
        K_uiScale,             // the 2D interface's size in percent (the exe reads it: src/client/userInterface/UiScale.h)
        K_count
    };

    const int cms_filterBicubic = 0;
    const int cms_filterBilinear = 1;

    // the values the page edits, one int per key (the defaults are the plugin's)
    struct Settings
    {
        int value[K_count];
        Settings();
        int &operator[](Key k) { return value[k]; }
        int operator[](Key k) const { return value[k]; }
        bool operator==(const Settings &o) const;
        bool operator!=(const Settings &o) const { return !(*this == o); }
    };

    const wchar_t *keyName(Key key);              // "anisotropicFiltering" ...
    int defaultValue(Key key);
    bool dxvkOnly(Key key);                       // the four HDR keys: the HDR swapchain exists on DXVK only
    bool isBoolean(Key key);                      // smaa, hdr, hdrHighlights: a check box, not a list
    int normalize(Key key, int value);            // the value the plugin would use for `value` (see the table above)
    int fromFileValue(Key key, const std::wstring &text);   // a value as options.cfg has it, read like the client's ConfigFile (fileWord, then strtol base 0
                                                            // as getKeyInt: "0x10" = 16, "010" = 8); renderScaleFilter: the word
    std::wstring toFileValue(Key key, int value); // the text save() writes ("bilinear"; numbers in decimal)

    // the client's ConfigFile reading of a line (src/shared/config/ConfigFile.cpp): the key and the value trimmed, one pair of quotes around the value removed, keys
    // compared without case
    std::wstring fileWord(const std::wstring &value);
    int fileInt(const std::wstring &value);
    bool isKey(const std::wstring &fileKey, const wchar_t *name);
    bool isKnownKey(const std::wstring &fileKey);   // one of the page's keys, or aa
    bool fileBool(const std::wstring &value);       // getKeyBool: true / yes / on, false / no / off, else strtol base 0 != 0

    // the choices of a list (not for the boolean keys): value and label, ascending; `current` (normalised) is added with its own label when it is not one of them,
    // so a value the file had (e.g. renderScale=133) is shown and kept rather than replaced
    struct Choice
    {
        int value;
        std::wstring label;
    };
    std::vector<Choice> choices(Key key, int current);
    std::wstring label(Key key, int value);

    // which controls of the page are usable: nothing with [ClientImprovements] enabled=0; the HDR keys need Vulkan (DXVK) chosen and usable (every other upgrade
    // and uiScale work on both renderers); the scaling filter only matters away from 100 %; the HDR details only with hdr on
    bool enabled(Key key, const Settings &s, bool dxvk, bool improvementsOn);

    // the page's fixed texts
    const wchar_t *introText();                    // "... take effect the next time the client starts."
    std::wstring rendererText(bool dxvk, bool dxvkUsable, bool improvementsOn);
    const wchar_t *tabText();                      // "Visual quality"
}

#endif
