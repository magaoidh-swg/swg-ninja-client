// w31_final_client_improvements_test.cpp -- the shared [ClientImprovements] reader of the improved client (src/shared/clientImprovements/ClientImprovements.h).
//
// Checks, with the real ConfigFile:
//   * ClientImprovements::isEnabled / isOn: `enabled` and each key default 1, `enabled=0` turns every key off, a key of its own =0 turns only that one off, the
//     last definition wins (the command line's -s after swgemu.cfg), the values ConfigFile reads as booleans (on / off / yes / no / true / false / numbers);
//   * the three exe-side improvements that read through it give the same answer for every configuration of a matrix: ParallelLoadingOptions::fromConfig,
//     BoundedCaches::isEnabledIn, and isOn(..., "gpuSkinning") (what configureGpuSkinning requests); the graphics plugin's reads through the exe's
//     ConfigFile::getKeyBool export (DllExportBridge::getKeyBool, what Direct3d9Ex.cpp's readConfig calls) see the same entries;
//   * safeTeardown (the key ClientProceduralTerrainAppearance::configureSafeTeardown reads): default 1, off with enabled=0 or safeTeardown=0
//   * the test switch SWG_CLIENT_IMPROVEMENTS: unset / any value other than exactly "0" or "1" changes nothing; "0" turns every improvement off, also for the
//     plugin's reads; a -s ClientImprovements enabled=1 loaded after it still decides;
//   * describe(): the requested state the client logs at start-up;
//   * framePacing and frameRateLimit through the reader and HighFrameRate::readSettings for a matrix (the number rule of frameRateLimit), and the
//     test switch SWG_CLIENT_FRAME_RATE_LIMIT (applyEnvironmentValue: the values it refuses, a later -s still decides, enabled=0 does not read the key);
//   * dpiAware: the reader and the plugin's reads through the exe's export agree (27 combinations), the start-up line.
//   * shaderCache: the graphics plugin's reads (enabled && shaderCache through the exe's export) agree with isOn for a matrix; the start-up line names it.
//   * maxFrameLatency: getMaxFrameLatency (the start-up line) and the plugin's reads through the exe's getKeyBool / getKeyInt exports agree on a matrix with
//     enabled and d3d9Ex (default 1, 0 / negative / a word = the driver's default, above 16 = 16).
//   * fastRendering (the graphics plugin reads it through the exe's ConfigFile::getKeyBool export, Direct3d9StateCache.cpp readConfig): default 1, off with
//     enabled=0 or fastRendering=0, the plugin's reads agree with isOn, and the switch SWG_CLIENT_IMPROVEMENTS=0 reaches it.
//   * smoothPlay (the key Game::install reads): default 1, off with enabled=0 or smoothPlay=0, named in the start-up line.
//   * fastAppearances (SkeletalAppearance2::configureFastAppearances): default 1, off with enabled=0 or fastAppearances=0, named in the start-up line.
//   * fastLoadingScreen (LoadingScreenPace::install reads isOn(config, "fastLoadingScreen") and getFastLoadingScreenFrameRate; w33_05_pace_unit_test checks
//     what it switches): default 1, off with enabled=0 or fastLoadingScreen=0; fastLoadingScreenFrameRate's number rule (default 240, 0 = none, at most 1000, -1
//     with the key off) for a matrix.
//   * anisotropicFiltering through getAnisotropicFiltering (describe) and the plugin's reads through the exe's exports + AnisotropicFiltering::levelFor
//     (the level on 16x / 8x / incapable devices) for a matrix of enabled and key values.
//   * fastAlters (the key Game::install reads, installFastAlters -> FastAlters::setOn): default 1, off with enabled=0 or fastAlters=0, named in the start-up
//     line; the switch SWG_CLIENT_IMPROVEMENTS=0 reaches it.
//   * gpuBatchSkinning (FullGeometrySkeletalAppearanceBatchRenderer::configureGpuBatchSkinning) and cachedShadowVolumes (ShadowVolume::configureCache): default
//     1, off with enabled=0 or the key =0, independent of each other and of gpuSkinning in the reader, named in the start-up line.
//   * d3d9ExRetryCreate (a sub-key of d3d9Ex the plugin reads through the exe's export): the plugin's reads agree with isOn for 27 combinations, the start-up
//     line names it ("retry create on|off" inside the d3d9Ex brackets).
//   * fastMessagePump / fastFpuControl: the reader, FrameStartImprovements::readSettings (what ClientMain installs) and the start-up line agree on 27
//     combinations with enabled; SWG_CLIENT_IMPROVEMENTS=0 turns both off.
//   * fastGroundLoad (FastGroundLoad::install): default 1, off with enabled=0, fastGroundLoad=0 or SWG_CLIENT_IMPROVEMENTS=0, named in the start-up line
//     (27 combinations with fastLoadingScreen).
//   * fastObjectWork (Game::install, installFastAlters -> FastAlters::setObjectWorkOn): default 1, off with enabled=0 or fastObjectWork=0, independent of
//     fastAlters, named in the start-up line; the switch SWG_CLIENT_IMPROVEMENTS=0 reaches it.
//   * fastCollision: the reader, FastCollision::readSetting / configure (what ShaderPrimitiveSetTemplate::install calls) and the start-up line agree on 27
//     combinations with enabled; SWG_CLIENT_IMPROVEMENTS=0 turns it off.
#include "AnisotropicFiltering.h"
#include "BoundedCaches.h"
#include "ClientImprovements.h"
#include "ConfigFile.h"
#include "DllExport.h"
#include "DllExportBridge.h"
#include "FastCollision.h"
#include "FrameStartImprovements.h"
#include "HighFrameRate.h"
#include "ParallelLoadingOptions.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const std::string &what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    void checkText(const std::string &actual, const std::string &expected, const std::string &what)
    {
        ++s_checks;
        if (actual != expected)
        {
            ++s_failures;
            std::printf("FAIL: %s:\n  got      '%s'\n  expected '%s'\n", what.c_str(), actual.c_str(), expected.c_str());
        }
    }

    ConfigFile configFrom(const std::string &text)
    {
        ConfigFile config;
        config.loadString(text, ".", "<w31_final>");
        return config;
    }

    void setSwitch(const char *value)
    {
        const std::string assignment = std::string(ClientImprovements::cms_environmentSwitch) + "=" + (value ? value : "");
        _putenv(assignment.c_str());   // "NAME=" removes the variable
    }

    bool keyExpected(bool master, const char *value) { return master && (!value || value[0] == '1'); }
}

int main()
{
    setSwitch(nullptr);

    // ---- isEnabled / isOn ----
    const ConfigFile empty = configFrom("[SharedFoundation]\n\tframeRateLimit=30\n");
    check(ClientImprovements::isEnabled(empty), "no section: enabled (the default of the improved branch)");
    check(ClientImprovements::isOn(empty, "gpuSkinning"), "no section: a key is on");
    check(ClientImprovements::isOn(empty, "someFutureKey"), "no section: any key defaults to on");
    const ConfigFile masterOff = configFrom("[ClientImprovements]\n\tenabled=0\n\tgpuSkinning=1\n");
    check(!ClientImprovements::isEnabled(masterOff), "enabled=0: not enabled");
    check(!ClientImprovements::isOn(masterOff, "gpuSkinning"), "enabled=0 turns gpuSkinning=1 off");
    const ConfigFile oneOff = configFrom("[ClientImprovements]\n\tparallelLoading=0\n");
    check(ClientImprovements::isEnabled(oneOff), "parallelLoading=0: still enabled");
    check(!ClientImprovements::isOn(oneOff, "parallelLoading"), "parallelLoading=0: off");
    check(ClientImprovements::isOn(oneOff, "boundedCaches"), "parallelLoading=0 leaves boundedCaches on");
    const ConfigFile lastWins = configFrom("[ClientImprovements]\n\tenabled=0\n[ClientImprovements]\n\tenabled=1\n");
    check(ClientImprovements::isEnabled(lastWins), "the last definition of enabled wins");
    const ConfigFile words = configFrom("[clientimprovements]\n\tGPUSKINNING=off\n\tboundedCaches=no\n\tparallelLoading=yes\n\td3d9Ex=false\n\td3d9ExFlipModel=0x1\n");
    check(!ClientImprovements::isOn(words, "gpuSkinning"), "gpuSkinning=off (names case-insensitive)");
    check(!ClientImprovements::isOn(words, "boundedCaches"), "boundedCaches=no");
    check(ClientImprovements::isOn(words, "parallelLoading"), "parallelLoading=yes");
    check(!ClientImprovements::isOn(words, "d3d9Ex"), "d3d9Ex=false");
    check(ClientImprovements::isOn(words, "d3d9ExFlipModel"), "d3d9ExFlipModel=0x1");

    // ---- the readers agree on a matrix of configurations ----
    const char *const values[] = { nullptr, "0", "1" };
    int combinations = 0;
    for (const char *enabled : values)
        for (const char *gpu : values)
            for (const char *loading : values)
                for (const char *bounded : values)
                    for (const char *ex : values)
                    {
                        std::string text = "[ClientImprovements]\n";
                        if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                        if (gpu) text += std::string("\tgpuSkinning=") + gpu + "\n";
                        if (loading) text += std::string("\tparallelLoading=") + loading + "\n";
                        if (bounded) text += std::string("\tboundedCaches=") + bounded + "\n";
                        if (ex) text += std::string("\td3d9Ex=") + ex + "\n";
                        const ConfigFile config = configFrom(text);
                        const bool master = !enabled || enabled[0] == '1';
                        const std::string where = " for\n" + text;
                        check(ClientImprovements::isEnabled(config) == master, "isEnabled" + where);
                        check(ClientImprovements::isOn(config, "gpuSkinning") == keyExpected(master, gpu), "gpuSkinning" + where);
                        check(ParallelLoadingOptions::fromConfig(config).enabled == keyExpected(master, loading), "ParallelLoadingOptions::fromConfig" + where);
                        check(BoundedCaches::isEnabledIn(&config) == keyExpected(master, bounded), "BoundedCaches::isEnabledIn" + where);
                        // the plugin (Direct3d9Ex.cpp readConfig): enabled && d3d9Ex through the exe's export
                        DllExportServices::setConfig(&config);
                        const bool pluginEx = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true) &&
                                              DllExportBridge::getKeyBool(ClientImprovements::cms_section, "d3d9Ex", true);
                        DllExportServices::setConfig(nullptr);
                        check(pluginEx == keyExpected(master, ex), "the plugin's d3d9Ex reads" + where);
                        check(pluginEx == ClientImprovements::isOn(config, "d3d9Ex"), "the plugin's reads agree with isOn" + where);
                        ++combinations;
                    }
    check(combinations == 243, "243 combinations");
    check(!BoundedCaches::isEnabledIn(nullptr), "BoundedCaches without a ConfigFile: off (unchanged)");

    // the plugin's sub-keys of d3d9Ex (Direct3d9Ex.cpp readConfig, through the exe's export): d3d9ExKeepSwapChain, d3d9ExNoDirectDraw
    {
        int w32Combinations = 0;
        for (const char *enabled : values)
            for (const char *ex : values)
                for (const char *keep : values)
                    for (const char *noDirectDraw : values)
                    {
                        std::string text = "[ClientImprovements]\n";
                        if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                        if (ex) text += std::string("\td3d9Ex=") + ex + "\n";
                        if (keep) text += std::string("\td3d9ExKeepSwapChain=") + keep + "\n";
                        if (noDirectDraw) text += std::string("\td3d9ExNoDirectDraw=") + noDirectDraw + "\n";
                        const ConfigFile config = configFrom(text);
                        const bool master = !enabled || enabled[0] == '1';
                        const std::string where = " for\n" + text;
                        DllExportServices::setConfig(&config);
                        const bool pluginEx = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true) &&
                                              DllExportBridge::getKeyBool(ClientImprovements::cms_section, "d3d9Ex", true);
                        const bool pluginKeep = pluginEx && DllExportBridge::getKeyBool(ClientImprovements::cms_section, "d3d9ExKeepSwapChain", true);
                        const bool pluginNoDirectDraw = pluginEx && DllExportBridge::getKeyBool(ClientImprovements::cms_section, "d3d9ExNoDirectDraw", true);
                        DllExportServices::setConfig(nullptr);
                        check(pluginKeep == (keyExpected(master, ex) && keyExpected(master, keep)), "the plugin's d3d9ExKeepSwapChain" + where);
                        check(pluginNoDirectDraw == (keyExpected(master, ex) && keyExpected(master, noDirectDraw)), "the plugin's d3d9ExNoDirectDraw" + where);
                        check(pluginKeep == (ClientImprovements::isOn(config, "d3d9Ex") && ClientImprovements::isOn(config, "d3d9ExKeepSwapChain")),
                              "d3d9ExKeepSwapChain: the plugin's reads agree with isOn" + where);
                        check(pluginNoDirectDraw == (ClientImprovements::isOn(config, "d3d9Ex") && ClientImprovements::isOn(config, "d3d9ExNoDirectDraw")),
                              "d3d9ExNoDirectDraw: the plugin's reads agree with isOn" + where);
                        ++w32Combinations;
                    }
        check(w32Combinations == 81, "81 combinations of the d3d9Ex sub-keys");
        const ConfigFile w32Words = configFrom("[ClientImprovements]\n\td3d9ExKeepSwapChain=no\n\td3d9ExNoDirectDraw=yes\n");
        check(!ClientImprovements::isOn(w32Words, "d3d9ExKeepSwapChain") && ClientImprovements::isOn(w32Words, "d3d9ExNoDirectDraw"), "d3d9ExKeepSwapChain=no, d3d9ExNoDirectDraw=yes");
        const ConfigFile w32MasterOff = configFrom("[ClientImprovements]\n\tenabled=0\n\td3d9ExKeepSwapChain=1\n\td3d9ExNoDirectDraw=1\n");
        check(!ClientImprovements::isOn(w32MasterOff, "d3d9ExKeepSwapChain") && !ClientImprovements::isOn(w32MasterOff, "d3d9ExNoDirectDraw"),
              "enabled=0 turns the d3d9Ex sub-keys off");
    }
    // d3d9ExRetryCreate, a sub-key of d3d9Ex the plugin reads through the exe's export (Direct3d9Ex.cpp readConfig: enabled && d3d9Ex && the key, each
    // default 1), against isOn and the start-up line ----
    {
        int w34Combinations = 0;
        for (const char *enabled : values)
            for (const char *ex : values)
                for (const char *retry : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (ex) text += std::string("\td3d9Ex=") + ex + "\n";
                    if (retry) text += std::string("\td3d9ExRetryCreate=") + retry + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    DllExportServices::setConfig(&config);
                    const bool pluginEx = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true) &&
                                          DllExportBridge::getKeyBool(ClientImprovements::cms_section, "d3d9Ex", true);
                    const bool pluginRetry = pluginEx && DllExportBridge::getKeyBool(ClientImprovements::cms_section, "d3d9ExRetryCreate", true);
                    DllExportServices::setConfig(nullptr);
                    const bool expected = keyExpected(master, ex) && keyExpected(master, retry);
                    check(pluginRetry == expected, "the plugin's d3d9ExRetryCreate" + where);
                    check(pluginRetry == (ClientImprovements::isOn(config, "d3d9Ex") && ClientImprovements::isOn(config, "d3d9ExRetryCreate")),
                          "d3d9ExRetryCreate: the plugin's reads agree with isOn" + where);
                    check(ClientImprovements::describe(config).find(std::string(", retry create ") + (expected ? "on" : "off") + ",") != std::string::npos,
                          "describe names d3d9ExRetryCreate" + where);
                    ++w34Combinations;
                }
        check(w34Combinations == 27, "27 combinations of d3d9ExRetryCreate");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\td3d9ExRetryCreate=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create off, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, d3d9ExRetryCreate=0");
    }
    // maxFrameLatency, a number the plugin reads with d3d9Ex (Direct3d9Ex.cpp readConfig: getKeyInt through the exe's export, default 1, 0 or less = the
    // driver's default, at most 16; used on the 9Ex device only) against getMaxFrameLatency (the start-up line) ----
    {
        const char *const latencies[] = { nullptr, "0", "1", "2", "16", "17", "-1", "fast", "0x3" };
        int w33Combinations = 0;
        for (const char *enabled : values)
            for (const char *ex : values)
                for (const char *latency : latencies)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (ex) text += std::string("\td3d9Ex=") + ex + "\n";
                    if (latency) text += std::string("\tmaxFrameLatency=") + latency + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    // the documented rule: absent 1; a number <= 0 or a word 0 (the driver's default); above 16 -> 16; read as strtol base 0 (0x3 = 3)
                    int expected = 0;
                    if (keyExpected(master, ex))
                    {
                        const std::string l = latency ? latency : "";
                        if (!latency || l == "1") expected = 1;
                        else if (l == "2") expected = 2;
                        else if (l == "16" || l == "17") expected = 16;
                        else if (l == "0x3") expected = 3;
                    }
                    check(ClientImprovements::getMaxFrameLatency(config) == expected, "getMaxFrameLatency " + std::to_string(ClientImprovements::getMaxFrameLatency(config)) +
                          " (expected " + std::to_string(expected) + ")" + where);
                    // the plugin's reads through the exe's ConfigFile::getKeyBool / getKeyInt exports, with Direct3d9Ex.cpp's rule
                    DllExportServices::setConfig(&config);
                    const bool pluginEx = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true) &&
                                          DllExportBridge::getKeyBool(ClientImprovements::cms_section, "d3d9Ex", true);
                    const int pluginValue = DllExportBridge::getKeyInt(ClientImprovements::cms_section, "maxFrameLatency", 1);
                    DllExportServices::setConfig(nullptr);
                    const int pluginLatency = !pluginEx || pluginValue <= 0 ? 0 : (pluginValue > ClientImprovements::cms_maximumFrameLatency ? ClientImprovements::cms_maximumFrameLatency : pluginValue);
                    check(pluginLatency == ClientImprovements::getMaxFrameLatency(config), "maxFrameLatency: the plugin's reads agree with getMaxFrameLatency" + where);
                    ++w33Combinations;
                }
        check(w33Combinations == 81, "81 combinations of the maxFrameLatency key");
    }

    // safeTeardown (ClientProceduralTerrainAppearance::configureSafeTeardown reads isOn(config, "safeTeardown"); w32_03_terrain_teardown_test checks that
    // reader and what it switches) against enabled, and next to the other keys ----
    int safeCombinations = 0;
    for (const char *enabled : values)
        for (const char *safe : values)
            for (const char *bounded : values)
            {
                std::string text = "[ClientImprovements]\n";
                if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                if (safe) text += std::string("\tsafeTeardown=") + safe + "\n";
                if (bounded) text += std::string("\tboundedCaches=") + bounded + "\n";
                const ConfigFile config = configFrom(text);
                const bool master = !enabled || enabled[0] == '1';
                const std::string where = " for\n" + text;
                check(ClientImprovements::isOn(config, "safeTeardown") == keyExpected(master, safe), "safeTeardown" + where);
                check(BoundedCaches::isEnabledIn(&config) == keyExpected(master, bounded), "boundedCaches next to safeTeardown" + where);
                ++safeCombinations;
            }
    check(safeCombinations == 27, "27 safeTeardown combinations");

    // fastRendering (the plugin's Direct3d9StateCache.cpp readConfig: getKeyBool(enabled, true) && getKeyBool(fastRendering, true) through the exe's
    // export) against enabled, and next to the other plugin keys ----
    int fastCombinations = 0;
    for (const char *enabled : values)
        for (const char *fast : values)
            for (const char *ex : values)
            {
                std::string text = "[ClientImprovements]\n";
                if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                if (fast) text += std::string("\tfastRendering=") + fast + "\n";
                if (ex) text += std::string("\td3d9Ex=") + ex + "\n";
                const ConfigFile config = configFrom(text);
                const bool master = !enabled || enabled[0] == '1';
                const std::string where = " for\n" + text;
                check(ClientImprovements::isOn(config, "fastRendering") == keyExpected(master, fast), "fastRendering" + where);
                DllExportServices::setConfig(&config);
                const bool pluginFast = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true) &&
                                        DllExportBridge::getKeyBool(ClientImprovements::cms_section, "fastRendering", true);
                DllExportServices::setConfig(nullptr);
                check(pluginFast == keyExpected(master, fast), "the plugin's fastRendering" + where);
                check(pluginFast == ClientImprovements::isOn(config, "fastRendering"), "fastRendering: the plugin's reads agree with isOn" + where);
                check(ClientImprovements::isOn(config, "d3d9Ex") == keyExpected(master, ex), "d3d9Ex next to fastRendering" + where);
                const std::string line = ClientImprovements::describe(config);
                check(line.find(std::string(", fastRendering ") + (keyExpected(master, fast) ? "on" : "off")) != std::string::npos, "describe names fastRendering" + where);
                ++fastCombinations;
            }
    check(fastCombinations == 27, "27 fastRendering combinations");
    {
        const ConfigFile fastWords = configFrom("[ClientImprovements]\n\tfastRendering=no\n");
        check(!ClientImprovements::isOn(fastWords, "fastRendering"), "fastRendering=no");
        const ConfigFile fastLast = configFrom("[ClientImprovements]\n\tfastRendering=0\n[ClientImprovements]\n\tfastRendering=1\n");
        check(ClientImprovements::isOn(fastLast, "fastRendering"), "fastRendering: the last definition wins");
    }

    // fastLoadingScreen and fastLoadingScreenFrameRate (LoadingScreenPace::install)
    {
        const char *const rates[] = { nullptr, "60", "0", "-5", "fast", "5000", "300.7" };
        int w33Combinations = 0;
        for (const char *enabled : values)
            for (const char *fast : values)
                for (const char *rate : rates)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (fast) text += std::string("\tfastLoadingScreen=") + fast + "\n";
                    if (rate) text += std::string("\tfastLoadingScreenFrameRate=") + rate + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const bool on = keyExpected(master, fast);
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "fastLoadingScreen") == on, "fastLoadingScreen" + where);
                    // the number rule: absent, negative or a word keeps 240; 0 = none; above 1000 is 1000; a fraction is truncated (getKeyInt)
                    int expectedRate = -1;
                    if (on)
                    {
                        const std::string r(rate ? rate : "");
                        expectedRate = r == "60" ? 60 : r == "0" ? 0 : r == "5000" ? 1000 : r == "300.7" ? 300 : ClientImprovements::cms_defaultLoadingFrameRate;
                    }
                    check(ClientImprovements::getFastLoadingScreenFrameRate(config) == expectedRate, "fastLoadingScreenFrameRate" + where);
                    check(ClientImprovements::isOn(config, "safeTeardown") == master, "safeTeardown next to fastLoadingScreen" + where);
                    ++w33Combinations;
                }
        check(w33Combinations == 63, "63 combinations of the fastLoadingScreen keys");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastLoadingScreen=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen off, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, fastLoadingScreen off");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastLoadingScreenFrameRate=120\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on (120 frames a second), anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, fastLoadingScreenFrameRate 120");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastLoadingScreenFrameRate=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on (no frame rate limit), anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, fastLoadingScreenFrameRate 0");
    }

    // ---- SWG_CLIENT_IMPROVEMENTS ----
    {
        ConfigFile config = configFrom("[ClientImprovements]\n\tenabled=1\n");
        check(ClientImprovements::applyEnvironmentSwitch(config) == 0, "unset: nothing applied");
        check(ClientImprovements::isEnabled(config), "unset: enabled as configured");
        const char *const ignored[] = { "2", "00", "off", "10", " 0" };
        for (const char *value : ignored)
        {
            setSwitch(value);
            check(ClientImprovements::applyEnvironmentSwitch(config) == 0, std::string("SWG_CLIENT_IMPROVEMENTS='") + value + "' is ignored");
            check(ClientImprovements::isEnabled(config), std::string("SWG_CLIENT_IMPROVEMENTS='") + value + "' leaves enabled=1");
        }
        const size_t entriesBefore = config.entries().size();
        setSwitch("0");
        check(ClientImprovements::applyEnvironmentSwitch(config) == '0', "=0 is applied");
        check(config.entries().size() == entriesBefore + 1, "=0 adds one entry");
        check(!ClientImprovements::isEnabled(config), "=0: every improvement off");
        check(!ClientImprovements::isOn(config, "gpuSkinning") && !ParallelLoadingOptions::fromConfig(config).enabled && !BoundedCaches::isEnabledIn(&config),
              "=0: gpuSkinning, parallelLoading and boundedCaches off");
        DllExportServices::setConfig(&config);
        check(!DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true), "=0: the plugin reads enabled=0 through the exe's export");
        check(!ClientImprovements::isOn(config, "fastRendering"), "=0: fastRendering off");
        checkText(ClientImprovements::describe(config),
                  "enabled=0; gpuSkinning off, d3d9Ex off (flip model off, keep swap chain off, no DirectDraw off, retry create off, max frame latency off), parallelLoading off, boundedCaches off, safeTeardown off, frameRateLimit off, framePacing off, dpiAware off, shaderCache off, fastRendering off, smoothPlay off, fastLoadingScreen off, anisotropicFiltering off, fastAlters off, gpuBatchSkinning off, cachedShadowVolumes off, fastAppearances off, fastMessagePump off, fastFpuControl off, fastGroundLoad off, fastObjectWork off, fastCollision off, fastCharacterSheet off", "describe, =0");
        // the command line's -s ClientImprovements enabled=1 is loaded after the switch and decides
        config.loadString("[ClientImprovements]\nenabled=1\n", ".", "<command line>");
        check(ClientImprovements::isEnabled(config), "a later -s enabled=1 decides");
        check(DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", false), "a later -s enabled=1 reaches the plugin");
        DllExportServices::setConfig(nullptr);

        ConfigFile offConfig = configFrom("[ClientImprovements]\n\tenabled=0\n");
        setSwitch("1");
        check(ClientImprovements::applyEnvironmentSwitch(offConfig) == '1', "=1 is applied");
        check(ClientImprovements::isEnabled(offConfig), "=1 turns a configured enabled=0 on for the run");
        setSwitch(nullptr);
    }

    // framePacing and frameRateLimit -- HighFrameRate::readSettings reads them through this reader
    {
        const char *const limits[] = { nullptr, "auto", "30", "144", "0", "fast", "-1", "5000", "90.5" };
        int w31Combinations = 0;
        for (const char *enabled : values)
            for (const char *pacing : values)
                for (const char *limit : limits)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (pacing) text += std::string("\tframePacing=") + pacing + "\n";
                    if (limit) text += std::string("\tframeRateLimit=") + limit + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    // the expectation from the key's documented rule: a number >= 0 (at most 1000) is given; absent, auto, a word or a negative number is not
                    bool expectedGiven = false;
                    float expectedLimit = -1.0f;
                    if (master && limit)
                    {
                        const std::string l(limit);
                        if (l == "30") { expectedGiven = true; expectedLimit = 30.0f; }
                        else if (l == "144") { expectedGiven = true; expectedLimit = 144.0f; }
                        else if (l == "0") { expectedGiven = true; expectedLimit = 0.0f; }
                        else if (l == "5000") { expectedGiven = true; expectedLimit = 1000.0f; }
                        else if (l == "90.5") { expectedGiven = true; expectedLimit = 90.5f; }
                    }
                    float value = -2.0f;
                    const bool given = ClientImprovements::getFrameRateLimit(config, value);
                    check(given == expectedGiven, "getFrameRateLimit" + where);
                    if (given && expectedGiven)
                        check(value == expectedLimit, "getFrameRateLimit's value" + where);
                    check(ClientImprovements::isOn(config, "framePacing") == keyExpected(master, pacing), "framePacing" + where);
                    const HighFrameRate::Settings settings = HighFrameRate::readSettings(config);
                    check(settings.improvementsEnabled == master, "HighFrameRate::readSettings enabled" + where);
                    check((settings.improvementsEnabled && settings.framePacing) == keyExpected(master, pacing), "HighFrameRate::readSettings framePacing" + where);
                    check(settings.frameRateLimitGiven == expectedGiven, "HighFrameRate::readSettings frameRateLimit given" + where);
                    if (settings.frameRateLimitGiven && expectedGiven)
                        check(settings.frameRateLimit == expectedLimit, "HighFrameRate::readSettings frameRateLimit" + where);
                    ++w31Combinations;
                }
        check(w31Combinations == 81, "81 combinations of the framePacing / frameRateLimit keys");
    }

    // SWG_CLIENT_FRAME_RATE_LIMIT: applyEnvironmentValue
    {
        const auto setVariable = [](const char *value) {
            const std::string assignment = std::string(ClientImprovements::cms_frameRateLimitSwitch) + "=" + (value ? value : "");
            _putenv(assignment.c_str());
        };
        ConfigFile config = configFrom("[ClientImprovements]\n\tframeRateLimit=144\n");
        setVariable(nullptr);
        check(ClientImprovements::applyEnvironmentValue(config, ClientImprovements::cms_frameRateLimitSwitch, "frameRateLimit").empty(), "SWG_CLIENT_FRAME_RATE_LIMIT unset: nothing applied");
        const char *const ignored[] = { "3 0", "30;x", "a=b", "[x]", "12345678901234567", "-1" };
        for (const char *value : ignored)
        {
            setVariable(value);
            check(ClientImprovements::applyEnvironmentValue(config, ClientImprovements::cms_frameRateLimitSwitch, "frameRateLimit").empty(),
                  std::string("SWG_CLIENT_FRAME_RATE_LIMIT='") + value + "' is ignored");
        }
        float limit = 0.0f;
        check(ClientImprovements::getFrameRateLimit(config, limit) && limit == 144.0f, "the ignored values left frameRateLimit=144");
        const size_t entriesBefore = config.entries().size();
        setVariable("30");
        checkText(ClientImprovements::applyEnvironmentValue(config, ClientImprovements::cms_frameRateLimitSwitch, "frameRateLimit"), "30", "=30 is applied");
        check(config.entries().size() == entriesBefore + 1, "=30 adds one entry");
        check(ClientImprovements::getFrameRateLimit(config, limit) && limit == 30.0f, "=30: frameRateLimit 30");
        check(HighFrameRate::readSettings(config).frameRateLimitGiven && HighFrameRate::readSettings(config).frameRateLimit == 30.0f, "=30 reaches HighFrameRate");
        config.loadString("[ClientImprovements]\nframeRateLimit=120\n", ".", "<command line>");
        check(ClientImprovements::getFrameRateLimit(config, limit) && limit == 120.0f, "a later -s frameRateLimit=120 decides");
        setVariable("auto");
        checkText(ClientImprovements::applyEnvironmentValue(config, ClientImprovements::cms_frameRateLimitSwitch, "frameRateLimit"), "auto", "=auto is applied");
        check(!ClientImprovements::getFrameRateLimit(config, limit), "=auto: the default");
        ConfigFile offConfig = configFrom("[ClientImprovements]\n\tenabled=0\n");
        setVariable("60");
        ClientImprovements::applyEnvironmentValue(offConfig, ClientImprovements::cms_frameRateLimitSwitch, "frameRateLimit");
        check(!ClientImprovements::getFrameRateLimit(offConfig, limit), "enabled=0: frameRateLimit is not read");
        setVariable(nullptr);
    }

    // dpiAware (ClientMain: DpiAwareness::apply(isOn(config, "dpiAware")); the plugin's positionWindow reads enabled && dpiAware through the exe's export)
    {
        int dpiCombinations = 0;
        for (const char *enabled : values)
            for (const char *dpi : values)
                for (const char *pacing : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (dpi) text += std::string("\tdpiAware=") + dpi + "\n";
                    if (pacing) text += std::string("\tframePacing=") + pacing + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "dpiAware") == keyExpected(master, dpi), "dpiAware" + where);
                    DllExportServices::setConfig(&config);
                    const bool pluginDpi = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true) &&
                                           DllExportBridge::getKeyBool(ClientImprovements::cms_section, "dpiAware", true);
                    DllExportServices::setConfig(nullptr);
                    check(pluginDpi == ClientImprovements::isOn(config, "dpiAware"), "dpiAware: the plugin's reads agree with isOn" + where);
                    check(ClientImprovements::isOn(config, "framePacing") == keyExpected(master, pacing), "framePacing next to dpiAware" + where);
                    ++dpiCombinations;
                }
        check(dpiCombinations == 27, "27 dpiAware combinations");
        const ConfigFile dpiWords = configFrom("[ClientImprovements]\n\tdpiaware=no\n");
        check(!ClientImprovements::isOn(dpiWords, "dpiAware"), "dpiaware=no (names case-insensitive)");
    }

    // shaderCache (the graphics plugin's Direct3d9ShaderBuild.cpp readConfig: enabled && shaderCache through the exe's ConfigFile::getKeyBool
    // export, shaderCache not read when enabled=0) against isOn, and next to another plugin key ----
    {
        int cacheCombinations = 0;
        for (const char *enabled : values)
            for (const char *cache : values)
                for (const char *ex : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (cache) text += std::string("\tshaderCache=") + cache + "\n";
                    if (ex) text += std::string("\td3d9Ex=") + ex + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    DllExportServices::setConfig(&config);
                    const bool pluginCache = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true) &&
                                             DllExportBridge::getKeyBool(ClientImprovements::cms_section, "shaderCache", true);
                    const bool pluginEx = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true) &&
                                          DllExportBridge::getKeyBool(ClientImprovements::cms_section, "d3d9Ex", true);
                    DllExportServices::setConfig(nullptr);
                    check(pluginCache == keyExpected(master, cache), "the plugin's shaderCache reads" + where);
                    check(pluginCache == ClientImprovements::isOn(config, "shaderCache"), "shaderCache: the plugin's reads agree with isOn" + where);
                    check(pluginEx == keyExpected(master, ex), "d3d9Ex next to shaderCache" + where);
                    ++cacheCombinations;
                }
        check(cacheCombinations == 27, "27 shaderCache combinations");
    }

    // anisotropicFiltering -- the exe's reader (describe) and the plugin's reads through the exe's exports (Direct3d9Anisotropic.cpp readConfig
    // getKeyBool enabled, getKeyInt anisotropicFiltering default 16, then AnisotropicFiltering::levelFor with the device's caps) ----
    {
        const char *const levels[] = { nullptr, "0", "1", "2", "8", "16", "32", "-4", "yes", "0x10" };
        int w33Combinations = 0;
        for (const char *enabled : values)
            for (const char *level : levels)
            {
                std::string text = "[ClientImprovements]\n";
                if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                if (level) text += std::string("\tanisotropicFiltering=") + level + "\n";
                const ConfigFile config = configFrom(text);
                const bool master = !enabled || enabled[0] == '1';
                const std::string where = " for\n" + text;
                // the documented rule: absent = 16; a number above 1 is the level; 0, 1, a negative number and a word (strtol: 0) are off; strtol reads 0x10 as 16
                int expected = 0;
                if (master)
                {
                    const std::string l = level ? level : "";
                    if (!level || l == "16" || l == "0x10") expected = 16;
                    else if (l == "2") expected = 2;
                    else if (l == "8") expected = 8;
                    else if (l == "32") expected = 32;
                }
                check(ClientImprovements::getAnisotropicFiltering(config) == expected, "getAnisotropicFiltering" + where);
                DllExportServices::setConfig(&config);
                const bool pluginEnabled = DllExportBridge::getKeyBool(ClientImprovements::cms_section, "enabled", true);
                const int pluginRequested = DllExportBridge::getKeyInt(ClientImprovements::cms_section, "anisotropicFiltering", AnisotropicFiltering::cms_defaultLevel);
                DllExportServices::setConfig(nullptr);
                const unsigned capable16 = AnisotropicFiltering::levelFor(pluginEnabled, pluginRequested, 16u, true);
                check(capable16 == static_cast<unsigned>(expected > 16 ? 16 : expected), "the plugin's level on a 16x device" + where);
                check(AnisotropicFiltering::levelFor(pluginEnabled, pluginRequested, 8u, true) == static_cast<unsigned>(expected > 8 ? 8 : expected),
                      "the plugin's level on an 8x device" + where);
                check(AnisotropicFiltering::levelFor(pluginEnabled, pluginRequested, 16u, false) == 0u, "no anisotropic minification on the device: off" + where);
                check(AnisotropicFiltering::levelFor(pluginEnabled, pluginRequested, 1u, true) == 0u, "a device that allows 1: off" + where);
                check(AnisotropicFiltering::levelFor(pluginEnabled, pluginRequested, 0u, true) == 0u, "a device that reports 0: off" + where);
                ++w33Combinations;
            }
        check(w33Combinations == 30, "30 combinations of the anisotropicFiltering key");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tanisotropicFiltering=8\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 8, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, anisotropicFiltering 8");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tanisotropicFiltering=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering off, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, anisotropicFiltering 0");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tanisotropicFiltering=1\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering off, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, anisotropicFiltering 1");
    }

    // ---- describe ----
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tshaderCache=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache off, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, shaderCache off");
    checkText(ClientImprovements::describe(empty),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on", "describe, defaults");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\td3d9ExFlipModel=0\n\tboundedCaches=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model off, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches off, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, flip model and boundedCaches off");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\td3d9Ex=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex off (flip model off, keep swap chain off, no DirectDraw off, retry create off, max frame latency off), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on", "describe, d3d9Ex off");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tframeRateLimit=120\n\tframePacing=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit 120, framePacing off, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, frameRateLimit 120 and framePacing off");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tframeRateLimit=90.5\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit 90.5, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on", "describe, frameRateLimit 90.5");
    // the sub-keys of d3d9Ex
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\td3d9ExKeepSwapChain=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain off, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, d3d9ExKeepSwapChain off");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\td3d9ExNoDirectDraw=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw off, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, d3d9ExNoDirectDraw off");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tdpiAware=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware off, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, dpiAware off");
    // the maximum frame latency of the 9Ex device
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tmaxFrameLatency=2\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 2), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, maxFrameLatency 2");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tmaxFrameLatency=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency off), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, maxFrameLatency 0 (the driver's default)");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tmaxFrameLatency=99\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 16), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, maxFrameLatency 99 -> 16");
    checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastRendering=0\n")),
              "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering off, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
              "describe, fastRendering off");

    // smoothPlay (Game::install reads isOn(config, "smoothPlay")) against enabled, next to the other keys, and in the start-up line
    {
        int smoothCombinations = 0;
        for (const char *enabled : values)
            for (const char *smooth : values)
                for (const char *pacing : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (smooth) text += std::string("\tsmoothPlay=") + smooth + "\n";
                    if (pacing) text += std::string("\tframePacing=") + pacing + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "smoothPlay") == keyExpected(master, smooth), "smoothPlay" + where);
                    check(ClientImprovements::isOn(config, "framePacing") == keyExpected(master, pacing), "framePacing next to smoothPlay" + where);
                    const std::string line = ClientImprovements::describe(config);
                    check(line.find(std::string(", smoothPlay ") + (keyExpected(master, smooth) ? "on" : "off")) != std::string::npos, "describe names smoothPlay" + where);
                    ++smoothCombinations;
                }
        check(smoothCombinations == 27, "27 smoothPlay combinations");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tsmoothPlay=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay off, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, smoothPlay off");
    }

    // fastAlters (Game::install reads isOn(config, "fastAlters")) against enabled, next to the other keys, and in the start-up line
    {
        int alterCombinations = 0;
        for (const char *enabled : values)
            for (const char *alters : values)
                for (const char *smooth : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (alters) text += std::string("\tfastAlters=") + alters + "\n";
                    if (smooth) text += std::string("\tsmoothPlay=") + smooth + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "fastAlters") == keyExpected(master, alters), "fastAlters" + where);
                    check(ClientImprovements::isOn(config, "smoothPlay") == keyExpected(master, smooth), "smoothPlay next to fastAlters" + where);
                    const std::string line = ClientImprovements::describe(config);
                    check(line.find(std::string(", fastAlters ") + (keyExpected(master, alters) ? "on" : "off")) != std::string::npos, "describe names fastAlters" + where);
                    ++alterCombinations;
                }
        check(alterCombinations == 27, "27 fastAlters combinations");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastAlters=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters off, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, fastAlters off");
        // the test switch: SWG_CLIENT_IMPROVEMENTS=0 after the configuration turns it off
        ConfigFile switched = configFrom("[ClientImprovements]\n\tfastAlters=1\n");
        setSwitch("0");
        check(ClientImprovements::applyEnvironmentSwitch(switched) == '0', "SWG_CLIENT_IMPROVEMENTS=0 applied (fastAlters)");
        setSwitch(nullptr);
        check(!ClientImprovements::isOn(switched, "fastAlters"), "SWG_CLIENT_IMPROVEMENTS=0 turns fastAlters off");
    }

    // gpuBatchSkinning and cachedShadowVolumes against enabled and each other, and in the start-up line
    {
        int w34Combinations = 0;
        for (const char *enabled : values)
            for (const char *batch : values)
                for (const char *shadows : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (batch) text += std::string("\tgpuBatchSkinning=") + batch + "\n";
                    if (shadows) text += std::string("\tcachedShadowVolumes=") + shadows + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "gpuBatchSkinning") == keyExpected(master, batch), "gpuBatchSkinning" + where);
                    check(ClientImprovements::isOn(config, "cachedShadowVolumes") == keyExpected(master, shadows), "cachedShadowVolumes" + where);
                    check(ClientImprovements::isOn(config, "gpuSkinning") == master, "gpuSkinning next to the gpuBatchSkinning / cachedShadowVolumes keys" + where);
                    const std::string line = ClientImprovements::describe(config);
                    check(line.find(std::string(", gpuBatchSkinning ") + (keyExpected(master, batch) ? "on" : "off")) != std::string::npos, "describe names gpuBatchSkinning" + where);
                    check(line.find(std::string(", cachedShadowVolumes ") + (keyExpected(master, shadows) ? "on" : "off")) != std::string::npos,
                          "describe names cachedShadowVolumes" + where);
                    ++w34Combinations;
                }
        check(w34Combinations == 27, "27 gpuBatchSkinning / cachedShadowVolumes combinations");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tgpuBatchSkinning=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning off, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, gpuBatchSkinning off");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tcachedShadowVolumes=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes off, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, cachedShadowVolumes off");
    }

    // fastAppearances (SkeletalAppearance2::configureFastAppearances reads isOn(config, "fastAppearances")) against enabled, next to the other keys, and in the
    // start-up line
    {
        int appearanceCombinations = 0;
        for (const char *enabled : values)
            for (const char *appearances : values)
                for (const char *fast : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (appearances) text += std::string("\tfastAppearances=") + appearances + "\n";
                    if (fast) text += std::string("\tfastRendering=") + fast + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "fastAppearances") == keyExpected(master, appearances), "fastAppearances" + where);
                    check(ClientImprovements::isOn(config, "fastRendering") == keyExpected(master, fast), "fastRendering next to fastAppearances" + where);
                    const std::string line = ClientImprovements::describe(config);
                    check(line.find(std::string(", fastAppearances ") + (keyExpected(master, appearances) ? "on" : "off")) != std::string::npos,
                          "describe names fastAppearances" + where);
                    ++appearanceCombinations;
                }
        check(appearanceCombinations == 27, "27 fastAppearances combinations");
        check(!ClientImprovements::isOn(configFrom("[ClientImprovements]\n\tfastAppearances=no\n"), "fastAppearances"), "fastAppearances=no");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastAppearances=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances off, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, fastAppearances off");
    }

    // fastMessagePump and fastFpuControl (FrameStartImprovements::readSettings, which ClientMain installs) against enabled and each other, in the start-up
    // line, and the test switch SWG_CLIENT_IMPROVEMENTS=0
    {
        int frameStartCombinations = 0;
        for (const char *enabled : values)
            for (const char *pump : values)
                for (const char *fpu : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (pump) text += std::string("\tfastMessagePump=") + pump + "\n";
                    if (fpu) text += std::string("\tfastFpuControl=") + fpu + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "fastMessagePump") == keyExpected(master, pump), "fastMessagePump" + where);
                    check(ClientImprovements::isOn(config, "fastFpuControl") == keyExpected(master, fpu), "fastFpuControl" + where);
                    const FrameStartImprovements::Settings settings = FrameStartImprovements::readSettings(config);
                    check(settings.improvementsEnabled == master, "FrameStartImprovements::readSettings enabled" + where);
                    check(settings.fastMessagePump == keyExpected(master, pump), "FrameStartImprovements::readSettings fastMessagePump" + where);
                    check(settings.fastFpuControl == keyExpected(master, fpu), "FrameStartImprovements::readSettings fastFpuControl" + where);
                    const std::string line = ClientImprovements::describe(config);
                    check(line.find(std::string(", fastMessagePump ") + (keyExpected(master, pump) ? "on" : "off")) != std::string::npos, "describe names fastMessagePump" + where);
                    check(line.find(std::string(", fastFpuControl ") + (keyExpected(master, fpu) ? "on" : "off")) != std::string::npos, "describe names fastFpuControl" + where);
                    ++frameStartCombinations;
                }
        check(frameStartCombinations == 27, "27 fastMessagePump / fastFpuControl combinations");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastMessagePump=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump off, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, fastMessagePump off");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastFpuControl=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl off, fastGroundLoad on, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, fastFpuControl off");
        // the test suite's improvements-off switch reaches both keys
        _putenv_s(ClientImprovements::cms_environmentSwitch, "0");
        ConfigFile switched = configFrom("[ClientImprovements]\n\tfastMessagePump=1\n\tfastFpuControl=1\n");
        ClientImprovements::applyEnvironmentSwitch(switched);
        _putenv_s(ClientImprovements::cms_environmentSwitch, "");
        const FrameStartImprovements::Settings off = FrameStartImprovements::readSettings(switched);
        check(!off.fastMessagePump && !off.fastFpuControl && !off.improvementsEnabled, "SWG_CLIENT_IMPROVEMENTS=0 turns fastMessagePump and fastFpuControl off");
    }

    // fastGroundLoad (FastGroundLoad::install reads isOn(config, "fastGroundLoad") and sets GroundLoadWork::setOn) against enabled, next to
    // fastLoadingScreen, in the start-up line, and the test switch SWG_CLIENT_IMPROVEMENTS=0
    {
        int groundLoadCombinations = 0;
        for (const char *enabled : values)
            for (const char *ground : values)
                for (const char *screen : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (ground) text += std::string("\tfastGroundLoad=") + ground + "\n";
                    if (screen) text += std::string("\tfastLoadingScreen=") + screen + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "fastGroundLoad") == keyExpected(master, ground), "fastGroundLoad" + where);
                    check(ClientImprovements::isOn(config, "fastLoadingScreen") == keyExpected(master, screen), "fastLoadingScreen next to fastGroundLoad" + where);
                    const std::string line = ClientImprovements::describe(config);
                    check(line.find(std::string(", fastGroundLoad ") + (keyExpected(master, ground) ? "on" : "off")) != std::string::npos,
                          "describe names fastGroundLoad" + where);
                    ++groundLoadCombinations;
                }
        check(groundLoadCombinations == 27, "27 fastGroundLoad / fastLoadingScreen combinations");
        check(!ClientImprovements::isOn(configFrom("[ClientImprovements]\n\tfastGroundLoad=no\n"), "fastGroundLoad"), "fastGroundLoad=no");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastGroundLoad=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad off, fastObjectWork on, fastCollision on, fastCharacterSheet on",
                  "describe, fastGroundLoad off");
        _putenv_s(ClientImprovements::cms_environmentSwitch, "0");
        ConfigFile switched = configFrom("[ClientImprovements]\n\tfastGroundLoad=1\n");
        ClientImprovements::applyEnvironmentSwitch(switched);
        _putenv_s(ClientImprovements::cms_environmentSwitch, "");
        check(!ClientImprovements::isOn(switched, "fastGroundLoad"), "SWG_CLIENT_IMPROVEMENTS=0 turns fastGroundLoad off");
    }

    // fastObjectWork (Game::install reads isOn(config, "fastObjectWork") next to fastAlters) against enabled and fastAlters, in the start-up line, and the
    // test switch SWG_CLIENT_IMPROVEMENTS=0
    {
        int objectWorkCombinations = 0;
        for (const char *enabled : values)
            for (const char *work : values)
                for (const char *alters : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (work) text += std::string("\tfastObjectWork=") + work + "\n";
                    if (alters) text += std::string("\tfastAlters=") + alters + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "fastObjectWork") == keyExpected(master, work), "fastObjectWork" + where);
                    check(ClientImprovements::isOn(config, "fastAlters") == keyExpected(master, alters), "fastAlters next to fastObjectWork" + where);
                    const std::string line = ClientImprovements::describe(config);
                    check(line.find(std::string(", fastObjectWork ") + (keyExpected(master, work) ? "on" : "off")) != std::string::npos, "describe names fastObjectWork" + where);
                    check(line.find(std::string(", fastAlters ") + (keyExpected(master, alters) ? "on" : "off")) != std::string::npos,
                          "describe names fastAlters next to fastObjectWork" + where);
                    ++objectWorkCombinations;
                }
        check(objectWorkCombinations == 27, "27 fastObjectWork combinations");
        check(!ClientImprovements::isOn(configFrom("[ClientImprovements]\n\tfastObjectWork=no\n"), "fastObjectWork"), "fastObjectWork=no");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastObjectWork=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork off, fastCollision on, fastCharacterSheet on",
                  "describe, fastObjectWork off");
        ConfigFile switched = configFrom("[ClientImprovements]\n\tfastObjectWork=1\n");
        setSwitch("0");
        check(ClientImprovements::applyEnvironmentSwitch(switched) == '0', "SWG_CLIENT_IMPROVEMENTS=0 applied (fastObjectWork)");
        setSwitch(nullptr);
        check(!ClientImprovements::isOn(switched, "fastObjectWork"), "SWG_CLIENT_IMPROVEMENTS=0 turns fastObjectWork off");
    }

    // fastCollision (ShaderPrimitiveSetTemplate::install -> FastCollision::configure, which reads FastCollision::readSetting) against enabled and a
    // neighbour, in the start-up line, and the test switch SWG_CLIENT_IMPROVEMENTS=0
    {
        int collisionCombinations = 0;
        for (const char *enabled : values)
            for (const char *collision : values)
                for (const char *alters : values)
                {
                    std::string text = "[ClientImprovements]\n";
                    if (enabled) text += std::string("\tenabled=") + enabled + "\n";
                    if (collision) text += std::string("\tfastCollision=") + collision + "\n";
                    if (alters) text += std::string("\tfastAlters=") + alters + "\n";
                    const ConfigFile config = configFrom(text);
                    const bool master = !enabled || enabled[0] == '1';
                    const std::string where = " for\n" + text;
                    check(ClientImprovements::isOn(config, "fastCollision") == keyExpected(master, collision), "fastCollision" + where);
                    check(FastCollision::readSetting(config) == keyExpected(master, collision), "FastCollision::readSetting" + where);
                    check(ClientImprovements::isOn(config, "fastAlters") == keyExpected(master, alters), "fastAlters next to fastCollision" + where);
                    const std::string line = ClientImprovements::describe(config);
                    check(line.find(std::string(", fastCollision ") + (keyExpected(master, collision) ? "on" : "off")) != std::string::npos, "describe names fastCollision" + where);
                    ++collisionCombinations;
                }
        check(collisionCombinations == 27, "27 fastCollision combinations");
        checkText(ClientImprovements::describe(configFrom("[ClientImprovements]\n\tfastCollision=0\n")),
                  "enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on, no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on, safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on, smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on, cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on, fastObjectWork on, fastCollision off, fastCharacterSheet on",
                  "describe, fastCollision off");
        // configure() sets the switch the mesh collision code tests
        FastCollision::configure(configFrom("[ClientImprovements]\n\tfastCollision=0\n"));
        check(!FastCollision::isOn() && !FastCollision::isOnHere(), "FastCollision::configure: fastCollision=0 turns the switch off");
        FastCollision::configure(configFrom("[ClientImprovements]\n"));
        check(FastCollision::isOn() && FastCollision::isOnHere(), "FastCollision::configure: the default turns the switch on (on this thread)");
        // the test suite's improvements-off switch reaches it
        _putenv_s(ClientImprovements::cms_environmentSwitch, "0");
        ConfigFile switched = configFrom("[ClientImprovements]\n\tfastCollision=1\n");
        ClientImprovements::applyEnvironmentSwitch(switched);
        _putenv_s(ClientImprovements::cms_environmentSwitch, "");
        check(!FastCollision::readSetting(switched), "SWG_CLIENT_IMPROVEMENTS=0 turns fastCollision off");
        FastCollision::configure(switched);
        check(!FastCollision::isOn(), "FastCollision::configure after SWG_CLIENT_IMPROVEMENTS=0: off");
    }

    std::printf("w31_final_client_improvements_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
