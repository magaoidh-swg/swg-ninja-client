// w31_05_bounded_caches_test.cpp -- [ClientImprovements] boundedCaches (src/shared/boundedCaches/BoundedCaches.h).
//
// Checks, with the real ConfigFile and the real exe side of the graphics plugin's config services (DllExportBridge::getKeyInt, the function the plugin's imported
// ConfigFile::getKeyInt export forwards to):
//   * the switch: [ClientImprovements] enabled and boundedCaches, both default 1; either one 0 turns it off; no ConfigFile: off;
//   * the answer to the plugin's getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0x40) (Direct3d9::readConfig): 0x400 with the switch on and no
//     configured value, the configured value whatever the switch says, the plugin's default 0x40 with the switch off or without a ConfigFile (the v1.0 answer);
//   * every other key answers as before (the switch touches one key only), the section and key names are case-insensitive as ConfigFile's;
//   * the capacity the plugin makes of it (Direct3d9::installDynamicIndexBuffer: (size & 0x3fffff) << 9 indices): 32768 indices (64 KB) as v1.0, 524288 (1 MB) improved: the largest batch of
//     FullGeometrySkeletalAppearanceBatchRenderer (0x8000 indices) fills the v1.0 buffer exactly once, the improved one 16 times.
#include "BoundedCaches.h"
#include "ConfigFile.h"
#include "DllExport.h"
#include "DllExportBridge.h"

#include <cstdio>
#include <string>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const char *what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what);
        }
    }

    void checkInt(int actual, int expected, const char *what)
    {
        ++s_checks;
        if (actual != expected)
        {
            ++s_failures;
            std::printf("FAIL: %s: %d (0x%x), expected %d (0x%x)\n", what, actual, actual, expected, expected);
        }
    }

    ConfigFile configFrom(const std::string &text)
    {
        ConfigFile config;
        config.loadString(text, ".", "<w31_05>");
        return config;
    }

    // Direct3d9::installDynamicIndexBuffer: the capacity in indices
    int pluginCapacity(int size) { return static_cast<int>((static_cast<unsigned>(size) & 0x3fffffu) << 9); }
}

int main()
{
    const int pluginDefault = BoundedCaches::kOriginalDynamicIndexBufferSize;
    checkInt(pluginDefault, 0x40, "the plugin's default of dynamicIndexBufferSize (push 0x40)");

    // ---- the switch ----
    check(!BoundedCaches::isEnabledIn(nullptr), "no ConfigFile: off");
    const ConfigFile empty = configFrom("[SharedFoundation]\n\tframeRateLimit=30\n");
    check(BoundedCaches::isEnabledIn(&empty), "no [ClientImprovements] section: on (the default of the improved branch)");
    const ConfigFile off = configFrom("[ClientImprovements]\n\tenabled=0\n");
    check(!BoundedCaches::isEnabledIn(&off), "enabled=0: off");
    const ConfigFile keyOff = configFrom("[ClientImprovements]\n\tboundedCaches=0\n");
    check(!BoundedCaches::isEnabledIn(&keyOff), "boundedCaches=0: off");
    const ConfigFile bothOn = configFrom("[ClientImprovements]\n\tenabled=1\n\tboundedCaches=1\n");
    check(BoundedCaches::isEnabledIn(&bothOn), "enabled=1 boundedCaches=1: on");
    const ConfigFile masterOff = configFrom("[ClientImprovements]\n\tenabled=0\n\tboundedCaches=1\n");
    check(!BoundedCaches::isEnabledIn(&masterOff), "enabled=0 turns boundedCaches=1 off");

    // ---- the answer to the plugin ----
    checkInt(BoundedCaches::dynamicIndexBufferSize(nullptr, pluginDefault), 0x40, "no ConfigFile: the plugin's default");
    checkInt(BoundedCaches::dynamicIndexBufferSize(&empty, pluginDefault), 0x400, "switch on, no value: the improved default");
    checkInt(BoundedCaches::dynamicIndexBufferSize(&off, pluginDefault), 0x40, "enabled=0: the plugin's default (v1.0)");
    checkInt(BoundedCaches::dynamicIndexBufferSize(&keyOff, pluginDefault), 0x40, "boundedCaches=0: the plugin's default (v1.0)");
    const ConfigFile configuredOn = configFrom("[Direct3d9]\n\tdynamicIndexBufferSize=8\n");
    checkInt(BoundedCaches::dynamicIndexBufferSize(&configuredOn, pluginDefault), 8, "switch on, a configured value: the configured value");
    const ConfigFile configuredOff = configFrom("[Direct3d9]\n\tdynamicIndexBufferSize=0x80\n[ClientImprovements]\n\tboundedCaches=0\n");
    checkInt(BoundedCaches::dynamicIndexBufferSize(&configuredOff, pluginDefault), configuredOff.getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0, pluginDefault),
             "switch off, a configured value: what ConfigFile answers (v1.0)");

    // ---- the exe side of the plugin's ConfigFile::getKeyInt import ----
    DllExportServices::setConfig(&empty);
    checkInt(DllExportBridge::getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0x40), 0x400, "bridge, switch on: the improved default");
    checkInt(DllExportBridge::getKeyInt("direct3d9", "DynamicIndexBufferSize", 0x40), 0x400, "bridge: section and key are case-insensitive");
    checkInt(DllExportBridge::getKeyInt("Direct3d9", "dynamicVertexBufferSize", 0x100), 0x100, "bridge, switch on: another key keeps its default");
    checkInt(DllExportBridge::getKeyInt("Direct3d9", "fullscreenRefreshRate", 0), 0, "bridge, switch on: an unrelated key keeps its default");
    checkInt(DllExportBridge::getKeyInt("SharedFoundation", "frameRateLimit", 7), 30, "bridge, switch on: an unrelated configured key answers its value");
    DllExportServices::setConfig(&off);
    checkInt(DllExportBridge::getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0x40), 0x40, "bridge, enabled=0: the plugin's default (v1.0)");
    DllExportServices::setConfig(&keyOff);
    checkInt(DllExportBridge::getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0x40), 0x40, "bridge, boundedCaches=0: the plugin's default (v1.0)");
    DllExportServices::setConfig(&configuredOn);
    checkInt(DllExportBridge::getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0x40), 8, "bridge, a configured value wins");
    DllExportServices::setConfig(nullptr);
    checkInt(DllExportBridge::getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0x40), 0x40, "bridge without a ConfigFile: the caller's default (v1.0)");

    // ---- what the plugin makes of it ----
    checkInt(pluginCapacity(0x40), 32768, "v1.0 capacity: 32768 indices (64 KB)");
    checkInt(pluginCapacity(0x400), 524288, "improved capacity: 524288 indices (1 MB)");
    const int largestBatch = 0x8000;                                                       // FullGeometrySkeletalAppearanceBatchRenderer
    checkInt(pluginCapacity(0x40) / largestBatch, 1, "the v1.0 buffer holds one largest batch: every full batch is locked with D3DLOCK_DISCARD");
    checkInt(pluginCapacity(0x400) / largestBatch, 16, "the improved buffer holds 16 largest batches");

    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    if (s_failures)
        return 1;
    std::printf("PASS\n");
    return 0;
}
