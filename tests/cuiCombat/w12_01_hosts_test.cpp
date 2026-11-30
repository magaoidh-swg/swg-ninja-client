// w12_01_hosts_test -- the combat manager inside the live user interface chain, with hand-derived expectations
// (no game data needed):
//   * ManagerStepBindings binds CuiCombatManager::install and remove into the CuiManagerManager step lists at their original places
//   * the default attack: SwgCuiHudAction "defaultAction" on an attackable creature performs Cui::MenuInfoTypes::COMBAT_ATTACK (3), whose radial_menu.iff command is "attack"
//     and the client command queue sends it with the creature as the target (the original command, through ClientCommandQueue::enqueueCommand)
//   * target acquisition feeds the default action: the nearest creature acquired by the "cycleTargetsOutwardAll" CuiAction becomes the look-at target, and the parameterless
//     "defaultAction" route attacks it
//   * "peace" through the combat HUD seam (CuiCombatManager::enqueuePeaceCommand) reaches the queue
#include "TestHarness.h"

#include "ResourceTestSupport.h"
#include "StubGraphicsApi.h"

#include "Callback.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientScreenHosts.h"
#include "Command.h"
#include "CommandTable.h"
#include "ContainedByProperty.h"
#include "CombatHudHost.h"
#include "ConfigClientUserInterface.h"
#include "ConfigFile.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CuiActionManager.h"
#include "CuiCombatActions.h"
#include "CuiCombatBindings.h"
#include "CuiCombatManager.h"
#include "CuiManagerManager.h"
#include "CuiRadialMenuManager.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "Game.h"
#include "IffSource.h"
#include "LocalMachineOptionManager.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "PlayerCreatureController.h"
#include "RadialMenuRanges.h"
#include "ScreenHostsInternal.h"
#include "Sphere.h"
#include "SwgCuiHudAction.h"
#include "Transform.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace ResTest;

namespace
{
    // ---- a data table image (FORM DTII/0001), as the client's .iff files hold them ------------------------------------------------------------------------------------------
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
            return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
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

    // radial_menu.iff as the client reads it (name, range, command, passes-target): type 3 (COMBAT_ATTACK) = "attack", type 4 (COMBAT_PEACE) = "peace", type 7 (EXAMINE) = "examine"
    std::string radialTable()
    {
        std::vector<iffw::Row> rows;
        for (int i = 0; i < 8; ++i)
        {
            iffw::Row r;
            r.push_back("row");
            r.push_back("10.0");
            r.push_back(i == 3 ? "attack" : (i == 4 ? "peace" : (i == 7 ? "examine" : "")));
            r.push_back(i == 4 ? "0" : "1");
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

    class TestCreature : public CreatureObject
    {
    public:
        explicit TestCreature(const SharedObjectTemplate *t) : CreatureObject(t) {}
        virtual bool isTargettable() const { return true; }
    };

    void testStepBindings()
    {
        std::printf("-- ManagerStepBindings: CuiCombatManager::install / remove sit in the CuiManagerManager lists\n");
        bool inInstall = false, inRemove = false;
        const std::vector<unsigned int> &install = CuiManagerManager::steps(CuiManagerManager::Install);
        const std::vector<unsigned int> &remove = CuiManagerManager::steps(CuiManagerManager::Remove);
        for (size_t i = 0; i < install.size(); ++i)
            inInstall = inInstall || install[i] == 0x8c74a0;
        for (size_t i = 0; i < remove.size(); ++i)
            inRemove = inRemove || remove[i] == 0x8c7c30;
        CHECK(inInstall && inRemove);
        // the install step comes after the action manager's (the first step): the actions need the manager
        CHECK(install.size() > 9 && install[0] == 0x8cc0c0 && install[8] == 0x8c74a0);
        ScreenHostsInternal::bindManagerSteps();
        CHECK(ScreenHostsInternal::isManagerStepBound(CuiManagerManager::Install, 0x8c74a0));
        CHECK(ScreenHostsInternal::isManagerStepBound(CuiManagerManager::Remove, 0x8c7c30));
        CHECK(!ScreenHostsInternal::isManagerStepBound(CuiManagerManager::Install, 0x8c7c30));
        CHECK_EQ(ScreenHostsInternal::getRejectedManagerStepCount(), 0);
    }

    struct SentCommand2
    {
        uint32_t hash;
        int64_t target;
    };

    void testDefaultAttack(MapProvider &provider, ConfigFile &config)
    {
        std::printf("-- the default attack: defaultAction on an attackable creature -> COMBAT_ATTACK -> radial_menu.iff \"attack\" -> the command queue; acquisition feeds it\n");
        provider.files["datatables/player/radial_menu.iff"] = radialTable();
        RadialMenuRanges::reset();
        ClientScreenHosts::installAll(&config);
        CHECK(ScreenHostsInternal::isRadialMenuHostInstalled());

        ClientCreatureObjectTemplate creatureTemplate("object/creature/test/shared_w12_01_hosts.iff");
        TestCreature *const player = new TestCreature(&creatureTemplate);
        player->setNetworkId(NetworkId(9500));
        player->setObjectName(Unicode::narrowToWide("Player"));
        PlayerCreatureController *const controller = new PlayerCreatureController(player);
        player->setController(controller);
        controller->setAuthoritative(true);
        TestCreature *const nearCreature = new TestCreature(&creatureTemplate);
        nearCreature->setNetworkId(NetworkId(9601));
        nearCreature->setObjectName(Unicode::narrowToWide("Near Creature"));
        nearCreature->setPosition_p(Vector(0.0f, 0.0f, 6.0f));
        nearCreature->setPvpStatus(1u, 0u);                                          // attackable (TangibleObject::isAttackable: pvp flag bit 0)
        TestCreature *const farCreature = new TestCreature(&creatureTemplate);
        farCreature->setNetworkId(NetworkId(9602));
        farCreature->setObjectName(Unicode::narrowToWide("Far Creature"));
        farCreature->setPosition_p(Vector(0.0f, 0.0f, 30.0f));
        farCreature->setPvpStatus(1u, 0u);
        TestCreature *const friendly = new TestCreature(&creatureTemplate);
        friendly->setNetworkId(NetworkId(9603));
        friendly->setObjectName(Unicode::narrowToWide("Friendly Creature"));
        friendly->setPosition_p(Vector(0.0f, 0.0f, 3.0f));
        NetworkScene scene("w12_01_hosts");
        scene.setPlayer(player);
        Game::setScene(&scene);
        player->setPlayerSpecificCallbacks();
        CreatureBuildingExternals::hooks().sendControllerMessage = [](const ControllerSendRequest &, bool) {};
        CreatureBuildingExternals::hooks().getSyncStamp = []() -> uint32_t { return 1000; };

        RecordingQueueHost queue;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&queue);
        ClientCommandQueue::install();
        registerCommand("attack");
        registerCommand("peace");
        registerCommand("examine");
        registerCommand("combattarget");

        CuiCombatBindings::install();
        SwgCuiHudAction action(nullptr, nullptr);

        // 1. the player's default action on the attackable creature by id
        queue.sent.clear();
        CHECK(action.performAction("defaultAction", Unicode::narrowToWide("9601")));
        CHECK_EQ(static_cast<int>(queue.sent.size()), 1);
        if (!queue.sent.empty())
        {
            CHECK(queue.sent[0].hash == Crc::normalizeAndCalculate("attack"));
            CHECK(queue.sent[0].target == 9601);
        }
        // a creature that is not attackable offers examine instead
        queue.sent.clear();
        CHECK(action.performAction("defaultAction", Unicode::narrowToWide("9603")));
        CHECK_EQ(static_cast<int>(queue.sent.size()), 1);
        if (!queue.sent.empty())
            CHECK(queue.sent[0].hash == Crc::normalizeAndCalculate("examine") && queue.sent[0].target == 9603);

        // 2. acquisition: the "cycleTargetsOutwardAll" action picks the nearest creature (the friendly one, 3 m) and the parameterless default action examines it; the attackable
        //    cycle ("cycleTargetOutward") picks the nearest attackable creature and the default action attacks it
        CuiActionManager::install();
        CuiCombatActions::install();
        CuiCombatActions::world().isSphereVisible = [](const Sphere &) { return true; };
        CuiCombatActions::world().findObjectsInRange = [&](const Vector &, float, std::vector<Object *> &out) { out.push_back(player); out.push_back(nearCreature); out.push_back(farCreature); out.push_back(friendly); };
        CHECK(CuiActionManager::performAction("cycleTargetsOutwardAll", Unicode::String()));
        CHECK(player->getLookAtTarget().getNetworkId() == NetworkId(9603));
        player->setLookAtTarget(CachedNetworkId());
        CHECK(CuiActionManager::performAction("cycleTargetOutward", Unicode::String()));
        CHECK(player->getLookAtTarget().getNetworkId() == NetworkId(9601));
        queue.sent.clear();
        CuiRadialMenuManager::clear();
        CHECK(action.performAction("defaultAction", Unicode::String()));
        CHECK_EQ(static_cast<int>(queue.sent.size()), 1);
        if (!queue.sent.empty())
            CHECK(queue.sent[0].hash == Crc::normalizeAndCalculate("attack") && queue.sent[0].target == 9601);
        // the next attackable creature: ahead of the look-at target
        CHECK(CuiActionManager::performAction("cycleTargetOutward", Unicode::String()));
        CHECK(player->getLookAtTarget().getNetworkId() == NetworkId(9602));

        // 3. peace: the HUD seam sends the command with no target
        queue.sent.clear();
        CombatHud::services().enqueuePeaceCommand();
        CHECK_EQ(static_cast<int>(queue.sent.size()), 1);
        if (!queue.sent.empty())
            CHECK(queue.sent[0].hash == Crc::normalizeAndCalculate("peace") && queue.sent[0].target == 0);

        CuiCombatActions::resetWorld();
        CuiCombatActions::remove();
        CuiActionManager::remove();
        CuiCombatActions::clearTargetHistory();
        ClientCommandQueue::setHost(nullptr);
        ClientCommandQueue::resetForTest();
        CuiRadialMenuManager::clear();
        CuiRadialMenuManager::resetForTests();
        ClientScreenHosts::removeAll();
        Game::setScene(nullptr);
        provider.files.erase("datatables/player/radial_menu.iff");
        delete friendly;
        delete farCreature;
        delete nearCreature;
        delete player;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    CellProperty::install();
    StubGraphicsApi::install();
    installLocalization();
    ClientObjectExternals::resetHooks();
    installIdHooks();
    ClientObjectExternals::hooks().getPlayer = []() -> Object * { return Game::getPlayer(); };
    CreatureBuildingInstall::installCreatureBuilding();
    CreatureController::install();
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
    LocalMachineOptionManager::install();
    ConfigClientUserInterface::installDefaults();
    ConfigFile config;
    config.loadString("[ClientGame]\nprofanityFiltered=1\n", "", "w12_01_hosts");

    testStepBindings();
    testDefaultAttack(provider, config);

    IffSource::setProvider(nullptr);
    std::printf("\nw12_01_hosts_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
