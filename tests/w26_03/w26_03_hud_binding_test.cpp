// w26_03_hud_binding_test -- the PRODUCTION binding of the HUD service getTargetNothingUntargets (GroundHudBindings::install -> GroundHudServices).
// SwgCuiHud::selectTargetRadial and selectTargetTabbed clear the target on a click on nothing when
// CuiPreferences::getTargetNothingUntargets (byte, "targetNothingUntargets", default 1) returns true.  If the service were bound to
// CuiPreferences::getAllowTargetAnything (byte, default 0: the radial menu's preference), a click on nothing would never clear the target.
// The bound service must follow setTargetNothingUntargets and ignore the allowTargetAnything setter.
#include "CuiCoreTestSupport.h"
#include "TestHarness.h"

#include "AbstractFile.h"
#include "Callback.h"
#include "ConfigFile.h"
#include "CuiMediatorHost.h"
#include "CuiPreferences.h"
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
#include <functional>

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };

    void testBinding()
    {
        std::printf("-- GroundHudBindings::install binds getTargetNothingUntargets to CuiPreferences\n");
        CuiMediatorHost::reset();
        SwgCuiToolbarHost::reset();
        SwgCuiHudServices::reset();
        SwgCuiGroundRadarHost::reset();
        SwgCuiHudGround::resetHooks();
        CHECK(!SwgCuiHudServices::services().getTargetNothingUntargets);

        ConfigFile config;
        config.loadString("[ClientGame]\n\thudDisabled=0\n", ".", "<hud binding test>");
        GroundHudBindings::install(config);
        const std::function<bool()> untargets = SwgCuiHudServices::services().getTargetNothingUntargets;
        CHECK(static_cast<bool>(untargets));
        if (!untargets)
            return;

        // the original's default of the byte is 1 (and the allowTargetAnything byte is 0): with the defaults a click on nothing clears the target
        CHECK(untargets());
        CHECK(!CuiPreferences::getAllowTargetAnything());

        for (int untargetsOn = 0; untargetsOn < 2; ++untargetsOn)
            for (int allowAnything = 0; allowAnything < 2; ++allowAnything)
            {
                CuiPreferences::setTargetNothingUntargets(untargetsOn != 0);
                CuiPreferences::setAllowTargetAnything(allowAnything != 0);
                CHECK(untargets() == (untargetsOn != 0));
                if (untargets() != (untargetsOn != 0))
                    std::printf("   targetNothingUntargets %d allowTargetAnything %d -> service %d\n", untargetsOn, allowAnything, untargets() ? 1 : 0);
            }
        CuiPreferences::setTargetNothingUntargets(true);
        CuiPreferences::setAllowTargetAnything(false);
    }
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
        testBinding();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    std::printf("w26_03_hud_binding_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
