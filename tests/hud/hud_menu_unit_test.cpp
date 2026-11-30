// hud_menu_unit_test -- CuiRadialMenuManager::populateMenu, menu creation, answers and selection, the double
// click action and the range helpers.  Every expected value is derived by hand from the behaviour of the original client.
#include "TestHarness.h"
#include "HudTestSupport.h"

#include "PerThreadData.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIPopupMenu.h"
#include "UIRadialMenu.h"
#include "UIWidget.h"

using namespace CuiTest;

namespace
{
    int g_nextPopulateId = 10000;

    // runs populateMenu for an object with the given facts; the result is "<return>|<vector>"
    std::string populate(Env &env, const Facts &f, bool defaultOnly = false)
    {
        const int id = g_nextPopulateId++;
        Object *o = makeObject(env, id);
        env.facts[id] = f;
        CuiMenuInfoHelper helper;
        const bool r = CRM::populateMenu(helper, *o, defaultOnly);
        std::string s = std::string(r ? "1|" : "0|") + describeVector(helper.getDataVector());
        NetworkIdManager::removeObject(*o);
        delete o;
        return s;
    }

    Facts creature()
    {
        Facts f;
        f.isClientObject = f.hasTangible = f.hasCreature = true;
        f.gameObjectType = 0x401;
        return f;
    }

    Facts tangible(int got)
    {
        Facts f;
        f.isClientObject = f.hasTangible = true;
        f.gameObjectType = got;
        return f;
    }

    void testPopulate()
    {
        std::printf("-- CuiRadialMenuManager: populateMenu decision tree\n");
        Env env;
        freshManager(env);
        env.playerObject = makeObject(env, 1);
        env.player.exists = true;

        // ---- creatures
        CHECK_EQ(populate(env, creature()), "1|1.0/7:01");                      // a quiet NPC: Examine only (as the original client shows it)
        Facts attackable = creature();
        attackable.attackable = true;
        CHECK_EQ(populate(env, attackable), "1|1.0/3:01 2.0/7:01");
        attackable.condition = 0x08;                                             // conversable: the conversation entry goes after the attack
        CHECK_EQ(populate(env, attackable), "1|1.0/3:01 2.0/25:01 3.0/7:01");
        attackable.condition = 0x48;                                             // conversable and bit 6 set: first
        CHECK_EQ(populate(env, attackable), "1|1.0/25:01 2.0/3:01 3.0/7:01");
        attackable.condition = 0;
        env.player.inCombat = true;                                              // the player is fighting: Peace after Attack
        CHECK_EQ(populate(env, attackable), "1|1.0/3:01 2.0/4:01 3.0/7:01");
        env.player.inCombat = false;
        attackable.incapacitated = true;
        attackable.playerOrAttackerFlagged = true;                               // finish a player off; players are group candidates too
        CHECK_EQ(populate(env, attackable), "1|1.0/6:01 2.0/8:01 3.0/7:01 4.0/37:01");
        attackable.playerOrAttackerFlagged = false;                              // incapacitated NPC: nothing to attack
        CHECK_EQ(populate(env, attackable), "1|1.0/7:01");
        attackable.dead = true;                                                  // dead -> not attackable, loot
        attackable.attackable = true;
        CHECK_EQ(populate(env, attackable), "1|1.0/36:01 2.1/35:01 3.0/7:01");
        CHECK_EQ(populate(env, attackable, true), "1|1.0/36:01");                // default only: stops after the first entry

        Facts other = creature();                                                // another player, not attackable
        other.playerOrAttackerFlagged = true;
        CHECK_EQ(populate(env, other), "1|1.0/8:01 2.0/5:01 3.0/7:01 4.0/37:01");
        CHECK_EQ(populate(env, other, true), "1|1.0/8:01");
        other.groupExists = true;
        CHECK_EQ(populate(env, other), "1|1.0/8:01 2.0/5:01 3.0/7:01 4.0/37:01");          // not a member: invite
        other.groupHasCreature = true;
        CHECK_EQ(populate(env, other), "1|1.0/8:01 2.0/5:01 3.0/7:01 4.0/39:01");          // member: leave
        other.playerIsGroupLeader = true;
        CHECK_EQ(populate(env, other), "1|1.0/8:01 2.0/5:01 3.0/7:01 4.0/40:01 5.4/41:01");   // leader: kick with disband below it
        other.groupExists = false;
        other.groupInviterIsThis = true;
        CHECK_EQ(populate(env, other), "1|1.0/8:01 2.0/5:01 3.0/7:01 4.0/38:01 5.0/42:01");   // invited by this one: join / decline
        other.groupInviterIsThis = false;
        other.playerHasGroup = other.creatureInPlayersGroup = other.imageDesignSkillMods = true;
        CHECK_EQ(populate(env, other), "1|1.0/8:01 2.0/5:01 3.0/7:01 4.0/49:01 5.0/37:01");

        Facts follow = creature();
        follow.autoFollowTargetIsThis = true;
        CHECK_EQ(populate(env, follow), "1|1.0/7:01 2.0/47:01");
        follow = creature();
        follow.combatTargetIsThis = true;
        CHECK_EQ(populate(env, follow), "1|1.0/7:01 2.0/46:01");
        follow = creature();
        follow.shareGroupForFollow = true;
        CHECK_EQ(populate(env, follow), "1|1.0/7:01 2.0/46:01");
        env.single = true;
        CHECK_EQ(populate(env, creature()), "1|1.0/7:01 2.0/25:01 3.2/28:01");
        env.single = false;

        Facts pet = creature();                                                  // a creature the player carries (a pet in its datapad): call it
        pet.nestedInventory = true;
        CHECK_EQ(populate(env, pet), "1|1.0/44:01 2.0/7:01");
        CHECK_EQ(populate(env, pet, true), "1|1.0/44:01");
        Facts vendor = creature();
        vendor.condition = 0x02;
        CHECK_EQ(populate(env, vendor), "1|1.0/45:01 2.0/7:01");
        CHECK_EQ(populate(env, vendor, true), "1|1.0/45:01");
        vendor.nestedInventory = true;
        CHECK_EQ(populate(env, vendor), "1|1.0/13:01 2.0/7:01");

        // ---- objects that are not (or not only) a client object
        Facts nothing;
        CHECK_EQ(populate(env, nothing), "0|");                                  // no client object and no "target anything" preference
        CRM::host().getAllowTargetAnything = [] { return true; };
        CHECK_EQ(populate(env, nothing), "1|1.0/7:01");
        CRM::host().getAllowTargetAnything = nullptr;
        Facts plainClient;
        plainClient.isClientObject = true;
        CHECK_EQ(populate(env, plainClient), "1|1.0/7:01");

        // ---- tangibles
        Facts crate = tangible(0x2011);                                          // a factory crate: extract, split, examine, destroy
        crate.nestedInventory = true;
        crate.hasContainedBy = true;
        crate.count = 3;
        CHECK_EQ(populate(env, crate), "1|1.0/43:01 2.0/48:01 3.0/7:01 4.0/14:01");
        CHECK_EQ(populate(env, crate, true), "1|1.0/43:01");
        crate.count = 1;
        CHECK_EQ(populate(env, crate), "1|1.0/43:01 2.0/7:01 3.0/14:01");
        crate.playerInInteriorCell = true;                                       // the player stands in a building: items can be dropped
        CHECK_EQ(populate(env, crate), "1|1.0/43:01 2.0/7:01 3.0/13:01 4.0/14:01");
        crate.nestedInventory = false;                                           // in a container, not carried: pick it up
        CHECK_EQ(populate(env, crate), "1|1.0/10:01 2.0/7:01");
        crate.hasContainedBy = false;                                            // lying around in the world: just examine
        CHECK_EQ(populate(env, crate), "1|1.0/7:01");

        Facts corpse = tangible(1);
        CHECK_EQ(populate(env, corpse), "1|1.0/36:01 2.1/35:01 3.0/7:01");
        Facts looseItem = tangible(0x2013);
        looseItem.hasContainedBy = true;                                         // inside a container, not in the world, not carried: pick up
        CHECK_EQ(populate(env, looseItem), "1|1.0/10:01 2.0/7:01");
        looseItem.containedByHasCell = true;                                     // in a room (in the world)
        CHECK_EQ(populate(env, looseItem), "1|1.0/7:01");
        CRM::host().getAllowRadialMenuPickup = [] { return true; };
        CHECK_EQ(populate(env, looseItem), "1|1.0/10:01 2.0/7:01");
        CHECK_EQ(populate(env, looseItem, true), "1|1.0/10:01");                 // default only returns at the pickup
        CRM::host().getAllowRadialMenuPickup = nullptr;

        Facts container = tangible(0x2005);
        container.nestedInventory = container.hasVolumeContainer = true;
        container.hasContainedBy = true;
        CHECK_EQ(populate(env, container), "1|1.0/16:01 2.1/17:01 3.0/7:01 4.0/14:01");
        container.nestedInventory = false;
        container.hasContainedBy = false;
        CHECK_EQ(populate(env, container), "1|1.0/16:01 2.0/7:01");               // in the world: open, no new window entry
        CHECK_EQ(populate(env, container, true), "1|1.0/16:01");

        Facts weapon = tangible(0x20002);
        weapon.nestedEquipped = true;
        weapon.hasContainedBy = true;
        weapon.hasArrangements = weapon.canPotentiallyEquip = true;
        CHECK_EQ(populate(env, weapon), "1|1.0/11:01 2.0/7:01 3.0/14:01");
        weapon.itemIsEquipped = true;
        CHECK_EQ(populate(env, weapon), "1|1.0/12:01 2.0/7:01 3.0/14:01");
        CHECK_EQ(populate(env, weapon, true), "1|1.0/12:01");
        env.player.incapacitated = true;                                         // an incapacitated player cannot equip
        CHECK_EQ(populate(env, weapon), "1|1.0/7:01 2.0/14:01");
        env.player.incapacitated = false;

        Facts food = tangible(0x200a);
        food.nestedInventory = true;
        food.hasContainedBy = true;
        CHECK_EQ(populate(env, food), "1|1.0/20:01 2.0/7:01 3.0/14:01");
        CHECK_EQ(populate(env, food, true), "1|1.0/20:01");
        env.player.dead = true;
        CHECK_EQ(populate(env, food), "1|1.0/7:01 2.0/14:01");
        env.player.dead = false;
        food.nestedInventory = false;
        food.hasContainedBy = false;
        CHECK_EQ(populate(env, food), "1|1.0/7:01");                              // not carried: no use

        Facts crystal = tangible(0x2021);
        crystal.nestedInventory = true;
        CHECK_EQ(populate(env, crystal), "1|1.0/20:03 2.0/7:01 3.0/14:01");      // server notified use

        Facts terminal = tangible(0x4001);
        CHECK_EQ(populate(env, terminal), "1|1.0/20:01 2.0/7:01");
        terminal.gameObjectType = 0x4006;
        CHECK_EQ(populate(env, terminal), "1|1.0/33:01 2.0/7:01");
        terminal.gameObjectType = 0x4002;                                        // bazaar terminal
        CHECK_EQ(populate(env, terminal), "1|1.0/45:01 2.0/7:01");
        terminal.attackable = true;                                              // terminals can be attacked (turrets etc.): the combat entry comes first
        CHECK_EQ(populate(env, terminal), "1|1.0/3:01 2.0/45:01 3.0/7:01");

        Facts tool = tangible(0x8001);
        tool.nestedInventory = true;
        CHECK_EQ(populate(env, tool), "1|1.0/30:01 2.0/7:01 3.0/14:01");
        Facts chair = tangible(0x200b);
        chair.canSitOn = chair.playerClosestChairIsThis = true;
        CHECK_EQ(populate(env, chair), "1|1.0/23:01 2.0/7:01");
        CHECK_EQ(populate(env, chair, true), "1|1.0/23:01");
        chair.playerClosestChairIsThis = false;
        CHECK_EQ(populate(env, chair), "1|1.0/7:01");
        Facts resource = tangible(0x200e);
        resource.nestedInventory = true;
        resource.objectType = 0x52434354;
        resource.resourceQuantity = 5;
        CHECK_EQ(populate(env, resource), "1|1.0/48:01 2.0/7:01 3.0/14:01");
        Facts bank = tangible(0x2013);
        bank.nestedInPlayerBank = true;
        CHECK_EQ(populate(env, bank), "1|1.0/7:01 2.0/14:01");
        Facts single = tangible(0x2013);
        env.single = true;
        CHECK_EQ(populate(env, single), "1|1.0/7:01 2.1/44:01 3.1/25:01");        // single player: pet / conversation entries below Examine
        env.single = false;

        // ---- an object nobody may manipulate: Examine only
        CRM::registerCanBeManipulated([](const Object *) { return false; });
        CHECK_EQ(populate(env, food), "1|1.0/7:01");
        CHECK_EQ(populate(env, creature()), "1|1.0/7:01");                        // creatures are tangibles too
        Facts nonTangible = creature();
        nonTangible.hasTangible = false;
        CHECK_EQ(populate(env, nonTangible), "1|1.0/7:01");
        CRM::resetForTests();
        CRM::install();

        // ---- intangibles
        Facts petDevice;
        petDevice.isClientObject = petDevice.isIntangible = true;
        petDevice.gameObjectType = 0x807;
        CHECK_EQ(populate(env, petDevice), "1|1.0/44:03 2.0/14:01 3.0/7:01");
        petDevice.count = 1;
        CHECK_EQ(populate(env, petDevice), "1|1.0/59:03 2.0/14:01 3.0/7:01");
        petDevice.gameObjectType = 0x808;
        CHECK_EQ(populate(env, petDevice), "1|1.0/61:03 2.0/14:01 3.0/7:01");
        petDevice.count = 0;
        CHECK_EQ(populate(env, petDevice), "1|1.0/60:03 2.0/14:01 3.0/7:01");
        petDevice.count = 7;
        CHECK_EQ(populate(env, petDevice), "1|1.0/14:01 2.0/7:01");               // an invalid count adds neither
        petDevice.gameObjectType = 0x80b;
        petDevice.count = 0;
        petDevice.droidProgrammable = true;
        CHECK_EQ(populate(env, petDevice), "1|1.0/44:03 2.0/14:01 3.0/7:01");     // the space expansion bit is not set
        CRM::host().getGameFeatureBits = [] { return 0x10u; };
        CHECK_EQ(populate(env, petDevice), "1|1.0/44:03 2.0/14:01 3.0/7:01 4.0/66:01");
        CRM::host().getPlayerPilotedShipId = [] { return NetworkId(5555); };
        CHECK_EQ(populate(env, petDevice), "1|1.0/44:03 2.0/14:01 3.0/7:01");     // piloting a ship: no droid programming
        CRM::host().getPlayerPilotedShipId = nullptr;

        Facts waypoint;
        waypoint.isClientObject = waypoint.isIntangible = waypoint.isWaypoint = true;
        waypoint.gameObjectType = 0x805;
        CHECK_EQ(populate(env, waypoint), "1|1.0/18:01 2.0/50:01 3.0/7:01 4.0/14:01");
        CHECK_EQ(populate(env, waypoint, true), "1|1.0/18:01");
        waypoint.waypointActive = true;
        CRM::host().getCompositionWindowCount = [] { return 2; };
        CHECK_EQ(populate(env, waypoint), "1|1.0/19:01 2.0/50:01 3.0/24:01 4.0/7:01 5.0/14:01");
        waypoint.waypointOnCurrentPlanet = true;
        CRM::host().getPlayerPilotedShipId = [] { return NetworkId(5555); };
        CHECK_EQ(populate(env, waypoint), "1|1.0/19:01 2.0/65:01 3.0/50:01 4.0/24:01 5.0/7:01 6.0/14:01");
        CRM::host().getPlayerPilotedShipId = nullptr;
        waypoint.waypointPoiOrGroup = true;                                       // points of interest / group waypoints are not the player's own
        CHECK_EQ(populate(env, waypoint), "1|1.0/19:01");

        Facts mission;
        mission.isClientObject = mission.isIntangible = mission.isMission = true;
        mission.gameObjectType = 0x803;
        CHECK_EQ(populate(env, mission), "1|1.0/34:01 2.0/62:01");
        mission.missionHasVisibleWaypoint = true;
        CHECK_EQ(populate(env, mission), "1|1.0/34:01 2.0/18:01 3.0/62:01");
        mission.missionWaypointActive = true;
        mission.missionIsDuty = true;
        CHECK_EQ(populate(env, mission), "1|1.0/34:01 2.0/19:01 3.0/63:01");

        Facts ship;
        ship.isClientObject = ship.isIntangible = true;
        ship.gameObjectType = 0x80a;
        CHECK_EQ(populate(env, ship), "1|1.0/64:01 2.0/7:01 3.0/14:01");           // on the ground
        CRM::host().isSpace = [] { return true; };
        CHECK_EQ(populate(env, ship), "1|1.0/7:01 2.0/14:01");                    // in space only gods may manage the ship
        CRM::host().isAdmin = [] { return true; };
        CHECK_EQ(populate(env, ship), "1|1.0/64:01 2.0/7:01 3.0/14:01");
        CRM::host().isSpace = nullptr;
        CRM::host().isAdmin = nullptr;
        Facts intangibleOther;
        intangibleOther.isClientObject = intangibleOther.isIntangible = true;
        intangibleOther.gameObjectType = 0x806;
        CHECK_EQ(populate(env, intangibleOther), "1|1.0/7:01 2.0/14:01");

        // canPickUp over a table of object types
        static const unsigned int notPickable[] = { 0x200, 0x201, 0x202, 4, 6, 0x200b, 0x2006, 0x1001, 0x1002, 0x1003, 0x1004, 0x4000, 0x10000, 1, 0x4001, 0x4002, 0x4003,
                                                    0x4004, 0x4005, 0x4006, 0x4007, 0x4008, 0x4009, 0x400a, 0x40ff };
        for (size_t i = 0; i < sizeof(notPickable) / sizeof(notPickable[0]); ++i)
            CHECK(!CRM::canPickUp(notPickable[i]));
        static const unsigned int pickable[] = { 0, 2, 3, 5, 7, 8, 0x100, 0x203, 0x400, 0x800, 0x1000, 0x1005, 0x2005, 0x2013, 0x20001, 0x8000, 0x4100 };
        for (size_t i = 0; i < sizeof(pickable) / sizeof(pickable[0]); ++i)
            CHECK(CRM::canPickUp(pickable[i]));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testMenusAndSelection()
    {
        std::printf("-- CuiRadialMenuManager: createMenu, answers, selection, out of range, default actions\n");
        Env env;
        freshManager(env);
        env.playerObject = makeObject(env, 1);
        env.player.exists = true;
        env.player.networkId = NetworkId(1);
        UIPage *context = loadPage("<Page Name='ctx' Size='400,300'/>", nullptr);
        env.contextParent = context;
        Object *target = makeObject(env, 1000);
        env.facts[1000] = creature();
        const NetworkId id(1000);

        CHECK(!CRM::createMenu(*env.playerObject, UIPoint(1, 1)));              // never a menu for the player himself
        CHECK(CRM::createMenu(*target, UIPoint(120, 80)));
        UIRadialMenu *radial = CRM::getRadial();
        CHECK(radial != nullptr && CRM::getPopup() == nullptr && CRM::isActive());
        CHECK_EQ(CRM::getSequenceGlobal(), 1);                                   // the first menu is sequence 1 (as in the original client)
        CHECK_EQ(env.requests.size(), static_cast<size_t>(1));
        CHECK(env.requests[0].target == id && env.requests[0].requestor == NetworkId(1) && env.requests[0].sequence == 1);
        CHECK_EQ(describeVector(env.requests[0].data), "1.0/7:01");
        CHECK(CRM::getSequenceActive() == 1 && !CRM::getRadialComplete());
        CHECK(radial->GetLocation() == UIPoint(120, 80) && radial->GetParent() == context);
        CHECK(env.log.size() == 1 && env.log[0] == "push:8");
        CHECK(CRM::getTarget() == target);
        CHECK_EQ(radial->GetDataSource()->GetChildCount(), 1ul);
        CHECK(radial->GetDataSource()->GetChild("7") != nullptr);

        // the server's answer (flags 3 = enabled + server notify) completes the menu
        ObjectMenuData response(ControllerMessageId::ObjectMenuResponse);
        response.target = 1000;
        response.requestor = 1;
        response.sequence = 1;
        RadialMenuEntry e;
        e.id = 1;
        e.parent = 0;
        e.radialType = 7;
        e.flags = 3;
        response.entries.push_back(e);
        CRM::handleObjectMenuRequestMessage(response);
        CHECK(CRM::findCache(id)->ok && CRM::getRadialComplete());
        UIData *d7 = static_cast<UIData *>(radial->GetDataSource()->GetChild("7"));
        bool serverNotify = false;
        CHECK(d7->GetPropertyBoolean(CuiMenuInfoHelper::PROP_SERVER_NOTIFY, serverNotify) && serverNotify);
        CHECK_EQ(describeVector(CRM::getHelper().getDataVector()), "1.0/7:03");
        // an answer with another sequence updates the cache but not the open menu
        response.sequence = 9;
        e.flags = 1;
        response.entries[0] = e;
        CRM::handleObjectMenuRequestMessage(response);
        CHECK_EQ(describeVector(CRM::getHelper().getDataVector()), "1.0/7:03");

        // selection: the radial's button press -> OnPopupMenuSelection -> performMenuAction; the server was told about the selection
        UIPage *button = loadPage("<Page Name='7'/>", nullptr);
        env.log.clear();
        radial->OnButtonPressed(button);
        CHECK_EQ(env.selects.size(), static_cast<size_t>(1));
        CHECK(env.selects[0].first == id && env.selects[0].second == 7);
        CHECK(env.log.size() == 1 && env.log[0] == "cmd:7");
        CHECK_EQ(CRM::getSequenceGlobal(), 2);                                   // the handler bumps the sequence
        // hiding the radial: the pointer goes back to where the menu was opened, the radial is released
        radial->SetVisible(false);
        CHECK(CRM::getRadial() == nullptr && !CRM::isActive());
        CHECK(env.warpedTo == UIPoint(120, 80));

        // ---- out of range entries are announced instead of executed
        CuiMenuInfoHelper::services().getRangeForMenuType = [](int, float &range) { range = 5.0f; return true; };
        env.playerObject->setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        target->setPosition_p(Vector(50.0f, 0.0f, 0.0f));
        target->addToWorld();
        env.requests.clear();
        env.selects.clear();
        env.log.clear();
        CHECK(CRM::createMenu(*target, UIPoint(10, 10)));
        radial = CRM::getRadial();
        CHECK(!env.requests.empty());
        CHECK_EQ(describeVector(env.requests.back().data), "1.0/7:05");           // the out of range flag (4) travels with the request
        UIData *far7 = static_cast<UIData *>(radial->GetDataSource()->GetChild("7"));
        float opacity = 1.0f;
        CHECK(far7->GetPropertyFloat(UIWidget::PropertyName::Opacity, opacity) && opacity == 0.5f);
        env.log.clear();
        radial->OnButtonPressed(button);
        CHECK(env.selects.empty());
        CHECK_EQ(env.log.size(), static_cast<size_t>(2));
        CHECK(env.log[0].find("outOfRange:") == 0);
        CHECK(env.log[1] == "negative");
        CRM::clear();                                                             // pops the context widgets and releases the radial
        CHECK(CRM::getRadial() == nullptr);
        CHECK(env.log.back() == "pop");
        CuiMenuInfoHelper::resetServices();

        // ---- popup variant
        env.log.clear();
        CHECK(CRM::createMenu(*target, UIPoint(30, 40), true));
        UIPopupMenu *popup = CRM::getPopup();
        CHECK(popup != nullptr && CRM::getRadial() == nullptr && popup->GetLocation() == UIPoint(30, 40));
        CHECK(env.log.size() == 1 && env.log[0] == "push:0");
        CHECK(popup->GetDataSourceContainer() != nullptr && popup->GetDataSourceContainer()->GetChild("7") != nullptr);
        CHECK_EQ(CuiMediator::getCountKeyboardInputActive(), 1);                  // setPopup claims keyboard input
        CRM::onHidePopupMenu(popup);
        CHECK(CRM::getPopup() == nullptr && CuiMediator::getCountKeyboardInputActive() == 0);

        // mergeWithServerData keeps the menu on the screen -- bug for bug: every correction is applied to y
        env.log.clear();
        CHECK(CRM::createMenu(*target, UIPoint(80, 70)));
        radial = CRM::getRadial();
        radial->SetRect(UIRect(80, 70, 120, 100));
        context->SetSize(UISize(100, 80));
        DataVector server(1, item(1, 0, 7, 3));
        CRM::mergeWithServerData(server);
        CHECK(radial->GetLocation() == UIPoint(80, 30));                          // bottom 100 >= 80: y -= 20; right 120 >= 100: y -= 20; x untouched
        radial->SetRect(UIRect(-10, 5, 30, 35));
        CRM::mergeWithServerData(server);
        CHECK(radial->GetLocation() == UIPoint(-10, 15));                         // x < 0: y -= x
        CRM::clear();

        // performDefaultAction: the default entry is executed without opening a menu (a second object: nothing cached yet)
        Object *target2 = makeObject(env, 1001);
        env.facts[1001] = creature();
        const NetworkId id2(1001);
        env.requests.clear();
        env.selects.clear();
        env.log.clear();
        const uint8_t seqBefore = CRM::getSequenceGlobal();
        CRM::performDefaultAction(*target2);
        CHECK_EQ(CRM::getSequenceGlobal(), seqBefore + 1);
        CHECK_EQ(env.requests.size(), static_cast<size_t>(1));
        CHECK_EQ(CRM::getPendingServerNotifications().size(), static_cast<size_t>(1));      // the answer is awaited, then the selection is sent
        const std::pair<std::pair<NetworkId, uint8_t>, uint8_t> waiting = CRM::getPendingServerNotifications()[0];
        CHECK(waiting.first.first == id2 && waiting.first.second == seqBefore + 1 && waiting.second == 7);
        response.target = 1001;
        response.sequence = static_cast<uint8_t>(seqBefore + 1);
        e.flags = 3;
        response.entries[0] = e;
        CRM::handleObjectMenuRequestMessage(response);
        CHECK(env.selects.size() == 1 && env.selects[0].first == id2 && env.selects[0].second == 7);
        CHECK(CRM::getPendingServerNotifications().empty());
        // with a fresh cached answer the selection is sent at once (server notify flag of the answer)
        env.selects.clear();
        CRM::performDefaultAction(*target2);
        CHECK(env.selects.size() == 1 && env.selects[0].second == 7);
        // allowOpenOnly: only open / extract entries run
        env.selects.clear();
        CRM::performDefaultAction(*target2, true);
        CHECK(env.selects.empty());
        // typeToUse picks another entry; unknown types do nothing
        CRM::performDefaultAction(*target2, false, 99);
        CHECK(env.selects.empty());
        CHECK_EQ(CRM::findDefaultAction(*target2), 7);
        CHECK_EQ(CRM::findDefaultAction(*env.playerObject), 0);

        // other selections reach their managers; the manager's target is the object of the last default action (1001)
        env.log.clear();
        Facts f = creature();
        f.isMission = true;
        f.missionIsSpaceMission = true;
        env.facts[1001] = f;
        CRM::performMenuAction(34, -1, true, 1, true);
        CRM::performMenuAction(62, -1, true, 1, true);
        CRM::performMenuAction(63, -1, true, 1, true);
        f.missionIsSpaceMission = false;
        env.facts[1001] = f;
        CRM::performMenuAction(34, -1, true, 1, true);
        CRM::performMenuAction(33, -1, true, 1, true);
        CRM::performMenuAction(30, -1, true, 1, true);
        CRM::performMenuAction(31, -1, true, 1, true);
        CRM::performMenuAction(27, 2, true, 1, true);
        f.gameObjectType = 0x400b;
        env.facts[1001] = f;
        CRM::performMenuAction(20, -1, true, 1, true);
        std::string joined;
        for (size_t i = 0; i < env.log.size(); ++i)
            joined += (i ? "," : "") + env.log[i];
        CHECK_EQ(joined, "cmd:34,action:questJournal:activate,cmd:62,missionRemove,cmd:63,missionRemove,cmd:34,missionDetails,action:missionDetails:,cmd:33,missionTerminal,"
                         "action:missionBrowser:,cmd:30,craft,cmd:31,hopper,cmd:27,respond:2,cmd:20,action:shipChoose:");
        env.log.clear();
        Facts wp;
        wp.isClientObject = wp.isWaypoint = true;
        wp.gameObjectType = 0x805;
        env.facts[1001] = wp;
        CRM::performMenuAction(50, -1, true, 1, true);
        CHECK(env.log.size() == 2 && env.log[1] == "action:setName:1001 WP");
        env.log.clear();
        Facts droid;
        droid.isClientObject = true;
        droid.gameObjectType = 0x80b;
        env.facts[1001] = droid;
        CRM::performMenuAction(66, -1, true, 1, true);
        CHECK(env.log.size() == 2 && env.log[1] == "action:droidCommand:1001");
        CRM::host().getPlayerPilotedShipId = [] { return NetworkId(77); };
        env.log.clear();
        CRM::performMenuAction(66, -1, true, 1, true);
        CHECK_EQ(env.log.size(), static_cast<size_t>(1));
        CRM::host().getPlayerPilotedShipId = nullptr;
        env.log.clear();
        Facts shipDevice;
        shipDevice.isClientObject = true;
        shipDevice.gameObjectType = 0x80a;
        shipDevice.shipInControlDevice = NetworkId(9001);
        env.facts[1001] = shipDevice;
        CRM::performMenuAction(64, -1, true, 1, true);
        CHECK(env.log.size() == 2 && env.log[1] == "action:manageShipComponents:9001");
        // a non server-notify selection waits for the answer unless the menu is complete
        env.selects.clear();
        CRM::performMenuAction(7, -1, false, 5, false);
        CHECK(env.selects.empty() && CRM::getPendingServerNotifications().size() == 1);
        CRM::performMenuAction(7, -1, false, 6, true);                           // complete menu: nothing to wait for, nothing to send
        CHECK(env.selects.empty() && CRM::getPendingServerNotifications().size() == 1);
        // without a player nothing happens
        env.player.exists = false;
        env.log.clear();
        CRM::performMenuAction(7, -1, true, 7, true);
        CHECK(env.selects.empty() && env.log.empty());
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testDoubleClickAndRange()
    {
        std::printf("-- CuiRadialMenuManager: double click action and ranges\n");
        Env env;
        freshManager(env);
        env.playerObject = makeObject(env, 1);
        env.player.exists = true;

        // isInUsableRange: distance minus the radii (no appearance here: radius 0) compared with the range
        Object *a = makeObject(env, 2, 0.0f);
        Object *b = makeObject(env, 3, 10.0f);
        CHECK(!CRM::isInUsableRange(a, b, 7.0f) && CRM::isInUsableRange(a, b, 11.0f) && !CRM::isInUsableRange(a, b, 10.0f));
        CHECK(!CRM::isInUsableRange(nullptr, b, 100.0f) && !CRM::isInUsableRange(a, nullptr, 100.0f));
        // x87 precision: the original compares the root minus the radii with the range straight from the register.  Here
        // sqrt(0.94054973^2 + 6.9365239^2) = 6.99999984365 (double) rounds to 7.0f; rounding before the compare would put the object out of range
        {
            Object *c = makeObject(env, 4, 0.0f);
            c->setPosition_p(Vector(0.9405497312545776f, 6.936523914337158f, 0.0f));
            CHECK(CRM::isInUsableRange(c, a, 7.0f));
            CHECK(CRM::isInUsableRange(a, c, 7.0f));
            CHECK(!CRM::isInUsableRange(c, a, 6.9999995f));
            NetworkIdManager::removeObject(*c);
            delete c;
        }

        // updateRanges(helper, object): the distance between the player and the topmost container
        CuiMenuInfoHelper::services().getRangeForMenuType = [](int, float &r) { r = 8.0f; return true; };
        CuiMenuInfoHelper helper;
        helper.addRootMenu(Cui::MenuInfoTypes::EXAMINE, 0);
        env.playerObject->setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        b->addToWorld();
        CHECK(CRM::updateRanges(helper, *b));                                     // 10 > 8: out of range
        CHECK(helper.getDataVector()[0].isOutOfRange());
        CRM::host().getTopmostContainer = [](const Object &) { return static_cast<const Object *>(nullptr); };
        FoundationDebug::resetWarningCount();
        CHECK(!CRM::updateRanges(helper, *b));                                    // "no topmost container"
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);
        CRM::host().getTopmostContainer = [](const Object &o) { return &o; };
        CuiMenuInfoHelper::resetServices();

        // the double click: debounced by 0.5 s of frame time since the last action
        Object *station = makeObject(env, 100);
        env.facts[100] = tangible(0x2006);
        station->setPosition_p(Vector(3.0f, 0.0f, 0.0f));
        CHECK(CRM::performDefaultDoubleClickAction(*station));                    // the accumulator starts at 0: swallowed (returns true)
        CHECK(env.log.empty());
        env.frame = 0.6f;
        CRM::update();
        env.log.clear();
        CRM::host().enqueueCommand = [](const char *name, const NetworkId &t) { g_env->log.push_back(std::string("cmd:") + name + ":" + std::to_string(t.getValue())); };
        CRM::host().isCrafting = [] { return false; };
        CHECK(CRM::performDefaultDoubleClickAction(*station));
        CHECK_EQ(env.log.size(), static_cast<size_t>(2));
        CHECK(env.log[0] == "cmd:requestCraftingSession:100" && env.log[1] == "select");
        CHECK(CRM::performDefaultDoubleClickAction(*station));                    // swallowed again: the accumulator was reset
        CHECK_EQ(env.log.size(), static_cast<size_t>(2));
        CRM::update();
        env.log.clear();
        CRM::host().isCrafting = [] { return true; };
        CHECK(CRM::performDefaultDoubleClickAction(*station));                    // already crafting: success without a new request
        CHECK(env.log.size() == 1 && env.log[0] == "select");
        // out of range (7.0): no action
        station->setPosition_p(Vector(30.0f, 0.0f, 0.0f));
        CRM::update();
        env.log.clear();
        CHECK(!CRM::performDefaultDoubleClickAction(*station) && env.log.empty());
        station->setPosition_p(Vector(3.0f, 0.0f, 0.0f));
        // anything that is not a crafting station and not a mount of the player: nothing
        env.facts[100] = tangible(0x2013);
        CHECK(!CRM::performDefaultDoubleClickAction(*station));
        // an owned mount in the world: mount / dismount
        Facts mount = creature();
        mount.condition = 0x1000;
        mount.creatureMasterIsPlayer = true;
        env.facts[100] = mount;
        env.log.clear();
        CHECK(CRM::performDefaultDoubleClickAction(*station));
        CHECK(env.log.size() == 2 && env.log[0] == "cmd:mount:100");
        env.player.mountedOrRiding = true;
        CRM::update();
        env.log.clear();
        CHECK(!CRM::performDefaultDoubleClickAction(*station));                   // riding a different mount: the rider is not the player
        mount.creatureRiderIsPlayer = true;
        env.facts[100] = mount;
        CHECK(CRM::performDefaultDoubleClickAction(*station));
        CHECK(env.log.size() == 2 && env.log[0] == "cmd:dismount:100");
        env.player.mountedOrRiding = false;
        // an incapacitated enemy player: the death blow goes through the data driven command table, refused -> false
        Facts enemy = creature();
        enemy.isEnemy = enemy.incapacitated = enemy.playerOrAttackerFlagged = true;
        env.facts[100] = enemy;
        CRM::update();
        env.log.clear();
        CHECK(!CRM::performDefaultDoubleClickAction(*station));
        CHECK(env.log.size() == 1 && env.log[0] == "cmd:6");
        CRM::host().actions.executeMenuCommand = [](int type, const NetworkId &, int) { g_env->log.push_back("cmd:" + std::to_string(type)); return true; };
        env.log.clear();
        CHECK(CRM::performDefaultDoubleClickAction(*station));
        CHECK(env.log.size() == 2 && env.log[0] == "cmd:6" && env.log[1] == "select");
        // a dead player does nothing
        env.player.dead = true;
        CRM::update();
        CHECK(!CRM::performDefaultDoubleClickAction(*station));
        env.player.dead = false;
        // a non client object needs the "target anything" preference
        env.facts[100] = Facts();
        CRM::update();
        CHECK(!CRM::performDefaultDoubleClickAction(*station));
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        testPopulate();
        testMenusAndSelection();
        testDoubleClickAndRange();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("hud_menu_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
