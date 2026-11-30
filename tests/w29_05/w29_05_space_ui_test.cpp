// w29_05_space_ui_test -- the small space UI items with hand-derived expectations:
//   * SwgCuiIMEIndicatorSpace: the same window as SwgCuiIMEIndicator -- sticky visible, the location saved but not the size -- registered last as
//     "WS_IMEIndicatorSpace" -> "/pda.imeSpace" (Constructor vtable, duplicate only)
//   * CuiIMEIndicator (CuiIMEManager): the name the HUD factory stores, replaced by the next name; no name, nothing to (de)activate
//   * SwgCuiSpaceFlyOutPageNamespace::getChassisSlotLongName: StringId("ship_slot_n", the name of the component type of the slot).localize.
#include "TestHarness.h"
#include "../inventory/InventoryTestSupport.h"
#include "../shipManagement/ShipTestSupport.h"

#include "CuiIMEIndicator.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "PerThreadData.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentType.h"
#include "SwgCuiIMEIndicator.h"
#include "SwgCuiMiscSetup.h"
#include "SwgCuiSpaceFlyOutPage.h"
#include "UIPage.h"

#include <string>

namespace
{
    void testIMEIndicatorSpace()
    {
        std::printf("-- SwgCuiIMEIndicatorSpace: sticky visible, saved location only\n");
        UIPage *const top = InventoryTest::loadPage("<Page Name='top' Size='800,600'><Page Name='ime' Size='120,30'/></Page>", "ime");
        CHECK(top != nullptr);
        if (!top)
            return;
        SwgCuiIMEIndicatorSpace *const indicator = new SwgCuiIMEIndicatorSpace(*top);
        indicator->fetch();
        CHECK(indicator->hasState(CuiMediator::MS_stickyVisible));
        CHECK(!indicator->hasState(CuiMediator::MS_settingsAutoSize));
        CHECK(indicator->hasState(CuiMediator::MS_settingsAutoLoc));
        indicator->release();
        CuiMediator::garbageCollect(true);
    }

    void testRegistration()
    {
        std::printf("-- SwgCuiMiscSetup: WS_IMEIndicatorSpace -> /pda.imeSpace (workspace window)\n");
        CuiMediatorFactory::install();
        CHECK(CuiMediatorFactory::findConstructor("WS_IMEIndicatorSpace") == nullptr);
        SwgCuiMiscSetup::installMediators();
        CuiMediatorFactory::ConstructorBase *const space = CuiMediatorFactory::findConstructor("WS_IMEIndicatorSpace");
        CuiMediatorFactory::ConstructorBase *const ground = CuiMediatorFactory::findConstructor("WS_IMEIndicator");
        CHECK(space != nullptr && ground != nullptr);
        if (space && ground)
        {
            CHECK(space->getPath() == "/pda.imeSpace" && space->isDuplicateOnly());
            CHECK(ground->getPath() == "/pda.ime" && ground->isDuplicateOnly());
            CHECK(std::string(space->getTypeId().name()).find("SwgCuiIMEIndicatorSpace") != std::string::npos);
        }
        CuiMediatorFactory::remove();
    }

    void testIndicatorName()
    {
        std::printf("-- CuiIMEIndicator: the stored window name and the no-name guard of\n");
        CuiMediatorFactory::install();                  // the deactivations go through the factory (no workspace: they find nothing)
        CuiIMEIndicator::reset();
        CHECK(CuiIMEIndicator::getIndicatorName().empty());
        CuiIMEIndicator::activate(true);                 // no name: nothing happens (no workspace is needed)
        CuiIMEIndicator::activate(false);
        CuiIMEIndicator::setIndicator("WS_IMEIndicator");
        CHECK(CuiIMEIndicator::getIndicatorName() == "WS_IMEIndicator");
        CuiIMEIndicator::setIndicator("WS_IMEIndicatorSpace");
        CHECK(CuiIMEIndicator::getIndicatorName() == "WS_IMEIndicatorSpace");
        CuiIMEIndicator::setIndicator(nullptr);
        CHECK(CuiIMEIndicator::getIndicatorName().empty());
        CuiIMEIndicator::reset();
        CuiMediatorFactory::remove();
    }

    void testChassisSlotLongName()
    {
        std::printf("-- getChassisSlotLongName: \"ship_slot_n\" + the component type name of the slot\n");
        ShipTest::StringTables tables;
        tables["ship_slot_n"]["reactor"] = "Reactor Slot";
        tables["ship_slot_n"]["engine"] = "Engine Slot";
        tables["ship_slot_n"]["weapon"] = "Weapon Slot";
        ShipTest::installLocalization(tables);
        using SwgCuiSpaceFlyOutPageNamespace::getChassisSlotLongName;
        // the slot -> component type table: slot 0 is a reactor, slot 1 an engine, the weapon slots 12 .. 111 are weapons
        CHECK(ShipTest::N(getChassisSlotLongName(ShipChassisSlotType::SCST_reactor)) == "Reactor Slot");
        CHECK(ShipTest::N(getChassisSlotLongName(ShipChassisSlotType::SCST_engine)) == "Engine Slot");
        CHECK(ShipTest::N(getChassisSlotLongName(ShipChassisSlotType::SCST_weapon_first)) == "Weapon Slot");
        CHECK(ShipTest::N(getChassisSlotLongName(ShipChassisSlotType::SCST_weapon_last)) == "Weapon Slot");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    PerThreadData::install();
    testIMEIndicatorSpace();
    testRegistration();
    testIndicatorName();
    testChassisSlotLongName();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
