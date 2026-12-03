// dxv_vq_options_test.cpp -- the "Visual quality" keys in options.cfg (SwgClientSetup's Options + VisualQuality).
//
//   * the plugin's reading: VisualQuality::normalize / fromFileValue against a table of the plugin's own rules (Direct3d9SceneSettings, the plugin's
//     settings module; AnisotropicFiltering.cpp levelFor with a 16x device) -- written here independently, value by value, not by calling the code under test
//   * the lists: every value a list offers is one the plugin uses unchanged, and inside its range; a file value that is not in the list is added (shown and kept)
//   * the first rule of the upgrades: an untouched page writes nothing -- the file is byte for byte the one written without the page
//   * every key changed is written into [ClientImprovements] (after renderer), and the file loads back to the same settings and saves to the same bytes
//   * a key the file had is written back even at its default; out-of-range values in the file are written back as the plugin reads them; aa=smaa
//   * [ClientImprovements] enabled is read as the client reads a bool (the page greys everything out with enabled=0) and kept on save
//   * the setter cannot store a value outside the ranges
//   * the client's reader (ConfigFile, the class the plugin reads its keys through) finds the keys in the written file via swgemu.cfg's .include
//   * uiScale (the exe's key, not the plugin's): its range, the list around 100 %, both renderers, written and read back like the others
#include "ConfigFile.h"
#include "Options.h"
#include "SetupTestSupport.h"
#include "VisualQuality.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <string>

namespace
{
    using namespace VisualQuality;

    std::string readText(const std::wstring &path)
    {
        const std::vector<unsigned char> bytes = SetupTest::readFile(path);
        std::string text;   // the setup writes text-mode files (CRLF): compared with LF
        for (unsigned char c : bytes)
            if (c != '\r')
                text.push_back(static_cast<char>(c));
        return text;
    }

    std::string saved(const SetupTest::TempDirectory &dir, const wchar_t *name = L"out.cfg")
    {
        SETUP_CHECK(Options::save(dir.file(name)));
        return readText(dir.file(name));
    }

    void loadText(const SetupTest::TempDirectory &dir, const std::string &text, const wchar_t *name = L"in.cfg")
    {
        SETUP_CHECK(SetupTest::writeFile(dir.file(name), text));
        Options::reset();
        Options::load(0, dir.file(name));
    }

    std::string narrow(const std::wstring &w)
    {
        std::string out;   // the keys and values are ASCII
        for (wchar_t c : w)
            out.push_back(static_cast<char>(c));
        return out;
    }

    // the plugin's rules, restated (see the head of the file)
    int pluginValue(Key key, int v)
    {
        switch (key)
        {
        case K_anisotropicFiltering: return v <= 1 ? 0 : (v < 16 ? v : 16);                       // levelFor(true, v, 16, true); 0 = off
        case K_renderScale: return v <= 0 ? 100 : v < 50 ? 50 : v > 200 ? 200 : v;
        case K_msaa: return v >= 8 ? 8 : v >= 4 ? 4 : v >= 2 ? 2 : 1;
        case K_shadowSoftness: return v < 0 ? 0 : v > 4 ? 4 : v;
        case K_smaa: case K_hdr: case K_hdrHighlights: return v != 0;
        case K_hdrPaperWhite: return v < 0 ? 0 : (v > 0 && v < 80) ? 80 : v > 400 ? 400 : v;
        case K_hdrPeak: return v < 0 ? 0 : (v > 0 && v < 80) ? 80 : v > 10000 ? 10000 : v;
        case K_renderScaleFilter: return v == cms_filterBilinear ? cms_filterBilinear : cms_filterBicubic;
        case K_uiScale: return v <= 0 ? 100 : v < 50 ? 50 : v > 200 ? 200 : v;                     // the exe's ClientImprovements::getUiScale
        default: return -12345;
        }
    }

    bool inRange(Key key, int v)
    {
        switch (key)
        {
        case K_anisotropicFiltering: return v == 0 || (v >= 2 && v <= 16);
        case K_renderScale: return v >= 50 && v <= 200;
        case K_renderScaleFilter: return v == cms_filterBicubic || v == cms_filterBilinear;
        case K_msaa: return v == 1 || v == 2 || v == 4 || v == 8;
        case K_shadowSoftness: return v >= 0 && v <= 4;
        case K_smaa: case K_hdr: case K_hdrHighlights: return v == 0 || v == 1;
        case K_hdrPaperWhite: return v == 0 || (v >= 80 && v <= 400);
        case K_hdrPeak: return v == 0 || (v >= 80 && v <= 10000);
        case K_uiScale: return v >= 50 && v <= 200;
        default: return false;
        }
    }

    void testRules()
    {
        // the defaults are the plugin's (rule 1: every upgrade off; anisotropic filtering at its shipped 16x)
        const Settings d;
        SETUP_CHECK_EQ(16LL, d[K_anisotropicFiltering]);
        SETUP_CHECK_EQ(100LL, d[K_renderScale]);
        SETUP_CHECK_EQ(static_cast<long long>(cms_filterBicubic), d[K_renderScaleFilter]);
        SETUP_CHECK_EQ(1LL, d[K_msaa]);
        for (Key k : { K_smaa, K_shadowSoftness, K_hdr, K_hdrHighlights, K_hdrPaperWhite, K_hdrPeak })
            SETUP_CHECK_EQ(0LL, d[k]);
        SETUP_CHECK_EQ(100LL, d[K_uiScale]);   // the original's interface size
        // only the four HDR keys need DXVK (the HDR swapchain); every other upgrade and the UI scale work on the system's Direct3D 9 as well
        for (int k = 0; k < K_count; ++k)
            SETUP_CHECK_EQ(static_cast<long long>(k >= K_hdr && k <= K_hdrPeak), static_cast<long long>(dxvkOnly(static_cast<Key>(k))));

        // the key names are the plugin's
        const char *names[K_count] = { "anisotropicFiltering", "renderScale", "renderScaleFilter", "msaa", "smaa", "shadowSoftness", "hdr", "hdrHighlights",
                                       "hdrPaperWhite", "hdrPeak", "uiScale" };
        for (int k = 0; k < K_count; ++k)
            SETUP_CHECK_EQ(std::string(names[k]), narrow(keyName(static_cast<Key>(k))));

        // normalize == the plugin's rule on every value of a wide sweep, and the result is always inside the range
        const int probes[] = { INT_MIN, -100000, -1, 0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 32, 49, 50, 51, 79, 80, 81, 99, 100, 133, 199, 200, 201, 203, 399, 400,
                               401, 1000, 9999, 10000, 10001, INT_MAX };
        for (int k = 0; k < K_count; ++k)
            for (int v : probes)
            {
                const Key key = static_cast<Key>(k);
                const int n = normalize(key, v);
                if (n != pluginValue(key, v) || !inRange(key, n))
                {
                    std::printf("normalize(%ls, %d) = %d, the plugin: %d\n", keyName(key), v, n, pluginValue(key, v));
                    SETUP_CHECK(false);
                }
            }

        // the file's text: getKeyInt's reading (decimal, a word is 0), the filter a word in any case
        SETUP_CHECK_EQ(4LL, fromFileValue(K_msaa, L"4"));
        SETUP_CHECK_EQ(2LL, fromFileValue(K_msaa, L"3"));
        SETUP_CHECK_EQ(1LL, fromFileValue(K_msaa, L"many"));
        SETUP_CHECK_EQ(100LL, fromFileValue(K_renderScale, L"big"));
        SETUP_CHECK_EQ(200LL, fromFileValue(K_renderScale, L"300"));
        SETUP_CHECK_EQ(0LL, fromFileValue(K_anisotropicFiltering, L"1"));
        SETUP_CHECK_EQ(static_cast<long long>(cms_filterBilinear), fromFileValue(K_renderScaleFilter, L"Bilinear"));
        SETUP_CHECK_EQ(static_cast<long long>(cms_filterBilinear), fromFileValue(K_renderScaleFilter, L" bilinear "));
        SETUP_CHECK_EQ(static_cast<long long>(cms_filterBicubic), fromFileValue(K_renderScaleFilter, L"nearest"));
        // ConfigFile's reading: strtol base 0 (hex, octal), one pair of quotes and the blanks around the value removed
        SETUP_CHECK_EQ(16LL, fromFileValue(K_anisotropicFiltering, L"0x10"));
        SETUP_CHECK_EQ(8LL, fromFileValue(K_anisotropicFiltering, L"010"));
        SETUP_CHECK_EQ(4LL, fromFileValue(K_msaa, L"\"4\""));
        SETUP_CHECK_EQ(4LL, fromFileValue(K_msaa, L" 4 "));
        SETUP_CHECK_EQ(4LL, fromFileValue(K_msaa, L"4abc"));
        SETUP_CHECK_EQ(static_cast<long long>(cms_filterBilinear), fromFileValue(K_renderScaleFilter, L"\"bilinear\""));
        SETUP_CHECK(isKey(L"MSAA ", L"msaa") && !isKey(L"msaa2", L"msaa") && isKnownKey(L"AA") && !isKnownKey(L"enabled"));
        SETUP_CHECK_EQ(std::wstring(L"bilinear"), toFileValue(K_renderScaleFilter, cms_filterBilinear));
        SETUP_CHECK_EQ(std::wstring(L"bicubic"), toFileValue(K_renderScaleFilter, cms_filterBicubic));
        SETUP_CHECK_EQ(std::wstring(L"400"), toFileValue(K_hdrPaperWhite, 9000));

        // the lists: only values the plugin uses unchanged; the default is offered; ascending; no list for the check boxes
        for (int k = 0; k < K_count; ++k)
        {
            const Key key = static_cast<Key>(k);
            if (isBoolean(key))
            {
                SETUP_CHECK(choices(key, 0).empty());
                continue;
            }
            const std::vector<Choice> list = choices(key, defaultValue(key));
            SETUP_CHECK(list.size() >= 2);
            bool hasDefault = false;
            for (size_t i = 0; i < list.size(); ++i)
            {
                SETUP_CHECK(inRange(key, list[i].value));
                SETUP_CHECK_EQ(static_cast<long long>(list[i].value), normalize(key, list[i].value));
                SETUP_CHECK(!list[i].label.empty());
                if (i > 0)
                    SETUP_CHECK(list[i - 1].value < list[i].value);
                hasDefault = hasDefault || list[i].value == defaultValue(key);
            }
            SETUP_CHECK(hasDefault);
            // a value from the file that is not offered: added in its place, once; an out-of-range one is added as the plugin reads it
            for (int v : { 133, 3, 250, -5, 7000 })
            {
                const std::vector<Choice> with = choices(key, v);
                int matches = 0;
                for (size_t i = 0; i < with.size(); ++i)
                {
                    SETUP_CHECK(inRange(key, with[i].value));
                    if (i > 0)
                        SETUP_CHECK(with[i - 1].value < with[i].value);
                    matches += with[i].value == normalize(key, v);
                }
                SETUP_CHECK_EQ(1LL, matches);
            }
        }
        // renderScale below 100 % (a performance setting that blurs) is not offered, but a file's 50 / 75 is shown
        SETUP_CHECK_EQ(100LL, choices(K_renderScale, 100).front().value);
        SETUP_CHECK_EQ(75LL, choices(K_renderScale, 75).front().value);
        SETUP_CHECK(choices(K_renderScale, 75).front().label.find(L"blur") != std::wstring::npos);
        // the UI scale offers smaller and larger sizes around 100 %, all inside the client's 50 .. 200 %, labelled as such; a file's 133 is shown and kept
        {
            const std::vector<Choice> ui = choices(K_uiScale, 100);
            SETUP_CHECK(ui.front().value < 100 && ui.back().value > 100 && ui.back().value <= 200 && ui.front().value >= 50);
            for (const Choice &c : ui)
                SETUP_CHECK(c.label.find(c.value == 100 ? L"original" : c.value < 100 ? L"smaller" : L"larger") != std::wstring::npos);
            SETUP_CHECK_EQ(std::wstring(L"100 % (the original size)"), label(K_uiScale, 100));
            SETUP_CHECK_EQ(std::wstring(L"150 % (larger)"), label(K_uiScale, 150));
            const std::vector<Choice> kept = choices(K_uiScale, 133);
            SETUP_CHECK(std::any_of(kept.begin(), kept.end(), [](const Choice &c) { return c.value == 133; }));
        }
        SETUP_CHECK_EQ(125LL, fromFileValue(K_uiScale, L"0x7d"));
        SETUP_CHECK_EQ(100LL, fromFileValue(K_uiScale, L"big"));
        SETUP_CHECK_EQ(200LL, fromFileValue(K_uiScale, L"400"));
        SETUP_CHECK_EQ(50LL, fromFileValue(K_uiScale, L"10"));

        // which controls are usable
        Settings s;
        // without DXVK: everything but the HDR keys (and the filter at 100 %)
        SETUP_CHECK(enabled(K_anisotropicFiltering, s, false, true) && enabled(K_renderScale, s, false, true) && enabled(K_msaa, s, false, true) &&
                    enabled(K_smaa, s, false, true) && enabled(K_shadowSoftness, s, false, true));
        for (int k = K_hdr; k <= K_hdrPeak; ++k)
            SETUP_CHECK(!enabled(static_cast<Key>(k), s, false, true));
        SETUP_CHECK(enabled(K_uiScale, s, false, true) && enabled(K_uiScale, s, true, true));   // the UI scale: both renderers
        SETUP_CHECK(enabled(K_renderScale, s, true, true) && enabled(K_msaa, s, true, true) && enabled(K_smaa, s, true, true) && enabled(K_shadowSoftness, s, true, true) &&
                    enabled(K_hdr, s, true, true));
        SETUP_CHECK(!enabled(K_renderScaleFilter, s, true, true) && !enabled(K_renderScaleFilter, s, false, true));   // 100 %: the filter is not used
        SETUP_CHECK(!enabled(K_hdrHighlights, s, true, true) && !enabled(K_hdrPaperWhite, s, true, true) && !enabled(K_hdrPeak, s, true, true));
        s[K_renderScale] = 150;
        s[K_hdr] = 1;
        SETUP_CHECK(enabled(K_renderScaleFilter, s, true, true) && enabled(K_renderScaleFilter, s, false, true));   // not an HDR key: both renderers
        SETUP_CHECK(enabled(K_hdrHighlights, s, true, true) && enabled(K_hdrPaperWhite, s, true, true) && enabled(K_hdrPeak, s, true, true));
        SETUP_CHECK(!enabled(K_hdrPeak, s, false, true) && !enabled(K_hdrHighlights, s, false, true));
        // msaa 2x or more: SMAA and the soft shadow edges are greyed on both renderers (the client refuses them); the other keys stay usable
        s[K_msaa] = 2;
        SETUP_CHECK(!enabled(K_smaa, s, true, true) && !enabled(K_shadowSoftness, s, true, true) && !enabled(K_smaa, s, false, true) &&
                    !enabled(K_shadowSoftness, s, false, true));
        SETUP_CHECK(enabled(K_msaa, s, true, true) && enabled(K_renderScale, s, true, true) && enabled(K_hdr, s, true, true));
        s[K_msaa] = 8;
        SETUP_CHECK(!enabled(K_smaa, s, true, true) && !enabled(K_shadowSoftness, s, false, true));
        s[K_msaa] = 1;
        SETUP_CHECK(enabled(K_smaa, s, true, true) && enabled(K_shadowSoftness, s, false, true));
        for (int k = 0; k < K_count; ++k)   // enabled=0 in options.cfg: nothing
            SETUP_CHECK(!enabled(static_cast<Key>(k), s, true, false) && !enabled(static_cast<Key>(k), s, false, false));

        // enabled is read as the client reads a bool
        SETUP_CHECK(fileBool(L"1") && fileBool(L" True ") && fileBool(L"YES") && fileBool(L"on") && fileBool(L"\"2\"") && fileBool(L"0x10") && !fileBool(L"junk1"));
        SETUP_CHECK(!fileBool(L"0") && !fileBool(L"false") && !fileBool(L"No") && !fileBool(L"OFF") && !fileBool(L"") && !fileBool(L"00"));

        // the texts: the restart, the renderer
        SETUP_CHECK(std::wstring(introText()).find(L"next time the client starts") != std::wstring::npos);
        SETUP_CHECK_EQ(std::wstring(L"Vulkan (DXVK) renderer: every setting on this page applies."), rendererText(true, true, true));
        SETUP_CHECK_EQ(std::wstring(L"Direct3D 9 renderer: HDR needs Vulkan (DXVK) (Graphics page); the other settings apply."), rendererText(false, true, true));
        SETUP_CHECK_EQ(std::wstring(L"Vulkan (DXVK) is not available on this machine: HDR is not offered; the other settings apply."), rendererText(false, false, true));
        for (int a = 0; a < 4; ++a)   // enabled=0 wins over the renderer
            SETUP_CHECK_EQ(std::wstring(L"options.cfg turns every client improvement off ([ClientImprovements] enabled=0): nothing on this page applies."),
                           rendererText((a & 1) != 0, (a & 2) != 0, false));
        SETUP_CHECK_EQ(std::wstring(L"Visual quality"), std::wstring(tabText()));
    }

    void testFile()
    {
        SetupTest::TempDirectory dir(L"dxvvqopt");
        Options::reset();
        const std::string baseline = saved(dir);
        SETUP_CHECK(baseline.find("ClientImprovements") == std::string::npos);   // rule 1: the untouched page writes nothing

        // every value set to its default again: still nothing
        Options::setVisualQuality(Settings());
        SETUP_CHECK_EQ(baseline, saved(dir));
        // a change and back: nothing (not a key of the file)
        Options::setVisualQuality(K_msaa, 4);
        Options::setVisualQuality(K_msaa, 1);
        SETUP_CHECK_EQ(baseline, saved(dir));

        // the setter cannot store a value outside the ranges
        Options::setVisualQuality(K_renderScale, 999);
        SETUP_CHECK_EQ(200LL, Options::getVisualQuality()[K_renderScale]);
        Options::setVisualQuality(K_hdrPeak, 5);
        SETUP_CHECK_EQ(80LL, Options::getVisualQuality()[K_hdrPeak]);
        Options::setVisualQuality(K_msaa, 6);
        SETUP_CHECK_EQ(4LL, Options::getVisualQuality()[K_msaa]);

        // every key away from its default: the section, after the rest of the file's graphics sections, in key order
        Options::reset();
        Settings all;
        all[K_anisotropicFiltering] = 8;
        all[K_renderScale] = 150;
        all[K_renderScaleFilter] = cms_filterBilinear;
        all[K_msaa] = 4;
        all[K_smaa] = 1;
        all[K_shadowSoftness] = 2;
        all[K_hdr] = 1;
        all[K_hdrHighlights] = 1;
        all[K_hdrPaperWhite] = 203;
        all[K_hdrPeak] = 1000;
        all[K_uiScale] = 125;
        Options::setVisualQuality(all);
        const std::string written = saved(dir, L"all.cfg");
        const std::string block = "\n[ClientImprovements]\n\tanisotropicFiltering=8\n\trenderScale=150\n\trenderScaleFilter=bilinear\n\tmsaa=4\n\tsmaa=1\n"
                                  "\tshadowSoftness=2\n\thdr=1\n\thdrHighlights=1\n\thdrPaperWhite=203\n\thdrPeak=1000\n\tuiScale=125\n";
        {
            size_t at = baseline.find("\n[SharedFile]\n");
            if (at == std::string::npos)
                at = baseline.find("\n[SharedUtility]\n");
            SETUP_CHECK(at != std::string::npos);
            SETUP_CHECK_EQ(baseline.substr(0, at) + block + baseline.substr(at), written);   // exactly the block, nothing else moved
        }
        loadText(dir, written);
        SETUP_CHECK(Options::getVisualQuality() == all);
        SETUP_CHECK_EQ(written, saved(dir, L"again.cfg"));   // a file the setup wrote loads and saves to the same bytes

        // one key at a time: only that key
        for (int k = 0; k < K_count; ++k)
        {
            const Key key = static_cast<Key>(k);
            Options::reset();
            Options::setVisualQuality(key, all[key]);
            const std::string one = saved(dir, L"one.cfg");
            const std::string line = "\n[ClientImprovements]\n\t" + narrow(keyName(key)) + "=" + narrow(toFileValue(key, all[key])) + "\n";
            SETUP_CHECK(one.find(line) != std::string::npos);
            SETUP_CHECK_EQ(1LL, static_cast<long long>(std::count(one.begin(), one.end(), '=')) - static_cast<long long>(std::count(baseline.begin(), baseline.end(), '=')));
        }

        // anisotropic filtering off: written as 0 (the original filters)
        Options::reset();
        Options::setVisualQuality(K_anisotropicFiltering, 0);
        SETUP_CHECK(saved(dir).find("\n[ClientImprovements]\n\tanisotropicFiltering=0\n") != std::string::npos);

        // with the renderer: one section, renderer first
        Options::reset();
        Options::setUseVulkan(false);
        Options::setVisualQuality(K_anisotropicFiltering, 4);
        const std::string both = saved(dir, L"both.cfg");
        SETUP_CHECK(both.find("\n[ClientImprovements]\n\trenderer=d3d9\n\tanisotropicFiltering=4\n") != std::string::npos);
        SETUP_CHECK(both.find("ClientImprovements") == both.rfind("ClientImprovements"));

        // a key the file had is kept, even at its default (msaa=1 here); out-of-range values are written back as the plugin reads them
        loadText(dir, "[ClientImprovements]\n\tmsaa=1\n\trenderScale=500\n\thdrPaperWhite=20\n\tshadowSoftness=-3\n\tenabled=1\n\tfastAlters=1\n");
        SETUP_CHECK_EQ(1LL, Options::getVisualQuality()[K_msaa]);
        SETUP_CHECK_EQ(200LL, Options::getVisualQuality()[K_renderScale]);
        SETUP_CHECK_EQ(80LL, Options::getVisualQuality()[K_hdrPaperWhite]);
        SETUP_CHECK_EQ(0LL, Options::getVisualQuality()[K_shadowSoftness]);
        {
            const std::string kept = saved(dir, L"kept.cfg");
            // the section's other keys are kept as they were, after the page's keys (enabled=0 and the MSAA companions must survive OK)
            SETUP_CHECK(kept.find("\n[ClientImprovements]\n\trenderScale=200\n\tmsaa=1\n\tshadowSoftness=0\n\thdrPaperWhite=80\n\tenabled=1\n\tfastAlters=1\n") !=
                        std::string::npos);
            loadText(dir, kept);
            SETUP_CHECK_EQ(kept, saved(dir, L"kept2.cfg"));
        }
        loadText(dir, "[ClientImprovements]\n\tenabled=0\n\tmsaaAlphaToCoverage=1\n\trenderer=vulkan\n");
        SETUP_CHECK(!Options::getImprovementsEnabled());
        SETUP_CHECK(saved(dir, L"other.cfg").find("\n[ClientImprovements]\n\trenderer=vulkan\n\tenabled=0\n\tmsaaAlphaToCoverage=1\n") != std::string::npos);
        loadText(dir, "[ClientImprovements]\n\tRenderer=d3d9\n");   // a renderer key the setup does not read (the renderer choice's case rule) is not kept either: no second renderer
        {
            const std::string noRenderer = saved(dir, L"renderer_case.cfg");
            SETUP_CHECK(noRenderer.find("\tRenderer=") == std::string::npos && noRenderer.find("\trenderer=") == std::string::npos);
            SETUP_CHECK(noRenderer.find("ClientImprovements") == std::string::npos);
        }

        // keys without case and with blanks around them (as ConfigFile); another section's keys do not count; the last value wins
        loadText(dir, "[ClientImprovements]\n\tMSAA=4\n[ClientGraphics]\n\tmsaa=8\n");
        SETUP_CHECK_EQ(4LL, Options::getVisualQuality()[K_msaa]);
        SETUP_CHECK(saved(dir, L"case.cfg").find("\n[ClientImprovements]\n\tmsaa=4\n") != std::string::npos);
        loadText(dir, "[ClientImprovements]\n\tmsaa =2\n");
        SETUP_CHECK_EQ(2LL, Options::getVisualQuality()[K_msaa]);
        loadText(dir, "[ClientImprovements]\n\tmsaa=8\n[ClientImprovements]\n\tmsaa=2\n");
        SETUP_CHECK_EQ(2LL, Options::getVisualQuality()[K_msaa]);

        // every value text is read as the client's ConfigFile reads it, and an untouched page writes back what the client reads the same way
        {
            char narrowDir[MAX_PATH * 2] = {};
            WideCharToMultiByte(CP_ACP, 0, dir.path().c_str(), -1, narrowDir, sizeof narrowDir, nullptr, nullptr);
            const char *texts[] = { "0x10", "010", "\"4\"", " 4 ", "4abc", "", "-0x5", "\"0x8\"", "\"150\"", "1e3", "+2", "0X4", "\"bilinear\"", "BILINEAR", "\"smaa\"" };
            for (int k = 0; k < K_count; ++k)
                for (const char *t : texts)
                {
                    const Key key = static_cast<Key>(k);
                    const std::string file = "[ClientImprovements]\n\t" + narrow(keyName(key)) + "=" + t + "\n";
                    SETUP_CHECK(SetupTest::writeFile(dir.file(L"edge.cfg"), file));
                    ConfigFile client;
                    SETUP_CHECK(client.load(std::string(narrowDir) + "/edge.cfg"));
                    const int clientValue = key == K_renderScaleFilter
                                                ? (_stricmp(client.getKeyString("ClientImprovements", "renderScaleFilter", 0, "").c_str(), "bilinear") == 0 ? cms_filterBilinear
                                                                                                                                                      : cms_filterBicubic)
                                                : pluginValue(key, client.getKeyInt("ClientImprovements", narrow(keyName(key)), 0, defaultValue(key)));
                    loadText(dir, file);
                    const int setupValue = Options::getVisualQuality()[key];
                    SETUP_CHECK(Options::save(dir.file(L"edge_out.cfg")));
                    ConfigFile after;
                    SETUP_CHECK(after.load(std::string(narrowDir) + "/edge_out.cfg"));
                    const int afterValue = key == K_renderScaleFilter
                                               ? (after.getKeyString("ClientImprovements", "renderScaleFilter", 0, "") == "bilinear" ? cms_filterBilinear : cms_filterBicubic)
                                               : pluginValue(key, after.getKeyInt("ClientImprovements", narrow(keyName(key)), 0, defaultValue(key)));
                    if (setupValue != clientValue || afterValue != clientValue)
                    {
                        std::printf("%s=%s: the client reads %d, the setup %d, the client after the setup's save %d\n", narrow(keyName(key)).c_str(), t, clientValue,
                                    setupValue, afterValue);
                        SETUP_CHECK(false);
                    }
                }
            // aa: the word as ConfigFile gives it
            for (const char *t : { "\"smaa\"", " SMAA ", "smaa" })
            {
                loadText(dir, std::string("[ClientImprovements]\n\taa=") + t + "\n");
                SETUP_CHECK_EQ(1LL, Options::getVisualQuality()[K_smaa]);
            }
        }

        // aa=smaa (the alias of smaa): SMAA on whatever smaa says, written back as smaa=1; another word is ignored
        loadText(dir, "[ClientImprovements]\n\taa=SMAA\n\tsmaa=0\n");
        SETUP_CHECK_EQ(1LL, Options::getVisualQuality()[K_smaa]);
        {
            const std::string aa = saved(dir, L"aa.cfg");
            SETUP_CHECK(aa.find("\tsmaa=1\n") != std::string::npos && aa.find("\taa=") == std::string::npos);   // the alias is not written
        }
        loadText(dir, "[ClientImprovements]\n\taa=fxaa\n");
        SETUP_CHECK_EQ(0LL, Options::getVisualQuality()[K_smaa]);
        SETUP_CHECK_EQ(baseline, saved(dir, L"aa_other.cfg"));
        loadText(dir, "[ClientImprovements]\n\taa=smaa\n\taa=none\n");   // the last value of aa counts
        SETUP_CHECK_EQ(0LL, Options::getVisualQuality()[K_smaa]);

        // the other options of the file are read as before
        loadText(dir, "[ClientImprovements]\n\thdr=1\n\n[ClientGraphics]\n\tscreenWidth=1280\n");
        SETUP_CHECK(Options::getVisualQuality()[K_hdr] == 1 && Options::getScreenWidth() == 1280);

        // the client's reader: swgemu.cfg includes options.cfg, the keys are there with the values written
        Options::reset();
        Options::setVisualQuality(all);
        SETUP_CHECK(Options::save(dir.file(L"options.cfg")));
        SETUP_CHECK(SetupTest::writeFile(dir.file(L"swgemu.cfg"), ".include \"options.cfg\"\n"));
        {
            char narrowDir[MAX_PATH * 2] = {};
            WideCharToMultiByte(CP_ACP, 0, dir.path().c_str(), -1, narrowDir, sizeof narrowDir, nullptr, nullptr);
            ConfigFile client;
            SETUP_CHECK(client.load(std::string(narrowDir) + "/swgemu.cfg"));
            for (int k = 0; k < K_count; ++k)
            {
                const Key key = static_cast<Key>(k);
                SETUP_CHECK_EQ(narrow(toFileValue(key, all[key])), std::string(client.getKeyString("ClientImprovements", narrow(keyName(key)).c_str(), 0, "unset")));
            }
            SETUP_CHECK_EQ(150LL, static_cast<long long>(client.getKeyInt("ClientImprovements", "renderScale", 0, 100)));
            SETUP_CHECK_EQ(1000LL, static_cast<long long>(client.getKeyInt("ClientImprovements", "hdrPeak", 0, 0)));
            SETUP_CHECK_EQ(125LL, static_cast<long long>(client.getKeyInt("ClientImprovements", "uiScale", 0, 100)));

            Options::reset();
            SETUP_CHECK(Options::save(dir.file(L"options.cfg")));   // untouched: the client's defaults stand
            ConfigFile client2;
            SETUP_CHECK(client2.load(std::string(narrowDir) + "/swgemu.cfg"));
            for (int k = 0; k < K_count; ++k)
                SETUP_CHECK_EQ(std::string("unset"), std::string(client2.getKeyString("ClientImprovements", narrow(keyName(static_cast<Key>(k))).c_str(), 0, "unset")));
        }
    }
}

int main()
{
    testRules();
    testFile();
    return SetupTest::summary("dxv_vq_options_test");
}
