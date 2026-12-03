// VisualQuality.cpp -- see VisualQuality.h.
#include "VisualQuality.h"

#include "SetupText.h"

#include <cwchar>
#include <cwctype>
#include <cstddef>

namespace
{
    using VisualQuality::Key;

    struct KeyInfo
    {
        const wchar_t *name;
        int defaultValue;
        bool dxvkOnly;
        bool boolean;
    };

    const KeyInfo s_keys[VisualQuality::K_count] = {
        { L"anisotropicFiltering", 16, false, false },
        { L"renderScale", 100, false, false },
        { L"renderScaleFilter", VisualQuality::cms_filterBicubic, false, false },
        { L"msaa", 1, false, false },
        { L"smaa", 0, false, true },
        { L"shadowSoftness", 0, false, false },
        { L"hdr", 0, true, true },
        { L"hdrHighlights", 0, true, true },
        { L"hdrPaperWhite", 0, true, false },
        { L"hdrPeak", 0, true, false },
        { L"uiScale", 100, false, false },
    };

    // the values each list offers (besides a value the file had); ascending.  renderScale below 100 % is a performance switch (it blurs the scene), not a
    // visual upgrade: not offered, but kept and shown when options.cfg has it
    const int s_anisotropic[] = { 0, 2, 4, 8, 16 };
    const int s_renderScale[] = { 100, 125, 150, 175, 200 };
    const int s_filter[] = { VisualQuality::cms_filterBicubic, VisualQuality::cms_filterBilinear };
    const int s_msaa[] = { 1, 2, 4, 8 };
    const int s_softness[] = { 0, 1, 2, 3, 4 };
    const int s_paperWhite[] = { 0, 80, 100, 120, 160, 203, 240, 280, 320, 400 };
    const int s_peak[] = { 0, 400, 600, 800, 1000, 1500, 2000, 4000, 10000 };
    // the interface sizes offered (UiScale.h: 50 .. 200 %, and at most what keeps the interface's screen at 800 x 600 or more, decided by the client)
    const int s_uiScale[] = { 75, 90, 100, 110, 125, 150, 175, 200 };

    template <size_t N>
    std::vector<int> list(const int (&values)[N])
    {
        return std::vector<int>(values, values + N);
    }

    std::vector<int> offered(Key key)
    {
        switch (key)
        {
        case VisualQuality::K_anisotropicFiltering: return list(s_anisotropic);
        case VisualQuality::K_renderScale: return list(s_renderScale);
        case VisualQuality::K_renderScaleFilter: return list(s_filter);
        case VisualQuality::K_msaa: return list(s_msaa);
        case VisualQuality::K_shadowSoftness: return list(s_softness);
        case VisualQuality::K_hdrPaperWhite: return list(s_paperWhite);
        case VisualQuality::K_hdrPeak: return list(s_peak);
        case VisualQuality::K_uiScale: return list(s_uiScale);
        default: return std::vector<int>();
        }
    }

    int clampNits(int value, int upper)
    {
        if (value <= 0)
            return 0;
        if (value < 80)
            return 80;
        return value > upper ? upper : value;
    }
}

namespace VisualQuality
{

Settings::Settings()
{
    for (int k = 0; k < K_count; ++k)
        value[k] = s_keys[k].defaultValue;
}

bool Settings::operator==(const Settings &o) const
{
    for (int k = 0; k < K_count; ++k)
        if (value[k] != o.value[k])
            return false;
    return true;
}

const wchar_t *keyName(Key key)
{
    return key >= 0 && key < K_count ? s_keys[key].name : L"";
}

int defaultValue(Key key)
{
    return key >= 0 && key < K_count ? s_keys[key].defaultValue : 0;
}

bool dxvkOnly(Key key)
{
    return key >= 0 && key < K_count && s_keys[key].dxvkOnly;
}

bool isBoolean(Key key)
{
    return key >= 0 && key < K_count && s_keys[key].boolean;
}

int normalize(Key key, int value)
{
    switch (key)
    {
    case K_anisotropicFiltering:   // levelFor: 0 and 1 (and below) are the original filters
        return value <= 1 ? 0 : value > 16 ? 16 : value;
    case K_renderScale:            // the scene target (Direct3d9SceneSettings): <= 0 keeps 100; clamped to 50 .. 200
        return value <= 0 ? 100 : value < 50 ? 50 : value > 200 ? 200 : value;
    case K_renderScaleFilter:
        return value == cms_filterBilinear ? cms_filterBilinear : cms_filterBicubic;
    case K_msaa:                   // the next lower power of two, 1 .. 8
        return value >= 8 ? 8 : value >= 4 ? 4 : value >= 2 ? 2 : 1;
    case K_smaa:
    case K_hdr:
    case K_hdrHighlights:
        return value != 0 ? 1 : 0;
    case K_shadowSoftness:
        return value < 0 ? 0 : value > 4 ? 4 : value;
    case K_hdrPaperWhite:          // HDR (Direct3d9SceneSettings): 0 = the Windows SDR white level; 80 .. 400 nits
        return clampNits(value, 400);
    case K_hdrPeak:                // HDR (Direct3d9SceneSettings): 0 = DXGI's MaxLuminance; 80 .. 10000 nits
        return clampNits(value, 10000);
    case K_uiScale:                // the exe's ClientImprovements::getUiScale: <= 0 keeps 100; clamped to 50 .. 200
        return value <= 0 ? 100 : value < 50 ? 50 : value > 200 ? 200 : value;
    default:
        return 0;
    }
}

std::wstring fileWord(const std::wstring &value)
{
    std::wstring v = SetupText::trimRight(SetupText::trimLeft(value));
    if (v.size() >= 2 && v.front() == L'"' && v.back() == L'"')
        v = v.substr(1, v.size() - 2);
    return v;
}

int fileInt(const std::wstring &value)
{
    return static_cast<int>(std::wcstol(fileWord(value).c_str(), nullptr, 0));   // getKeyInt: strtol(value, 0, 0)
}

bool isKey(const std::wstring &fileKey, const wchar_t *name)
{
    return _wcsicmp(SetupText::trimRight(SetupText::trimLeft(fileKey)).c_str(), name) == 0;
}

bool fileBool(const std::wstring &value)
{
    std::wstring v = fileWord(value);
    for (wchar_t &ch : v)
        ch = static_cast<wchar_t>(std::towlower(ch));
    if (v == L"true" || v == L"yes" || v == L"on")
        return true;
    if (v == L"false" || v == L"no" || v == L"off")
        return false;
    return std::wcstol(v.c_str(), nullptr, 0) != 0;
}

bool isKnownKey(const std::wstring &fileKey)
{
    if (isKey(fileKey, L"aa"))
        return true;
    for (int k = 0; k < K_count; ++k)
        if (isKey(fileKey, s_keys[k].name))
            return true;
    return false;
}

int fromFileValue(Key key, const std::wstring &text)
{
    if (key == K_renderScaleFilter)   // a word (improvementWord): any case
        return _wcsicmp(fileWord(text).c_str(), L"bilinear") == 0 ? cms_filterBilinear : cms_filterBicubic;
    return normalize(key, fileInt(text));
}

std::wstring toFileValue(Key key, int value)
{
    if (key == K_renderScaleFilter)
        return value == cms_filterBilinear ? L"bilinear" : L"bicubic";
    return std::to_wstring(normalize(key, value));
}

std::wstring label(Key key, int value)
{
    const std::wstring n = std::to_wstring(value);
    switch (key)
    {
    case K_anisotropicFiltering:
        if (value == 0)
            return L"Off (the original filtering)";
        return n + L"x" + (value == 16 ? L" (default)" : L"");
    case K_renderScale:
        if (value == 100)
            return L"100 % (off)";
        return n + L" %" + (value < 100 ? L" (blurs; a performance setting)" : L"");
    case K_renderScaleFilter:
        return value == cms_filterBilinear ? L"Bilinear" : L"Bicubic (default)";
    case K_msaa:
        return value == 1 ? L"Off" : n + L"x";
    case K_shadowSoftness:
        if (value == 0)
            return L"Off";
        return n + (value == 1 ? L" pixel" : L" pixels");
    case K_hdrPaperWhite:
        if (value == 0)
            return L"Windows SDR white level";
        return n + L" nits" + (value == 203 ? L" (reference white)" : L"");
    case K_hdrPeak:
        if (value == 0)
            return L"The display's own peak";
        return n + L" nits";
    case K_uiScale:
        if (value == 100)
            return L"100 % (the original size)";
        return n + L" %" + (value < 100 ? L" (smaller)" : L" (larger)");
    default:
        return value ? L"On" : L"Off";
    }
}

std::vector<Choice> choices(Key key, int current)
{
    std::vector<Choice> out;
    if (isBoolean(key) || key < 0 || key >= K_count)
        return out;
    std::vector<int> values = offered(key);
    const int c = normalize(key, current);
    bool found = false;
    for (int v : values)
        found = found || v == c;
    if (!found)
    {
        size_t at = 0;
        while (at < values.size() && values[at] < c)
            ++at;
        values.insert(values.begin() + static_cast<std::ptrdiff_t>(at), c);
    }
    for (int v : values)
        out.push_back(Choice{ v, label(key, v) });
    return out;
}

bool enabled(Key key, const Settings &s, bool dxvk, bool improvementsOn)
{
    if (!improvementsOn)
        return false;
    if (dxvkOnly(key) && !dxvk)
        return false;
    switch (key)
    {
    case K_renderScaleFilter:
        return s[K_renderScale] != 100;
    case K_smaa:                   // with msaa 2x or more the client does not run SMAA and refuses the soft shadow edges (each with a log line),
    case K_shadowSoftness:         // so the page greys them; their values stay in options.cfg
        return s[K_msaa] < 2;
    case K_hdrHighlights:
    case K_hdrPaperWhite:
    case K_hdrPeak:
        return s[K_hdr] != 0;
    default:
        return true;
    }
}

const wchar_t *introText()
{
    return L"Changes take effect the next time the client starts.";
}

std::wstring rendererText(bool dxvk, bool dxvkUsable, bool improvementsOn)
{
    if (!improvementsOn)
        return L"options.cfg turns every client improvement off ([ClientImprovements] enabled=0): nothing on this page applies.";
    if (dxvk)
        return L"Vulkan (DXVK) renderer: every setting on this page applies.";
    if (!dxvkUsable)
        return L"Vulkan (DXVK) is not available on this machine: HDR is not offered; the other settings apply.";
    return L"Direct3D 9 renderer: HDR needs Vulkan (DXVK) (Graphics page); the other settings apply.";
}

const wchar_t *tabText()
{
    return L"Visual quality";
}

}
