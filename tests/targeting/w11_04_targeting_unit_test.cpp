// w11_04_targeting_unit_test.cpp -- behaviour tests of targeting and the radial menu with hand-derived expectations (no game data):
//   * Cui::MenuInfoTypes label / cursor table: 94 entries, the three step lookup
//   * HudTargeting::projectBox (after the best-fit box) with a real Camera: hand-computed screen rectangles, the off screen branches, the terrain clamp;
//     the rectangle centre
//   * the ObjectMenuRequest sender: the controller message 0x146 the player's controller concludes is byte for byte the request packer's message
//   * the radial menu host over a scripted world: the facts of a client object / creature, populateMenu, the default action chain defaultAction route -> performDefaultAction ->
//     executeCommandForMenu (radial_menu.iff column 2) -> the client command queue
//   * the look-at target flag refresh default and the action object lookup
#include "TestHarness.h"

#include "ResourceTestSupport.h"
#include "StubGraphicsApi.h"

#include "Callback.h"
#include "Camera.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientScreenHosts.h"
#include "Command.h"
#include "CommandTable.h"
#include "ConfigFile.h"
#include "ContainedByProperty.h"
#include "ControllerWireBridge.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CuiMenuInfoHelper.h"
#include "CuiMenuInfoTable.h"
#include "CuiMenuInfoTypes.h"
#include "CuiRadialMenuManager.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "GameMessages.h"
#include "Game.h"
#include "HudTargeting.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "PlayerControlExternals.h"
#include "PlayerCreatureController.h"
#include "RadialMenuRanges.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiHudAction.h"
#include "SwgCuiHudServices.h"
#include "Transform.h"
#include "UnicodeUtils.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace ResTest;

namespace
{
    // ---- a data table image (FORM DTII/0001), as the client's .iff files hold them --------------------------------------------------------------------------------------
    namespace iffw
    {
        void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
        std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); s += payload; return s; }
        std::string form(const char *type, const std::string &children)
        {
            std::string s("FORM", 4);
            be32(s, static_cast<uint32_t>(children.size() + 4));
            s += std::string(type, 4);
            s += children;
            return s;
        }
        typedef std::vector<std::string> Row;
        std::string table(const Row &cols, const Row &types, const std::vector<Row> &rows)
        {
            std::string colsP;
            le32(colsP, static_cast<uint32_t>(cols.size()));
            for (size_t i = 0; i < cols.size(); ++i)
                cstr(colsP, cols[i]);
            std::string typeP;
            for (size_t i = 0; i < types.size(); ++i)
                cstr(typeP, types[i]);
            std::string rowsP;
            le32(rowsP, static_cast<uint32_t>(rows.size()));
            for (size_t r = 0; r < rows.size(); ++r)
                for (size_t c = 0; c < cols.size(); ++c)
                {
                    const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                    if (types[c][0] == 's')
                        cstr(rowsP, v);
                    else if (types[c][0] == 'f')
                    {
                        const float f = static_cast<float>(std::atof(v.c_str()));
                        uint32_t bits;
                        std::memcpy(&bits, &f, sizeof(bits));
                        le32(rowsP, bits);
                    }
                    else
                        le32(rowsP, static_cast<uint32_t>(std::atoi(v.c_str())));
                }
            std::string inner = chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP);
            return form("DTII", form("0001", inner));
        }
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    // name, range, command, passes-target (the layout of radial_menu.iff the radial code reads: columns 1, 2, 3)
    std::string radialTable()
    {
        std::vector<iffw::Row> rows;
        for (int i = 0; i < 8; ++i)
        {
            iffw::Row r;
            r.push_back("row");
            r.push_back("10.0");
            r.push_back(i == 7 ? "examine" : (i == 3 ? "attackhere" : ""));
            r.push_back(i == 3 ? "0" : "1");
            rows.push_back(r);
        }
        iffw::Row cols; cols.push_back("name"); cols.push_back("range"); cols.push_back("command"); cols.push_back("flag");
        iffw::Row types; types.push_back("s"); types.push_back("f"); types.push_back("s"); types.push_back("i");
        return iffw::table(cols, types, rows);
    }

    void registerCommand(const char *name)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = Crc::normalizeAndCalculate(name);
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 1;
        c.m_targetType = 0;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[c.m_commandHash] = c;
    }

    bool isNear(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

    // ---- 1. the label table ---------------------------------------------------------------------------------------------------------------------------------------------
    void testLabelTable()
    {
        std::printf("-- Cui::MenuInfoTypes table inserts 94 entries looks (type, game object type) up in three steps\n");
        using namespace Cui::MenuInfoTypes;
        CHECK_EQ(getLabelInfoCount(), 94);
        // every type 0 .. 0x42 except CONVERSE_RESPONSE (27, labelled by the server) has an entry with game object type 0 or one specialisation
        for (int type = 0; type < CLIENT_MENU_LAST; ++type)
        {
            bool found = false;
            for (int i = 0; i < getLabelInfoCount(); ++i)
                found = found || getLabelInfo(i)->type == type;
            CHECK(found == (type != CONVERSE_RESPONSE));
        }
        const LabelInfo *examine = findLabelInfo(EXAMINE, 0);
        CHECK(examine && std::strcmp(examine->stringKey, "examine") == 0 && std::strcmp(examine->cursorPath, "/styles.cursors.info") == 0);
        // exact match first
        const LabelInfo *food = findLabelInfo(ITEM_USE, 0x200a);
        CHECK(food && std::strcmp(food->stringKey, "item_use_food") == 0 && std::strcmp(food->cursorPath, "/styles.cursors.use_eat") == 0);
        // the game object type with its low byte cleared: 0x2012 has an exact entry (travel ticket), 0x2002 falls back to 0x2000 (none) and then to type 0
        const LabelInfo *plain = findLabelInfo(ITEM_USE, 0x2002);
        CHECK(plain && std::strcmp(plain->stringKey, "item_use") == 0);
        // a category entry: terminal_auction_use (45, 0x4002) and vendor_use (45, 7) / (45, 0x400)
        CHECK(std::strcmp(findLabelInfo(TERMINAL_AUCTION_USE, 0x4002)->stringKey, "terminal_auction_use") == 0);
        CHECK(std::strcmp(findLabelInfo(TERMINAL_AUCTION_USE, 7)->stringKey, "vendor_use") == 0);
        CHECK(findLabelInfo(TERMINAL_AUCTION_USE, 0) == nullptr);                  // no entry of type 45 with game object type 0
        CHECK(findLabelInfo(CONVERSE_RESPONSE, 0) == nullptr);
        CHECK(findLabelInfo(200, 0) == nullptr);
        CHECK(std::strcmp(getCursorPath(COMBAT_ATTACK, 0), "/styles.cursors.attack") == 0);
        CHECK(getCursorPath(COMBAT_TARGET, 0) == nullptr);                          // an entry without a cursor
        CHECK(std::strcmp(cs_labelTable, "ui_radial") == 0);
    }

    class TestCamera : public Camera
    {
    public:
        virtual void drawScene() const {}
    };

    // ---- 2. the projection ----------------------------------------------------------------------------------------------------------------------------------------------
    void testProjection()
    {
        std::printf("-- HudTargeting::projectBox: the eight corners through the object's transform and Camera::projectInCameraSpace\n");
        TestCamera camera;
        camera.setViewport(0, 0, 800, 600);
        camera.setNearPlane(1.0f);
        camera.setFarPlane(1000.0f);
        // tan(45 degrees) = 1: x_screen = 400 + 400 * x / z.  The vertical field of view is height * hfov / width (Camera::setup: 1.1781 rad), its half tangent 0.66818, so
        // y_screen = 300 - 300 * (y / z) / 0.66818
        camera.setHorizontalFieldOfView(1.5707963f);

        HudTargeting::ScreenRect rect;
        Transform at10;
        at10.setPosition_p(Vector(0.0f, 0.0f, 10.0f));
        const Vector lo(-1.0f, -1.0f, -1.0f), hi(1.0f, 1.0f, 1.0f);
        // the nearest corners (z = 9) span x 355.55 .. 444.44 and y 250.11 .. 349.89; the padding is 12 horizontally and 8 vertically, the floats are truncated by __ftol
        CHECK(HudTargeting::projectBox(camera, at10, lo, hi, std::function<bool(const Vector &, float &)>(), rect));
        CHECK_EQ(rect.left, 355 - HudTargeting::kPadX);
        CHECK_EQ(rect.right, 444 + HudTargeting::kPadX);
        CHECK_EQ(rect.top, 250 - HudTargeting::kPadY);
        CHECK_EQ(rect.bottom, 349 + HudTargeting::kPadY);
        UIPoint centre;
        CHECK(HudTargeting::getRectCenter(rect, centre));
        CHECK(isNear(static_cast<float>(centre.x), 399.0f) || isNear(static_cast<float>(centre.x), 400.0f));
        CHECK(isNear(static_cast<float>(centre.y), 299.0f) || isNear(static_cast<float>(centre.y), 300.0f));

        // behind the camera: no corner projects
        Transform behind;
        behind.setPosition_p(Vector(0.0f, 0.0f, -10.0f));
        CHECK(!HudTargeting::projectBox(camera, behind, lo, hi, std::function<bool(const Vector &, float &)>(), rect));

        // far to the right: every corner projects (z in the planes) but x is beyond the view: maxX is pinned to 10000 and minX keeps its start value 100000 (the quirk of
        // y is the ordinary extent
        Transform right;
        right.setPosition_p(Vector(20.0f, 0.0f, 10.0f));
        CHECK(HudTargeting::projectBox(camera, right, lo, hi, std::function<bool(const Vector &, float &)>(), rect));
        CHECK_EQ(rect.left, 100000 - HudTargeting::kPadX);
        CHECK_EQ(rect.right, 10000 + HudTargeting::kPadX);
        CHECK_EQ(rect.top, 250 - HudTargeting::kPadY);
        CHECK_EQ(rect.bottom, 349 + HudTargeting::kPadY);

        // far to the left: minX pinned to -10000, maxX stays 0
        Transform left;
        left.setPosition_p(Vector(-20.0f, 0.0f, 10.0f));
        CHECK(HudTargeting::projectBox(camera, left, lo, hi, std::function<bool(const Vector &, float &)>(), rect));
        CHECK_EQ(rect.left, -10000 - HudTargeting::kPadX);
        CHECK_EQ(rect.right, 0 + HudTargeting::kPadX);

        // above the view (ndc y > 1): minY pinned to -10000; below: maxY pinned to 10000
        Transform above;
        above.setPosition_p(Vector(0.0f, 30.0f, 10.0f));
        CHECK(HudTargeting::projectBox(camera, above, lo, hi, std::function<bool(const Vector &, float &)>(), rect));
        CHECK_EQ(rect.top, -10000 - HudTargeting::kPadY);
        Transform below;
        below.setPosition_p(Vector(0.0f, -30.0f, 10.0f));
        CHECK(HudTargeting::projectBox(camera, below, lo, hi, std::function<bool(const Vector &, float &)>(), rect));
        CHECK_EQ(rect.bottom, 10000 + HudTargeting::kPadY);

        // the terrain clamp raises the y of a corner that is below the terrain: a terrain at height 1000 puts every corner far above the view (ndc y > 1)
        CHECK(HudTargeting::projectBox(camera, at10, lo, hi, [](const Vector &, float &height) { height = 1000.0f; return true; }, rect));
        CHECK_EQ(rect.top, -10000 - HudTargeting::kPadY);
        // a terrain that answers false leaves the corners alone
        CHECK(HudTargeting::projectBox(camera, at10, lo, hi, [](const Vector &, float &) { return false; }, rect));
        CHECK_EQ(rect.left, 355 - HudTargeting::kPadX);
        // a terrain below the object changes nothing (y = max(height, y))
        CHECK(HudTargeting::projectBox(camera, at10, lo, hi, [](const Vector &, float &height) { height = -500.0f; return true; }, rect));
        CHECK_EQ(rect.top, 250 - HudTargeting::kPadY);

        // centre: integer halves of the rectangle
        HudTargeting::ScreenRect odd(11, 21, 36, 52);
        CHECK(HudTargeting::getRectCenter(odd, centre));
        CHECK(isNear(static_cast<float>(centre.x), 23.0f) && isNear(static_cast<float>(centre.y), 36.0f));                 // (36-11)/2+11 = 23, (52-21)/2+21 = 36

        // the first token of a parameter string
        CHECK(Unicode::wideToNarrow(HudTargeting::firstToken(Unicode::narrowToWide("  1234  rest"))) == "1234");
        CHECK(HudTargeting::firstToken(Unicode::narrowToWide("   ")).empty());
    }

    // ---- 3. the world ---------------------------------------------------------------------------------------------------------------------------------------------------
    struct Sent
    {
        int message;
        uint32_t flags;
        std::unique_ptr<ObjControllerMessage> wire;
    };
    std::vector<Sent> g_sent;
    uint32_t g_clock = 1000;

    void capture(const ControllerSendRequest &request, bool)
    {
        Sent s;
        s.message = request.message;
        s.flags = request.flags;
        s.wire = ControllerWireBridge::build(request);
        g_sent.push_back(std::move(s));
    }
    uint32_t clockNow() { return g_clock; }
    std::vector<std::pair<int64_t, int> > g_selects;
    void observeSelect(const NetworkId &target, uint8_t selection) { g_selects.push_back(std::make_pair(target.getValue(), static_cast<int>(selection))); }

    ClientObject *makeClientObject(int64_t id, const char *name)
    {
        ClientObject *const o = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        o->setNetworkId(NetworkId(id));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        if (name)
            o->setObjectName(Unicode::narrowToWide(name));
        return o;
    }

    bool hasType(const CuiMenuInfoHelper &helper, int type)
    {
        for (size_t i = 0; i < helper.getDataVector().size(); ++i)
            if (helper.getDataVector()[i].m_menuItemType == type)
                return true;
        return false;
    }

    void testRadialWorld(MapProvider &provider, ConfigFile &config)
    {
        std::printf("-- the radial menu host over a scripted world: facts, populateMenu, ObjectMenuRequest 0x146, the default action chain\n");
        provider.files["datatables/player/radial_menu.iff"] = radialTable();
        RadialMenuRanges::reset();
        ClientScreenHosts::installAll(&config);
        CHECK(ScreenHostsInternal::isRadialMenuHostInstalled());
        CHECK(ScreenHostsInternal::isTargetingHostInstalled());
        CHECK(static_cast<bool>(CuiRadialMenuManager::host().describeObject));
        CHECK(static_cast<bool>(CuiRadialMenuManager::host().sendObjectMenuRequest));
        CHECK(static_cast<bool>(CuiRadialMenuManager::host().sendObjectMenuSelect));
        CHECK(static_cast<bool>(SwgCuiHudServices::services().projectObjectBounds));
        CHECK(static_cast<bool>(SwgCuiHudServices::services().projectObjectCenter));

        // radial_menu.iff columns 2 / 3
        {
            std::string command;
            bool passesTarget = false;
            CHECK(RadialMenuRanges::getCommandForMenuType(7, command, passesTarget) && command == "examine" && passesTarget);
            CHECK(RadialMenuRanges::getCommandForMenuType(3, command, passesTarget) && command == "attackhere" && !passesTarget);
            CHECK(!RadialMenuRanges::getCommandForMenuType(99, command, passesTarget));
        }

        // the player: a creature with a PlayerCreatureController whose messages are captured
        ClientCreatureObjectTemplate creatureTemplate("object/creature/test/shared_w11_04.iff");
        CreatureObject *const player = new CreatureObject(&creatureTemplate);
        player->setNetworkId(NetworkId(9500));
        player->setObjectName(Unicode::narrowToWide("Player"));
        PlayerCreatureController *const controller = new PlayerCreatureController(player);
        player->setController(controller);
        controller->setAuthoritative(true);
        NetworkScene scene("w11_04");
        scene.setPlayer(player);
        Game::setScene(&scene);
        CreatureBuildingExternals::hooks().sendControllerMessage = &capture;
        CreatureBuildingExternals::hooks().getSyncStamp = &clockNow;
        g_sent.clear();

        // the facts of a plain client object and of a creature
        ClientObject *const thing = makeClientObject(7001, "Thing");
        CuiRadialMenuManager::ObjectFacts facts;
        CuiRadialMenuManager::host().describeObject(*thing, facts);
        CHECK(facts.isClientObject && !facts.hasTangible && !facts.hasCreature && !facts.isIntangible && !facts.isMission && !facts.isWaypoint);
        CHECK(!facts.nestedInventory && !facts.nestedEquipped && !facts.hasVolumeContainer);
        CuiRadialMenuManager::host().describeObject(*player, facts);
        CHECK(facts.isClientObject && facts.hasCreature && facts.hasTangible && !facts.dead && !facts.incapacitated);
        const CuiRadialMenuManager::PlayerFacts playerFacts = CuiRadialMenuManager::host().describePlayer();
        CHECK(playerFacts.exists && playerFacts.networkId.getValue() == 9500 && !playerFacts.incapacitated && !playerFacts.dead && !playerFacts.inCombat);

        // populateMenu: a client object that is neither tangible nor intangible offers Examine (type 7) and nothing else
        CuiMenuInfoHelper helper;
        CHECK(CuiRadialMenuManager::populateMenu(helper, *thing, false));
        CHECK_EQ(static_cast<int>(helper.getDataVector().size()), 1);
        CHECK(hasType(helper, Cui::MenuInfoTypes::EXAMINE));
        CHECK(CuiRadialMenuManager::findDefaultAction(*thing) == Cui::MenuInfoTypes::EXAMINE);

        // ---- ObjectMenuRequest (controller message 0x146, flags 0x23): the message the player's controller concludes ------------------------------------------------------
        CuiRadialMenuManager::ObjectMenuRequestDataVector data;
        data.push_back(ObjectMenuRequestData(1, 0, Cui::MenuInfoTypes::EXAMINE, W("Examine"), true, false));
        data.push_back(ObjectMenuRequestData(2, 0, Cui::MenuInfoTypes::ITEM_USE, W("Use"), false, true));
        CHECK(CuiRadialMenuManager::host().sendObjectMenuRequest(NetworkId(7001), NetworkId(9500), data, 5));
        g_clock += 50;
        controller->alter(0.05f);
        controller->conclude();
        const Sent *request = nullptr;
        for (size_t i = 0; i < g_sent.size(); ++i)
            if (g_sent[i].message == ControllerMessageId::ObjectMenuRequest)
                request = &g_sent[i];
        CHECK(request != nullptr);
        if (request)
        {
            CHECK_EQ(static_cast<int>(request->flags & 0xff), 0x23);
            CHECK(request->wire != nullptr);
            if (request->wire)
            {
                std::vector<RadialMenuEntry> entries(2);
                entries[0].id = 1; entries[0].parent = 0; entries[0].radialType = 7; entries[0].flags = 1; entries[0].label = u"Examine";
                entries[1].id = 2; entries[1].parent = 0; entries[1].radialType = 20; entries[1].flags = 2; entries[1].label = u"Use";
                // the request packer builds the same payload bytes
                const std::unique_ptr<ObjControllerMessage> expected = makeObjectMenuRequestMessage(9500, 7001, entries, 5);
                const Archive::ByteStream a = request->wire->pack();
                const Archive::ByteStream b = expected->pack();
                CHECK_EQ(static_cast<int>(a.getSize()), static_cast<int>(b.getSize()));
                CHECK(a.getSize() == b.getSize() && std::memcmp(a.getBuffer(), b.getBuffer(), a.getSize()) == 0);
                const ObjectMenuData *const payload = request->wire->dataAs<ObjectMenuData>();
                CHECK(payload && payload->target == 7001 && payload->requestor == 9500 && payload->sequence == 5 && payload->entries.size() == 2);
            }
        }

        // ObjectMenuSelectMessage layout: 15 bytes (u16 count, u32 type, i64 object, u8 selection)
        {
            const ObjectMenuSelectMessage select(7001, 7);
            CHECK_EQ(static_cast<int>(select.pack().getSize()), 15);
        }

        // ---- the default action chain ----------------------------------------------------------------------------------------------------------------------------------------
        RecordingQueueHost queue;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&queue);
        ClientCommandQueue::install();
        registerCommand("examine");
        // the object is the player's look-at target; the "defaultAction" route without parameters finds it (with useLookAtTarget) and performs its default action
        // Examine, which radial_menu.iff row 7 maps to the client command "examine" with the target
        player->setLookAtTarget(CachedNetworkId(NetworkId(7001)));
        CHECK(HudTargeting::findObjectForAction(Unicode::String(), true) == NetworkId(7001));
        CHECK(HudTargeting::findObjectForAction(Unicode::String(), false) == NetworkId::cms_invalid);
        CHECK(HudTargeting::findObjectForAction(Unicode::narrowToWide("7001"), false) == NetworkId(7001));
        CHECK(HudTargeting::findObjectForAction(Unicode::narrowToWide("7001 more"), false) == NetworkId(7001));
        CHECK(HudTargeting::findObjectForAction(Unicode::narrowToWide("123456"), true) == NetworkId(7001));       // no such object: the look-at target
        CHECK(HudTargeting::findObjectForAction(Unicode::narrowToWide("123456"), false) == NetworkId::cms_invalid);
        SwgCuiHudAction action(nullptr, nullptr);
        queue.sent.clear();
        CuiRadialMenuManager::clear();
        CHECK(action.performAction("defaultAction", Unicode::String()));
        CHECK_EQ(static_cast<int>(queue.sent.size()), 1);
        if (!queue.sent.empty())
        {
            CHECK(queue.sent[0].hash == Crc::normalizeAndCalculate("examine"));
            CHECK(queue.sent[0].target == 7001);
        }
        // a named object that does not exist: the route answers true and does nothing
        queue.sent.clear();
        player->setLookAtTarget(CachedNetworkId());
        CHECK(action.performAction("defaultAction", Unicode::narrowToWide("55555")));
        CHECK(queue.sent.empty());
        // with a parameter the route does not need the look-at target
        CHECK(action.performAction("defaultAction", Unicode::narrowToWide("7001")));
        CHECK_EQ(static_cast<int>(queue.sent.size()), 1);
        // a server notified entry that is chosen: the ObjectMenuSelectMessage (the manager's target is the object of the last default action)
        {
            g_selects.clear();
            ScreenHostsInternal::setObjectMenuSelectObserver(&observeSelect);
            CuiRadialMenuManager::performMenuAction(Cui::MenuInfoTypes::ITEM_USE, -1, true, 3, true);
            ScreenHostsInternal::setObjectMenuSelectObserver(nullptr);
            CHECK_EQ(static_cast<int>(g_selects.size()), 1);
            if (!g_selects.empty())
                CHECK(g_selects[0].first == 7001 && g_selects[0].second == Cui::MenuInfoTypes::ITEM_USE);
            CHECK(queue.sent.size() == 1);              // type 20 has no client command in the scripted radial_menu.iff, the earlier default action is not repeated
        }
        // the player itself has no default action (returns at once)
        queue.sent.clear();
        CHECK(action.performAction("defaultAction", Unicode::narrowToWide("9500")));
        CHECK(queue.sent.empty());
        // "radialMenu" with no menu up and no object: true, nothing opens
        CHECK(action.performAction("radialMenu", Unicode::String()));
        CHECK(!CuiRadialMenuManager::isActive());

        // the look-at target flag refresh: nothing for a target that is not a ship
        player->setLookAtTarget(CachedNetworkId(NetworkId(7001)));
        PlayerControlExternals::hooks().refreshLookAtFlags(player);
        CHECK_EQ(player->getLookAtTargetFlags(), 0x70);

        ClientCommandQueue::setHost(nullptr);
        ClientCommandQueue::resetForTest();
        CuiRadialMenuManager::clear();
        CuiRadialMenuManager::resetForTests();
        ClientScreenHosts::removeAll();
        CHECK(!ScreenHostsInternal::isRadialMenuHostInstalled());
        CHECK(!SwgCuiHudServices::services().projectObjectBounds);
        Game::setScene(nullptr);
        provider.files.erase("datatables/player/radial_menu.iff");
        delete thing;
        delete player;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *text) { std::printf("REPORT %s\n", text); });
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();
    installLocalization();
    ClientObjectExternals::resetHooks();
    installIdHooks();
    CreatureBuildingInstall::installCreatureBuilding();
    Callback::install();
    struct CountingNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };
    ObjectExternals::hooks().containedByPropertyGetContainedBy = [](const ContainedByProperty *p) -> Object * { return NetworkIdManager::getObjectById(p->getContainedByNetworkId()); };
    CommandTable::clear();

    DataTableManager::install(false);
    MapProvider provider;
    IffSource::setProvider(&provider);
    ConfigFile config;
    config.loadString("[ClientGame]\nprofanityFiltered=1\n", "", "w11_04");

    testLabelTable();
    testProjection();
    testRadialWorld(provider, config);

    IffSource::setProvider(nullptr);
    std::printf("\n%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
