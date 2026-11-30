// w21_02_manager_steps_test -- four CuiManagerManager steps are plugged in by GroundHudBindings::install and not reported UNIMPLEMENTED:
//   four install steps and their four remove steps (two empty functions, the radial menu label
//   table (a const table here), the write-only loadout flag / lazily loaded map, and the chatter speech list that is emptied and loaded again).
#include "CuiCoreTestSupport.h"
#include "TestHarness.h"
#include "AbstractFile.h"
#include "Callback.h"
#include "CommandHost.h"
#include "ConfigFile.h"
#include "CuiManagerManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "Fatal.h"
#include "GroundHudBindings.h"
#include "LocalMachineOptionManager.h"
#include "LocalizationManager.h"
#include "PerThreadData.h"
#include "SwgCuiGroundRadarHost.h"
#include "SwgCuiHudGround.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiToolbarHost.h"
#include "UIVolumePage.h"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace
{
    std::string stepText(const char *phase, unsigned int address)
    {
        char text[96];
        std::snprintf(text, sizeof(text), "CuiManagerManager %s step 0x%06x", phase, address);
        return text;
    }

    void testSteps()
    {
        std::printf("-- CuiManagerManager steps\n");
        CuiMediatorHost::reset();
        SwgCuiToolbarHost::reset();
        SwgCuiHudServices::reset();
        SwgCuiGroundRadarHost::reset();
        SwgCuiHudGround::resetHooks();
        CuiManagerManager::clearHandlers();

        ConfigFile config;
        config.loadString("[ClientGame]\n\tdisableMovementInventoryOverload=5\n\tdebugPrint=1\n\thudDisabled=0\n", ".", "<w21-02 test>");
        GroundHudBindings::install(config);
        CuiMediatorHost::clearUnimplementedReports();

        const unsigned int installSteps[] = { 0x97fd60, 0xa02d60, 0x9c8500, 0xa0d800 };
        const unsigned int removeSteps[] = { 0x97fd70, 0xa08c90, 0x9c8510, 0xa0d8f0 };
        // the steps are part of the original lists
        for (unsigned int address : installSteps)
        {
            bool found = false;
            for (unsigned int step : CuiManagerManager::steps(CuiManagerManager::Install))
                found = found || step == address;
            CHECK(found);
        }
        for (unsigned int address : removeSteps)
        {
            bool found = false;
            for (unsigned int step : CuiManagerManager::steps(CuiManagerManager::Remove))
                found = found || step == address;
            CHECK(found);
        }

        // the chatter list of needs the data table manager; the steps only forget a loaded list, ChatterSpeech::getCommands builds it on first use
        CuiManagerManager::install(nullptr);
        const std::set<std::string> &afterInstall = CuiMediatorHost::unimplementedReports();
        for (unsigned int address : installSteps)
            CHECK(afterInstall.count(stepText("install", address)) == 0);
        bool someOtherStepReported = false;
        for (const std::string &line : afterInstall)
            someOtherStepReported = someOtherStepReported || line.find("CuiManagerManager install step") != std::string::npos;
        CHECK(someOtherStepReported);                                                     // the other steps stay reported until they are bound

        CuiManagerManager::remove();
        const std::set<std::string> &afterRemove = CuiMediatorHost::unimplementedReports();
        for (unsigned int address : removeSteps)
            CHECK(afterRemove.count(stepText("remove", address)) == 0);
    }
}

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (!LocalizationManager::isInstalled())
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    UIVolumePage::registerLoader();
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        Callback::install();
        CurrentUserOptionManager::install();
        LocalMachineOptionManager::install();
        testSteps();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    std::printf("w21_02_manager_steps_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
