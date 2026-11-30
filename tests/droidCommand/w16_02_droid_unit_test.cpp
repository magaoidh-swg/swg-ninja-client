// w16_02_droid_unit_test -- the droid command screen (SwgCuiDroidCommand) and its helper unit on a synthetic "/PDA.droidcommand"
// page built from text (the real UIList / UIButton / UIText / UIPage widgets), a scripted SwgCuiDroidCommandHost and in-memory string tables.  The expected values are derived by
// hand.  Nothing here needs real objects (the datapad volume, the chips, the attribute polling) or a client install.
#include "TestHarness.h"

#include "DroidTestSupport.h"

#include "ClientObject.h"
#include "ClientObjectTemplate.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "ObjectAttributeManager.h"
#include "PerThreadData.h"
#include "StringId.h"
#include "SwgCuiDroidCommand.h"
#include "SwgCuiDroidCommandHelpers.h"
#include "SwgCuiDroidCommandHost.h"
#include "SwgCuiDroidCommandSetup.h"
#include "SwgCuiDroidCommandStrings.h"
#include "SwgCuiToolbarHost.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIList.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace DroidTest;
namespace S = SwgCuiDroidCommandStrings;
namespace H = SwgCuiDroidCommandHelpers;

namespace
{
    // the tables of the scenario: the command names, the descriptions and the confirmation texts
    StringTables scenarioTables()
    {
        StringTables t;
        t["space/droid_commands"]["droidcommand_a"] = "Zeta";
        t["space/droid_commands"]["droidcommand_b"] = "Alpha";
        t["space/droid_commands"]["pre_droidcommand_c"] = "Mid";
        t["space/droid_commands"]["droidcommand_d"] = "Beta";
        t["cmd_d"]["droidcommand_a"] = "describes a";
        t["cmd_d"]["droidcommand_b"] = "describes b";
        t["ui_droid"]["loaded"] = " [loaded]";
        t["ui_droid"]["removed"] = " [removed]";
        t["ui_droid"]["not_enough_space"] = "no room";
        t["ui_droid"]["no_changes"] = "nothing to do";
        t["ui_droid"]["querying_chip_status"] = "querying";
        return t;
    }

    UIList *addRows(UIList &list, const char *const *rows, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
            list.AddRow(W(rows[i * 2]), rows[i * 2 + 1]);
        return &list;
    }

    // ---- 1. the constants of the translation unit ---------------------------------------------------------------------------------------------------------------------------
    void testConstants()
    {
        std::printf("-- the StringIds (initialisers) and the strings\n");
        struct Row { const StringId &(*accessor)(); const char *text; };
        const Row rows[] = {
            { &S::load_warning, "load_warning" }, { &S::unload_warning, "unload_warning" }, { &S::loaded, "loaded" }, { &S::not_enough_space, "not_enough_space" },
            { &S::removed, "removed" }, { &S::no_changes, "no_changes" }, { &S::querying_chip_status, "querying_chip_status" }, { &S::changes_message_pre, "changes_message_pre" },
            { &S::command_added, "command_added" }, { &S::chip_added, "chip_added" }, { &S::chip_removed, "chip_removed" }, { &S::changes_message_post, "changes_message_post" } };
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
        {
            CHECK_EQ(rows[i].accessor().getTable(), std::string("ui_droid"));
            CHECK_EQ(rows[i].accessor().getText(), std::string(rows[i].text));
        }
        CHECK_EQ(S::droidCommandPre(), std::string("droidcommand_"));
        CHECK_EQ(S::droidProgramNameStringFile(), std::string("space/droid_commands"));
        CHECK_EQ(S::droidIntangibleCommandChipTemplateName(), std::string("object/intangible/data_item/shared_droid_command.iff"));
        CHECK_EQ(S::droidCommandAttributeName(), std::string("droid_command_name"));
        CHECK_EQ(S::descriptionTable(), std::string("cmd_d"));
        CHECK(S::separator() == W("\n"));
        CHECK_EQ(static_cast<int>(S::GOT_misc_droid_programming_chip), 0x2022);
        CHECK_EQ(static_cast<int>(S::GOT_tool_crafting), 0x8001);
        CHECK_STR(SwgCuiDroidCommand::MediatorName, "WS_DroidCommand");
        CHECK_STR(SwgCuiDroidCommand::PagePath, "/PDA.droidcommand");
        CHECK(SwgCuiDroidCommand::PendingPollSeconds == 0.5f);
        CHECK(SwgCuiDroidCommand::PendingGiveUpSeconds == 10.0f);
    }

    // ---- 2. the helper unit -----------------------------------------------------------------------------------------------------------------------------------------------
    void testHelpers()
    {
        std::printf("-- the helper unit on lists of plain command names\n");
        installLocalization(scenarioTables());
        UIPage *const page = loadPage(pageDocument(), "PDA.droidcommand");
        CHECK(page != nullptr);
        if (!page)
            return;
        equipLists(*page);
        UIList *const list = dynamic_cast<UIList *>(page->GetObjectFromPath("listLeft"));
        UIText *const text = dynamic_cast<UIText *>(page->GetObjectFromPath("textLeft"));
        CHECK(list && text);
        if (!list || !text)
            return;
        const char *const rows[] = { "Zeta", "droidcommand_a", "Alpha", "droidcommand_b", "plain", "777" };
        addRows(*list, rows, 3);

        CHECK_EQ(list->GetRowCount(), 3);
        CHECK_EQ(H::getListItemName(*list, 0), std::string("droidcommand_a"));
        CHECK_EQ(H::getListItemName(*list, 1), std::string("droidcommand_b"));
        CHECK_EQ(H::getListItemName(*list, 2), std::string("777"));
        CHECK_EQ(H::getListItemName(*list, 3), std::string());                                      // no such row: the empty string
        CHECK_EQ(H::getListItemName(*list, 0xffffffffu), std::string());

        // a name that is not a NetworkId is the command itself; "777" is a NetworkId whose attributes are not known: the empty string
        CHECK_EQ(H::getDroidCommandNameFromListItemName("droidcommand_a"), std::string("droidcommand_a"));
        CHECK_EQ(H::getDroidCommandNameFromListItemName(""), std::string());
        CHECK_EQ(H::getDroidCommandNameFromListItemName("777"), std::string());
        ObjectAttributeManager::AttributeVector attributes;
        attributes.push_back(ObjectAttributeManager::AttributePair("other", W("x")));
        attributes.push_back(ObjectAttributeManager::AttributePair("droid_command_name", W("droidcommand_zz")));
        ObjectAttributeManager::updateAttributes(NetworkId(777), attributes);
        CHECK_EQ(H::getDroidCommandNameFromListItemName("777"), std::string("droidcommand_zz"));    // the attribute "droid_command_name", narrowed
        ObjectAttributeManager::AttributeVector without;
        without.push_back(ObjectAttributeManager::AttributePair("other", W("x")));
        ObjectAttributeManager::updateAttributes(NetworkId(778), without);
        CHECK_EQ(H::getDroidCommandNameFromListItemName("778"), std::string());                     // no such attribute: the empty string

        CHECK(H::commandNameExistsIn(*list, "droidcommand_b"));
        CHECK(H::commandNameExistsIn(*list, "droidcommand_zz"));                                    // row "777" stands for droidcommand_zz
        CHECK(!H::commandNameExistsIn(*list, "droidcommand_x"));
        CHECK_EQ(H::getRowForCommandName(*list, "droidcommand_b"), 1);
        CHECK_EQ(H::getRowForCommandName(*list, "droidcommand_zz"), 2);
        CHECK_EQ(H::getRowForCommandName(*list, "droidcommand_x"), -1);
        CHECK_EQ(H::getRowForListItemName(*list, "777"), 2);                                        // the raw name
        CHECK_EQ(H::getRowForListItemName(*list, "droidcommand_zz"), -1);
        CHECK_EQ(H::getRowForListItemName(*list, "droidcommand_a"), 0);

        // StringId("space/droid_commands", name).localize
        CHECK(H::getLocalizedDroidCommandName("droidcommand_a") == W("Zeta"));
        {
            const std::string missing = N(H::getLocalizedDroidCommandName("droidcommand_missing"));
            if (missing != "space/droid_commands:[droidcommand_missing]")
                std::printf("   a missing id reads [%s]\n", missing.c_str());
            CHECK_EQ(missing, std::string("space/droid_commands:[droidcommand_missing]"));          // a missing id of an existing table reads "<table>:[<text>]"
        }

        H::setLocalizedListItemName(*list, 1, W("changed"));
        UIString shown;
        CHECK(list->GetLocalText(1, shown) && NU(shown) == "changed");

        // StringId("cmd_d", command).localize into the text, cleared for an empty command name
        H::setCommandDescriptionIntoText(*list, 0, *text);
        CHECK_EQ(NU(text->GetLocalText()), std::string("describes a"));
        H::setCommandDescriptionIntoText(*list, 1, *text);
        CHECK_EQ(NU(text->GetLocalText()), std::string("describes b"));
        H::setCommandDescriptionIntoText(*list, 2, *text);                                          // "777" -> droidcommand_zz: no description in the table: the readable text of the missing id
        if (NU(text->GetLocalText()) != "cmd_d:[droidcommand_zz]")
            std::printf("   the description reads [%s]\n", NU(text->GetLocalText()).c_str());
        CHECK_EQ(NU(text->GetLocalText()), std::string("cmd_d:[droidcommand_zz]"));
        text->SetLocalText(W("stale"));
        H::setCommandDescriptionIntoText(*list, 9, *text);                                          // no such row: the command is "", an invalid StringId: cleared
        CHECK(text->GetLocalText().empty());

        // no object has these ids
        CHECK(!H::isAChipInInventory("777") && !H::isAChipInDatapad("777") && !H::isAChipInInventoryOrDatapad("777"));
        CHECK(!H::isAChipInInventory("droidcommand_a") && !H::isAChipInInventoryOrDatapad(""));
    }

    // ---- 3. the screen ------------------------------------------------------------------------------------------------------------------------------------------------------
    void testScreen()
    {
        std::printf("-- the screen on a synthetic page: construction, the command list, selection, buttons, double click, Cancel\n");
        installLocalization(scenarioTables());
        SwgCuiDroidCommand::resetStateForTests();
        UIPage *const page = loadPage(pageDocument(), "PDA.droidcommand");
        CHECK(page != nullptr);
        if (!page)
            return;
        equipLists(*page);

        ScriptedHost host;
        ClientObject *const player = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        player->setNetworkId(NetworkId(4001));
        host.player = player;
        host.commands.push_back("jumpkick");
        host.commands.push_back("droidcommand_a");
        host.commands.push_back("pre_droidcommand_c");
        host.commands.push_back("droidcommand_b");
        host.commands.push_back("droidcommand_d");
        SwgCuiDroidCommandHost::setHost(&host);

        SwgCuiDroidCommand *const screen = new SwgCuiDroidCommand(*page);
        screen->fetch();

        // the constructor: every CodeData widget, the buttons off, the bars empty, the state bits
        CHECK(screen->getListLeft() && screen->getListRight() && screen->getButtonLoad() && screen->getButtonUnload() && screen->getButtonCancel() && screen->getButtonOk());
        CHECK(screen->getTextLeft() && screen->getTextRight() && screen->getVolumeHolster() && screen->getVolumeBar() && screen->getVolumeBarDelta());
        CHECK(!screen->getButtonLoad()->IsEnabled() && !screen->getButtonUnload()->IsEnabled());
        CHECK(screen->getButtonCancel()->IsEnabled() && screen->getButtonOk()->IsEnabled());
        CHECK(!screen->getListLeft()->GetRenderSeperatorLines() && !screen->getListRight()->GetRenderSeperatorLines());
        CHECK(screen->getTextLeft()->GetFlags() & UIText::F_PreLocalized);
        CHECK(screen->getTextRight()->GetFlags() & UIText::F_PreLocalized);
        CHECK_EQ(screen->getVolumeBar()->GetSize().y, 0);
        CHECK_EQ(screen->getVolumeBarDelta()->GetSize().y, 0);
        CHECK(screen->isCloseable() && screen->isCloseDeactivates());
        CHECK(!screen->getShowFocusedGlowRect());
        CHECK(!SwgCuiDroidCommand::isDataBuilt());
        CHECK(screen->getDroidControlDevice() == nullptr);
        CHECK(SwgCuiDroidCommand::getChipsWithUnknownStatus().empty() && SwgCuiDroidCommand::getDroidProgrammingChipsInInventory().empty() && SwgCuiDroidCommand::getDroidProgrammingChipsInDroidDatapad().empty());

        // the commands that contain "droidcommand_" (not only start with it), under their localized names in alphabetical order, the name of a row is the command
        screen->rebuildData();
        CHECK(SwgCuiDroidCommand::isDataBuilt());
        UIList &left = *screen->getListLeft();
        UIList &right = *screen->getListRight();
        CHECK_EQ(left.GetRowCount(), 4);
        CHECK_EQ(right.GetRowCount(), 0);
        const char *const expectedText[] = { "Alpha", "Beta", "Mid", "Zeta" };
        const char *const expectedName[] = { "droidcommand_b", "droidcommand_d", "pre_droidcommand_c", "droidcommand_a" };
        for (int i = 0; i < 4 && i < left.GetRowCount(); ++i)
        {
            UIString shown;
            CHECK(left.GetLocalText(i, shown) && NU(shown) == expectedText[i]);
            CHECK_EQ(H::getListItemName(left, static_cast<unsigned int>(i)), std::string(expectedName[i]));
        }

        // activation: the lists call the screen back, the pointer is requested, the screen updates
        screen->activate();
        CHECK(screen->isActive() && screen->isUpdating());

        // selecting a row of the left list: the description shows, Load stays off (no droid: the program does not fit), Unload off
        left.SelectRow(0);                                                                          // Alpha = droidcommand_b
        screen->OnGenericSelectionChanged(&left);
        CHECK_EQ(NU(screen->getTextLeft()->GetLocalText()), std::string("describes b"));
        CHECK_EQ(left.GetLastSelectedRow(), 0);
        CHECK(!screen->getButtonLoad()->IsEnabled());
        CHECK(!screen->getButtonUnload()->IsEnabled());
        CHECK(!SwgCuiDroidCommand::isUpdatingListSelections());
        // Load follows the selection of the left list, Unload that of the right list
        screen->update(0.016f);
        CHECK(screen->getButtonLoad()->IsEnabled());
        CHECK(!screen->getButtonUnload()->IsEnabled());
        left.RemoveRowSelection(left.GetLastSelectedRow());
        screen->update(0.016f);
        CHECK(!screen->getButtonLoad()->IsEnabled());

        // a row of the right list (by hand: the load flow needs a droid)
        right.AddRow(W("Zeta"), "droidcommand_a");
        right.SelectRow(0);
        screen->OnGenericSelectionChanged(&right);
        CHECK(screen->getButtonUnload()->IsEnabled());
        CHECK(!screen->getButtonLoad()->IsEnabled());
        CHECK_EQ(left.GetLastSelectedRow(), -1);                                                    // the left selection was removed
        CHECK_EQ(NU(screen->getTextRight()->GetLocalText()), std::string("describes a"));
        CHECK(H::commandNameExistsIn(right, "droidcommand_a"));
        screen->updateCommandStates();                                                              // the left row of Zeta is on the right: the marker is appended
        UIString shown;
        CHECK(left.GetLocalText(3, shown) && NU(shown) == "Zeta [loaded]");
        CHECK(left.GetLocalText(0, shown) && NU(shown) == "Alpha");
        screen->updateCommandStates();                                                              // idempotent
        CHECK(left.GetLocalText(3, shown) && NU(shown) == "Zeta [loaded]");
        right.RemoveRow(0);                                                                         // the command left the droid: the marker goes
        screen->updateCommandStates();
        CHECK(left.GetLocalText(3, shown) && NU(shown) == "Zeta");

        // the other case of the selection handler: a widget that is neither list
        screen->OnGenericSelectionChanged(screen->getButtonOk());                                   // neither selection: both buttons off
        CHECK(!screen->getButtonLoad()->IsEnabled() && !screen->getButtonUnload()->IsEnabled());

        // a double click on a list is consumed, anything else is not
        UIMessage doubleClick;
        doubleClick.Type = UIMessage::LeftMouseDoubleClick;
        UIMessage move;
        move.Type = UIMessage::MouseMove;
        CHECK(!screen->OnMessage(&left, doubleClick));                                              // no droid: the "not enough space" info box (none without the /MsgBox page), nothing pressed
        CHECK(!screen->OnMessage(&right, doubleClick));
        CHECK(screen->OnMessage(screen->getButtonOk(), doubleClick));
        CHECK(screen->OnMessage(&left, move));
        CHECK(screen->OnMessage(&right, move));

        // Cancel: both lists and descriptions are emptied, the screen closes
        screen->OnButtonPressed(screen->getButtonCancel());
        CHECK_EQ(left.GetRowCount(), 0);
        CHECK(screen->getTextLeft()->GetLocalText().empty() && screen->getTextRight()->GetLocalText().empty());
        CHECK(!SwgCuiDroidCommand::isDataBuilt());
        CHECK(!screen->isActive());                                                                 // closeThroughWorkspace without a workspace: close, which deactivates (performDeactivate)
        CHECK(!screen->isUpdating());

        // OK with an empty right list and no droid: nothing changed: the lists stay empty, the screen closes
        screen->activate();
        screen->rebuildData();
        screen->OnButtonPressed(screen->getButtonOk());
        CHECK(SwgCuiDroidCommand::getCommands().empty() && SwgCuiDroidCommand::getChipsToAdd().empty() && SwgCuiDroidCommand::getChipsToRemove().empty());
        CHECK(host.sent.empty());
        CHECK(!screen->isActive());

        // the unload of a row the player does not own wants a confirmation, one he owns goes straight
        screen->activate();
        screen->rebuildData();
        right.AddRow(W("Zeta"), "droidcommand_a");                                                  // the player has droidcommand_a
        right.SelectRow(0);
        const size_t leftBefore = static_cast<size_t>(left.GetRowCount());
        screen->OnButtonPressed(screen->getButtonUnload());
        CHECK_EQ(right.GetRowCount(), 0);                                                           // hasCommand: removeSelectedRightCommandFromRightList() at once
        CHECK_EQ(static_cast<size_t>(left.GetRowCount()), leftBefore);                              // an item that is not a command item adds no "removed" row
        right.AddRow(W("gone"), "droidcommand_gone");                                               // not owned: the confirmation box (none without the /MsgBox page) -> nothing happens
        right.SelectRow(0);
        screen->OnButtonPressed(screen->getButtonUnload());
        CHECK_EQ(right.GetRowCount(), 1);

        screen->release();
        SwgCuiDroidCommandHost::setHost(nullptr);
        delete player;
        SwgCuiDroidCommand::resetStateForTests();
    }

    // ---- 4. the host defaults ---------------------------------------------------------------------------------------------------------------------------------------------
    void testHostDefaults()
    {
        std::printf("-- the default SwgCuiDroidCommandHost: a client without a game world\n");
        SwgCuiDroidCommandHost::setHost(nullptr);
        SwgCuiDroidCommandHost &host = SwgCuiDroidCommandHost::get();
        CHECK(host.getPlayerCreature() == nullptr);                                                 // Game::getPlayerCreature without a scene
        CHECK(host.getPlayerBank() == nullptr);
        CHECK(host.getPlayerCommands().empty());
        CHECK(!host.playerHasCommand("droidcommand_a"));
        SwgCuiDroidCommandHost::Programming programming;
        programming.commands.push_back("droidcommand_a");
        CHECK(!host.sendProgramming(programming));                                                  // nothing is sent: the controller message is the production host's
        ScriptedHost scripted;
        SwgCuiDroidCommandHost::setHost(&scripted);
        CHECK(&SwgCuiDroidCommandHost::get() == &scripted);
        SwgCuiDroidCommandHost::setHost(nullptr);
        CHECK(&SwgCuiDroidCommandHost::get() == &host);
    }

    // ---- 5. the registration and the window action ---------------------------------------------------------------------------------------------------------------------------
    void testSetup()
    {
        std::printf("-- SwgCuiDroidCommandSetup: the registration and the \"droidCommand\" window action\n");
        installLocalization(scenarioTables());
        ObjectExternals::installSharedObjectHooks();
        UIPage *const top = loadPage("<Page Name='top' Size='200,100'/>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        CHECK(CuiMediatorFactory::findConstructor("WS_DroidCommand") == nullptr);

        // the window actions of the toolbar package that were there before keep working
        std::vector<std::string> previousCalls;
        SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
        services.windowAction = [&previousCalls](const char *what, CuiMediator *, const NetworkId &, const NetworkId &) { previousCalls.push_back(what); };
        SwgCuiDroidCommandSetup::resetHudHooksForTests();
        SwgCuiDroidCommandSetup::installMediators();
        CuiMediatorFactory::ConstructorBase *const constructor = CuiMediatorFactory::findConstructor("WS_DroidCommand");
        CHECK(constructor != nullptr);
        if (constructor)
        {
            CHECK_EQ(constructor->getPath(), std::string("/PDA.droidcommand"));
            CHECK(constructor->isDuplicateOnly());
            CHECK(std::string(constructor->getTypeId().name()).find("SwgCuiDroidCommand") != std::string::npos);
        }
        SwgCuiDroidCommandSetup::installMediators();                                                // idempotent: the first constructor stays, the hook is chained once
        CHECK(CuiMediatorFactory::findConstructor("WS_DroidCommand") == constructor);

        services.windowAction("toggleSurveyWindow", nullptr, NetworkId(), NetworkId());
        CHECK_EQ(previousCalls.size(), static_cast<size_t>(1));                                     // not ours: handed on
        CHECK_EQ(previousCalls.empty() ? std::string() : previousCalls[0], std::string("toggleSurveyWindow"));

        UIPage *const page = loadPage(pageDocument(), "PDA.droidcommand");
        CHECK(page != nullptr);
        if (page)
        {
            equipLists(*page);
            SwgCuiDroidCommand *const screen = new SwgCuiDroidCommand(*page);
            screen->fetch();
            ClientObject *const droid = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
            droid->setNetworkId(NetworkId(8123));
            // the droid of the id is looked up (NetworkIdManager::getObjectById) and handed to the window; the window action is consumed (not handed on)
            services.windowAction("droidCommand", screen, NetworkId(8123), NetworkId());
            CHECK(screen->getDroidControlDevice() == droid);
            CHECK_EQ(previousCalls.size(), static_cast<size_t>(1));
            services.windowAction("droidCommand", screen, NetworkId(999999), NetworkId());          // no such object: the droid stays
            CHECK(screen->getDroidControlDevice() == droid);
            services.windowAction("droidCommand", nullptr, NetworkId(8123), NetworkId());           // no window: nothing happens
            CHECK_EQ(previousCalls.size(), static_cast<size_t>(1));
            delete droid;                                                                           // the watcher forgets the droid (WatchedByList)
            CHECK(screen->getDroidControlDevice() == nullptr);
            screen->release();
        }
        services.windowAction = nullptr;
        SwgCuiDroidCommandSetup::resetHudHooksForTests();
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
    }

}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    testConstants();
    testHelpers();
    testScreen();
    testHostDefaults();
    testSetup();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
