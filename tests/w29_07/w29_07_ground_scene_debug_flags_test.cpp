// w29_07_ground_scene_debug_flags_test -- GroundScene::install debug flag registrations and their removal (GroundSceneNamespace::remove).
// Expected names / sections are read from the original's string table: "ClientGame" for six of them, "ClientGame/GroundScene" for testSpaceDeathUsingPanorama.
#include "ConfigClientGame.h"
#include "ConfigFile.h"
#include "DebugFlags.h"
#include "GroundScene.h"
#include "PerThreadData.h"

#include <cstdio>
#include <cstring>

namespace
{
    int s_failures = 0;
    void check(bool ok, const char *what)
    {
        if (!ok)
        {
            std::printf("FAIL: %s\n", what);
            ++s_failures;
        }
    }
}

int main()
{
    PerThreadData::install();
    ConfigClientGame::installDefaults();
    ConfigFile config;
    config.loadString("[ClientGame]\ntestCollision=1\ngroundSceneNoDraw=1\n[ClientGame/GroundScene]\ntestSpaceDeathUsingPanorama=1\n", ".");
    DebugFlags::reset();
    DebugFlags::setConfigFile(&config);

    GroundScene::install();

    static const struct { const char *section; const char *name; bool expected; } kFlags[] = {
        { "ClientGame", "logCreateMessages", false },
        { "ClientGame", "testCollision", true },
        { "ClientGame", "renderDetailLevel", false },
        { "ClientGame", "renderProjectilePath", false },
        { "ClientGame", "letterBoxedViewport", false },
        { "ClientGame/GroundScene", "testSpaceDeathUsingPanorama", true },
        { "ClientGame", "groundSceneNoDraw", true },
    };
    check(DebugFlags::getNumberOfFlags() == 7, "seven flags registered");
    for (const auto &f : kFlags)
    {
        const bool *flag = DebugFlags::findFlag(f.section, f.name);
        char what[160];
        std::snprintf(what, sizeof(what), "flag %s/%s registered", f.section, f.name);
        check(flag != nullptr, what);
        if (flag)
        {
            std::snprintf(what, sizeof(what), "flag %s/%s initial value from the configuration", f.section, f.name);
            check(*flag == f.expected, what);
        }
    }
    // GroundSceneNamespace::remove unregisters six of the seven flags: groundSceneNoDraw stays registered in the original
    GroundScene::remove();
    check(DebugFlags::getNumberOfFlags() == 1, "remove leaves exactly one flag registered");
    for (const auto &f : kFlags)
    {
        const bool stays = std::strcmp(f.name, "groundSceneNoDraw") == 0;
        char what[160];
        std::snprintf(what, sizeof(what), "flag %s/%s %s after remove", f.section, f.name, stays ? "still registered" : "unregistered");
        check((DebugFlags::findFlag(f.section, f.name) != nullptr) == stays, what);
    }
    std::printf(s_failures ? "w29_07_ground_scene_debug_flags_test: %d FAILED\n" : "w29_07_ground_scene_debug_flags_test: PASS\n", s_failures);
    return s_failures ? 1 : 0;
}
