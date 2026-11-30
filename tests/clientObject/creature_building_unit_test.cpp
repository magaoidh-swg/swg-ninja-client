// creature_building_unit_test.cpp -- behaviour tests of the creature / building / cell / player object classes and the client / remote creature controllers that
// need no client assets.  Expectations follow the behaviour of the original, never the code under test itself.
#include "TestHarness.h"

#include "BuildingObject.h"
#include "CellObject.h"
#include "ClientBuildingObjectTemplate.h"
#include "ClientCellObjectTemplate.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientPlayerObjectTemplate.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "IffSource.h"
#include "MessageQueueDataTransform.h"
#include "PlayerObject.h"
#include "RemoteCreatureController.h"
#include "CreatureController.h"
#include "CellProperty.h"
#include "ClientController.h"
#include "NetworkController.h"
#include "SlotIdManager.h"
#include "Transform.h"
#include "PerThreadData.h"
#include "MemoryBlockManager.h"
#include "Fatal.h"

#include <cmath>
#include <map>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    // ---- an in-memory IFF provider with the slot definitions the creature install looks up ("hold_r", "hp_hold_l", "rider")
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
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
    MemoryProvider s_provider;

    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);   // holds anything, player modifiable, appearance related
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);   // combat bone
        data += static_cast<char>(0); data += static_cast<char>(0);   // observe / expose with parent
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();   // world cell owner, network id manager, contained-by lookups
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    }

    template <class T> T *makeTemplate(const char *name) { return new T(name); }

    Unicode::String wide(const char *s)
    {
        Unicode::String r;
        while (*s)
            r.push_back(static_cast<Unicode::unicode_char_t>(*s++));
        return r;
    }

    // packages as the server sends them (wire order = the order of the add*Variable calls of the constructors)
    // TangibleObject shared package 3 (11 variables, see client_object_unit_test makeTano3)
    void putTano3(Archive::ByteStream &s)
    {
        Archive::put(s, static_cast<uint16_t>(18));   // 11 (tangible / client object) + 7 (creature)
        Archive::put(s, 1.0f);                          // complexity
        Archive::put(s, std::string("obj_n"));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, std::string("creature"));
        Archive::put(s, wide("Test Creature"));
        Archive::put(s, static_cast<int32_t>(1));
        Archive::put(s, std::string(""));
        Archive::put(s, static_cast<uint32_t>(0));      // component set
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));      // options
        Archive::put(s, static_cast<int32_t>(0));       // count
        Archive::put(s, static_cast<int32_t>(0));       // damage
        Archive::put(s, static_cast<int32_t>(100));     // max hit points
        Archive::put(s, static_cast<uint8_t>(1));       // visible
    }

    // CreatureObject shared package 3 tail (add order): server posture, rank, master id, scale factor, shock wounds, states, attribute wounds
    void putCreo3Tail(Archive::ByteStream &s, uint8_t posture, uint8_t rank, int64_t master, float scale, int shock, uint64_t states, const std::vector<int> &wounds)
    {
        Archive::put(s, posture);
        Archive::put(s, rank);
        put(s, NetworkId(master));
        Archive::put(s, scale);
        Archive::put(s, static_cast<int32_t>(shock));
        Archive::put(s, states);
        Archive::put(s, static_cast<uint32_t>(wounds.size()));
        Archive::put(s, static_cast<uint32_t>(0));
        for (size_t i = 0; i < wounds.size(); ++i)
            Archive::put(s, static_cast<int32_t>(wounds[i]));
    }

    // CreatureObject client_server_np package 4: accelPercent, accelScale, attributeBonus, skillMods, movementPercent, movementScale, performanceListenTarget, runSpeed,
    // slopeModAngle, slopeModPercent, turnScale, walkSpeed, waterModPercent, missionCriticalObjects
    Archive::ByteStream makeCreo4(float accelPercent, float accelScale, float movementPercent, float movementScale, float runSpeed, float turnScale, float walkSpeed)
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(14));
        Archive::put(s, accelPercent);
        Archive::put(s, accelScale);
        Archive::put(s, static_cast<uint32_t>(0));      // attributeBonus: empty vector
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));      // skillMods: empty map
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, movementPercent);
        Archive::put(s, movementScale);
        put(s, NetworkId(0));                  // performance listen target
        Archive::put(s, runSpeed);
        Archive::put(s, 0.0f);                          // slope mod angle
        Archive::put(s, 1.0f);                          // slope mod percent
        Archive::put(s, turnScale);
        Archive::put(s, walkSpeed);
        Archive::put(s, 1.0f);                          // water mod percent
        Archive::put(s, static_cast<uint32_t>(0));      // mission critical objects: empty set
        Archive::put(s, static_cast<uint32_t>(0));
        return s;
    }

    CreatureObject *makeCreature(ClientCreatureObjectTemplate *&t)
    {
        t = makeTemplate<ClientCreatureObjectTemplate>("object/creature/test/shared_c.iff");
        Object *o = t->createObject();
        return dynamic_cast<CreatureObject *>(o);
    }

    void testFactoryAndPackages()
    {
        std::printf("-- factory / package layout\n");
        ClientObjectExternals::resetHooks();
        CreatureBuildingInstall::installCreatureBuilding();

        ClientCreatureObjectTemplate *ct = makeTemplate<ClientCreatureObjectTemplate>("object/creature/test/shared_c.iff");
        Object *o = ct->createObject();
        CHECK(o != 0 && typeid(*o) == typeid(CreatureObject));
        CreatureObject *c = dynamic_cast<CreatureObject *>(o);
        CHECK(c != 0);
        if (c)
        {
            CHECK(c->asCreatureObject() == c);
            // registers (on top of TangibleObject's 11 shared / 2 shared_np / 2 client_server): shared 7, shared_np 16, client_server 2, client_server_np 14
            CHECK_EQ(c->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(18));
            CHECK_EQ(c->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(18));
            CHECK_EQ(c->getPackage(ClientObject::PI_clientServer)->getVariableCount(), static_cast<size_t>(4));
            CHECK_EQ(c->getPackage(ClientObject::PI_clientServerNp)->getVariableCount(), static_cast<size_t>(14));
        }
        delete o;
        delete ct;

        ClientBuildingObjectTemplate *bt = makeTemplate<ClientBuildingObjectTemplate>("object/building/test/shared_b.iff");
        Object *b = bt->createObject();
        CHECK(b != 0 && typeid(*b) == typeid(BuildingObject));
        delete b;
        delete bt;

        ClientCellObjectTemplate *celt = makeTemplate<ClientCellObjectTemplate>("object/cell/shared_cell.iff");
        Object *cell = celt->createObject();
        CHECK(cell != 0 && typeid(*cell) == typeid(CellObject));
        delete cell;
        delete celt;

        ClientPlayerObjectTemplate *pt = makeTemplate<ClientPlayerObjectTemplate>("object/player/shared_player.iff");
        Object *p = pt->createObject();
        CHECK(p != 0 && typeid(*p) == typeid(PlayerObject));
        delete p;
        delete pt;
    }

    struct StatesListener : public MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::StatesChanged>
    {
        StatesListener() : count(0) { listenForAny(); }
        virtual void receiveMessage(const CreatureObject &) { ++count; }
        int count;
    };

    void testBaselines()
    {
        std::printf("-- CreatureObject baselines (packages 3 / 4 registration order)\n");
        ClientCreatureObjectTemplate *t = 0;
        CreatureObject *c = makeCreature(t);
        CHECK(c != 0);
        if (!c)
            return;

        // package 3: 11 tangible variables, then server posture, rank, master id, scale factor, shock wounds, states, attribute wounds
        Archive::ByteStream shared;
        putTano3(shared);
        std::vector<int> wounds;
        for (int i = 0; i < 9; ++i)
            wounds.push_back(i + 1);
        putCreo3Tail(shared, 0, 5, 77, 1.5f, 12, 0x22, wounds);
        Archive::ReadIterator ri = shared.begin();
        c->beginBaselines();
        c->applyBaselines(ClientObject::PI_shared, ri);
        CHECK_EQ(ri.getSize(), static_cast<size_t>(0));   // every byte consumed
        CHECK_EQ(c->getRank(), static_cast<uint8_t>(5));
        CHECK_EQ(c->getMasterId().getValue(), 77LL);
        CHECK_EQ(c->getScaleFactor(), 1.5f);
        CHECK_EQ(c->getShockWounds(), 12);
        CHECK(c->getStates() == 0x22u);
        CHECK(c->hasState(CreatureObject::S_combat) && c->hasState(CreatureObject::S_berserk));
        CHECK(!c->hasState(CreatureObject::S_peace));
        CHECK_EQ(c->getAttributeWound(0), 1);
        CHECK_EQ(c->getAttributeWound(8), 9);

        // package 4: acceleration / movement / speed floats (walk 1.5, run 5, movement scale 2 * percent 0.5)
        Archive::ByteStream np = makeCreo4(1.25f, 1.5f, 0.5f, 2.0f, 5.0f, 1.0f, 1.5f);
        ri = np.begin();
        c->applyBaselines(ClientObject::PI_clientServerNp, ri);
        CHECK_EQ(ri.getSize(), static_cast<size_t>(0));
        CHECK_EQ(c->getAccelPercent(), 1.25f);
        CHECK_EQ(c->getAccelScale(), 1.5f);
        CHECK_EQ(c->getTurnScale(), 1.0f);
        CHECK_EQ(c->getMovementPercent(), 0.5f);
        CHECK_EQ(c->getMovementScale(), 2.0f);
        // scale * percent * speed
        CHECK_EQ(c->getRunSpeed(), 5.0f);
        CHECK_EQ(c->getWalkSpeed(), 1.5f);
        CHECK_EQ(c->getMinimumMovementSpeed(), 1.5f);

        // the package round-trips byte for byte (pack of the unpacked package equals the received bytes)
        Archive::ByteStream packed;
        c->getPackage(ClientObject::PI_clientServerNp)->pack(packed);
        CHECK(packed.getSize() == np.getSize() && std::memcmp(packed.getBuffer(), np.getBuffer(), np.getSize()) == 0);
        c->endBaselines();   // fires the controller's endBaselines

        delete c;
        delete t;
    }

    void testStatesAndScale()
    {
        std::printf("-- states / scale factor\n");
        ClientCreatureObjectTemplate *t = 0;
        CreatureObject *c = makeCreature(t);
        CHECK(c != 0);
        if (!c)
            return;
        StatesListener listener;
        c->setState(CreatureObject::S_combat, true);    // bit 1
        CHECK(c->getStates() == 2u);
        c->setState(CreatureObject::S_alert, true);     // bit 4
        CHECK(c->getStates() == 0x12u);
        CHECK_EQ(listener.count, 2);
        c->setState(CreatureObject::S_combat, false);
        CHECK(c->getStates() == 0x10u);
        c->setState(CreatureObject::S_alert, true);     // no change: no message
        CHECK_EQ(listener.count, 3);
        CHECK(!c->hasState(CreatureObject::S_combat) && c->hasState(CreatureObject::S_alert));

        // attitude: exactly one of the three combat attitude bits (7 / 8 / 9) is set; other values are rejected
        c->setAttitude(CreatureObject::S_combatAttitudeNormal);
        CHECK(c->hasState(CreatureObject::S_combatAttitudeNormal) && !c->hasState(CreatureObject::S_combatAttitudeEvasive) && !c->hasState(CreatureObject::S_combatAttitudeAggressive));
        c->setAttitude(CreatureObject::S_combatAttitudeAggressive);
        CHECK(!c->hasState(CreatureObject::S_combatAttitudeNormal) && c->hasState(CreatureObject::S_combatAttitudeAggressive));
        c->setAttitude(CreatureObject::S_berserk);
        CHECK(!c->hasState(CreatureObject::S_berserk) && c->hasState(CreatureObject::S_combatAttitudeAggressive));

        // scale factor: values at or below 0.001 become 1.0
        c->setScaleFactor(0.0005f);
        CHECK_EQ(c->getScaleFactor(), 1.0f);
        c->setScaleFactor(2.5f);
        CHECK_EQ(c->getScaleFactor(), 2.5f);
        c->setScaleFactor(-3.0f);
        CHECK_EQ(c->getScaleFactor(), 1.0f);
        delete c;
        delete t;
    }

    void testPlayerObject()
    {
        std::printf("-- PlayerObject commands\n");
        ClientPlayerObjectTemplate *pt = makeTemplate<ClientPlayerObjectTemplate>("object/player/shared_player.iff");
        PlayerObject *p = dynamic_cast<PlayerObject *>(pt->createObject());
        CHECK(p != 0);
        if (!p)
            return;
        // registration: shared 5 (IntangibleObject) + 5, shared_np 1 + 1, first parent client_server 7, first parent client_server_np 18
        CHECK_EQ(p->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(10));
        CHECK_EQ(p->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(2));
        CHECK_EQ(p->getPackage(ClientObject::PI_firstParentClientServer)->getVariableCount(), static_cast<size_t>(7));
        CHECK_EQ(p->getPackage(ClientObject::PI_firstParentClientServerNp)->getVariableCount(), static_cast<size_t>(18));
        CHECK_EQ(p->getExperimentationPoints(), 8);   // 0x3a8 / 0x3ac are initialised to 8
        p->addCommand("jump");
        p->addCommand("sit");
        p->addCommand("jump");
        CHECK_EQ(p->getCommands().size(), static_cast<size_t>(3));
        p->removeCommand("jump");   // only the first match
        CHECK_EQ(p->getCommands().size(), static_cast<size_t>(2));
        CHECK(p->getCommands()[0] == "sit" && p->getCommands()[1] == "jump");
        p->removeCommand("missing");
        CHECK_EQ(p->getCommands().size(), static_cast<size_t>(2));
        CHECK(p->hasCommand("sit") && !p->hasCommand("stand"));
        delete p;
        delete pt;
    }

    // the transform the server sends: identity rotation at the given position
    Transform serverTransform(float x, float y, float z)
    {
        Transform t;
        t.setPosition_p(Vector(x, y, z));
        return t;
    }

    void testRemoteCreatureController()
    {
        std::printf("-- RemoteCreatureController\n");
        ClientCreatureObjectTemplate *t = 0;
        CreatureObject *c = makeCreature(t);
        CHECK(c != 0);
        if (!c)
            return;
        Archive::ByteStream np = makeCreo4(1.0f, 1.0f, 1.0f, 1.0f, 5.0f, 1.0f, 1.5f);   // walk 1.5, run 5
        Archive::ReadIterator ri = np.begin();
        c->createDefaultController();   // the world / scene code of the original does this right after creating the object
        c->beginBaselines();
        c->applyBaselines(ClientObject::PI_clientServerNp, ri);
        c->endBaselines();
        c->addToWorld();   // a creature of the scene lives in the world cell
        RemoteCreatureController *rc = dynamic_cast<RemoteCreatureController *>(c->getController());
        CHECK(rc != 0);
        if (!rc)
        {
            delete c;
            delete t;
            return;
        }
        CHECK(!rc->isMoving());
        CHECK_EQ(rc->getLastCounter(), 0);

        // movement counter: an older or equal counter is dropped, a newer one replaces the server transform (lastCounter < counter)
        MessageQueueDataTransform m5(5, serverTransform(0.0f, 0.0f, 10.0f), 0);
        rc->handleMessage(0x71, 0.0f, &m5, 0);
        CHECK_EQ(rc->getLastCounter(), 5);
        CHECK_EQ(rc->getServerTransform().getPosition_p().z, 10.0f);
        MessageQueueDataTransform m3(3, serverTransform(0.0f, 0.0f, 99.0f), 0);
        rc->handleMessage(0x71, 0.0f, &m3, 0);
        CHECK_EQ(rc->getLastCounter(), 5);
        CHECK_EQ(rc->getServerTransform().getPosition_p().z, 10.0f);
        MessageQueueDataTransform m5b(5, serverTransform(0.0f, 0.0f, 98.0f), 0);
        rc->handleMessage(0x71, 0.0f, &m5b, 0);
        CHECK_EQ(rc->getServerTransform().getPosition_p().z, 10.0f);

        // target speed ladder: horizontal distance d to the server transform; walk 1.5, run 5, no warp tolerance
        //   d < 0.25 -> 0;  d < walk -> d;  d < run -> run;  d < 2 * max(3 * run + speed, tolerance) = 30 -> min(4 * run, d)
        struct Case { float z; float target; };
        const Case cases[] = {{0.1f, 0.0f}, {1.0f, 1.0f}, {3.0f, 5.0f}, {12.0f, 12.0f}, {25.0f, 20.0f}};
        int counter = 6;
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            MessageQueueDataTransform m(static_cast<uint32_t>(counter++), serverTransform(0.0f, 0.0f, cases[i].z), 0);
            rc->handleMessage(0x71, 0.0f, &m, 0);
            c->setTransform_o2p(Transform());   // back to the origin
            rc->alter(0.01f);
            CHECK_EQ(rc->getTargetSpeed(), cases[i].target);
        }

        // too far (>= 2 * (3 * run + speed) = 30 m): the creature is put at the server transform
        MessageQueueDataTransform far(static_cast<uint32_t>(counter++), serverTransform(0.0f, 0.0f, 100.0f), 0);
        rc->handleMessage(0x71, 0.0f, &far, 0);
        c->setTransform_o2p(Transform());
        rc->alter(0.01f);
        CHECK_EQ(c->getPosition_p().z, 100.0f);

        delete c;
        delete t;
    }

    // CreatureController::realAlter: an unmounted creature is turned towards its up vector a quarter of the way per frame
    void testCreatureControllerAlignment()
    {
        std::printf("-- CreatureController alignment\n");
        ClientCreatureObjectTemplate *t = 0;
        CreatureObject *c = makeCreature(t);
        CHECK(c != 0);
        if (!c)
            return;
        CreatureController *cc = new CreatureController(c);
        c->setController(cc);
        // tilted by 0.3 rad around its x axis at (10, 2, 30): the frame rebuilt around the up vector differs by more than 0.005 (the comparison fails twice), so the
        // original slerps a quarter of the way and then copies the owner's current translation into m03 / m13 / m23 of the
        // blended transform before it stores the transform: the position does not change
        Transform tilted;
        tilted.pitch_l(0.3f);
        tilted.setPosition_p(Vector(10.0f, 2.0f, 30.0f));
        c->setTransform_o2p(tilted);
        const float jyBefore = c->getTransform_o2p().matrix[1][1];
        cc->alter(0.1f);
        const Transform &after = c->getTransform_o2p();
        CHECK_EQ(after.matrix[0][3], 10.0f);
        CHECK_EQ(after.matrix[1][3], 2.0f);
        CHECK_EQ(after.matrix[2][3], 30.0f);
        CHECK(after.matrix[1][1] > jyBefore);               // closer to the upright frame
        CHECK(after.matrix[1][1] < 1.0f - 0.005f);          // but only a quarter of the way (not the 0.005 snap)
        delete c;   // deletes the controller
        delete t;
    }

    // CreatureObject::setVisualPosture: the post incapacitation / death posture lock out
    bool s_postureLockout = false;
    bool postureLockoutHook() { return s_postureLockout; }

    void testPostureLockout()
    {
        std::printf("-- visual posture lock out\n");
        ClientCreatureObjectTemplate *t = 0;
        CreatureObject *c = makeCreature(t);
        CHECK(c != 0);
        if (!c)
            return;
        CreatureBuildingExternals::hooks().postIncapDeathPostureChangeLockout = &postureLockoutHook;
        s_postureLockout = false;
        c->setVisualPosture(CreatureObject::P_dead);
        CHECK_EQ(static_cast<int>(c->getVisualPosture()), static_cast<int>(CreatureObject::P_dead));
        s_postureLockout = true;
        c->setVisualPosture(CreatureObject::P_upright);           // dead -> upright is ignored while the flag is set
        CHECK_EQ(static_cast<int>(c->getVisualPosture()), static_cast<int>(CreatureObject::P_dead));
        c->setVisualPosture(CreatureObject::P_incapacitated);     // dead <-> incapacitated is not locked
        CHECK_EQ(static_cast<int>(c->getVisualPosture()), static_cast<int>(CreatureObject::P_incapacitated));
        c->setVisualPosture(CreatureObject::P_sitting);
        CHECK_EQ(static_cast<int>(c->getVisualPosture()), static_cast<int>(CreatureObject::P_incapacitated));
        s_postureLockout = false;
        c->setVisualPosture(CreatureObject::P_upright);
        CHECK_EQ(static_cast<int>(c->getVisualPosture()), static_cast<int>(CreatureObject::P_upright));
        s_postureLockout = true;
        c->setVisualPosture(CreatureObject::P_sitting);           // the lock out only applies when leaving dead / incapacitated
        CHECK_EQ(static_cast<int>(c->getVisualPosture()), static_cast<int>(CreatureObject::P_sitting));
        CreatureBuildingExternals::resetHooks();
        delete c;
        delete t;
    }

    // ClientController: sending and receiving transforms
    struct SentMessage
    {
        int message;
        uint32_t flags;
        uint32_t syncStamp;
        bool reliable;
        uint32_t counter;
        uint32_t speedBits;
        bool withParent;
        int64_t parent;
        float z;
    };
    std::vector<SentMessage> s_sent;

    uint32_t fakeSyncStamp() { return 0xabcd; }
    void captureSend(const ControllerSendRequest &request, bool reliable)
    {
        SentMessage m;
        m.message = request.message;
        m.flags = request.flags;
        std::memcpy(&m.syncStamp, &request.value, 4);
        m.reliable = reliable;
        m.withParent = false;
        m.parent = 0;
        m.counter = 0;
        m.speedBits = 0;
        m.z = 0.0f;
        if (const MessageQueueDataTransform *d = dynamic_cast<const MessageQueueDataTransform *>(request.data))
        {
            m.counter = d->getSyncStamp();
            m.speedBits = d->getSequenceNumber();
            m.z = d->getTransform().getPosition_p().z;
        }
        else if (const MessageQueueDataTransformWithParent *p = dynamic_cast<const MessageQueueDataTransformWithParent *>(request.data))
        {
            m.withParent = true;
            m.parent = p->getParent().getValue();
            m.counter = p->getSyncStamp();
            m.speedBits = p->getSequenceNumber();
            m.z = p->getTransform().getPosition_p().z;
        }
        s_sent.push_back(m);
    }

    bool s_terrainInstalled = false;
    bool s_terrainValid = true;
    bool fakeTerrainInstalled() { return s_terrainInstalled; }
    bool fakeTerrainValid(const Vector &) { return s_terrainValid; }

    void testClientController()
    {
        std::printf("-- ClientController\n");
        ClientCreatureObjectTemplate *t = 0;
        CreatureObject *c = makeCreature(t);
        CHECK(c != 0);
        if (!c)
            return;
        ClientController *cc = new ClientController(c);
        c->setController(cc);
        c->addToWorld();
        CHECK(c->isAuthoritative());   // setAuthoritative(true)
        CHECK(!cc->isEndBaselinesReceived());
        cc->endBaselines();
        CHECK(cc->isEndBaselinesReceived());

        CreatureBuildingExternals::hooks().getSyncStamp = &fakeSyncStamp;
        CreatureBuildingExternals::hooks().sendControllerMessage = &captureSend;

        // sending: DataTransform 0x71 (no parent), flags 0x21 (0x23 reliable), the movement counter pre-increments (1, 2, ...), value = the sync stamp of the connection
        s_sent.clear();
        cc->sendNetUpdateTransform(serverTransform(1.0f, 2.0f, 3.0f), false);
        cc->sendNetUpdateTransform(serverTransform(1.0f, 2.0f, 4.0f), true);
        CHECK_EQ(s_sent.size(), static_cast<size_t>(2));
        if (s_sent.size() == 2)
        {
            CHECK_EQ(s_sent[0].message, 0x71);
            CHECK_EQ(s_sent[0].flags, 0x21u);
            CHECK(!s_sent[0].reliable && !s_sent[0].withParent);
            CHECK_EQ(s_sent[0].counter, 1u);
            CHECK_EQ(s_sent[0].syncStamp, 0xabcdu);
            CHECK_EQ(s_sent[0].z, 3.0f);
            CHECK_EQ(s_sent[1].message, 0x71);
            CHECK_EQ(s_sent[1].flags, 0x23u);
            CHECK(s_sent[1].reliable);
            CHECK_EQ(s_sent[1].counter, 2u);
            CHECK_EQ(s_sent[1].z, 4.0f);
        }
        // with an explicit parent id: DataTransformWithParent 0xf1; a zero parent id falls back to the plain message
        s_sent.clear();
        cc->sendNetUpdateTransform(serverTransform(0.0f, 0.0f, 1.0f), NetworkId(555), false);
        cc->sendNetUpdateTransform(serverTransform(0.0f, 0.0f, 1.0f), NetworkId(), false);
        CHECK_EQ(s_sent.size(), static_cast<size_t>(2));
        if (s_sent.size() == 2)
        {
            CHECK_EQ(s_sent[0].message, 0xf1);
            CHECK(s_sent[0].withParent && s_sent[0].parent == 555);
            CHECK_EQ(s_sent[0].counter, 3u);
            CHECK_EQ(s_sent[1].message, 0x71);
        }
        // a controller message without one of the bits 0xe0 stays on the client
        s_sent.clear();
        ControllerSendRequest local;
        local.networkId = c->getNetworkId();
        local.message = 0x10;
        local.flags = 0x03;
        local.value = 0.0f;
        local.data = 0;
        cc->sendControllerMessage(local);
        CHECK(s_sent.empty());
        local.flags = 0x23;
        cc->sendControllerMessage(local);
        CHECK_EQ(s_sent.size(), static_cast<size_t>(1));

        // receiving a DataTransform: the owner takes the transform
        MessageQueueDataTransform in(1, serverTransform(7.0f, 8.0f, 9.0f), 0);
        cc->handleMessage(0x71, 0.0f, &in, 0);
        CHECK(c->getPosition_p().x == 7.0f && c->getPosition_p().y == 8.0f && c->getPosition_p().z == 9.0f);

        // terrain installed and the position outside the map: ignored
        s_terrainInstalled = true;
        s_terrainValid = false;
        ObjectExternals::hooks().terrainIsInstalled = &fakeTerrainInstalled;
        CreatureBuildingExternals::hooks().terrainIsPositionValid = &fakeTerrainValid;
        MessageQueueDataTransform bad(2, serverTransform(1.0f, 1.0f, 1.0f), 0);
        cc->handleMessage(0x71, 0.0f, &bad, 0);
        CHECK(c->getPosition_p().z == 9.0f);
        s_terrainValid = true;
        MessageQueueDataTransform good(3, serverTransform(1.0f, 1.0f, 1.0f), 0);
        cc->handleMessage(0x71, 0.0f, &good, 0);
        CHECK(c->getPosition_p().z == 1.0f);
        s_terrainInstalled = false;

        // receiving a DataTransformWithParent: a position in cell space beyond 512 is ignored, an unknown parent is ignored, and so is an invalid parent id (the object lookup of id 0 fails; only the position validity differs)
        MessageQueueDataTransformWithParent tooFar(1, NetworkId(555), serverTransform(0.0f, 0.0f, 600.0f), 0);
        cc->handleMessage(0xf1, 0.0f, &tooFar, 0);
        CHECK(c->getPosition_p().z == 1.0f);
        MessageQueueDataTransformWithParent unknown(2, NetworkId(555), serverTransform(0.0f, 0.0f, 20.0f), 0);
        cc->handleMessage(0xf1, 0.0f, &unknown, 0);
        CHECK(c->getPosition_p().z == 1.0f);
        MessageQueueDataTransformWithParent world(3, NetworkId(), serverTransform(0.0f, 0.0f, 30.0f), 0);
        cc->handleMessage(0xf1, 0.0f, &world, 0);
        CHECK(c->getPosition_p().z == 1.0f);

        // messages 0x127 and 0xe3 are swallowed
        MessageQueueDataTransform ignored(9, serverTransform(0.0f, 0.0f, 99.0f), 0);
        cc->handleMessage(0x127, 0.0f, &ignored, 0);
        cc->handleMessage(0xe3, 0.0f, &ignored, 0);
        CHECK(c->getPosition_p().z == 1.0f);

        ObjectExternals::resetHooks();
        ObjectExternals::installContainerHooks();
        CreatureBuildingExternals::resetHooks();
        delete c;
        delete t;
    }


    // ---- CellObject / BuildingObject ---------------------------------------------------------------------------------------------------------------
    class CountingNotification : public ObjectNotification
    {
    public:
        CountingNotification() : added(0) {}
        virtual void addToWorld(Object &) const { ++added; }
        mutable int added;
    };
    CountingNotification s_buildingNotification;
    int s_layoutCalls = 0;
    const ObjectNotification *fakeBuildingNotification() { return &s_buildingNotification; }
    void fakeInteriorLayout(Object &) { ++s_layoutCalls; }

    void testCellAndBuilding()
    {
        std::printf("-- CellObject / BuildingObject\n");
        ClientObjectExternals::resetHooks();
        CreatureBuildingExternals::resetHooks();

        // CellObject: the constructor registers one shared variable (the cell number) after the four of ClientObject
        ClientCellObjectTemplate *celt = makeTemplate<ClientCellObjectTemplate>("object/cell/shared_cell.iff");
        CellObject *cell = dynamic_cast<CellObject *>(celt->createObject());
        CHECK(cell != 0);
        if (cell)
        {
            CHECK_EQ(cell->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(5));
            CHECK_EQ(cell->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(1));
            CHECK_EQ(cell->getCellNumber(), -1);   // both the value and the last value are -1
            CHECK(cell->isPublic());               // +0x29c = 1
            CHECK(cell->getCellProperty() != 0);   // the constructor adds a CellProperty

            Archive::ByteStream shared;
            Archive::put(shared, static_cast<uint16_t>(5));
            Archive::put(shared, 0.0f);
            Archive::put(shared, std::string(""));
            Archive::put(shared, static_cast<uint32_t>(0));
            Archive::put(shared, std::string(""));
            Archive::put(shared, wide(""));
            Archive::put(shared, static_cast<int32_t>(0));
            Archive::put(shared, static_cast<int32_t>(7));   // cell number
            Archive::ReadIterator ri = shared.begin();
            cell->beginBaselines();
            cell->applyBaselines(ClientObject::PI_shared, ri);
            CHECK_EQ(ri.getSize(), static_cast<size_t>(0));
            CHECK_EQ(cell->getCellNumber(), 7);

            // endBaselines of a cell without a containing building is a Fatal with the verbatim text
            bool fatal = false;
            try
            {
                cell->endBaselines();
            }
            catch (const FatalException &e)
            {
                fatal = std::string(e.what()).find("CellObject container is NULL") != std::string::npos;
            }
            CHECK(fatal);
            delete cell;
        }
        delete celt;

        // BuildingObject: the notification singleton is added in the constructor and addToWorld asks for the interior layout objects
        CreatureBuildingExternals::hooks().getBuildingNotification = &fakeBuildingNotification;
        CreatureBuildingExternals::hooks().buildingAddInteriorLayout = &fakeInteriorLayout;
        ClientBuildingObjectTemplate *bt = makeTemplate<ClientBuildingObjectTemplate>("object/building/test/shared_b.iff");
        BuildingObject *b = dynamic_cast<BuildingObject *>(bt->createObject());
        CHECK(b != 0);
        if (b)
        {
            CHECK(b->asTangibleObject() == b);
            s_layoutCalls = 0;
            s_buildingNotification.added = 0;
            b->addToWorld();
            CHECK(b->isInWorld());
            CHECK_EQ(s_layoutCalls, 1);
            CHECK_EQ(s_buildingNotification.added, 1);
            b->removeFromWorld();   // no portal property: nothing to evacuate
            CHECK(!b->isInWorld());
            CHECK(b->getInteriorLayout() == 0);
            CHECK(ObjectExternals::wasUnimplementedLogged("BuildingObject::getInteriorLayout: the InteriorLayoutReaderWriter of ClientBuildingObjectTemplate (+0x448) is not reconstructed"));
            delete b;
        }
        delete bt;
        CreatureBuildingExternals::resetHooks();
    }

}

#ifdef _WIN32
#include <windows.h>
namespace
{
    LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
    {
        std::fprintf(stderr, "CRASH code=%08lx eip=%p base=%p%c", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress, GetModuleHandleA(0), 10);
        return EXCEPTION_CONTINUE_SEARCH;
    }
}
#endif

int main()
{
#ifdef _WIN32
    SetUnhandledExceptionFilter(&crashFilter);
#endif
    std::setvbuf(stdout, 0, _IONBF, 0);
    setUpEnvironment();
    testFactoryAndPackages();
    testBaselines();
    testStatesAndScale();
    testPlayerObject();
    testRemoteCreatureController();
    testCreatureControllerAlignment();
    testPostureLockout();
    testClientController();
    testCellAndBuilding();
    std::printf("creature_building_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
