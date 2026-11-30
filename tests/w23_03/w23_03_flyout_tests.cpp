// w23_03_flyout_tests.cpp -- the ship system fly out page (SwgCuiSpaceFlyOutPage, the namespace functions, FlyOutTab ..) on a synthetic "FlyOut" page:
// the registered buttons and their TypeIndex properties, the pop out tabs and their lifespan, the button handler, the weapon group announcement and the scene change.  The
// state of the components of a real ship (triggerDamageInformation) is in w23_03_ship_test.cpp (testDamageFlow).  Expectations come from the behaviour of the original client.
#include "TestHarness.h"

#include "W2303Support.h"

#include "Emitter.h"
#include "Message.h"
#include "ShipWeaponGroupManager.h"
#include "SwgCuiSpaceFlyOutPage.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"

#include <cfloat>
#include <cstdio>

using namespace W2303Test;
using namespace SwgCuiSpaceFlyOutPageNamespace;

void runFlyOutTests();

namespace
{
    const char *const kFlyOutDoc =
        "<Page Name='root' Size='800,600'><Page Name='FlyOut' Size='300,200'>"
        "<Data Name='CodeData' popOut='popOut' buttonArmor='buttonArmor' buttonCapacitor='buttonCapacitor' buttonEngine='buttonEngine' buttonWeapon='buttonWeapon' "
        "buttonShield='buttonShield' buttonReactor='buttonReactor'/>"
        "<Button Name='buttonArmor' Location='10,20' Size='20,20'/><Button Name='buttonCapacitor' Location='40,20' Size='20,20'/>"
        "<Button Name='buttonEngine' Location='70,20' Size='20,20'/><Button Name='buttonWeapon' Location='100,20' Size='20,20'/>"
        "<Button Name='buttonShield' Location='130,20' Size='20,20'/><Button Name='buttonReactor' Location='160,20' Size='20,20'/>"
        "<Page Name='popOut' Size='100,30'><Data Name='CodeData' text='text' percent='percent' component='component'/>"
        "<Text Name='text'/><Text Name='percent'/><Text Name='component'/></Page>"
        "</Page></Page>";

    SwgCuiSpaceFlyOutPage *makeFlyOut(UIPage *&page)
    {
        clearStaticStateForTest();
        page = loadPage(kFlyOutDoc, "FlyOut");
        CHECK(page != nullptr);
        if (!page)
            return nullptr;
        SwgCuiSpaceFlyOutPage *const flyOut = new SwgCuiSpaceFlyOutPage(*page);
        flyOut->fetch();
        return flyOut;
    }

    std::string propertyOf(UIButton *button, int type)
    {
        UIString value;
        if (!getTypeIndex(button, type, value))
            return "-";
        return NU(value);
    }

    void testRegistration()
    {
        std::printf("-- the constructor: the buttons of the systems\n");
        CHECK_STR(SwgCuiSpaceFlyOutPage::MediatorName, "FlyOut");
        CHECK(sameBits(SwgCuiSpaceFlyOutPage::DefaultTabLifespan, 3.5f) && sameBits(SwgCuiSpaceFlyOutPage::DisablePageDuration, 0.25f));
        CHECK(bitsOf(SwgCuiSpaceFlyOutPage::UpdateDuration) == 0x3eaaaaabu);
        CHECK(sameBits(SwgCuiSpaceFlyOutPage::WeaponGroupTimeout, 1.0f));
        CHECK_EQ(SlotCount, 0x70);

        UIPage *page = nullptr;
        SwgCuiSpaceFlyOutPage *const flyOut = makeFlyOut(page);
        if (!flyOut)
            return;
        CHECK(getPopOutPageSample() != nullptr && !getPopOutPageSample()->IsVisible());                 // the sample is hidden
        // armor 4 / 5, capacitor 6, engine 1, weapons 12 .. 0x6f (100 slots), shields 2 / 3, reactor 0
        CHECK_EQ(getRegisteredPageCount(), static_cast<size_t>(2 + 1 + 1 + 100 + 2 + 1));
        for (int slot = 0; slot < SlotCount; ++slot)
        {
            const bool expected = slot <= 6 || slot >= 12;
            if (hasValidFlyOutPage(slot) != expected)
                CHECK(hasValidFlyOutPage(slot) == expected);
        }
        CHECK(hasValidFlyOutPage(0) && hasValidFlyOutPage(6) && !hasValidFlyOutPage(7) && !hasValidFlyOutPage(11) && hasValidFlyOutPage(12) && hasValidFlyOutPage(0x6f));
        CHECK(!hasValidFlyOutPage(0x70) && !hasValidFlyOutPage(-1));

        UIButton *const armor = getFlyoutButton(4);
        UIButton *const weapon = getFlyoutButton(12);
        UIButton *const shield = getFlyoutButton(2);
        CHECK(armor && getFlyoutButton(5) == armor && armor->IsName("buttonArmor"));
        CHECK(weapon && getFlyoutButton(0x6f) == weapon && weapon->IsName("buttonWeapon"));
        CHECK(shield && getFlyoutButton(3) == shield && shield->IsName("buttonShield"));
        CHECK(getFlyoutButton(6) && getFlyoutButton(6)->IsName("buttonCapacitor"));
        CHECK(getFlyoutButton(1) && getFlyoutButton(1)->IsName("buttonEngine"));
        CHECK(getFlyoutButton(0) && getFlyoutButton(0)->IsName("buttonReactor"));
        CHECK(getFlyoutButton(7) == nullptr && getFlyoutButton(11) == nullptr && getFlyoutButton(200) == nullptr);

        // "TypeIndex<slot>" properties: the number a multi slot system shows next to its name
        CHECK_EQ(propertyOf(armor, 4), std::string("1"));
        CHECK_EQ(propertyOf(armor, 5), std::string("2"));
        CHECK_EQ(propertyOf(shield, 2), std::string("1"));
        CHECK_EQ(propertyOf(shield, 3), std::string("2"));
        CHECK_EQ(propertyOf(weapon, 12), std::string("1"));
        CHECK_EQ(propertyOf(weapon, 13), std::string("2"));
        CHECK_EQ(propertyOf(weapon, 0x6f), std::string("100"));
        CHECK_EQ(propertyOf(getFlyoutButton(1), 1), std::string("-"));               // single systems carry none
        CHECK(!getTypeIndex(nullptr, 4, *new UIString));

        addTypeIndex(nullptr, 4, 9);                                                 // a null button is ignored
        addTypeIndex(armor, 40, 77);
        CHECK_EQ(propertyOf(armor, 40), std::string("77"));

        // the page has a minimum size after construction (the authoring fix up)
        CHECK(page->GetMinimumSize() == page->GetSize() && page->GetMaximumSize() == page->GetSize());
        CHECK(page->IsVisible());
        flyOut->release();
        clearStaticStateForTest();
    }

    void testTabs()
    {
        std::printf("-- the pop out tabs, FlyOutTab\n");
        UIPage *page = nullptr;
        SwgCuiSpaceFlyOutPage *const flyOut = makeFlyOut(page);
        if (!flyOut)
            return;
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK(createTab(12, nullptr) == nullptr);

        FlyOutTab *const tab = createTab(12, page, true);
        CHECK(tab != nullptr);
        if (!tab)
        {
            flyOut->release();
            return;
        }
        CHECK_EQ(getTabCount(), static_cast<size_t>(1));
        CHECK(findTab(12) == tab && findTab(13) == nullptr);
        CHECK_EQ(tab->getChassisSlot(), 12);
        CHECK(tab->getFlyout() != nullptr && tab->getFlyout() != getPopOutPageSample());           // a duplicate of the sample
        CHECK(tab->getFlyout() && tab->getFlyout()->GetParent() == page && tab->getFlyout()->IsVisible() && tab->getFlyout()->IsEnabled());
        CHECK(tab->getText() && tab->getPercent() && tab->getComponent());
        CHECK(sameBits(tab->getLifespan(), 3.5f) && sameBits(tab->getDisable(), 0.25f) && sameBits(tab->getTime(), 0.0f));
        // placed at the button of the system
        CHECK(tab->getFlyout()->GetLocation().x == getFlyoutButton(12)->GetLocation().x && tab->getFlyout()->GetLocation().y == getFlyoutButton(12)->GetLocation().y);
        CHECK_EQ(getVisibleButtonCount(), static_cast<size_t>(1));                        // the button of the tab counts as shown

        // the same slot again: the same tab with its life restarted
        tab->update(1.0f);
        CHECK(sameBits(tab->getTime(), 1.0f));
        CHECK(createTab(12, page, true) == tab);
        CHECK(sameBits(tab->getTime(), 0.0f));
        CHECK_EQ(getTabCount(), static_cast<size_t>(1));

        // the texts: setPercent "<percent>%" (truncated), setText: the damage type and "<slot> <index>", setTextOnly: the text, nothing else
        tab->setPercent(W("Laser"), W("Weapon"), 0.375f);
        CHECK_EQ(N(tab->getPercent()->GetLocalText().empty() ? tab->getPercent()->GetText() : tab->getPercent()->GetLocalText()), std::string("37%"));
        CHECK_EQ(N(tab->getText()->GetText()), std::string("Laser"));
        CHECK_EQ(N(tab->getComponent()->GetText()), std::string("Weapon"));
        tab->setPercent(W("Laser"), W("Weapon"), 1.0f);
        CHECK_EQ(N(tab->getPercent()->GetText()), std::string("100%"));
        tab->setPercent(W("Laser"), W("Weapon"), 0.0f);
        CHECK_EQ(N(tab->getPercent()->GetText()), std::string("0%"));
        tab->setPercent(W("Laser"), W("Weapon"), 0.999f);
        CHECK_EQ(N(tab->getPercent()->GetText()), std::string("99%"));
        tab->setText(W("Engine"), W("Slot"), W("Disabled"), W("2"));
        CHECK_EQ(N(tab->getPercent()->GetText()), std::string("Disabled"));
        CHECK_EQ(N(tab->getText()->GetText()), std::string("Engine"));
        CHECK_EQ(N(tab->getComponent()->GetText()), std::string("Slot 2"));
        tab->setTextOnly(W("Weapon group 2 selected"));
        CHECK_EQ(N(tab->getText()->GetText()), std::string("Weapon group 2 selected"));
        CHECK(tab->getPercent()->GetText().empty() && tab->getComponent()->GetText().empty());

        // the lifespan: the page is disabled for the last 0.25 seconds (its disable effector plays), the tab is released when the time is over
        CHECK(!tab->update(3.1f));
        CHECK(tab->getFlyout()->IsEnabled());
        CHECK(!tab->update(0.1f));                                  // 3.2 so far: 0.3 left
        CHECK(tab->getFlyout()->IsEnabled());
        CHECK(!tab->update(0.1f));                                  // checked before the step: 0.3 left at that point
        CHECK(tab->getFlyout()->IsEnabled());
        CHECK(!tab->update(0.1f));                                  // now 3.4 passed before the step... 0.2 left: disabled
        CHECK(!tab->getFlyout()->IsEnabled());
        CHECK(tab->update(0.2f));                                   // 3.7 >= 3.5

        // updateTabs deletes the expired tabs (and with them the page of the tab)
        UIPage *const tabPage = tab->getFlyout();
        CHECK(tabPage->GetParent() == page);
        updateTabs(0.0f);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK_EQ(getVisibleButtonCount(), static_cast<size_t>(0));

        // deleteTab by slot / by pointer / deleteTabs
        FlyOutTab *const a = createTab(4, page, false);
        FlyOutTab *const b = createTab(5, page, true);
        FlyOutTab *const c = createTab(6, page, true);
        CHECK(a && b && c);
        CHECK_EQ(getTabCount(), static_cast<size_t>(3));
        CHECK_EQ(getVisibleButtonCount(), static_cast<size_t>(3));
        deleteTab(5);
        CHECK(findTab(5) == nullptr && getTabCount() == 2);
        deleteTab(5);                                               // a slot without a tab: nothing
        CHECK_EQ(getTabCount(), static_cast<size_t>(2));
        deleteTab(a);
        CHECK(findTab(4) == nullptr && getTabCount() == 1);
        deleteTab(static_cast<FlyOutTab *>(nullptr));
        updateTabs(1.0f);                                           // the tab of the capacitor is half way through its life
        CHECK_EQ(getTabCount(), static_cast<size_t>(1));
        deleteTabs();
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK_EQ(getVisibleButtonCount(), static_cast<size_t>(0));
        flyOut->release();
        clearStaticStateForTest();
    }

    void testButtonsAndMessages()
    {
        std::printf("-- OnButtonPressed, receiveMessage, the component table\n");
        UIPage *page = nullptr;
        SwgCuiSpaceFlyOutPage *const flyOut = makeFlyOut(page);
        if (!flyOut)
            return;
        // the table starts zero filled (the constructor clears the initialised flags)
        for (int slot = 0; slot < SlotCount; ++slot)
            getComponentInfo(slot).m_isInitialized = true;
        resetComponentInfo();
        for (int slot = 0; slot < SlotCount; ++slot)
            if (getComponentInfo(slot).m_isInitialized)
                CHECK(!getComponentInfo(slot).m_isInitialized);

        // a button press asks for the state of every slot of the button again: damage FLT_MAX, flags 0, refresh set
        flyOut->OnButtonPressed(getFlyoutButton(2));
        CHECK(getComponentInfo(2).m_refreshInfo && getComponentInfo(3).m_refreshInfo && !getComponentInfo(4).m_refreshInfo);
        CHECK(sameBits(getComponentInfo(2).m_damage, FLT_MAX) && sameBits(getComponentInfo(3).m_damage, FLT_MAX));
        CHECK_EQ(getComponentInfo(2).m_flags, 0);
        flyOut->OnButtonPressed(getFlyoutButton(12));
        for (int slot = 12; slot < SlotCount; ++slot)
            if (!getComponentInfo(slot).m_refreshInfo)
                CHECK(getComponentInfo(slot).m_refreshInfo);
        flyOut->OnButtonPressed(nullptr);                            // nothing
        flyOut->OnButtonPressed(page);                               // not a system button: nothing
        CHECK(!getComponentInfo(0).m_refreshInfo && !getComponentInfo(1).m_refreshInfo);

        // Game::SCENE_CHANGED forgets what the page has seen
        getComponentInfo(0).m_isInitialized = true;
        getComponentInfo(5).m_isInitialized = true;
        MessageDispatch::Emitter emitter;
        flyOut->receiveMessage(emitter, MessageDispatch::MessageBase("Game::SCENE_CHANGED"));
        CHECK(!getComponentInfo(0).m_isInitialized && !getComponentInfo(5).m_isInitialized);
        getComponentInfo(0).m_isInitialized = true;
        flyOut->receiveMessage(emitter, MessageDispatch::MessageBase("Game::SOMETHING_ELSE"));
        CHECK(getComponentInfo(0).m_isInitialized);

        // ComponentInfo::refresh itself
        ComponentInfo info;
        CHECK(!info.m_isInitialized && !info.m_refreshInfo && sameBits(info.m_damage, 0.0f) && info.m_flags == 0);
        info.m_flags = 5;
        info.refresh();
        CHECK(info.m_refreshInfo && sameBits(info.m_damage, FLT_MAX) && info.m_flags == 0);

        // isDesiredComponentFlag: disabled | lowPower | active | demolished are reported (the flags & 0xf)
        CHECK(!isDesiredComponentFlag(0));
        CHECK(isDesiredComponentFlag(1) && isDesiredComponentFlag(2) && isDesiredComponentFlag(4) && isDesiredComponentFlag(8) && isDesiredComponentFlag(0xf));
        CHECK(!isDesiredComponentFlag(0x10) && !isDesiredComponentFlag(0x100));
        flyOut->release();
        clearStaticStateForTest();
    }

    void testWeaponGroupAnnouncement()
    {
        std::printf("-- the weapon group announcement of update\n");
        StringTables tables;
        tables["ui_spacehud"]["selectedgroupprose"] = "Group selected";
        installLocalization(tables);
        ProseHost host;
        ProsePackageManagerClient::setHost(&host);

        UIPage *page = nullptr;
        SwgCuiSpaceFlyOutPage *const flyOut = makeFlyOut(page);
        if (!flyOut)
            return;
        flyOut->activate();                                          // performActivate: updating, the transceiver connections
        CHECK(flyOut->isUpdating());

        // the group changed: the group is remembered, the timer restarts
        flyOut->onWeaponGroupChanged(std::make_pair(ShipWeaponGroupManager::GroupType(0), 2));
        CHECK_EQ(getSelectedWeaponGroup(), 2);
        CHECK(sameBits(getSelectedWeaponGroupTime(), 0.0f));

        // half a second: nothing yet; the timer runs
        flyOut->update(0.5f);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK(sameBits(getSelectedWeaponGroupTime(), 0.5f));
        CHECK_EQ(getSelectedWeaponGroup(), 2);

        // a second: the tab of the first weapon slot (12) shows the text of the group (the player's group number + 1), without a sound, the group is forgotten
        flyOut->update(0.5f);
        CHECK_EQ(getSelectedWeaponGroup(), -1);
        CHECK(sameBits(getSelectedWeaponGroupTime(), 0.0f));
        CHECK_EQ(getTabCount(), static_cast<size_t>(1));
        FlyOutTab *const tab = findTab(12);
        CHECK(tab != nullptr);
        if (tab)
        {
            CHECK_EQ(N(tab->getText()->GetText()), std::string("Group selected"));
            CHECK(tab->getPercent()->GetText().empty() && tab->getComponent()->GetText().empty());
        }
        CHECK_EQ(host.lastDigit, 3);                                  // group index 2 -> "group 3"

        // the tab lives its 3.5 seconds and goes (the page is updated each frame)
        flyOut->update(3.0f);
        CHECK_EQ(getTabCount(), static_cast<size_t>(1));
        flyOut->update(0.6f);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));

        // no group selected: no tab
        flyOut->update(2.0f);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));

        // deactivate stops the updates
        flyOut->deactivate();
        CHECK(!flyOut->isUpdating());
        flyOut->release();
        clearStaticStateForTest();
        ProsePackageManagerClient::setHost(nullptr);
    }
}

void runFlyOutTests()
{
    testRegistration();
    testTabs();
    testButtonsAndMessages();
    testWeaponGroupAnnouncement();
}
