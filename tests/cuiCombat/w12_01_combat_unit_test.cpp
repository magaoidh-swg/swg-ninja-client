// w12_01_combat_unit_test -- behaviour tests of the combat commands of CuiCombatManager with hand-derived expectations
// (no game data needed):
//   * CuiCombatManager::install / remove: the twelve CuiActions (ids, one shared action, the action manager's scene -1), the damage over head options,
//     the three creature callbacks; the dispatcher (an unknown id is not handled)
//   * the target acquisition with the predicates and the choosers over a scripted object set
//     (creatures, a friendly one, a corpse, an untargetable one, an off screen one, a plain tangible object): which object becomes the look-at target and that the TargetUpdate
//     controller message (0x126) goes out for it
//   * the look-at history (rotation, dedupe, the ten entry rule), the group member arithmetic
//   * the callbacks: the incapacity message of the player sends "combatuntarget", the look-at target lost line, the look-at target
//     changed message pushes the history
//   * CuiCombatManager::setLookAtTargetOfPlayer sends "combattarget" through the command queue; the posture requests (stand / kneel / prone / sit) reach the queue; the collision
//     property flags of setVisualPosture (+0x7e) and alter (+0x80); the client function of "attack" (single player only)
#include "TestHarness.h"

#include "AbstractFile.h"
#include "CachedNetworkId.h"
#include "Callback.h"
#include "CellProperty.h"
#include "CollisionProperty.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientTangibleObjectTemplate.h"
#include "Command.h"
#include "ContainedByProperty.h"
#include "CommandCppFuncs.h"
#include "CommandTable.h"
#include "ConfigClientUserInterface.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CuiActionManager.h"
#include "CuiCombatActions.h"
#include "CuiCombatBindings.h"
#include "CuiCombatManager.h"
#include "CuiSystemMessageManager.h"
#include "Fatal.h"
#include "Game.h"
#include "IffSource.h"
#include "LocalMachineOptionManager.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "PlayerCreatureController.h"
#include "StubGraphicsApi.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "SimpleExtent.h"
#include "Transform.h"
#include "UnicodeUtils.h"

#include <cmath>
#include <cstdio>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace
{
    bool isNear(float a, float b) { return std::fabs(a - b) < 1e-3f; }

    // ---- the recording hosts ------------------------------------------------------------------------------------------------------------------------------------------
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return nullptr; }
    };

    class EmptyProvider : public IffProvider
    {
    public:
        virtual bool exists(const std::string &) const { return false; }
        virtual bool read(const std::string &, std::vector<uint8_t> &) const { return false; }
    };

    struct SentCommand
    {
        uint32_t hash;
        int64_t target;
    };

    class RecordingQueueHost : public ClientCommandQueue::Host
    {
    public:
        RecordingQueueHost() : singlePlayer(false) {}
        std::vector<SentCommand> sent;
        bool singlePlayer;

        virtual bool hasPlayer() const { return true; }
        virtual bool hasPlayerCreature() const { return true; }
        virtual NetworkId getPlayerNetworkId() const { return NetworkId(9500); }
        virtual NetworkId getPlayerIntendedTarget() const { return NetworkId(); }
        virtual NetworkId findObjectByName(const Unicode::String &) const { return NetworkId(); }
        virtual bool isTestIoWinMode() const { return singlePlayer; }
        virtual void sendCommandToServer(uint32_t, uint32_t hash, const NetworkId &target, const Unicode::String &)
        {
            SentCommand c = { hash, target.getValue() };
            sent.push_back(c);
        }
        virtual void sendRemoveToServer(uint32_t) {}
        virtual void sendSystemMessage(const Unicode::String &) {}
        virtual Unicode::String localizeProse(const StringId &, const Unicode::String &, const Unicode::String &, const Unicode::String &) { return Unicode::String(); }
        virtual Unicode::String localizeProseTargetStringId(const StringId &, const StringId &) { return Unicode::String(); }
        virtual Unicode::String localize(const StringId &id) { return id.localize(); }
        virtual bool tryLocalize(const StringId &, Unicode::String &) { return false; }
        virtual Unicode::String getLocomotionText(int) { return Unicode::String(); }
        virtual Unicode::String getStateText(int) { return Unicode::String(); }

        int count(const char *command, int64_t target = -1) const
        {
            const uint32_t hash = Crc::normalizeAndCalculate(command);
            int n = 0;
            for (size_t i = 0; i < sent.size(); ++i)
                if (sent[i].hash == hash && (target < 0 || sent[i].target == target))
                    ++n;
            return n;
        }
    };

    // the controller messages the player's controller concludes
    int g_targetUpdates = 0;
    uint32_t g_clock = 1000;
    void captureController(const ControllerSendRequest &request, bool)
    {
        if (request.message == 0x126)       // TargetUpdate
            ++g_targetUpdates;
    }
    uint32_t clockNow() { return g_clock; }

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

    void registerCommands()
    {
        registerCommand("combattarget");
        registerCommand("combatuntarget");
        registerCommand("kneel");
        registerCommand("prone");
        registerCommand("stand");
        registerCommand("sit");
    }

    // a creature the test can make untargetable (TangibleObject::isTargettable reads the object template's `targetable` parameter, which a test template does not carry)
    class TestCreature : public CreatureObject
    {
    public:
        explicit TestCreature(const SharedObjectTemplate *t) : CreatureObject(t), targetable(true) {}
        bool targetable;
        virtual bool isTargettable() const { return targetable; }
    };

    class TestTangible : public TangibleObject
    {
    public:
        explicit TestTangible(const SharedObjectTemplate *t) : TangibleObject(t) {}
        virtual bool isTargettable() const { return true; }
    };

    // a Transceiver the test can emit with (the creature's tags are global receivers by type)
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::IncapacityChanged> IncapacityEmitter;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::LookAtTargetLost> LostEmitter;

    // listens to the system messages the look-at target lost callback sends
    struct SystemMessageListener : public MessageDispatch::Transceiver<const CuiSystemMessageManagerData &, CuiSystemMessageManager::Messages::Received>
    {
        SystemMessageListener() : count(0) { listenForAny(); }
        virtual void receiveMessage(const CuiSystemMessageManagerData &) { ++count; }
        int count;
    };

    // ---- the world --------------------------------------------------------------------------------------------------------------------------------------------------------
    struct World
    {
        World()
            : creatureTemplate("object/creature/test/shared_w12_01.iff"), tangibleTemplate("object/tangible/test/shared_w12_01.iff"), scene("w12_01"), player(nullptr)
        {
            player = new TestCreature(&creatureTemplate);
            player->setNetworkId(NetworkId(9500));
            player->setObjectName(Unicode::narrowToWide("Player"));
            controller = new PlayerCreatureController(player);
            player->setController(controller);
            controller->setAuthoritative(true);
            scene.setPlayer(player);
            Game::setScene(&scene);                    // reloads the command tables: the commands the test needs are registered afterwards
            registerCommands();
            player->setPlayerSpecificCallbacks();      // the first alter of the local player turns the look-at target callback on
            objects.push_back(player);
        }
        ~World()
        {
            Game::setScene(nullptr);
            for (size_t i = 0; i < objects.size(); ++i)
                delete objects[i];
        }

        TestCreature *creature(int64_t id, float x, float z, bool attackable, const char *name)
        {
            TestCreature *const c = new TestCreature(&creatureTemplate);
            c->setNetworkId(NetworkId(id));
            c->setObjectName(Unicode::narrowToWide(name));
            c->setPosition_p(Vector(x, 0.0f, z));
            c->setPvpStatus(attackable ? 1u : 0u, 0u);
            objects.push_back(c);
            return c;
        }
        TestTangible *tangible(int64_t id, float x, float z, bool attackable)
        {
            TestTangible *const t = new TestTangible(&tangibleTemplate);
            t->setNetworkId(NetworkId(id));
            t->setPosition_p(Vector(x, 0.0f, z));
            t->setPvpStatus(attackable ? 1u : 0u, 0u);
            objects.push_back(t);
            return t;
        }
        void flush()
        {
            g_clock += 50;
            controller->alter(0.05f);
            controller->conclude();
        }

        ClientCreatureObjectTemplate creatureTemplate;
        ClientTangibleObjectTemplate tangibleTemplate;
        NetworkScene scene;
        TestCreature *player;
        PlayerCreatureController *controller;
        std::vector<Object *> objects;
    };

    NetworkId lookAtOf(World &w) { return w.player->getLookAtTarget().getNetworkId(); }

    // ---- 1. the action ids ------------------------------------------------------------------------------------------------------------------------------------------------
    void testIds()
    {
        std::printf("-- the twelve action ids (the strings of the initialisers, the order of CuiCombatManager::install)\n");
        static const char *const expected[CuiCombatActions::NumberOfActions] = {
            "cycleTargetInward", "cycleTargetOutward", "cycleTargetNext", "cycleTargetPrev", "cycleTargetGroupNext", "cycleTargetGroupPrev", "cycleComponentTargetForward",
            "cycleComponentTargetBackward", "cycleTargetsOutwardFriendly", "cycleTargetsInwardFriendly", "cycleTargetsOutwardAll", "cycleTargetsInwardAll"
        };
        for (int i = 0; i < CuiCombatActions::NumberOfActions; ++i)
            CHECK(std::string(CuiCombatActions::getActionId(i)) == expected[i]);
        CHECK(CuiCombatActions::getActionId(12) == nullptr && CuiCombatActions::getActionId(-1) == nullptr);
    }

    // ---- 2. install / remove ---------------------------------------------------------------------------------------------------------------------------------------------
    void testInstallRemove()
    {
        std::printf("-- CuiCombatManager::install / remove: the actions, the options, the dispatcher\n");
        CHECK(!CuiCombatActions::isInstalled());
        CHECK(!CuiActionManager::hasAction("cycleTargetNext"));
        CuiCombatActions::install();
        CHECK(CuiCombatActions::isInstalled());
        CHECK_EQ(CuiActionManager::getActionCount(-1), CuiCombatActions::NumberOfActions);       // registered while no scene type was selected: every scene
        for (int i = 0; i < CuiCombatActions::NumberOfActions; ++i)
            CHECK(CuiActionManager::hasAction(CuiCombatActions::getActionId(i)));
        CHECK(!CuiActionManager::hasAction("cycleTargetNowhere"));
        // the options: the configured values (ConfigClientUserInterface defaults: both true, size 1.5), registered as local machine options
        CHECK(CuiCombatManager::getShowDamageOverHeadOthers() && CuiCombatManager::getShowDamageOverHeadSelf());
        CHECK(isNear(CuiCombatManager::getDamageOverHeadSizeModifier(), 1.5f));
        CHECK(CuiCombatActions::getCombatQueueSequenceId() == 0);
        CHECK(!CuiCombatActions::getLastTargetedIdInQueue().getNetworkId().isValid());

        // the dispatcher: one of the twelve, or nothing
        CHECK(!CuiCombatActions::dispatch("cycleTargetNowhere"));
        CHECK(!CuiCombatActions::dispatch(""));
        CHECK(CuiActionManager::performAction("cycleTargetNext", Unicode::String()));            // no player: nothing happens, but the action handled the id
        CHECK(!CuiActionManager::performAction("cycleTargetNowhere", Unicode::String()));

        // the setters
        CuiCombatManager::setShowDamageOverHeadOthers(false);
        CuiCombatManager::setShowDamageOverHeadSelf(false);
        CuiCombatManager::setDamageOverHeadSizeModifier(2.5f);
        CHECK(!CuiCombatManager::getShowDamageOverHeadOthers() && !CuiCombatManager::getShowDamageOverHeadSelf() && isNear(CuiCombatManager::getDamageOverHeadSizeModifier(), 2.5f));

        CuiCombatActions::remove();
        CHECK(!CuiCombatActions::isInstalled());
        CHECK_EQ(CuiActionManager::getActionCount(-1), 0);
        CHECK(!CuiCombatActions::dispatch("cycleTargetNowhere"));
        // a second install works the same
        CuiCombatActions::install();
        CHECK_EQ(CuiActionManager::getActionCount(-1), CuiCombatActions::NumberOfActions);
        CuiCombatActions::remove();
    }

    // ---- 3. the group member arithmetic ----------------------------------------------------------------------------------------------------------------------------------
    void testGroupArithmetic()
    {
        std::printf("-- cycleGroupTarget: the index arithmetic (the leader at index 0 is never chosen, the own slot is skipped, a member without an object is skipped)\n");
        std::vector<NetworkId> m;
        for (int i = 0; i < 5; ++i)
            m.push_back(NetworkId(100 + i));       // index 0 .. 4
        const std::function<bool(const NetworkId &)> all = [](const NetworkId &) { return true; };
        const NetworkId self(103);
        // the look-at target is member 1: +1 -> 2, -1 -> 0 (the leader: -1, nothing)
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, NetworkId(101), self, 1, all), 2);
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, NetworkId(101), self, -1, all), -1);
        // member 2 +1 -> 3 is the player itself: skipped to 4
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, NetworkId(102), self, 1, all), 4);
        // member 4 +1 wraps to 0 (the leader: not chosen)
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, NetworkId(104), self, 1, all), -1);
        // no look-at target in the group: the search starts at 0 for both directions
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, NetworkId(555), self, 1, all), -1);   // index 0 is the leader
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, NetworkId(555), self, -1, all), -1);
        // the member 3 (self) is the look-at target: +1 -> 4; -1 -> 2
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, self, self, 1, all), 4);
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, self, self, -1, all), 2);
        // member 2's object is missing: from 1, +1 -> 2 (missing) -> 3 is self -> ... the search skips to 4
        const std::function<bool(const NetworkId &)> no2 = [](const NetworkId &id) { return id != NetworkId(102); };
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, NetworkId(101), self, 1, no2), 4);
        // nobody exists: the search comes back to its start and gives up
        const std::function<bool(const NetworkId &)> none = [](const NetworkId &) { return false; };
        CHECK_EQ(CuiCombatActions::chooseGroupMember(m, NetworkId(101), self, 1, none), -1);
        // an empty group
        CHECK_EQ(CuiCombatActions::chooseGroupMember(std::vector<NetworkId>(), NetworkId(101), self, 1, all), -1);
    }

    // ---- 4. the target acquisition ---------------------------------------------------------------------------------------------------------------------------------------
    void testAcquisition(RecordingQueueHost &queue)
    {
        std::printf("-- acquireNearestTarget over a scripted object set: predicates, choosers\n");
        World w;
        // the player at the origin; creatures along +z
        w.player->setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        TestCreature *const a = w.creature(9601, 0.0f, 5.0f, true, "A");           // distance^2 25
        TestCreature *const b = w.creature(9602, 0.0f, 10.0f, true, "B");          // 100
        TestCreature *const c = w.creature(9603, 0.0f, 20.0f, true, "C");          // 400
        TestCreature *const d = w.creature(9604, 3.0f, 7.0f, false, "D friendly");  // 58, not attackable
        TestCreature *const e = w.creature(9605, 0.0f, 3.0f, true, "E corpse");    // 9, dead
        TestCreature *const f = w.creature(9606, 0.0f, 2.0f, true, "F off screen");   // 4, outside the frustum
        TestCreature *const g = w.creature(9607, 0.0f, 1.0f, true, "G untargetable");  // 1
        TestTangible *const h = w.tangible(9608, 0.0f, 15.0f, true);              // 225, a tangible object that is not a creature
        (void)a; (void)b; (void)c; (void)d; (void)h;
        e->setVisualPosture(CreatureObject::P_dead);
        g->targetable = false;
        const float offScreenZ = 2.0f;

        CuiCombatActions::World &world = CuiCombatActions::world();
        world.findObjectsInRange = [&w](const Vector &, float, std::vector<Object *> &out) { out = w.objects; };
        world.isSphereVisible = [offScreenZ](const Sphere &s) { return !isNear(s.getCenter().z, offScreenZ); };
        world.getTargetingRange = []() { return 160.0f; };
        world.isSpaceInterface = []() { return false; };
        (void)f;

        // the predicates alone
        CHECK(CuiCombatActions::isTargetCreature(w.player, a));
        CHECK(CuiCombatActions::isTargetCreature(w.player, d));
        CHECK(!CuiCombatActions::isTargetCreature(w.player, e));          // dead
        CHECK(!CuiCombatActions::isTargetCreature(w.player, f));          // not in the frustum
        CHECK(!CuiCombatActions::isTargetCreature(w.player, g));          // not targettable (slot 33)
        CHECK(!CuiCombatActions::isTargetCreature(w.player, w.player));   // the player
        CHECK(!CuiCombatActions::isTargetCreature(w.player, h));          // visible and attackable, but not a creature
        CHECK(!CuiCombatActions::isTargetCreature(w.player, nullptr));
        CHECK(CuiCombatActions::isTargetAttackable(w.player, a));
        CHECK(!CuiCombatActions::isTargetAttackable(w.player, d));
        CHECK(CuiCombatActions::isTargetAttackable(w.player, h));         // the attackable test does not need a creature
        CHECK(!CuiCombatActions::isTargetAttackable(w.player, e));
        CHECK(!CuiCombatActions::isTargetFriendlyCreature(w.player, a));
        CHECK(CuiCombatActions::isTargetFriendlyCreature(w.player, d));
        CHECK(!CuiCombatActions::isTargetFriendlyCreature(w.player, h));
        CHECK(CuiCombatActions::isTangibleFlagged(a) && !CuiCombatActions::isTangibleFlagged(d) && !CuiCombatActions::isTangibleFlagged(nullptr));

        // the whole chain through the action manager: the nearest creature first (no look-at target: nearest)
        CuiCombatActions::install();
        w.flush();
        g_targetUpdates = 0;
        CHECK(lookAtOf(w) == NetworkId::cms_invalid);
        CHECK(CuiActionManager::performAction("cycleTargetsOutwardAll", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9601));                            // A: 25 is the nearest creature (D 58, B 100)
        w.flush();
        CHECK_EQ(g_targetUpdates, 1);                                     // the TargetUpdate message of the new look-at target
        // from A: the reference is A; ahead (farther from the player than A is): B (25 from A), C, D (13 from A): D is the nearest ahead
        CHECK(CuiActionManager::performAction("cycleTargetsOutwardAll", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9604));
        // inward from D (reference D, player to D = 58): behind = nearer to the player than D: A (25): distance to D 13 ... the only one behind
        CHECK(CuiActionManager::performAction("cycleTargetsInwardAll", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9601));
        // from A inward again: nothing is behind A (only A itself was nearer: excluded), the choice is the farthest creature: C
        CHECK(CuiActionManager::performAction("cycleTargetsInwardAll", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9603));

        // attackable objects only (cycleTargetOutward): the plain tangible object is a candidate, the friendly creature is not.  From C (reference C,
        // 400): nothing is farther; A, B, H are all "behind" or equal; the player to C is 400 and every candidate is nearer, so the choice for outward = nearestAhead (none) =
        // the nearest object: A
        CHECK(CuiActionManager::performAction("cycleTargetOutward", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9601));
        // from A outward: ahead of A (>= 25 from the player): B (25 from A), H (100 from A), C: B
        CHECK(CuiActionManager::performAction("cycleTargetOutward", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9602));
        // inward from B (player to B 100): behind = nearer than B: A (25 from B); H (225) and C (400) are ahead: A
        CHECK(CuiActionManager::performAction("cycleTargetInward", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9601));

        // friendly creatures: only D
        CHECK(CuiActionManager::performAction("cycleTargetsOutwardFriendly", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9604));
        // from D, D is excluded: no candidate at all, the finder is empty and the look-at target stays
        CHECK(CuiActionManager::performAction("cycleTargetsInwardFriendly", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9604));

        // the player's root parent and an empty object list: nothing changes
        world.findObjectsInRange = [](const Vector &, float, std::vector<Object *> &) {};
        CHECK(CuiActionManager::performAction("cycleTargetsOutwardAll", Unicode::String()));
        CHECK(lookAtOf(w) == NetworkId(9604));

        // the space interface skips the frustum test
        world.findObjectsInRange = [&w](const Vector &, float, std::vector<Object *> &out) { out = w.objects; };
        world.isSpaceInterface = []() { return true; };
        w.player->setLookAtTarget(CachedNetworkId());
        CHECK(CuiCombatActions::isTargetCreature(w.player, f));           // F is off screen but the space interface does not test the frustum
        world.isSpaceInterface = []() { return false; };
        // without a frustum binding nothing is visible
        world.isSphereVisible = nullptr;
        CHECK(!CuiCombatActions::isTargetCreature(w.player, a));
        CuiCombatActions::resetWorld();
        CuiCombatActions::remove();
        queue.sent.clear();
    }

    // ---- 5. the look-at history -------------------------------------------------------------------------------------------------------------------------------------------
    void testHistory()
    {
        std::printf("-- the look-at history\n");
        World w;
        TestCreature *const a = w.creature(9701, 0.0f, 5.0f, true, "A");
        TestCreature *const b = w.creature(9702, 0.0f, 6.0f, true, "B");
        TestCreature *const c = w.creature(9703, 0.0f, 7.0f, true, "C");
        (void)a; (void)b; (void)c;
        CuiCombatActions::install();
        CuiCombatActions::clearTargetHistory();

        // the look-at target changed message of the player pushes the target
        w.player->setLookAtTarget(CachedNetworkId(NetworkId(9701)));
        w.player->setLookAtTarget(CachedNetworkId(NetworkId(9702)));
        w.player->setLookAtTarget(CachedNetworkId(NetworkId(9703)));
        std::vector<NetworkId> h = CuiCombatActions::getTargetHistory();
        CHECK_EQ(static_cast<int>(h.size()), 3);
        CHECK(h.size() == 3 && h[0] == NetworkId(9701) && h[1] == NetworkId(9702) && h[2] == NetworkId(9703));
        // pushing the same target again moves it to the back (std::remove + push_back)
        w.player->setLookAtTarget(CachedNetworkId(NetworkId(9701)));
        h = CuiCombatActions::getTargetHistory();
        CHECK(h.size() == 3 && h[0] == NetworkId(9702) && h[1] == NetworkId(9703) && h[2] == NetworkId(9701));

        // "previous": the last entry goes to the front and the NEW last entry becomes the look-at target; the change moves it to the back again
        CuiCombatActions::cycleTargetsPrevious();
        CHECK(lookAtOf(w) == NetworkId(9703));
        h = CuiCombatActions::getTargetHistory();
        CHECK(h.size() == 3 && h[0] == NetworkId(9701) && h[1] == NetworkId(9702) && h[2] == NetworkId(9703));
        // "next": the front entry becomes the look-at target (and then moves to the back)
        CuiCombatActions::cycleTargetsNext();
        CHECK(lookAtOf(w) == NetworkId(9701));
        h = CuiCombatActions::getTargetHistory();
        CHECK(h.size() == 3 && h[0] == NetworkId(9702) && h[1] == NetworkId(9703) && h[2] == NetworkId(9701));
        // the action ids
        CHECK(CuiCombatActions::dispatch("cycleTargetNext"));
        CHECK(lookAtOf(w) == NetworkId(9702));
        CHECK(CuiCombatActions::dispatch("cycleTargetPrev"));
        CHECK(lookAtOf(w) != NetworkId(9702));

        // an entry without an object is dropped by "next" (the front), the walk goes on with the following one
        CuiCombatActions::setTargetHistory({ NetworkId(555555), NetworkId(9703), NetworkId(9701) });
        CuiCombatActions::cycleTargetsNext();
        CHECK(lookAtOf(w) == NetworkId(9703));
        // fewer than two entries: nothing moves
        CuiCombatActions::setTargetHistory({ NetworkId(9701) });
        w.player->setLookAtTarget(CachedNetworkId(NetworkId(9702)));      // pushes 9702: the list is [9701, 9702]
        CuiCombatActions::setTargetHistory({ NetworkId(9701) });
        const NetworkId before = lookAtOf(w);
        CuiCombatActions::cycleTargetsPrevious();
        CuiCombatActions::cycleTargetsNext();
        CHECK(lookAtOf(w) == before);
        CHECK_EQ(static_cast<int>(CuiCombatActions::getTargetHistory().size()), 1);

        std::vector<NetworkId> ten;
        for (int i = 0; i < 10; ++i)
            ten.push_back(NetworkId(800000 + i));
        CuiCombatActions::setTargetHistory(ten);
        CuiCombatActions::pushTargetHistory();                            // the look-at target 9702 exists: eleven entries, ten erased
        h = CuiCombatActions::getTargetHistory();
        CHECK(h.size() == 1 && h[0] == NetworkId(9702));
        // with nine entries and a target: ten entries stay
        std::vector<NetworkId> nine(ten.begin(), ten.begin() + 9);
        CuiCombatActions::setTargetHistory(nine);
        CuiCombatActions::pushTargetHistory();
        CHECK_EQ(static_cast<int>(CuiCombatActions::getTargetHistory().size()), 10);
        // no look-at target object: nothing is pushed
        w.player->setLookAtTarget(CachedNetworkId());
        CuiCombatActions::setTargetHistory(nine);
        CuiCombatActions::pushTargetHistory();
        CHECK_EQ(static_cast<int>(CuiCombatActions::getTargetHistory().size()), 9);

        // other creatures' look-at changes are not the player's: no push
        CuiCombatActions::clearTargetHistory();
        a->setLookAtTarget(CachedNetworkId(NetworkId(9702)));
        CHECK(CuiCombatActions::getTargetHistory().empty());

        // after remove the callbacks are gone
        CuiCombatActions::remove();
        w.player->setLookAtTarget(CachedNetworkId(NetworkId(9703)));
        CHECK(CuiCombatActions::getTargetHistory().empty());
        CuiCombatActions::clearTargetHistory();
    }

    // ---- 6. the callbacks and the commands --------------------------------------------------------------------------------------------------------------------------
    void testCallbacksAndCommands(RecordingQueueHost &queue)
    {
        std::printf("-- the callbacks and CuiCombatManager::setLookAtTargetOfPlayer -> CreatureObject::setIntendedTarget -> the command queue\n");
        World w;
        TestCreature *const a = w.creature(9801, 0.0f, 5.0f, true, "A");
        (void)a;
        CuiCombatActions::install();
        CuiSystemMessageManager::install();
        queue.sent.clear();

        // setLookAtTargetOfPlayer: a tangible object target becomes the look-at target and "combattarget" is enqueued with its id
        CuiCombatManager::setLookAtTargetOfPlayer(NetworkId(9801));
        CHECK(lookAtOf(w) == NetworkId(9801));
        CHECK_EQ(queue.count("combattarget", 9801), 1);
        // an id of nobody: no look-at change, "combatuntarget"
        CuiCombatManager::setLookAtTargetOfPlayer(NetworkId(424242));
        CHECK(lookAtOf(w) == NetworkId(9801));
        CHECK_EQ(queue.count("combatuntarget"), 1);

        // the incapacity message of the player: setLookAtTargetOfPlayer(invalid) -> "combatuntarget"; the look-at target stays (an invalid id is no tangible object)
        queue.sent.clear();
        IncapacityEmitter incapacity;
        incapacity.emitMessage(*w.player);
        CHECK_EQ(queue.count("combatuntarget"), 1);
        // the same message of another creature is none of the player's business
        queue.sent.clear();
        incapacity.emitMessage(*a);
        CHECK(queue.sent.empty());

        // the look-at target lost message: a line only while the player is in combat or has a defender
        SystemMessageListener listener;
        LostEmitter lost;
        lost.emitMessage(*w.player);
        CHECK_EQ(listener.count, 0);                                      // not in combat, no defender
        w.player->setState(CreatureObject::S_combat, true);
        lost.emitMessage(*w.player);
        CHECK_EQ(listener.count, 1);                                      // the "lookat_target_lost" system message
        lost.emitMessage(*a);
        CHECK_EQ(listener.count, 1);                                      // not the player
        w.player->setState(CreatureObject::S_combat, false);

        // the client function of "attack": only in a single player game
        CuiCombatBindings::installCommandFunctions();
        const ClientCommandQueue::CommandCppFunc attack = CommandCppFuncs::getHandler(0x004891f0);
        CHECK(attack != nullptr);
        w.player->setLookAtTarget(CachedNetworkId());
        queue.sent.clear();
        if (attack)
        {
            Command command;
            attack(command, NetworkId(9500), NetworkId(9801), Unicode::String());
            CHECK(lookAtOf(w) == NetworkId::cms_invalid);                 // a game on a server: nothing
        }
        CHECK(CuiCombatActions::singlePlayerAttack(NetworkId(9801)));     // the function itself: the look-at target (and the intended target command)
        CHECK(lookAtOf(w) == NetworkId(9801));
        CHECK_EQ(queue.count("combattarget", 9801), 1);

        CuiSystemMessageManager::remove();
        CuiCombatActions::remove();
        queue.sent.clear();
    }

    // ---- 7. posture and the collision flags --------------------------------------------------------------------------------------------------------------------------
    void testPostureAndCollision(RecordingQueueHost &queue)
    {
        std::printf("-- posture requests reach the command queue; the collision property bytes +0x7e (setVisualPosture) and +0x80 (alter)\n");
        World w;
        // the property of a creature: the base class (the client subclass only changes the allocation); no template data: the test template carries no collision parameters
        CollisionProperty *const collision = new CollisionProperty(*w.player, nullptr);
        w.player->addProperty(*collision);
        CHECK(w.player->getCollisionProperty() == collision);
        CHECK(collision->isCollidable() && !collision->isInCombat());

        // +0x7e: not collidable while dead (14) or incapacitated (13)
        w.player->setVisualPosture(CreatureObject::P_dead);
        CHECK(!collision->isCollidable());
        w.player->setVisualPosture(CreatureObject::P_upright);
        // leaving the dead posture is held back by the post incapacitation lockout when it is configured; the default configuration allows it
        CHECK(w.player->getVisualPosture() == CreatureObject::P_upright);
        CHECK(collision->isCollidable());
        w.player->setVisualPosture(CreatureObject::P_incapacitated);
        CHECK(!collision->isCollidable());
        w.player->setVisualPosture(CreatureObject::P_upright);
        CHECK(collision->isCollidable());
        w.player->setVisualPosture(CreatureObject::P_prone);
        CHECK(collision->isCollidable());

        // +0x80 follows hasState(combat) at every alter
        w.player->setState(CreatureObject::S_combat, true);
        w.player->alter(0.01f);
        CHECK(collision->isInCombat());
        w.player->setState(CreatureObject::S_combat, false);
        w.player->alter(0.01f);
        CHECK(!collision->isInCombat());

        // the log lines are gone
        CHECK(!ObjectExternals::wasUnimplementedLogged("CreatureObject::setVisualPosture: collision property flag (+0x7e = posture is not dead / incapacitated)"));
        CHECK(!ObjectExternals::wasUnimplementedLogged("CreatureObject::alter: collision property combat flag (+0x80 = hasState(combat))"));

        // the posture keys: the server posture request of the player goes through the controller as a command (stand 0, kneel 1, prone 2, sit 8)
        w.player->setVisualPosture(CreatureObject::P_upright);
        queue.sent.clear();
        w.player->setServerPosture(CreatureObject::P_crouched);
        CHECK_EQ(queue.count("kneel"), 1);
        w.player->setServerPosture(CreatureObject::P_prone);
        CHECK_EQ(queue.count("prone"), 1);
        w.player->setServerPosture(CreatureObject::P_upright);
        CHECK_EQ(queue.count("stand"), 1);
        w.player->setServerPosture(CreatureObject::P_sitting);
        CHECK_EQ(queue.count("sit"), 1);
        queue.sent.clear();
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
    SimpleExtent::install();
    Object::install(false);
    CellProperty::install();
    StubGraphicsApi::install();
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    ClientObjectExternals::resetHooks();
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
    ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
    ClientObjectExternals::hooks().getPlayer = []() -> Object * { return Game::getPlayer(); };
    ClientObjectExternals::hooks().enqueueCommand = [](uint32_t crc, const NetworkId &target, const Unicode::String &params) { ClientCommandQueue::enqueueCommand(crc, target, params); };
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
    CreatureBuildingExternals::hooks().sendControllerMessage = &captureController;
    CreatureBuildingExternals::hooks().getSyncStamp = &clockNow;

    EmptyProvider provider;
    IffSource::setProvider(&provider);
    LocalMachineOptionManager::install();
    ConfigClientUserInterface::installDefaults();
    CuiActionManager::install();

    CommandTable::clear();
    registerCommands();
    RecordingQueueHost queue;
    ClientCommandQueue::resetForTest();
    ClientCommandQueue::setHost(&queue);
    ClientCommandQueue::install();

    // the production services (the command queue, the creature access) under test
    CuiCombatManager::resetServices();
    CuiCombatBindings::installManagerServices();

    // a fatal (FoundationDebug throws) in one section is a failure of that section, not the end of the run
    const auto run = [](const char *name, const std::function<void()> &section)
    {
        try
        {
            section();
        }
        catch (const std::exception &e)
        {
            ++TestHarness::checks();
            ++TestHarness::failures();
            std::printf("FAIL %s threw: %s\n", name, e.what());
        }
        catch (...)
        {
            ++TestHarness::checks();
            ++TestHarness::failures();
            std::printf("FAIL %s threw something\n", name);
        }
    };
    run("ids", [] { testIds(); });
    run("install", [] { testInstallRemove(); });
    run("group", [] { testGroupArithmetic(); });
    run("acquisition", [&queue] { testAcquisition(queue); });
    run("history", [] { testHistory(); });
    run("callbacks", [&queue] { testCallbacksAndCommands(queue); });
    run("posture", [&queue] { testPostureAndCollision(queue); });

    ClientCommandQueue::setHost(nullptr);
    ClientCommandQueue::resetForTest();
    CuiActionManager::remove();
    IffSource::setProvider(nullptr);
    std::printf("\nw12_01_combat_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
