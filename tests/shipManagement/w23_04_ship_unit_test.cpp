// w23_04_ship_unit_test -- the ship management screens without the client install:
//   * the constants: the 58 StringIds (tables, texts, the counts per table), the window names and page paths, the ranges and the game object types;
//   * the "/ship" command parser (SwgCuiCommandParserShip) with its "WeaponGroup" sub parser (SwgCuiCommandParserShipWeaponGroup): the tables, the tree and
//     the parse of a command without a player;
//   * the default SwgCuiShipManagementHost: a client without a game world, the UNIMPLEMENTED log of the launch bookkeeping, the parking check key;
//   * SwgCuiShipChoose and SwgCuiWeaponGroupAssignment on synthetic pages built from text (the real UIComposite / UIList / UIButton / UIText widgets), a
//     scripted host and in-memory string tables: construction, the button flows that do not need a ship, the parking data message, the selection and double click flows;
//   * SwgCuiShipManagementSetup: the five registrations of the mediator factory, the chained window actions, the "manageShipComponents" route and the "Ship" parser
//     added to the default command parser.
// The screens that need a ship (ShipView, ComponentDetail, ComponentManagement and the ship pages of ShipChoose) need game data and are not covered here.
// The expected values are derived by hand.
#include "TestHarness.h"

#include "ShipTestSupport.h"

#include "CommandParser.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "StringId.h"
#include "SwgCuiCommandParserDefault.h"
#include "SwgCuiCommandParserShip.h"
#include "SwgCuiCommandParserShipWeaponGroup.h"
#include "SwgCuiShipChoose.h"
#include "SwgCuiShipComponentDetail.h"
#include "SwgCuiShipComponentManagement.h"
#include "SwgCuiShipManagementHost.h"
#include "SwgCuiShipManagementSetup.h"
#include "SwgCuiShipManagementTypes.h"
#include "SwgCuiShipStrings.h"
#include "SwgCuiShipView.h"
#include "SwgCuiToolbarHost.h"
#include "SwgCuiWeaponGroupAssignment.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIList.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"

#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace ShipTest;
namespace S = SwgCuiShipStrings;

namespace
{
    // ---- 1. the constants ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testConstants()
    {
        std::printf("-- the StringIds (initialisers), the window names, the page paths and the ranges\n");
        size_t count = 0;
        const S::Entry *const entries = S::getEntries(count);
        CHECK_EQ(static_cast<int>(count), 58);
        std::map<std::string, int> perTable;
        std::set<std::string> distinct;
        std::set<unsigned> initializers;
        std::set<unsigned> globals;
        for (size_t i = 0; i < count; ++i)
        {
            const StringId &id = entries[i].accessor();
            CHECK_EQ(id.getTable(), std::string(entries[i].table));
            CHECK_EQ(id.getText(), std::string(entries[i].text));
            CHECK(&entries[i].accessor() == &entries[i].accessor());                                // one object per id
            ++perTable[entries[i].table];
            distinct.insert(std::string(entries[i].table) + ":" + entries[i].text);
            initializers.insert(entries[i].initializer);
            globals.insert(entries[i].global);
            CHECK(entries[i].initializer >= 0xDC9010u && entries[i].initializer <= 0xDF6250u);      // the translation units of the five screens
            CHECK(entries[i].global >= 0x01968300u && entries[i].global <= 0x01969AA4u);            // .data of the screens
        }
        CHECK_EQ(static_cast<int>(distinct.size()), 58);
        CHECK_EQ(static_cast<int>(initializers.size()), 58);
        CHECK_EQ(static_cast<int>(globals.size()), 58);
        CHECK_EQ(perTable["ui_shipcomponent"], 21);
        CHECK_EQ(perTable["ui_shipcomponents"], 13);
        CHECK_EQ(perTable["ui_shipview"], 6);
        CHECK_EQ(perTable["ui_shipchoose"], 13);
        CHECK_EQ(perTable["ui_weapongroupassignment"], 4);
        CHECK_EQ(perTable["ui_spacehud"], 1);
        CHECK_EQ(S::ShipView::na().getText(), std::string("na"));
        CHECK_EQ(S::ShipChoose::here().getText(), std::string("here"));
        CHECK_EQ(S::ShipComponent::mass().getText(), std::string("mass"));
        CHECK_EQ(S::SpaceHud::weapon_group().getTable(), std::string("ui_spacehud"));

        CHECK_STR(SwgCuiShipView::MediatorName, "WS_ShipView");
        CHECK_STR(SwgCuiShipView::PagePath, "/space.shipview");
        CHECK_STR(SwgCuiShipChoose::MediatorName, "WS_ShipChoose");
        CHECK_STR(SwgCuiShipChoose::PagePath, "/space.shipchoose");
        CHECK_STR(SwgCuiShipChoose::ShipNetworkIdProperty, "ShipNetworkId");
        CHECK_STR(SwgCuiShipComponentManagement::MediatorName, "WS_ShipComponentManagement");
        CHECK_STR(SwgCuiShipComponentManagement::PagePath, "/space.shipcomponents");
        CHECK_STR(SwgCuiShipComponentManagement::SlotNameProperty, "SlotName");
        CHECK_STR(SwgCuiShipComponentDetail::MediatorName, "WS_ShipComponentDetail");
        CHECK_STR(SwgCuiShipComponentDetail::PagePath, "/space.componentdetails");
        CHECK_STR(SwgCuiShipComponentDetail::SlotNameProperty, "slotname");
        CHECK_STR(SwgCuiWeaponGroupAssignment::MediatorName, "WS_WeaponGroupAssignment");
        CHECK_STR(SwgCuiWeaponGroupAssignment::PagePath, "/space.weapongroupassignment");
        CHECK_STR(SwgCuiWeaponGroupAssignment::WeaponIndexProperty, "weaponindex");
        CHECK(SwgCuiShipView::MaxRangeFromTerminal == 16.0f && SwgCuiShipChoose::MaxRangeFromTerminal == 16.0f && SwgCuiShipComponentManagement::MaxRangeFromTerminal == 16.0f);
        CHECK(SwgCuiShipView::UpdateSeconds == 1.0f);
        CHECK(SwgCuiShipComponentManagement::UpdateSeconds == 0.25f);

        CHECK_EQ(static_cast<int>(SwgCuiShipManagementTypes::GOT_terminal_space), 0x400b);
        CHECK_EQ(static_cast<int>(SwgCuiShipManagementTypes::GOT_tool_crafting), 0x8001);
        CHECK_EQ(static_cast<int>(SwgCuiShipManagementTypes::GOT_data_droid_control_device), 0x80b);
        CHECK_EQ(static_cast<int>(SwgCuiShipManagementTypes::GOT_ship_component), 0x40000000);
        CHECK_EQ(static_cast<int>(SwgCuiShipManagementTypes::GOT_ship_component_missilepack), 0x4000000d);
        CHECK_EQ(static_cast<int>(SwgCuiShipManagementTypes::GOT_ship_component_countermeasurepack), 0x4000000e);
        CHECK_EQ(static_cast<int>(SwgCuiShipManagementTypes::ChassisSlotInvalid), 0x70);
    }

    // ---- 2. the parsers -------------------------------------------------------------------------------------------------------------------------------------------------------
    void testParsers()
    {
        std::printf("-- SwgCuiCommandParserShip / SwgCuiCommandParserShipWeaponGroup: the tables and the tree\n");
        const CommandParser::CmdInfo *const shipTable = SwgCuiCommandParserShip::getCommandTable();
        CHECK_STR(shipTable[0].m_cmd, "info");
        CHECK_EQ(static_cast<int>(shipTable[0].m_minArgs), 0);
        CHECK_STR(shipTable[0].m_help, "Show ship info");
        CHECK_STR(shipTable[1].m_cmd, "");                                                          // the terminator: the retail table has the one row

        const char *const groupNames[] = { "info", "defaults", "add", "remove", "clear", "fire", "fireProjectile", "previousProjectile", "nextProjectile", "fireMissile",
                                           "fireCountermeasures", "previousMissile", "nextMissile" };
        const int groupMinArgs[] = { 0, 0, 2, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0 };
        const CommandParser::CmdInfo *const groupTable = SwgCuiCommandParserShipWeaponGroup::getCommandTable();
        for (int i = 0; i < 13; ++i)
        {
            CHECK_STR(groupTable[i].m_cmd, groupNames[i]);
            CHECK_EQ(static_cast<int>(groupTable[i].m_minArgs), groupMinArgs[i]);
        }
        CHECK_STR(groupTable[13].m_cmd, "");

        SwgCuiCommandParserShip ship;
        CHECK(ship.getCmd() == W("Ship"));
        CHECK(ship.getArgs() == W("..."));
        CHECK(ship.getHelp() == W("Ship commands"));
        CHECK_EQ(static_cast<int>(ship.getSubCommandCount()), 2);                                   // "info" and the "WeaponGroup" parser
        SwgCuiCommandParserShipWeaponGroup group;
        CHECK(group.getCmd() == W("WeaponGroup"));
        CHECK_EQ(static_cast<int>(group.getSubCommandCount()), 13);

        // a command without a player in a scene (Game::getPlayerCreature is null): the parser answers true and says nothing
        CommandParser root("root", 0, "", "", nullptr);
        root.addSubCommand(new SwgCuiCommandParserShip);
        CHECK_EQ(static_cast<int>(root.getSubCommandCount()), 1);
        UStr result;
        CHECK_EQ(static_cast<int>(root.parse(NetworkId(), W("ship info"), result)), static_cast<int>(CommandParser::ERR_SUCCESS));
        CHECK(result.empty());
        CHECK_EQ(static_cast<int>(root.parse(NetworkId(), W("ship weapongroup info all"), result)), static_cast<int>(CommandParser::ERR_SUCCESS));
        CHECK(result.empty());
        CHECK_EQ(static_cast<int>(root.parse(NetworkId(), W("ship weapongroup add 1"), result)), static_cast<int>(CommandParser::ERR_NOT_ENOUGH_ARGUMENTS));   // the table's minimum
        CHECK(static_cast<int>(root.parse(NetworkId(), W("ship nosuchcommand"), result)) != static_cast<int>(CommandParser::ERR_SUCCESS));
    }

    // ---- 3. the host ----------------------------------------------------------------------------------------------------------------------------------------------------------
    void testHostDefaults()
    {
        std::printf("-- the default SwgCuiShipManagementHost: a client without a game world\n");
        SwgCuiShipManagementHost::setHost(nullptr);
        SwgCuiShipManagementHost::resetUnimplementedForTests();
        SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();
        CHECK(host.getPlayerCreature() == nullptr);                                                 // Game::getPlayerCreature without a scene
        CHECK(host.getPlayer() == nullptr);
        CHECK(host.getPlayerPilotedShip() == nullptr);
        CHECK(!host.isAdmin());
        CHECK(host.getValidateShipParkingLocation());                                               // the key's default: true
        host.validateShipParkingLocationSource = []() { return false; };
        CHECK(!host.getValidateShipParkingLocation());
        host.validateShipParkingLocationSource = nullptr;
        CHECK(host.getValidateShipParkingLocation());

        // the launch bookkeeping of the group manager is not implemented: logged once, the counter is kept
        CHECK(!SwgCuiShipManagementHost::wasUnimplementedLogged("GroupManager::openedLaunchIntoSpaceUI: the launch invitation bookkeeping of the group manager is not reconstructed yet"));
        host.openedLaunchIntoSpaceUI();
        host.openedLaunchIntoSpaceUI();
        host.closedLaunchIntoSpaceUI();
        CHECK(SwgCuiShipManagementHost::wasUnimplementedLogged("GroupManager::openedLaunchIntoSpaceUI: the launch invitation bookkeeping of the group manager is not reconstructed yet"));
        CHECK(SwgCuiShipManagementHost::wasUnimplementedLogged("GroupManager::closedLaunchIntoSpaceUI: the launch invitation bookkeeping of the group manager is not reconstructed yet"));
        host.resetAcceptedLaunchMembers();
        CHECK(host.getAcceptedLaunchMembers().empty());
        CHECK(SwgCuiShipManagementHost::wasUnimplementedLogged("SwgCuiSpaceGroupLaunch::resetAcceptedMembers: the space group launch window is not reconstructed yet"));

        ScriptedHost scripted;
        SwgCuiShipManagementHost::setHost(&scripted);
        CHECK(&SwgCuiShipManagementHost::get() == &scripted);
        SwgCuiShipManagementHost::setHost(nullptr);
        CHECK(&SwgCuiShipManagementHost::get() == &host);
        SwgCuiShipManagementHost::resetUnimplementedForTests();
    }

    // ---- 4. SwgCuiShipChoose --------------------------------------------------------------------------------------------------------------------------------------------------
    StringTables chooseTables()
    {
        StringTables t;
        t["ui_shipchoose"]["no_parking_data"] = "no parking data yet";
        t["ui_shipchoose"]["here"] = "here";
        t["ui_shipchoose"]["select"] = "Select";
        t["ui_shipchoose"]["not_parked_here"] = "not here";
        t["ui_shipchoose"]["fetching"] = "fetching";
        t["ui_shipchoose"]["godparking"] = "god";
        t["ui_shipchoose"]["dont_own_a_ship"] = "You do not own a ship.";
        return t;
    }

    void testShipChoose()
    {
        std::printf("-- SwgCuiShipChoose on a synthetic page: construction, Select / Close, the parking data message\n");
        installLocalization(chooseTables());
        SwgCuiShipChoose::resetStateForTests();
        UIPage *const page = loadPage(shipChooseDocument(), "space.shipchoose");
        CHECK(page != nullptr);
        if (!page)
            return;

        ScriptedHost host;
        SwgCuiShipManagementHost::setHost(&host);
        SwgCuiShipChoose *const screen = new SwgCuiShipChoose(*page);
        screen->fetch();

        // the constructor: the widgets, the statics, the state bits
        CHECK(screen->getShipComp() && screen->getSampleShip() && screen->getCloseButton());
        CHECK_EQ(screen->getShipComp()->GetChildCount(), 0);
        CHECK(screen->isCloseable());
        CHECK(!screen->isParkingDataReceived());
        CHECK(SwgCuiShipChoose::needsToBuildPages());
        CHECK(!SwgCuiShipChoose::isClosing());
        CHECK(!SwgCuiShipChoose::getTerminal().isValid());
        CHECK(SwgCuiShipChoose::getShipCompPages().empty());

        // a button that is not ours and has no ship id: nothing happens
        UIButton *const select = new UIButton;
        select->Attach(nullptr);
        screen->OnButtonPressed(select);
        CHECK(host.infoBoxes.empty() && host.actions.empty());
        // a ship id that is not valid: nothing happens
        select->SetProperty(UILowerString("ShipNetworkId"), W("0"));
        screen->OnButtonPressed(select);
        CHECK(host.infoBoxes.empty() && host.actions.empty());

        // a valid id before the server told where the ships are parked: the info box, no action
        select->SetProperty(UILowerString("ShipNetworkId"), W("1234567"));
        screen->OnButtonPressed(select);
        CHECK_EQ(host.infoBoxes.size(), static_cast<size_t>(1));
        CHECK_EQ(host.infoBoxes.empty() ? std::string() : host.infoBoxes[0], std::string("no parking data yet"));
        CHECK(host.actions.empty());
        // a god, or a client that does not validate the parking, goes on: without a terminal nothing is opened
        host.admin = true;
        screen->OnButtonPressed(select);
        host.admin = false;
        host.validate = false;
        screen->OnButtonPressed(select);
        CHECK_EQ(host.infoBoxes.size(), static_cast<size_t>(1));
        CHECK(host.actions.empty());
        CHECK(!SwgCuiShipChoose::isClosing());
        host.validate = true;

        // setTerminal takes an object of the game object type 0x400b only: an unknown id is ignored
        screen->setTerminal(NetworkId(424242));
        CHECK(!SwgCuiShipChoose::getTerminal().isValid());

        // the message ShipParkingDataReceived: an empty list and a list for another terminal change nothing
        SwgCuiShipChoose::ShipParkingDataReceived::Payload payload;
        screen->onShipParkingDataReceived(payload);
        CHECK(!screen->isParkingDataReceived());
        payload.push_back(std::make_pair(NetworkId(99), std::string("Dantooine")));
        screen->onShipParkingDataReceived(payload);
        CHECK(!screen->isParkingDataReceived());
        // the first entry is the terminal: the (invalid) id of the terminal that is set matches
        payload[0].first = NetworkId::cms_invalid;
        payload.push_back(std::make_pair(NetworkId(1234567), std::string("Dantooine")));            // a ship without a page: skipped
        {
            // the message reaches the screen through the dispatcher
            MessageDispatch::Transceiver<const SwgCuiShipChoose::ShipParkingDataReceived::Payload &, SwgCuiShipChoose::ShipParkingDataReceived> emitter;
            emitter.emitMessage(payload);
        }
        CHECK(screen->isParkingDataReceived());
        // with the data received the Select button of a ship asks for the ship (it is not an object here: no action)
        host.infoBoxes.clear();
        screen->OnButtonPressed(select);
        CHECK(host.infoBoxes.empty() && host.actions.empty());

        // Close: closeThroughWorkspace without a workspace is CuiMediator::close, which deactivates only a window with the state MS_closeDeactivates: ShipChoose has not
        screen->activate();
        CHECK(screen->isActive());
        CHECK(!SwgCuiShipChoose::needsToBuildPages());                                              // performActivate built the pages (the player has no datapad)
        CHECK(host.fakeMessages.empty());                                                           // populateUI without a player creature: returns before the "dont own a ship" message
        screen->OnButtonPressed(screen->getCloseButton());
        CHECK(screen->isActive());
        screen->deactivate();
        CHECK(!screen->isActive());

        select->Detach(nullptr);
        screen->release();
        SwgCuiShipManagementHost::setHost(nullptr);
    }

    // ---- 5. SwgCuiWeaponGroupAssignment -----------------------------------------------------------------------------------------------------------------------------
    void testWeaponGroupAssignment()
    {
        std::printf("-- SwgCuiWeaponGroupAssignment on a synthetic page: construction, the lists, the buttons, the double click\n");
        StringTables tables;
        tables["ui_spacehud"]["weapon_group"] = "Group ";
        tables["ui_weapongroupassignment"]["suffix_empty"] = " (empty)";
        installLocalization(tables);
        UIPage *const page = loadPage(weaponGroupDocument(), "space.weapongroupassignment");
        CHECK(page != nullptr);
        if (!page)
            return;
        equipLists(*page);

        ScriptedHost host;
        SwgCuiShipManagementHost::setHost(&host);
        SwgCuiWeaponGroupAssignment *const screen = new SwgCuiWeaponGroupAssignment(*page);
        screen->fetch();

        CHECK(screen->getWeaponGroupList() && screen->getAllWeaponsList() && screen->getWeaponsInSelectedGroupList());
        CHECK(screen->getAddButton() && screen->getRemoveButton() && screen->getTextAttribsTop() && screen->getTextAttribsBottom());
        CHECK(screen->isCloseable() && screen->isCloseDeactivates());
        CHECK(screen->getTextAttribsTop()->GetFlags() & UIText::F_PreLocalized);
        CHECK(screen->getTextAttribsBottom()->GetFlags() & UIText::F_PreLocalized);
        CHECK(!screen->getShipId().isValid());
        CHECK_EQ(screen->getSelectedGroup(), 0);
        CHECK(screen->getShipObject() == nullptr);

        // the lists are wiped by the constructor; stray rows are removed by initializeUi when there is no ship
        screen->getWeaponGroupList()->AddRow(W("stray"), "stray");
        screen->getAllWeaponsList()->AddRow(W("stray"), "stray");
        screen->initializeUi();
        CHECK_EQ(screen->getWeaponGroupList()->GetRowCount(), 0);
        CHECK_EQ(screen->getAllWeaponsList()->GetRowCount(), 0);

        // the selection flow of the weapon lists: the top list enables Add, the bottom list Remove
        screen->OnGenericSelectionChanged(screen->getAllWeaponsList());
        CHECK(screen->getAddButton()->IsEnabled() && !screen->getRemoveButton()->IsEnabled());
        screen->OnGenericSelectionChanged(screen->getWeaponsInSelectedGroupList());
        CHECK(!screen->getAddButton()->IsEnabled() && screen->getRemoveButton()->IsEnabled());
        screen->OnGenericSelectionChanged(screen->getAddButton());                                  // not a list of the window: nothing changes
        CHECK(!screen->getAddButton()->IsEnabled() && screen->getRemoveButton()->IsEnabled());

        // the double click presses the button next to the list and the message is consumed (false); every other message goes on (true)
        UIMessage doubleClick;
        doubleClick.Type = UIMessage::LeftMouseDoubleClick;
        CHECK(!screen->OnMessage(screen->getAllWeaponsList(), doubleClick));
        CHECK(!screen->OnMessage(screen->getWeaponsInSelectedGroupList(), doubleClick));
        CHECK(screen->OnMessage(screen->getWeaponGroupList(), doubleClick));
        UIMessage click;
        click.Type = UIMessage::LeftMouseDown;
        CHECK(screen->OnMessage(screen->getAllWeaponsList(), click));

        // the buttons without a ship do nothing; the descriptions are cleared
        screen->getTextAttribsTop()->SetLocalText(W("old"));
        screen->OnButtonPressed(screen->getAddButton());
        screen->OnButtonPressed(screen->getRemoveButton());
        screen->updateWeaponDescriptions();
        CHECK(screen->getTextAttribsTop()->GetLocalText().empty() && screen->getTextAttribsBottom()->GetLocalText().empty());
        screen->setSelectedWeaponGroup(2);                                                           // without a ship nothing is selected
        CHECK_EQ(screen->getSelectedGroup(), 0);
        screen->onWeaponGroupsResetForShip(NetworkId(5));                                            // another ship than ours (none): ignored

        // performActivate: the piloted ship of the host; there is none
        screen->activate();
        CHECK(screen->isActive());
        CHECK(!screen->getShipId().isValid());
        screen->deactivate();
        CHECK(!screen->isActive());

        screen->release();
        SwgCuiShipManagementHost::setHost(nullptr);
    }

    // ---- 6. the registration and the hooks -------------------------------------------------------------------------------------------------------------------------------
    void testSetup()
    {
        std::printf("-- SwgCuiShipManagementSetup: the five registrations, the window actions, the route and the parsers\n");
        installLocalization(chooseTables());
        ObjectExternals::installSharedObjectHooks();
        UIPage *const top = loadPage("<Page Name='top' Size='200,100'/>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();

        const char *const names[] = { "WS_ShipView", "WS_ShipChoose", "WS_ShipComponentManagement", "WS_ShipComponentDetail", "WS_WeaponGroupAssignment" };
        const char *const paths[] = { "/space.shipview", "/space.shipchoose", "/space.shipcomponents", "/space.componentdetails", "/space.weapongroupassignment" };
        const char *const types[] = { "SwgCuiShipView", "SwgCuiShipChoose", "SwgCuiShipComponentManagement", "SwgCuiShipComponentDetail", "SwgCuiWeaponGroupAssignment" };
        for (int i = 0; i < 5; ++i)
            CHECK(CuiMediatorFactory::findConstructor(names[i]) == nullptr);

        // the hooks that were there before keep working
        std::vector<std::string> previousCalls;
        SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
        services.windowAction = [&previousCalls](const char *what, CuiMediator *, const NetworkId &, const NetworkId &) { previousCalls.push_back(what); };
        std::vector<std::string> previousRoutes;
        services.routeAction = [&previousRoutes](const std::string &id, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *)
        {
            previousRoutes.push_back(id);
            return id == "previousRoute";
        };
        SwgCuiCommandParserDefault::Host &parserHost = SwgCuiCommandParserDefault::host();
        int previousParserCalls = 0;
        parserHost.createSubParsers = [&previousParserCalls]()
        {
            ++previousParserCalls;
            return std::vector<CommandParser *>();
        };
        SwgCuiShipManagementSetup::resetHooksForTests();
        SwgCuiShipManagementSetup::installMediators();

        CuiMediatorFactory::ConstructorBase *constructors[5] = {};
        for (int i = 0; i < 5; ++i)
        {
            constructors[i] = CuiMediatorFactory::findConstructor(names[i]);
            CHECK(constructors[i] != nullptr);
            if (!constructors[i])
                continue;
            CHECK_EQ(constructors[i]->getPath(), std::string(paths[i]));
            CHECK(constructors[i]->isDuplicateOnly());
            CHECK(std::string(constructors[i]->getTypeId().name()).find(types[i]) != std::string::npos);
        }
        SwgCuiShipManagementSetup::installMediators();                                              // idempotent: the first constructors stay, the hooks are chained once
        for (int i = 0; i < 5; ++i)
            CHECK(CuiMediatorFactory::findConstructor(names[i]) == constructors[i]);

        // the window actions: ours are consumed, the others go on
        services.windowAction("toggleSurveyWindow", nullptr, NetworkId(), NetworkId());
        CHECK_EQ(previousCalls.size(), static_cast<size_t>(1));
        services.windowAction("shipChoose", nullptr, NetworkId(1), NetworkId());                     // no window: nothing happens, nothing is handed on
        services.windowAction("shipView", nullptr, NetworkId(1), NetworkId());
        CHECK_EQ(previousCalls.size(), static_cast<size_t>(1));

        // the route: "manageShipComponents" is consumed even without a ship; any other route goes on
        CHECK(services.routeAction("manageShipComponents", W(""), nullptr, nullptr));
        CHECK(services.routeAction("manageShipComponents", W("12345 67890"), nullptr, nullptr));    // no such ship: the window is not opened
        CHECK(previousRoutes.empty());
        CHECK(services.routeAction("previousRoute", W(""), nullptr, nullptr));
        CHECK(!services.routeAction("anotherRoute", W(""), nullptr, nullptr));
        CHECK_EQ(previousRoutes.size(), static_cast<size_t>(2));

        // the spawn functions answer false for an object that is not a ship
        CHECK(!SwgCuiShipManagementSetup::spawnShipComponentManagement(NetworkId(12345), NetworkId(1)));

        // the default command parser gets the "Ship" parser behind the ones that were there
        const std::vector<CommandParser *> parsers = parserHost.createSubParsers();
        CHECK_EQ(previousParserCalls, 1);
        CHECK_EQ(parsers.size(), static_cast<size_t>(1));
        if (!parsers.empty())
            CHECK(parsers.back()->getCmd() == W("Ship"));
        for (size_t i = 0; i < parsers.size(); ++i)
            delete parsers[i];

        services.windowAction = nullptr;
        services.routeAction = nullptr;
        parserHost.createSubParsers = nullptr;
        SwgCuiShipManagementSetup::resetHooksForTests();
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
    testParsers();
    testHostDefaults();
    testShipChoose();
    testWeaponGroupAssignment();
    testSetup();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
