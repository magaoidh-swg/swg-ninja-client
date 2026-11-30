// door_effect_unit_test.cpp -- the doors play their open / close effects: the PlayEffectHook of the client.
//
// The original client hands SetupSharedCollision::install a PlayEffectHook, ClientEffectManager::playClientEffect(name, object, hardpoint) (0x523020, stored
// at 0x429844 of SetupClientGame::install), and DoorObject::alter (0x1290760) plays the effect of each door event (the style's open / close sound and
// particles) through it: the name as a PersistentCrcString, the first drawn door, the empty hardpoint (0x129083a..0x129085a).  Without the hook the doors
// are silent.  That the door asks for its effects is checked on the real doors of the install by w13_01_door_object_test.
#include "TestHarness.h"

#include "ClientEffectManager.h"
#include "ConfigFile.h"
#include "CrcStrings.h"
#include "PerThreadData.h"
#include "SetupSharedCollision.h"
#include "WalkSeams.h"

#include <cstdio>

namespace
{
    // the hook as DoorObject calls it
    typedef bool (*PlayEffectHook)(const CrcString &effectName, Object *object, const CrcLowerString &hardpoint);

    void testInstalled()
    {
        std::printf("-- WalkSeams::installCollision hands ClientEffectManager::playClientEffect (0x523020) to SetupSharedCollision (0x429844)\n");
        CHECK(SetupSharedCollision::getPlayEffectHook() == nullptr);
        ConfigFile config;
        WalkSeams::installCollision(config);
        CHECK(SetupSharedCollision::isInstalled());
        const PlayEffectHook expected = &ClientEffectManager::playClientEffect;
        CHECK(SetupSharedCollision::getPlayEffectHook() == reinterpret_cast<SetupSharedCollision::PlayEffectHook>(expected));

        // the door's call: without an object nothing is played (0x523026), and nothing is looked up
        const PlayEffectHook hook = reinterpret_cast<PlayEffectHook>(SetupSharedCollision::getPlayEffectHook());
        CHECK(hook != nullptr);
        if (hook)
            CHECK(!(*hook)(PersistentCrcString("clienteffect/door_open_metal_style_01.cef", true), nullptr, CrcLowerString::getEmpty()));
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();   // the ExitChain entries of the collision installs
    testInstalled();
    std::printf("door_effect_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
