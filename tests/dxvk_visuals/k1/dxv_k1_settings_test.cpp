// dxv_k1_settings_test.cpp -- the keys of the plugin's visual upgrades (src/client/graphics/Direct3d9/Direct3d9SceneSettings.h).
//
// readSceneSettings runs on the exe's own ConfigFile exports (DllExportBridge::getKeyBool / getKeyInt over a ConfigFile loaded from text, as the client hands
// them to the plugin) and a word reader over the same configuration.  Checked:
//   * every key at its default, the key absent, enabled=0 with every key set, no exports: the defaults, no log line, and the keys that are read only
//     under a condition are not read at all (renderScaleFilter, msaaAlphaToCoverage, msaaCentroid, the words of aa / renderScaleFilter, the hdr sub-keys);
//   * renderScale, msaa, shadowSoftness, hdrPaperWhite, hdrPeak at and around every edge of their ranges, with the log line of each normalisation;
//   * renderScaleFilter (words, case, an unknown word), smaa / aa=smaa (and other words of aa), msaaAlphaToCoverage / msaaCentroid only with msaa above 1,
//     centroid logged as unavailable, hdr and its sub-keys only with hdr on;
//   * the exact text of the summary lines (renderScale, shadowSoftness, hdr) and anyActive();
//   * a second read starts from the defaults.
// Also the shadow marker's rule (Direct3d9SoftShadows.h markerArms): it arms only with shadowSoftness above 0 and the plugin's viewport.
// Exit code 0 = pass, 1 = fail.
#include "ConfigFile.h"
#include "DllExport.h"
#include "DllExportBridge.h"
#include "Direct3d9SceneSettings.h"
#include "Direct3d9SoftShadows.h"
#include "HdrDisplay.h"            // HdrRequest: what installDevice hands to Hdr::setRequest

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>

using Direct3d9::SceneSettings;

namespace
{
    int g_checks = 0;
    int g_failures = 0;
    std::string g_case;

    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL [%s]: %s\n", g_case.c_str(), what.c_str());
        }
    }

    // ---- the configuration and the access the plugin would get -----------------------------------------------------------------------------------------
    ConfigFile *g_config = nullptr;
    std::map<std::string, int> g_reads;          // [ClientImprovements] key -> number of getKeyBool / getKeyInt reads
    std::map<std::string, int> g_wordReads;      // key -> number of word reads
    std::vector<std::string> g_lines;            // "<key>: <text>"

    bool __cdecl getKeyBool(const char *section, const char *key, bool defaultValue)
    {
        if (std::string(section) == "ClientImprovements") ++g_reads[key];
        return DllExportBridge::getKeyBool(section, key, defaultValue);
    }

    int __cdecl getKeyInt(const char *section, const char *key, int defaultValue)
    {
        if (std::string(section) == "ClientImprovements") ++g_reads[key];
        return DllExportBridge::getKeyInt(section, key, defaultValue);
    }

    std::string getWord(const char *key, std::string &source)
    {
        ++g_wordReads[key];
        source = "the test's configuration";
        return g_config ? g_config->getKeyString("ClientImprovements", key, 0, "") : std::string();
    }

    void report(const char *key, const char *format, va_list ap)
    {
        char text[1024];
        std::vsnprintf(text, sizeof text, format, ap);
        g_lines.push_back(std::string(key ? key : "") + ": " + text);
    }

    const Direct3d9::SceneConfigAccess kAccess = { &getKeyBool, &getKeyInt, &getWord, &report };

    // reads `text` (the lines of [ClientImprovements], or a whole configuration when it starts with '[') and returns the settings
    const SceneSettings &readFrom(const std::string &name, const std::string &text, const Direct3d9::SceneConfigAccess &access = kAccess)
    {
        g_case = name;
        static std::unique_ptr<ConfigFile> config;
        DllExportServices::setConfig(nullptr);
        config.reset(new ConfigFile());
        config->loadString((text.empty() || text[0] != '[') ? "[ClientImprovements]\n" + text : text, ".", name);
        g_config = config.get();
        DllExportServices::setConfig(config.get());
        g_reads.clear();
        g_wordReads.clear();
        g_lines.clear();
        Direct3d9::readSceneSettings(access);
        return Direct3d9::sceneSettings();
    }

    bool isDefault(const SceneSettings &s)
    {
        const SceneSettings d;
        return s.scalePercent == d.scalePercent && s.filter == d.filter && s.samples == d.samples && s.alphaToCoverage == d.alphaToCoverage &&
               s.centroidRequested == d.centroidRequested && s.smaa == d.smaa && s.shadowSoftness == d.shadowSoftness && s.hdr == d.hdr &&
               s.hdrPaperWhite == d.hdrPaperWhite && s.hdrHighlights == d.hdrHighlights && s.hdrPeak == d.hdrPeak && !s.anyActive();
    }

    bool read(const char *key) { return g_reads.count(key) != 0; }
    bool wordRead(const char *key) { return g_wordReads.count(key) != 0; }

    std::string lines()
    {
        std::string all;
        for (const std::string &l : g_lines) all += "\n    " + l;
        return all;
    }

    bool hasLine(const std::string &line)
    {
        for (const std::string &l : g_lines)
            if (l == line) return true;
        return false;
    }

    void expectLines(const std::vector<std::string> &expected)
    {
        bool same = expected.size() == g_lines.size();
        for (size_t i = 0; same && i < expected.size(); ++i) same = expected[i] == g_lines[i];
        std::string want;
        for (const std::string &l : expected) want += "\n    " + l;
        check(same, "log lines" + lines() + "\n  expected" + want);
    }

    // the keys read only under a condition
    void expectConditionalKeysUnread()
    {
        check(!read("msaaAlphaToCoverage"), "msaaAlphaToCoverage not read");
        check(!read("msaaCentroid"), "msaaCentroid not read");
        check(!wordRead("renderScaleFilter"), "renderScaleFilter not read");
        check(!read("hdrPaperWhite") && !read("hdrHighlights") && !read("hdrPeak"), "the hdr sub-keys not read");
    }

    std::string summary(int scale, const char *filter, int msaa, const char *a2c, const char *centroid, const char *smaa)
    {
        char text[400];
        std::snprintf(text, sizeof text, "renderScale: %d %% (the 3D scene; the UI at the window's resolution), filter %s, msaa %d, alpha to coverage %s, centroid %s, smaa %s",
                      scale, filter, msaa, a2c, centroid, smaa);
        return text;
    }

    // ---- the cases -----------------------------------------------------------------------------------------------------------------------------------------
    void testDefaults()
    {
        {
            const SceneSettings &s = readFrom("empty configuration", "");
            check(isDefault(s), "defaults");
            expectLines({});
            check(read("enabled") && read("renderScale") && read("msaa") && read("shadowSoftness") && read("smaa") && read("hdr") && read("aa"),
                  "the switches are read");
            check(!wordRead("aa"), "aa's word not read when aa is not set");
            expectConditionalKeysUnread();
        }
        {
            const SceneSettings &s = readFrom("every key at its default",
                                              "renderScale=100\nrenderScaleFilter=bicubic\nmsaa=1\nmsaaAlphaToCoverage=0\nmsaaCentroid=0\nsmaa=0\nshadowSoftness=0\n"
                                              "hdr=0\nhdrPaperWhite=0\nhdrHighlights=0\nhdrPeak=0\n");
            check(isDefault(s), "defaults");
            expectLines({});
            expectConditionalKeysUnread();
        }
        {
            const SceneSettings &s = readFrom("the conditional keys alone", "renderScaleFilter=bilinear\nmsaaAlphaToCoverage=1\nmsaaCentroid=1\n"
                                                                            "hdrPaperWhite=203\nhdrHighlights=1\nhdrPeak=1000\n");
            check(isDefault(s), "defaults: the conditional keys mean nothing alone");
            expectLines({});
            expectConditionalKeysUnread();
        }
        {
            const std::string all = "renderScale=150\nrenderScaleFilter=bilinear\nmsaa=4\nmsaaAlphaToCoverage=1\nmsaaCentroid=1\nsmaa=1\naa=smaa\nshadowSoftness=2\n"
                                    "hdr=1\nhdrPaperWhite=203\nhdrHighlights=1\nhdrPeak=1000\n";
            const SceneSettings &s = readFrom("enabled=0 with every key set", "enabled=0\n" + all);
            check(isDefault(s), "defaults");
            expectLines({});
            check(g_reads.size() == 1 && read("enabled"), "only enabled is read");
            check(g_wordReads.empty(), "no word is read");

            const SceneSettings &on = readFrom("enabled=1 with every key set", "enabled=1\n" + all);
            check(on.scalePercent == 150 && on.samples == 4 && on.smaa && on.hdr, "read with enabled=1");
            const SceneSettings &enabledLast = readFrom("enabled=0 then enabled=1 (the last one wins)", "enabled=0\n" + all + "enabled=1\n");
            check(enabledLast.scalePercent == 150, "the last enabled decides");
            const SceneSettings &disabledLast = readFrom("enabled=1 then enabled=0", "enabled=1\n" + all + "enabled=0\n");
            check(isDefault(disabledLast), "the last enabled decides: off");
        }
        {
            const Direct3d9::SceneConfigAccess none = { nullptr, nullptr, &getWord, &report };
            const SceneSettings &s = readFrom("no exports", "renderScale=150\nmsaa=4\n", none);
            check(isDefault(s), "defaults without the exports");
            expectLines({});
            check(g_wordReads.empty(), "nothing read");
            const Direct3d9::SceneConfigAccess noInt = { &getKeyBool, nullptr, &getWord, &report };
            check(isDefault(readFrom("no getKeyInt export", "renderScale=150\n", noInt)), "defaults without getKeyInt");
            const Direct3d9::SceneConfigAccess noWord = { &getKeyBool, &getKeyInt, nullptr, nullptr };
            const SceneSettings &quiet = readFrom("no word reader, no report", "renderScale=150\nrenderScaleFilter=bilinear\naa=smaa\n", noWord);
            check(quiet.scalePercent == 150 && quiet.filter == SceneSettings::Bicubic && !quiet.smaa, "without a word reader the words are not set");
            check(g_lines.empty(), "no report: no line");
        }
        {
            readFrom("a full read first", "renderScale=150\nmsaa=8\nsmaa=1\nshadowSoftness=3\nhdr=1\nhdrPeak=600\n");
            const SceneSettings &s = readFrom("then an empty configuration", "");
            check(isDefault(s), "a second read starts from the defaults");
        }
    }

    void testRenderScale()
    {
        struct Case { const char *value; int scale; const char *line; };
        const Case cases[] = {
            { "100", 100, nullptr }, { "50", 50, "" }, { "51", 51, "" }, { "75", 75, "" }, { "150", 150, "" }, { "199", 199, "" }, { "200", 200, "" },
            { "49", 50, "renderScale: 49 clamped to 50" }, { "1", 50, "renderScale: 1 clamped to 50" },
            { "201", 200, "renderScale: 201 clamped to 200" }, { "1000", 200, "renderScale: 1000 clamped to 200" },
            { "0", 100, "renderScale: 0 is not a percentage of 50 .. 200: 100 (off)" },
            { "-5", 100, "renderScale: -5 is not a percentage of 50 .. 200: 100 (off)" },
            { "fast", 100, "renderScale: 0 is not a percentage of 50 .. 200: 100 (off)" },   // a word reads as 0
            { "0x96", 150, "" },                                                             // getKeyInt reads like strtol base 0
        };
        for (const Case &c : cases)
        {
            const SceneSettings &s = readFrom(std::string("renderScale=") + c.value, std::string("renderScale=") + c.value + "\n");
            check(s.scalePercent == c.scale, "scalePercent " + std::to_string(s.scalePercent) + ", expected " + std::to_string(c.scale));
            check(s.anyActive() == (c.scale != 100), "anyActive");
            std::vector<std::string> expected;
            if (c.line && *c.line) expected.push_back(c.line);
            if (c.scale != 100) expected.push_back(summary(c.scale, "bicubic", 1, "off", "off", "off"));
            expectLines(expected);
            check(wordRead("renderScaleFilter") == (c.scale != 100), "renderScaleFilter read only with the scene target");
            check(!read("msaaAlphaToCoverage") && !read("msaaCentroid"), "the multisample switches not read at msaa 1");
        }
    }

    void testFilter()
    {
        struct Case { const char *value; SceneSettings::Filter filter; bool logged; };
        const Case cases[] = {
            { "bilinear", SceneSettings::Bilinear, false }, { "BiLinear", SceneSettings::Bilinear, false }, { " bilinear ", SceneSettings::Bilinear, false },
            { "bicubic", SceneSettings::Bicubic, false }, { "BICUBIC", SceneSettings::Bicubic, false }, { "", SceneSettings::Bicubic, false },
            { "lanczos", SceneSettings::Bicubic, true }, { "1", SceneSettings::Bicubic, true },
        };
        for (const Case &c : cases)
        {
            const SceneSettings &s = readFrom(std::string("renderScaleFilter=") + c.value, std::string("renderScale=150\nrenderScaleFilter=") + c.value + "\n");
            check(s.filter == c.filter, std::string("filter ") + Direct3d9::sceneFilterName(s.filter));
            std::vector<std::string> expected;
            if (c.logged)
            {
                std::string word = c.value;
                expected.push_back("renderScaleFilter: '" + word + "' (the test's configuration) is not bilinear / bicubic: bicubic");
            }
            expected.push_back(summary(150, Direct3d9::sceneFilterName(c.filter), 1, "off", "off", "off"));
            expectLines(expected);
        }
        check(std::string(Direct3d9::sceneFilterName(SceneSettings::Bicubic)) == "bicubic" &&
              std::string(Direct3d9::sceneFilterName(SceneSettings::Bilinear)) == "bilinear", "sceneFilterName");
        // the filter is read whenever the scene target is wanted, by any of its keys
        const char *const wants[] = { "renderScale=50", "msaa=2", "smaa=1", "aa=smaa", "shadowSoftness=1" };
        for (const char *want : wants)
        {
            const SceneSettings &s = readFrom(std::string(want) + " with renderScaleFilter=bilinear", std::string(want) + "\nrenderScaleFilter=bilinear\n");
            check(wordRead("renderScaleFilter") && s.filter == SceneSettings::Bilinear, "the filter is read");
        }
        const SceneSettings &hdrOnly = readFrom("hdr=1 with renderScaleFilter=bilinear", "hdr=1\nrenderScaleFilter=bilinear\n");
        check(!wordRead("renderScaleFilter") && hdrOnly.filter == SceneSettings::Bicubic, "hdr alone does not read the filter");
    }

    void testMsaa()
    {
        struct Case { const char *value; int samples; bool logged; };
        const Case cases[] = {
            { "1", 1, false }, { "2", 2, false }, { "4", 4, false }, { "8", 8, false },
            { "0", 1, true }, { "-1", 1, true }, { "3", 2, true }, { "5", 4, true }, { "6", 4, true }, { "7", 4, true }, { "9", 8, true }, { "16", 8, true },
            { "many", 1, true },
        };
        for (const Case &c : cases)
        {
            const SceneSettings &s = readFrom(std::string("msaa=") + c.value, std::string("msaa=") + c.value + "\nmsaaAlphaToCoverage=1\n");
            check(s.samples == c.samples, "samples " + std::to_string(s.samples) + ", expected " + std::to_string(c.samples));
            check(s.anyActive() == (c.samples > 1), "anyActive");
            check(s.alphaToCoverage == (c.samples > 1), "alpha to coverage read only with msaa above 1");
            check(read("msaaAlphaToCoverage") == (c.samples > 1) && read("msaaCentroid") == (c.samples > 1), "the switches read only with msaa above 1");
            std::vector<std::string> expected;
            if (c.logged)
            {
                const int asRead = std::string(c.value) == "many" ? 0 : std::atoi(c.value);
                expected.push_back("msaa: " + std::to_string(asRead) + " is not 1, 2, 4 or 8: " + std::to_string(c.samples));
            }
            if (c.samples > 1) expected.push_back(summary(100, "bicubic", c.samples, "on", "off", "off"));
            expectLines(expected);
        }
    }

    void testMultisampleSwitches()
    {
        {
            const SceneSettings &s = readFrom("msaa=4, both switches off", "msaa=4\nmsaaAlphaToCoverage=0\nmsaaCentroid=0\n");
            check(!s.alphaToCoverage && !s.centroidRequested, "both off");
            expectLines({ summary(100, "bicubic", 4, "off", "off", "off") });
        }
        {
            const SceneSettings &s = readFrom("msaa=4, alpha to coverage on", "msaa=4\nmsaaAlphaToCoverage=1\n");
            check(s.alphaToCoverage && !s.centroidRequested, "alpha to coverage on");
            expectLines({ summary(100, "bicubic", 4, "on", "off", "off") });
        }
        {
            const SceneSettings &s = readFrom("msaa=2, msaaAlphaToCoverage=yes", "msaa=2\nmsaaAlphaToCoverage=yes\n");
            check(s.alphaToCoverage, "a boolean word");
        }
        {
            const SceneSettings &s = readFrom("msaa=8, centroid on", "msaa=8\nmsaaCentroid=1\n");
            check(s.centroidRequested && !s.alphaToCoverage, "centroid requested");
            check(s.samples == 8, "msaa unchanged by the request");
            expectLines({ "msaaCentroid: requested, but not available on this renderer (the plugin has no centroid sampling for the game's pixel programs): off",
                          summary(100, "bicubic", 8, "off", "unavailable", "off") });
        }
        {
            const SceneSettings &s = readFrom("msaa=1, both switches on", "msaa=1\nmsaaAlphaToCoverage=1\nmsaaCentroid=1\nrenderScale=150\n");
            check(!s.alphaToCoverage && !s.centroidRequested, "not read at msaa 1");
            expectLines({ summary(150, "bicubic", 1, "off", "off", "off") });
        }
    }

    void testSmaa()
    {
        struct Case { const char *text; bool smaa; bool wordRead; const char *line; };
        const Case cases[] = {
            { "smaa=0\n", false, false, nullptr },
            { "smaa=1\n", true, false, nullptr },
            { "smaa=2\n", true, false, nullptr },
            { "smaa=-1\n", true, false, nullptr },
            { "aa=smaa\n", true, true, nullptr },
            { "aa=SMAA\n", true, true, nullptr },
            { "aa= smaa \n", true, true, nullptr },
            { "smaa=0\naa=smaa\n", true, true, nullptr },
            { "smaa=1\naa=fxaa\n", true, true, "aa: 'fxaa' (the test's configuration) is not smaa: ignored" },
            { "aa=fxaa\n", false, true, "aa: 'fxaa' (the test's configuration) is not smaa: ignored" },
            { "aa=1\n", false, true, "aa: '1' (the test's configuration) is not smaa: ignored" },
            { "aa=0\n", false, true, "aa: '0' (the test's configuration) is not smaa: ignored" },
            { "aa=\n", false, true, "aa: '' (the test's configuration) is not smaa: ignored" },
        };
        for (const Case &c : cases)
        {
            const SceneSettings &s = readFrom(c.text, c.text);
            check(s.smaa == c.smaa, "smaa");
            check(wordRead("aa") == c.wordRead, "aa's word read only when aa is set");
            check(s.anyActive() == c.smaa, "anyActive");
            std::vector<std::string> expected;
            if (c.line) expected.push_back(c.line);
            if (c.smaa) expected.push_back(summary(100, "bicubic", 1, "off", "off", "on"));
            expectLines(expected);
            if (!c.smaa) expectConditionalKeysUnread();
        }
    }

    void testShadowSoftness()
    {
        struct Case { const char *value; int softness; bool logged; };
        const Case cases[] = {
            { "0", 0, false }, { "1", 1, false }, { "2", 2, false }, { "3", 3, false }, { "4", 4, false },
            { "5", 4, true }, { "100", 4, true }, { "-1", 0, true }, { "soft", 0, false },   // a word reads as 0, the default: nothing to say
        };
        for (const Case &c : cases)
        {
            const SceneSettings &s = readFrom(std::string("shadowSoftness=") + c.value, std::string("shadowSoftness=") + c.value + "\n");
            check(s.shadowSoftness == c.softness, "shadowSoftness " + std::to_string(s.shadowSoftness) + ", expected " + std::to_string(c.softness));
            check(s.anyActive() == (c.softness > 0), "anyActive");
            std::vector<std::string> expected;
            if (c.logged) expected.push_back(std::string("shadowSoftness: ") + c.value + " is not 0 .. 4: " + std::to_string(c.softness));
            if (c.softness > 0)
            {
                expected.push_back(summary(100, "bicubic", 1, "off", "off", "off"));
                expected.push_back("shadowSoftness: " + std::to_string(c.softness) + " window pixels (the stencil shadows' edge, soft mask in the scene target)");
            }
            expectLines(expected);
        }
    }

    void testHdr()
    {
        {
            const SceneSettings &s = readFrom("hdr=0 with its keys", "hdr=0\nhdrPaperWhite=203\nhdrHighlights=1\nhdrPeak=1000\n");
            check(isDefault(s), "defaults");
            expectLines({});
            expectConditionalKeysUnread();
        }
        {
            const SceneSettings &s = readFrom("hdr=1 alone", "hdr=1\n");
            check(s.hdr && s.hdrPaperWhite == 0 && !s.hdrHighlights && s.hdrPeak == 0, "hdr on, the sub-keys at their defaults");
            check(s.anyActive(), "hdr makes anyActive");
            check(s.scalePercent == 100 && s.samples == 1 && !s.smaa && s.shadowSoftness == 0, "the scene target keys stay off");
            expectLines({ "hdr: on (an HDR swapchain where the monitor is in HDR mode); paper white the Windows SDR white level, highlights off, peak DXGI's MaxLuminance" });
            check(read("hdrPaperWhite") && read("hdrHighlights") && read("hdrPeak"), "the sub-keys are read");
        }
        {
            const SceneSettings &s = readFrom("hdr=2, everything set", "hdr=2\nhdrPaperWhite=203\nhdrHighlights=7\nhdrPeak=1000\n");
            check(s.hdr && s.hdrPaperWhite == 203 && s.hdrHighlights && s.hdrPeak == 1000, "values");
            expectLines({ "hdr: on (an HDR swapchain where the monitor is in HDR mode); paper white 203 nits, highlights on, peak 1000 nits" });
        }
        struct Edge { const char *key; const char *value; int expected; const char *line; };
        const Edge edges[] = {
            { "hdrPaperWhite", "0", 0, nullptr }, { "hdrPaperWhite", "80", 80, nullptr }, { "hdrPaperWhite", "400", 400, nullptr },
            { "hdrPaperWhite", "-1", 0, "hdrPaperWhite: -1 is not 0 or 80 .. 400 nits: 0 (the Windows SDR white level)" },
            { "hdrPaperWhite", "1", 80, "hdrPaperWhite: 1 clamped to 80" }, { "hdrPaperWhite", "79", 80, "hdrPaperWhite: 79 clamped to 80" },
            { "hdrPaperWhite", "401", 400, "hdrPaperWhite: 401 clamped to 400" }, { "hdrPaperWhite", "10000", 400, "hdrPaperWhite: 10000 clamped to 400" },
            { "hdrPeak", "0", 0, nullptr }, { "hdrPeak", "80", 80, nullptr }, { "hdrPeak", "10000", 10000, nullptr },
            { "hdrPeak", "-5", 0, "hdrPeak: -5 is not 0 or 80 .. 10000 nits: 0 (DXGI's MaxLuminance)" },
            { "hdrPeak", "1", 80, "hdrPeak: 1 clamped to 80" }, { "hdrPeak", "79", 80, "hdrPeak: 79 clamped to 80" },
            { "hdrPeak", "10001", 10000, "hdrPeak: 10001 clamped to 10000" },
        };
        for (const Edge &e : edges)
        {
            const std::string text = std::string("hdr=1\n") + e.key + "=" + e.value + "\n";
            const SceneSettings &s = readFrom(text, text);
            const bool paper = std::string(e.key) == "hdrPaperWhite";
            const int got = paper ? s.hdrPaperWhite : s.hdrPeak;
            check(got == e.expected, std::string(e.key) + " " + std::to_string(got) + ", expected " + std::to_string(e.expected));
            if (e.line) check(hasLine(e.line), std::string("line '") + e.line + "'" + lines());
            check(g_lines.size() == (e.line ? 2u : 1u), "one hdr line (+ the normalisation)" + lines());
        }
        {
            const SceneSettings &s = readFrom("hdr=1 with the scene target", "hdr=1\nrenderScale=150\nshadowSoftness=2\n");
            check(s.hdr && s.scalePercent == 150 && s.shadowSoftness == 2, "values");
            expectLines({ "hdr: on (an HDR swapchain where the monitor is in HDR mode); paper white the Windows SDR white level, highlights off, peak DXGI's MaxLuminance",
                          summary(150, "bicubic", 1, "off", "off", "off"),
                          "shadowSoftness: 2 window pixels (the stencil shadows' edge, soft mask in the scene target)" });
        }
    }

    // the HDR output's request (Direct3d9SceneSettings.h hdrRequest, handed to Hdr::setRequest by installDevice): on with the numbers as read and
    // clamped; off with no numbers for hdr absent / hdr=0 / enabled=0, whatever the sub-keys say
    void testHdrRequest()
    {
        struct Case { const char *name; const char *text; bool on; int paperWhite; int peak; bool highlights; };
        const Case cases[] = {
            { "request: no configuration", "", false, 0, 0, false },
            { "request: the sub-keys without hdr", "hdrPaperWhite=250\nhdrPeak=600\nhdrHighlights=1\n", false, 0, 0, false },
            { "request: hdr=0 with its keys", "hdr=0\nhdrPaperWhite=250\nhdrPeak=600\nhdrHighlights=1\n", false, 0, 0, false },
            { "request: enabled=0 with hdr=1 and its keys", "enabled=0\nhdr=1\nhdrPaperWhite=250\nhdrPeak=600\nhdrHighlights=1\n", false, 0, 0, false },
            { "request: hdr=1 alone", "hdr=1\n", true, 0, 0, false },
            { "request: hdr=1 with the numbers", "hdr=1\nhdrPaperWhite=250\nhdrPeak=600\nhdrHighlights=1\n", true, 250, 600, true },
            { "request: hdr=1, the numbers clamped", "hdr=1\nhdrPaperWhite=50\nhdrPeak=20000\nhdrHighlights=0\n", true, 80, 10000, false },
            { "request: hdr=1, negative numbers", "hdr=1\nhdrPaperWhite=-3\nhdrPeak=-3\n", true, 0, 0, false },
        };
        for (const Case &c : cases)
        {
            const SceneSettings &s = readFrom(c.name, c.text);
            const Direct3d9Hdr::HdrRequest r = Direct3d9::hdrRequest(s);
            check(r.on == c.on && r.paperWhite == c.paperWhite && r.peak == c.peak && r.highlights == c.highlights,
                  "request on " + std::to_string(r.on) + " paper white " + std::to_string(r.paperWhite) + " peak " + std::to_string(r.peak) + " highlights " +
                  std::to_string(r.highlights) + ", expected " + std::to_string(c.on) + " " + std::to_string(c.paperWhite) + " " + std::to_string(c.peak) + " " +
                  std::to_string(c.highlights));
            if (!c.on)
                check(g_lines.empty(), "no log line with the request off" + lines());
        }
        // a settings struct that says off but carries numbers (not produced by readSceneSettings): the request is still off with no numbers
        SceneSettings odd;
        odd.hdrPaperWhite = 250;
        odd.hdrPeak = 600;
        odd.hdrHighlights = true;
        g_case = "request: hdr off, numbers set by hand";
        const Direct3d9Hdr::HdrRequest r = Direct3d9::hdrRequest(odd);
        check(!r.on && r.paperWhite == 0 && r.peak == 0 && !r.highlights, "off, no numbers");
    }

    void testEverything()
    {
        const SceneSettings &s = readFrom("every key", "renderScale=150\nrenderScaleFilter=bilinear\nmsaa=4\nmsaaAlphaToCoverage=1\nmsaaCentroid=0\nsmaa=1\n"
                                                       "shadowSoftness=2\nhdr=1\nhdrPaperWhite=203\nhdrHighlights=1\nhdrPeak=1000\n");
        check(s.scalePercent == 150 && s.filter == SceneSettings::Bilinear && s.samples == 4 && s.alphaToCoverage && !s.centroidRequested && s.smaa &&
              s.shadowSoftness == 2 && s.hdr && s.hdrPaperWhite == 203 && s.hdrHighlights && s.hdrPeak == 1000 && s.anyActive(), "values");
        expectLines({ "hdr: on (an HDR swapchain where the monitor is in HDR mode); paper white 203 nits, highlights on, peak 1000 nits",
                      summary(150, "bilinear", 4, "on", "off", "on"),
                      "shadowSoftness: 2 window pixels (the stencil shadows' edge, soft mask in the scene target)" });
        // the command line's -s after swgemu.cfg: the last definition wins
        const SceneSettings &last = readFrom("the last definition wins", "[ClientImprovements]\nrenderScale=150\nmsaa=4\n[ClientImprovements]\nrenderScale=75\nmsaa=1\n");
        check(last.scalePercent == 75 && last.samples == 1, "the later lines decide");
    }

    void testShadowMarkerRule()
    {
        g_case = "the shadow marker's rule";
        using Direct3d9::SoftShadows::Marker;
        using Direct3d9::SoftShadows::markerArms;
        SceneSettings off, on;
        on.shadowSoftness = 2;
        const Marker quad = { 0x80102030u, 0, 0, 1280, 720 };
        check(!markerArms(off, quad, 0, 0, 1280, 720), "shadowSoftness 0: never armed");
        check(markerArms(on, quad, 0, 0, 1280, 720), "shadowSoftness 2 and the viewport: armed");
        check(!markerArms(on, quad, 1, 0, 1280, 720) && !markerArms(on, quad, 0, 1, 1280, 720) && !markerArms(on, quad, 0, 0, 1279, 720) &&
              !markerArms(on, quad, 0, 0, 1280, 719), "another viewport: not armed");
        const Marker empty = { 0x80102030u, 0, 0, 0, 0 };
        check(!markerArms(on, empty, 0, 0, 0, 0), "an empty rectangle: not armed");
        const Marker inner = { 0xff000000u, 100, 50, 640, 360 };
        check(markerArms(on, inner, 100, 50, 640, 360), "an inner camera viewport equal to the plugin's: armed");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testDefaults();
    testRenderScale();
    testFilter();
    testMsaa();
    testMultisampleSwitches();
    testSmaa();
    testShadowSoftness();
    testHdr();
    testHdrRequest();
    testEverything();
    testShadowMarkerRule();
    DllExportServices::setConfig(nullptr);
    std::printf("dxv_k1_settings_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
