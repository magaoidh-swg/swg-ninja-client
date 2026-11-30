// mount_live_unit_test.cpp -- behaviour tests of the mount / seat / rider transitions of CreatureObject (no client assets).
//
// Expectations derive from the behaviour of the original client, never from the code under test.  The real
// container classes (ContainedByProperty, SlottedContainer, SlottedContainmentProperty) and the real UpdateContainment flow of ClientObject drive the transitions: a creature is
// put into a container with ClientObject::updateContainment (the call GroundScene makes for an UpdateContainmentMessage) and the objects, transforms, hooks and states that the
// original code produces are checked.  The packages above the object library (saddle tables, playback scripts, ships, the ground scene) are replaced by recording fakes.
#include "TestHarness.h"

#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientTangibleObjectTemplate.h"
#include "ContainedByProperty.h"
#include "CellProperty.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureMountExternals.h"
#include "CreatureObject.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerObject.h"
#include "ShipSlotIdManager.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "Vector.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cmath>
#include <exception>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// the test fake of a ship: a tangible whose asShipObject() answers (the creature code only asks whether the container is a ship)
class FakeShip : public TangibleObject
{
public:
    explicit FakeShip(const SharedObjectTemplate *t) : TangibleObject(t) {}
    virtual ShipObject *asShipObject() { return reinterpret_cast<ShipObject *>(this); }
    virtual const ShipObject *asShipObject() const { return reinterpret_cast<const ShipObject *>(this); }
};

namespace
{
    // ---- an in-memory IFF provider with the slot definitions (hold_r, hp_hold_l, rider and the ship seats)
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
        data += static_cast<char>(1); data += static_cast<char>(1); data += static_cast<char>(1);   // can accept any item (so that SlottedContainmentProperty makes a single slot arrangement for it), player modifiable, appearance related
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);   // combat bone
        data += static_cast<char>(0); data += static_cast<char>(0);   // observe / expose with parent
    }

    // ---- the ClientObjectExternals bound to the real sharedObject container classes (the bindings of SetupClientGame)
    Object *cbGetObjectById(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
    Property *cbCreateContainedBy(Object &owner) { return new ContainedByProperty(owner, nullptr); }
    void cbContainedBySetNetworkId(ContainedByProperty *property, const NetworkId &id, bool local) { property->setContainedBy(id, local); }
    Property *cbCreateSlottedContainment(Object &owner) { return new SlottedContainmentProperty(owner); }
    void cbSlottedContainmentAddArrangement(Property *property, const ArrangementDescriptor::SlotIdVector &arrangement)
    {
        if (property)
            static_cast<SlottedContainmentProperty *>(property)->addArrangement(arrangement);
    }
    int cbSlottedContainmentGetCurrentArrangement(const Property *property)
    {
        return property ? static_cast<const SlottedContainmentProperty *>(property)->getCurrentArrangement() : -1;
    }
    void cbSlottedContainmentSetCurrentArrangement(Property *property, int arrangement, bool local)
    {
        if (property)
            static_cast<SlottedContainmentProperty *>(property)->setCurrentArrangement(arrangement, local);
    }
    Property *cbCreateVolumeContainment(Object &owner, int volume) { return new VolumeContainmentProperty(owner, volume); }
    int cbVolumeContainmentGetVolume(const Property *property) { return property ? static_cast<const VolumeContainmentProperty *>(property)->getVolume() : 0; }
    void cbVolumeContainmentSetVolume(Property *property, int volume) { if (property) static_cast<VolumeContainmentProperty *>(property)->setVolume(volume); }
    Property *cbCreateSlottedContainer(Object &owner, const SlotDescriptor::SlotIdVector &slots) { return new SlottedContainer(owner, slots); }
    Property *cbCreateVolumeContainer(Object &owner, int limit) { return new VolumeContainer(owner, limit); }
    void cbContainerRemoveItem(Property *container, ClientObject &item) { static_cast<Container *>(container)->internalItemRemoved(item); }
    void cbContainerAddItem(Property *container, ClientObject &item) { static_cast<Container *>(container)->depersistContents(item); }
    bool cbContainerExposesItem(Property *container, ClientObject &item) { return static_cast<Container *>(container)->isContentItemExposedWith(item); }
    void cbCellAddItem(Property *cell, ClientObject &item) { static_cast<Container *>(cell)->depersistContents(item); }
    void cbSlottedContainerAddItem(Property *container, ClientObject &item, int arrangement) { static_cast<SlottedContainer *>(container)->depersistSlotContents(item, arrangement); }
    void cbSlottedContainerChangeArrangement(Property *container, ClientObject &item, int oldArrangement, int newArrangement)
    {
        static_cast<SlottedContainer *>(container)->updateArrangement(item, oldArrangement, newArrangement);
    }

    // ---- the recording fakes of CreatureMountExternals
    struct Recorder
    {
        Object *player;
        Object *saddle;                         // what getSaddleObject answers
        std::vector<std::string> hardpointNames;
        std::vector<Object *> hardpoints;
        std::vector<Object *> sat;
        std::vector<Object *> stood;
        int dressing, saddleAdded;
        std::vector<int> cameras;
        std::vector<std::pair<Object *, Object *> > pilotMounted;
        std::vector<Object *> pilotDismounted;
        std::vector<std::pair<Object *, int> > gunnerMounted, gunnerDismounted;
        bool space;
        Recorder() : player(0), saddle(0), dressing(0), saddleAdded(0), space(false) {}
        void reset() { *this = Recorder(); }
    } rec;

    class FakeHardpoint : public Object
    {
    public:
        explicit FakeHardpoint(const char *name) : Object() { hardpointName = name; }
        std::string hardpointName;
    };
    std::vector<FakeHardpoint *> g_liveHardpoints;

    Object *fakeGetPlayer() { return rec.player; }
    bool fakeIsSpace() { return rec.space; }
    Object *fakeGetSaddle(Object &) { return rec.saddle; }
    const CrcString *fakeGetRiderPose(const CreatureObject &, int, int) { return 0; }
    const CrcString *fakeGetRiderPoseForSaddle(const CrcString &, int) { return 0; }
    void fakeAddDressing(CreatureObject &) { ++rec.dressing; }
    Object *fakeAddSaddle(CreatureObject &) { ++rec.saddleAdded; return 0; }
    Object *fakeCreateHardpoint(const CrcString &name)
    {
        FakeHardpoint *const h = new FakeHardpoint(name.getString());
        g_liveHardpoints.push_back(h);
        rec.hardpointNames.push_back(name.getString());
        rec.hardpoints.push_back(h);
        return h;
    }
    bool fakeIsHardpoint(const Object &o) { return dynamic_cast<const FakeHardpoint *>(&o) != 0; }
    void fakeSit(Object &o) { rec.sat.push_back(&o); }
    void fakeStand(Object &o) { rec.stood.push_back(&o); }
    TransformModifier *fakeCreateRiderSpine(const Vector &) { return 0; }
    void fakePilotMounted(Object &ship, CreatureObject &pilot) { rec.pilotMounted.push_back(std::make_pair(&ship, static_cast<Object *>(&pilot))); }
    void fakePilotDismounted(Object &ship) { rec.pilotDismounted.push_back(&ship); }
    void fakeGunnerMounted(Object &ship, CreatureObject &, int index) { rec.gunnerMounted.push_back(std::make_pair(&ship, index)); }
    void fakeGunnerDismounted(Object &ship, CreatureObject &, int index) { rec.gunnerDismounted.push_back(std::make_pair(&ship, index)); }
    void fakeCamera(int index) { rec.cameras.push_back(index); }

    void bindFakes()
    {
        CreatureMountExternals::Hooks &h = CreatureMountExternals::hooks();
        h.isSpaceScene = &fakeIsSpace;
        h.getSaddleObject = &fakeGetSaddle;
        h.getRiderPoseNameForMount = &fakeGetRiderPose;
        h.getRiderPoseForSaddleAppearance = &fakeGetRiderPoseForSaddle;
        h.addDressingToMount = &fakeAddDressing;
        h.addRiderSaddleToMount = &fakeAddSaddle;
        h.createHardpointObject = &fakeCreateHardpoint;
        h.isHardpointObject = &fakeIsHardpoint;
        h.sitOnSaddle = &fakeSit;
        h.standFromSaddle = &fakeStand;
        h.createRiderSpineTransformModifier = &fakeCreateRiderSpine;
        h.shipPilotMounted = &fakePilotMounted;
        h.shipPilotDismounted = &fakePilotDismounted;
        h.shipGunnerMounted = &fakeGunnerMounted;
        h.shipGunnerDismounted = &fakeGunnerDismounted;
        h.setGroundSceneCamera = &fakeCamera;
        ClientObjectExternals::hooks().getPlayer = &fakeGetPlayer;
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        if (!Object::isInstalled())
            Object::install(false);
        ObjectExternals::installSharedObjectHooks();
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        addSlot(slots, "ship_pilot", "");
        addSlot(slots, "ship_pilot_pob", "");
        addSlot(slots, "ship_operations", "");
        addSlot(slots, "ship_operations_pob", "");
        addSlot(slots, "ship_droid", "");
        for (int i = 0; i < 100; ++i)
        {
            char name[40];
            std::snprintf(name, sizeof(name), "ship_gunner%d", i);
            addSlot(slots, name, "");
            std::snprintf(name, sizeof(name), "ship_gunner%d_pob", i);
            addSlot(slots, name, "");
        }
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        ShipSlotIdManager::install();

        CreatureBuildingInstall::installCreatureBuilding();
        ClientObjectExternals::Hooks &co = ClientObjectExternals::hooks();
        co.getObjectById = &cbGetObjectById;
        co.createContainedByProperty = &cbCreateContainedBy;
        co.containedBySetNetworkId = &cbContainedBySetNetworkId;
        co.createSlottedContainmentProperty = &cbCreateSlottedContainment;
        co.slottedContainmentAddArrangement = &cbSlottedContainmentAddArrangement;
        co.slottedContainmentGetCurrentArrangement = &cbSlottedContainmentGetCurrentArrangement;
        co.slottedContainmentSetCurrentArrangement = &cbSlottedContainmentSetCurrentArrangement;
        co.createVolumeContainmentProperty = &cbCreateVolumeContainment;
        co.volumeContainmentGetVolume = &cbVolumeContainmentGetVolume;
        co.volumeContainmentSetVolume = &cbVolumeContainmentSetVolume;
        co.createSlottedContainer = &cbCreateSlottedContainer;
        co.createVolumeContainer = &cbCreateVolumeContainer;
        co.containerRemoveItem = &cbContainerRemoveItem;
        co.containerAddItem = &cbContainerAddItem;
        co.containerExposesItem = &cbContainerExposesItem;
        co.cellAddItem = &cbCellAddItem;
        co.slottedContainerAddItem = &cbSlottedContainerAddItem;
        co.slottedContainerChangeArrangement = &cbSlottedContainerChangeArrangement;
        bindFakes();
    }

    ClientCreatureObjectTemplate *g_creatureTemplate = 0;
    ClientTangibleObjectTemplate *g_tangibleTemplate = 0;
    int64_t g_nextId = 5000;

    CreatureObject *makeCreature()
    {
        if (!g_creatureTemplate)
            g_creatureTemplate = new ClientCreatureObjectTemplate("object/creature/test/shared_c.iff");
        CreatureObject *const c = dynamic_cast<CreatureObject *>(g_creatureTemplate->createObject());
        c->setNetworkId(NetworkId(++g_nextId));
        return c;
    }
    FakeShip *makeShip()
    {
        if (!g_tangibleTemplate)
            g_tangibleTemplate = new ClientTangibleObjectTemplate("object/tangible/test/shared_t.iff");
        FakeShip *const s = new FakeShip(g_tangibleTemplate);
        s->setNetworkId(NetworkId(++g_nextId));
        return s;
    }

    // a container with the given slots and an item whose current arrangement can be placed into `slot`
    void giveSlots(Object &container, const char *const *names, int count)
    {
        SlotDescriptor::SlotIdVector slots;
        for (int i = 0; i < count; ++i)
            slots.push_back(SlotIdManager::findSlotId(std::string(names[i])));
        container.addProperty(*new SlottedContainer(container, slots));
    }
    // every ClientObject has a SlottedContainmentProperty with one single slot arrangement per slot that holds anything: the arrangement index of the slot
    int giveArrangement(Object &item, const char *slotName)
    {
        SlottedContainmentProperty *const containment = static_cast<SlottedContainmentProperty *>(item.getProperty(SlottedContainmentProperty::getClassPropertyId()));
        return containment ? containment->getBestArrangementForSlot(SlotIdManager::findSlotId(std::string(slotName))) : -1;
    }

    bool near(float a, float b) { return std::fabs(a - b) <= 1e-4f; }
    bool nearV(const Vector &a, const Vector &b) { return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z); }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testSeatTypes()
    {
        std::printf("-- seat types of the ship slots\n");
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getShipPilotSlotId()), 1);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getPobShipPilotSlotId()), 1);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getShipDroidSlotId()), 2);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getShipOperationsSlotId()), 3);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getPobShipOperationsSlotId()), 3);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getShipGunnerSlotId(0)), 4);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getShipGunnerSlotId(7)), 11);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getPobShipGunnerSlotId(7)), 11);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(ShipSlotIdManager::getShipGunnerSlotId(99)), 103);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(SlotIdManager::findSlotId(std::string("rider"))), 0);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(SlotIdManager::findSlotId(std::string("hold_r"))), 0);
        CHECK_EQ(CreatureObject::getSeatTypeForSlot(SlotId(12345)), 0);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testMountAndDismount(bool riderIsPlayer)
    {
        std::printf("-- rider mounts and dismounts a creature mount (%s)\n", riderIsPlayer ? "the local player" : "another creature");
        rec.reset();
        g_liveHardpoints.clear();
        bindFakes();

        CreatureObject *const mount = makeCreature();
        CreatureObject *const rider = makeCreature();
        Object *const saddle = new Object();
        mount->addChildObject_o(saddle);
        rec.saddle = saddle;
        if (riderIsPlayer)
            rec.player = rider;
        const char *const mountSlots[] = { "rider" };
        giveSlots(*mount, mountSlots, 1);
        const int arrangement = giveArrangement(*rider, "rider");
        CHECK(arrangement >= 0);

        // the mount is mountable: setting the condition dresses it and adds its saddle
        mount->setCondition(0x1000);
        CHECK_EQ(rec.dressing, 1);          // the mount is no vehicle (the test is the game object type 0x10000)
        CHECK_EQ(rec.saddleAdded, 1);

        mount->setPosition_p(Vector(100.0f, 0.0f, 200.0f));
        rider->setPosition_p(Vector(10.0f, 5.0f, 20.0f));
        rider->yaw_o(0.7f);
        const Vector riderWorldBefore = rider->getTransform_o2w().getPosition_p();

        CHECK(!rider->getHasMount());
        rider->updateContainment(mount->getNetworkId(), arrangement);

        CHECK(rider->getHasMount());
        CHECK(rider->getMountedCreature() == mount);
        CHECK_EQ(rider->getSeatType(), 0);                                     // no ship slot: the seat type is 0
        CHECK_EQ(rec.hardpointNames.size(), static_cast<size_t>(1));
        CHECK_EQ(rec.hardpointNames.empty() ? std::string() : rec.hardpointNames[0], std::string("player"));
        Object *const hardpoint = rec.hardpoints.empty() ? 0 : rec.hardpoints[0];
        CHECK(hardpoint && rider->getAttachedTo() == hardpoint && rider->isChildObject());   // the rider is a child of the hardpoint object
        CHECK(hardpoint && hardpoint->getAttachedTo() == saddle);              // which is a child of the saddle
        CHECK(saddle->getAttachedTo() == mount);
        CHECK(nearV(rider->getTransform_o2p().getPosition_p(), Vector(0.0f, 0.0f, 0.0f)));    // reset to the hardpoint
        CHECK(near(rider->getTransform_o2p().matrix[0][0], 1.0f) && near(rider->getTransform_o2p().matrix[1][1], 1.0f) && near(rider->getTransform_o2p().matrix[2][2], 1.0f));
        CHECK_EQ(rec.sat.size(), static_cast<size_t>(1));
        CHECK(!rec.sat.empty() && rec.sat[0] == rider);
        if (riderIsPlayer)
            CHECK(nearV(mount->getPosition_p(), riderWorldBefore));            // the mount jumps to the player
        else
            CHECK(nearV(mount->getPosition_p(), Vector(100.0f, 0.0f, 200.0f)));

        // the dismount puts the rider back at the transform of the mount, upright
        rec.sat.clear();
        const Transform mountBefore = mount->getTransform_o2w();
        rider->updateContainment(NetworkId::cms_invalid, -1);
        CHECK(!rider->getHasMount());
        CHECK(rider->getAttachedTo() != hardpoint);
        CHECK(rider->getAttachedTo() == 0 || rider->getAttachedTo() != saddle);
        CHECK(rec.stood.size() == 1 && rec.stood[0] == rider);
        CHECK(nearV(rider->getTransform_o2w().getPosition_p(), mountBefore.getPosition_p()));   // the position of the mount is copied
        const Vector i = rider->getTransform_o2w().getLocalFrameI_p();
        const Vector j = rider->getTransform_o2w().getLocalFrameJ_p();
        const Vector k = rider->getTransform_o2w().getLocalFrameK_p();
        CHECK(nearV(j, Vector(0.0f, 1.0f, 0.0f)));                              // the frame is (cross(Y, k), Y, k)
        CHECK(nearV(i, Vector(k.z, 0.0f, -k.x)));
        CHECK(nearV(k, mountBefore.getLocalFrameK_p()));                        // the heading of the mount is kept

        // the temporary hardpoint object is gone (the dismount deletes it): the saddle has no child hardpoint left
        CHECK_EQ(saddle->getNumberOfChildObjects(), 0);

        delete rider;
        delete mount;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testContainmentPreprocessing()
    {
        std::printf("-- UpdateContainmentMessage pre-processing of a rider\n");
        rec.reset();
        g_liveHardpoints.clear();
        bindFakes();
        CreatureObject *const mount = makeCreature();
        CreatureObject *const other = makeCreature();
        CreatureObject *const rider = makeCreature();
        Object *const saddle = new Object();
        mount->addChildObject_o(saddle);
        rec.saddle = saddle;
        const char *const mountSlots[] = { "rider" };
        giveSlots(*mount, mountSlots, 1);
        const int arrangement = giveArrangement(*rider, "rider");
        mount->setCondition(0x1000);
        rider->updateContainment(mount->getNetworkId(), arrangement);
        CHECK(rider->getHasMount());

        // the message names the mount the rider already sits on: nothing happens
        rider->handleContainmentUpdate(mount->getNetworkId());
        CHECK(rider->getHasMount());
        // the message names another container: the rider dismounts first (and clears the mount's player flag)
        rider->handleContainmentUpdate(other->getNetworkId());
        CHECK(!rider->getHasMount());
        CHECK(!mount->isPlayerMount());
        CHECK(rider->getAttachedTo() == 0 || rider->getAttachedTo() != saddle);
        CHECK_EQ(rec.stood.size(), static_cast<size_t>(1));
        // the containment update that follows finds the rider already dismounted and does not dismount twice
        rider->updateContainment(other->getNetworkId(), -1);
        CHECK_EQ(rec.stood.size(), static_cast<size_t>(1));
        delete rider;
        delete other;
        delete mount;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testShipSeats()
    {
        std::printf("-- ship seats: pilot, operations, droid and gunner\n");
        rec.reset();
        g_liveHardpoints.clear();
        bindFakes();
        FakeShip *const ship = makeShip();
        ship->setPosition_p(Vector(50.0f, 60.0f, 70.0f));
        ship->yaw_o(1.0f);
        const char *const shipSlots[] = { "ship_pilot", "ship_operations", "ship_droid", "ship_gunner3", "ship_gunner5" };
        giveSlots(*ship, shipSlots, 5);

        // pilot
        CreatureObject *const pilot = makeCreature();
        rec.player = pilot;
        int arrangement = giveArrangement(*pilot, "ship_pilot");
        pilot->updateContainment(ship->getNetworkId(), arrangement);
        CHECK_EQ(pilot->getSeatType(), 1);
        CHECK(pilot->getPilotedShip() == ship);
        CHECK(!pilot->getHasMount());
        CHECK(pilot->getAttachedTo() == ship && pilot->isChildObject());     // attached to the container
        CHECK_EQ(rec.pilotMounted.size(), static_cast<size_t>(1));
        CHECK(!rec.pilotMounted.empty() && rec.pilotMounted[0].first == ship && rec.pilotMounted[0].second == pilot);
        CHECK(!rec.cameras.empty() && rec.cameras.back() == 0);              // GroundScene::setCurrentCamera(0)
        CHECK_EQ(rec.sat.size(), static_cast<size_t>(1));
        CHECK(!pilot->computeShowMesh());                                    // a pilot inside a ship hides its mesh
        CHECK(nearV(pilot->getTransform_o2p().getPosition_p(), Vector(0.0f, 0.0f, 0.0f)));
        // leaving the seat
        const Transform shipTransform = ship->getTransform_o2c();
        pilot->updateContainment(NetworkId::cms_invalid, -1);
        CHECK_EQ(pilot->getSeatType(), 0);
        CHECK(pilot->getAttachedTo() != ship);
        CHECK_EQ(rec.pilotDismounted.size(), static_cast<size_t>(1));
        CHECK(!rec.pilotDismounted.empty() && rec.pilotDismounted[0] == ship);
        CHECK(!rec.cameras.empty() && rec.cameras.back() == 2);              // GroundScene::setCurrentCamera(2)
        CHECK(nearV(pilot->getTransform_o2w().getPosition_p(), shipTransform.getPosition_p()));   // the ship is a ship: no offset
        CHECK(near(pilot->getTransform_o2p().matrix[0][0], 1.0f) && near(pilot->getTransform_o2p().matrix[2][2], 1.0f));   // leaving the seat resets the rotation
        CHECK_EQ(rec.stood.size(), static_cast<size_t>(1));
        CHECK(pilot->computeShowMesh());

        // gunner 3
        rec.reset();
        bindFakes();
        CreatureObject *const gunner = makeCreature();
        arrangement = giveArrangement(*gunner, "ship_gunner3");
        gunner->updateContainment(ship->getNetworkId(), arrangement);
        CHECK_EQ(gunner->getSeatType(), 7);
        CHECK(gunner->getAttachedTo() == ship);                              // attached to the ship itself
        CHECK_EQ(rec.gunnerMounted.size(), static_cast<size_t>(1));
        CHECK(!rec.gunnerMounted.empty() && rec.gunnerMounted[0].first == ship && rec.gunnerMounted[0].second == 3);
        gunner->updateContainment(NetworkId::cms_invalid, -1);
        CHECK_EQ(rec.gunnerDismounted.size(), static_cast<size_t>(1));
        CHECK(!rec.gunnerDismounted.empty() && rec.gunnerDismounted[0].second == 3);
        CHECK(gunner->getAttachedTo() != ship);
        CHECK_EQ(gunner->getSeatType(), 0);

        // droid
        rec.reset();
        bindFakes();
        CreatureObject *const droid = makeCreature();
        arrangement = giveArrangement(*droid, "ship_droid");
        droid->updateContainment(ship->getNetworkId(), arrangement);
        CHECK_EQ(droid->getSeatType(), 2);
        CHECK_EQ(rec.hardpointNames.size(), static_cast<size_t>(1));
        CHECK_EQ(rec.hardpointNames.empty() ? std::string() : rec.hardpointNames[0], std::string("astromech"));
        CHECK(droid->getAttachedTo() && droid->getAttachedTo()->getAttachedTo() == ship);
        CHECK_EQ(rec.sat.size(), static_cast<size_t>(1));
        droid->updateContainment(NetworkId::cms_invalid, -1);                 // leaving the droid seat does nothing (the creature keeps its attachment)
        CHECK_EQ(droid->getSeatType(), 0);

        // operations: the ship is the container, so the appearance block warns that the creature has no appearance (a creature without appearance in the test)
        rec.reset();
        bindFakes();
        CreatureObject *const ops = makeCreature();
        arrangement = giveArrangement(*ops, "ship_operations");
        ops->updateContainment(ship->getNetworkId(), arrangement);
        CHECK_EQ(ops->getSeatType(), 3);
        CHECK(ops->getAttachedTo() == ship);
        CHECK_EQ(rec.sat.size(), static_cast<size_t>(1));
        ops->updateContainment(NetworkId::cms_invalid, -1);
        CHECK_EQ(ops->getSeatType(), 0);
        CHECK(rec.pilotDismounted.empty());                                    // leaving the operations seat does not tell the ship

        delete pilot;
        delete gunner;
        delete droid;
        delete ops;
        delete ship;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testShowMeshInSpace()
    {
        std::printf("-- show mesh flag\n");
        rec.reset();
        bindFakes();
        CreatureObject *const c = makeCreature();
        CHECK(c->computeShowMesh());                                          // on the ground, in the world: shown
        rec.space = true;
        CHECK(!c->computeShowMesh() || PlayerObject::getHasAdminCommand());   // in space, in the world, not a fake id: only admins see it
        CHECK_EQ(c->computeShowMesh(), PlayerObject::getHasAdminCommand());
        rec.space = false;
        delete c;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testScaleAndCondition()
    {
        std::printf("-- the saddle follows the inverse scale, a mount that stops being mountable only warns\n");
        rec.reset();
        bindFakes();
        CreatureObject *const mount = makeCreature();
        Object *const saddle = new Object();
        mount->addChildObject_o(saddle);
        rec.saddle = saddle;
        mount->setCondition(0x1000);
        mount->setScaleFactor(2.0f);
        CHECK(near(saddle->getScale().x, 0.5f) && near(saddle->getScale().y, 0.5f) && near(saddle->getScale().z, 0.5f));
        mount->setScaleFactor(0.25f);
        CHECK(near(saddle->getScale().x, 4.0f));
        const int dressing = rec.dressing, saddles = rec.saddleAdded;
        mount->clearCondition(0x1000);                                        // a Warning, no hook
        CHECK_EQ(rec.dressing, dressing);
        CHECK_EQ(rec.saddleAdded, saddles);
        delete mount;
    }

    void testNoUnimplementedLines()
    {
        std::printf("-- the three UNIMPLEMENTED lines of the live log are gone\n");
        CHECK(!ObjectExternals::wasUnimplementedLogged("CreatureObject::containedByModified: seat type / mount transitions"));
        CHECK(!ObjectExternals::wasUnimplementedLogged("CreatureObject::endBaselines: rider scale, the mount of a rider, SkeletalAppearance2 show mesh flag (+0x64)"));
        CHECK(!ObjectExternals::wasUnimplementedLogged("CreatureObject::doPostContainerChangeProcessing: mount appearance"));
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
    try
    {
        setUpEnvironment();
        testSeatTypes();
        testMountAndDismount(true);
        testMountAndDismount(false);
        testContainmentPreprocessing();
        testShipSeats();
        testShowMeshInSpace();
        testScaleAndCondition();
        testNoUnimplementedLines();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("mount_live_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
