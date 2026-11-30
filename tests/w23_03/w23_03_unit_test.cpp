// w23_03_unit_test -- unit tests of the space radar, the group window, the fly out page, the launch invitation, the formation window and
// the comm window.  The groups of tests live in the w23_03_*_tests.cpp files of this directory; every expectation is derived by hand from the behaviour of
// the original client.  No client assets are needed.
#include "TestHarness.h"

#include "Callback.h"
#include "CellProperty.h"
#include "CuiActionManager.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Transform.h"

#include <cstdio>

void runBlipTests();
void runLaunchTests();
void runPlanarTests();
void runFlyOutTests();
void runFormationTests();
void runConversationTests();
void runSphericalTests();
void runSetupTests();
void runRadarTests();

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    CellProperty::install();
    ObjectExternals::installContainerHooks();
    MemoryBlockManager::install(false);
    Object::install(false);
    DataTableManager::install(false);          // CuiSoundManager / PlanetMapManager open data tables (missing ones fail softly)
    CuiActionManager::install();               // the zoom actions of the radar are filed here
    Callback::install();                       // the callback lists of CuiPreferences (the radar select preference reaches the radar through one)
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        runBlipTests();
        runLaunchTests();
        runPlanarTests();
        runSphericalTests();
        runFlyOutTests();
        runFormationTests();
        runConversationTests();
        runSetupTests();
        runRadarTests();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
    std::printf("w23_03_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
