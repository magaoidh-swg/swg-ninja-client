// w10i_03_mediators_unit_test.cpp -- the registrations of SwgCuiMediatorFactorySetup::install.
// Every registration whose screen class exists is bound (90 of them); the four that stay pending are the ones whose class is not part of the repository:
// IMEInput, DebugInfoPage, BugSubmission and VehicleProto (debug / feature stub pages).  Registering a name before its class exists would hand the factory a
// constructor that cannot build the screen, so the install keeps logging them as UNIMPLEMENTED.  SwgCuiNews and the IME indicators are registered by SwgCuiMiscSetup.
// When one of the pending classes is added this list changes and this test says so.
#include "TestHarness.h"
#include "CuiCoreTestSupport.h"

#include "CuiMediatorFactory.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "IffSource.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SwgCuiMediatorFactorySetup.h"
#include "UIManager.h"

#include <set>
#include <string>
#include <vector>

using namespace CuiTest;

namespace
{
    void testPendingList()
    {
        std::printf("-- SwgCuiMediatorFactorySetup::install: only the screens without a reconstructed class stay pending\n");
        using namespace SwgCuiMediatorFactorySetup;
        UIPage *const top = loadPage("<Page Name='top' Size='200,100'/>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        install();
        CHECK(isInstalled());

        // HudSpace, WS_ShipTargetInfo and WS_ShipSelfInfo have their classes, SwgCuiHudSpace / CuiShipTargetInfo / CuiShipSelfInfo
        // WS_SpaceConversation, WS_SpaceAssignPlayerFormation and WS_SpaceGroupLaunch have theirs
        const char *const space[] = { "WS_IMEIndicatorSpace" };   // has its class and is registered: not in the expected set below
        const char *const withoutClass[] = { "IMEInput", "DebugInfoPage", "BugSubmission", "VehicleProto" };
        std::set<std::string> expected;
        (void)space;        // WS_IMEIndicatorSpace has its class (SwgCuiIMEIndicatorSpace) and is registered by SwgCuiMiscSetup
        for (size_t i = 0; i < sizeof(withoutClass) / sizeof(withoutClass[0]); ++i)
            expected.insert(withoutClass[i]);
        CHECK_EQ(static_cast<int>(expected.size()), 4);                             // every other screen has its class

        const std::vector<std::string> pending = getPendingNames();
        const std::set<std::string> actual(pending.begin(), pending.end());
        CHECK_EQ(static_cast<int>(pending.size()), 4);
        CHECK(actual == expected);
        for (std::set<std::string>::const_iterator i = actual.begin(); i != actual.end(); ++i)
            if (expected.find(*i) == expected.end())
                std::printf("   unexpected pending registration: %s\n", i->c_str());
        for (std::set<std::string>::const_iterator i = expected.begin(); i != expected.end(); ++i)
            if (actual.find(*i) == actual.end())
                std::printf("   registered now: %s\n", i->c_str());

        // LoadingSpace has its class now
        // every other registration of the table has its constructor
        int bound = 0;
        for (size_t i = 0; i < getRegistrationCount(); ++i)
            if (CuiMediatorFactory::findConstructor(getRegistration(i).name))
                ++bound;
        CHECK_EQ(bound, 90);
        remove();
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    DataTableManager::install(false);
    Random::install(77);
    testPendingList();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
