// ship_object_unit_test -- behaviour tests of the client ShipObject family: ShipObject, ShipBitArray, ShipTimer,
// ShipObjectEffects (state half), DynamicDebrisObject and the ShipObjectExternals seams.  No client assets.  The expectations are derived by hand from the
// behaviour of the original, never from the implementation itself.
#include "TestHarness.h"

#include "AlterResult.h"
#include "ClientObjectExternals.h"
#include "ClientShipObjectTemplate.h"
#include "CellProperty.h"
#include "DynamicDebrisObject.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "ShipBitArray.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentFlags.h"
#include "ShipObject.h"
#include "ShipObjectEffects.h"
#include "ShipObjectExternals.h"
#include "ShipObjectInstall.h"
#include "ShipTimer.h"
#include "SlotIdManager.h"
#include "Transform.h"
#include "IffSource.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <float.h>
#endif

namespace
{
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
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        Object::install(false);                    // world transforms of attached objects
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "ship_pilot", "");
        addSlot(slots, "ship_droid", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    }

    bool sameBits(float a, float b) { return std::memcmp(&a, &b, 4) == 0; }

    ShipObject *makeShip(ClientShipObjectTemplate *&t)
    {
        t = new ClientShipObjectTemplate("object/ship/test/shared_ship.iff");
        Object *o = t->createObject();
        return dynamic_cast<ShipObject *>(o);
    }

    // ShipTimer (setElapsedTime; the rest are inline field arithmetic in the callers)
    void testTimer()
    {
        std::printf("-- ShipTimer\n");
        ShipTimer t(2.0f);
        CHECK(!t.isExpired());
        CHECK(!t.updateNoReset(1.5f));
        CHECK(t.updateNoReset(0.5f));          // time >= expire expires
        CHECK(t.isExpired());
        CHECK(sameBits(t.getElapsedTime(), 2.0f));
        t.setElapsedTime(0.25f);
        CHECK(sameBits(t.getRemainingTime(), 1.75f));
        CHECK(t.updateSubtract(1.9f));
        CHECK(sameBits(t.getElapsedTime(), 0.15f + 0.0f) || std::fabs(t.getElapsedTime() - 0.15f) < 1e-5f);
        t.reset();
        CHECK(sameBits(t.getElapsedTime(), 0.0f));
        ShipTimer zero;
        CHECK(zero.isExpired());                // 0 >= 0
        CHECK(sameBits(zero.getElapsedRatio(), 0.0f));
    }

    // ShipBitArray (ctor grow(0x1f), setBit, clearBit, testBit, operator==)
    void testBitArray()
    {
        std::printf("-- ShipBitArray\n");
        ShipBitArray a;
        CHECK_EQ(a.bytes.size(), static_cast<size_t>(4));           // (0x1f >> 3) + 1
        CHECK_EQ(a.allocatedBytes, static_cast<uint32_t>(0x1f));
        CHECK(!a.testBit(0) && !a.testBit(31) && !a.testBit(-1) && !a.testBit(500));
        a.setBit(5);
        a.setBit(31);
        CHECK(a.testBit(5) && a.testBit(31) && !a.testBit(6));
        CHECK_EQ(a.bytes.size(), static_cast<size_t>(4));
        a.setBit(40);                                                // grows
        CHECK(a.testBit(40));
        CHECK(a.bytes.size() >= 6);
        a.clearBit(5);
        CHECK(!a.testBit(5));
        a.clearBit(900);                                             // outside: no effect
        ShipBitArray b;
        b.setBit(31);
        b.setBit(40);
        CHECK(a == b);                                               // different allocation, same bits
        b.setBit(2);
        CHECK(a != b);
        ShipBitArray c;                                              // same size content compare
        ShipBitArray d;
        c.setBit(9);
        d.setBit(9);
        CHECK(c == d);
        d.clearBit(9);
        CHECK(c != d);
    }

    // ShipObject registration order (11 shared, 36 client_server, 21 shared_np, 5 client_server_np variables on top of the base class)
    void testFactoryAndPackages()
    {
        std::printf("-- factory / packages\n");
        ClientObjectExternals::resetHooks();
        ShipObjectExternals::resetHooks();
        ShipObjectInstall::installShipObject();

        ClientShipObjectTemplate *t = 0;
        ShipObject *ship = makeShip(t);
        CHECK(ship != 0);
        if (ship)
        {
            CHECK(ship->asShipObject() == ship);
            CHECK_EQ(ship->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(11 + 11));
            CHECK_EQ(ship->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(2 + 21));
            CHECK_EQ(ship->getPackage(ClientObject::PI_clientServer)->getVariableCount(), static_cast<size_t>(2 + 36));
            CHECK_EQ(ship->getPackage(ClientObject::PI_clientServerNp)->getVariableCount(), static_cast<size_t>(5));
            CHECK_EQ(ShipObject::getNumberOfInstances(), 1);
            CHECK(!ship->hasWings());
            CHECK(sameBits(ship->getChassisSpeedMaximumModifier(), 1.0f));   // the constructor initialises the modifier to 1.0
        }
        delete ship;
        CHECK_EQ(ShipObject::getNumberOfInstances(), 0);
        delete t;
    }

    // component bookkeeping and health summaries
    void testComponentsAndHealth()
    {
        std::printf("-- components / health\n");
        ClientShipObjectTemplate *t = 0;
        ShipObject *ship = makeShip(t);
        CHECK(ship != 0);
        if (!ship)
            return;

        const int slotEngine = ShipChassisSlotType::SCST_engine;
        CHECK(!ship->isSlotInstalled(slotEngine));
        CHECK(sameBits(ship->getComponentHitpointsMaximum(slotEngine), 0.0f));    // a missing slot reads 0
        CHECK_EQ(ship->getComponentCrc(slotEngine), 0u);

        ship->clientSetComponentCrc(slotEngine, 0x1234abcdu);
        CHECK(ship->isSlotInstalled(slotEngine));
        CHECK_EQ(ship->getComponentCrc(slotEngine), 0x1234abcdu);
        ship->clientSetComponentHitPoints(slotEngine, 25.0f, 100.0f);
        CHECK(sameBits(ship->getComponentHitpointsCurrent(slotEngine), 25.0f));
        CHECK(sameBits(ship->getComponentHitpointsMaximum(slotEngine), 100.0f));

        // overall health = mean of the ratios: chassis 50/100 and one component 25/100  -> 0.375
        ship->clientSetChassisHitPoints(50.0f, 100.0f);
        CHECK(std::fabs(ship->getOverallHealth() - 0.375f) < 1e-6f);

        // flags
        CHECK(!ship->isComponentDisabled(slotEngine));
        CHECK(ship->clientSetComponentDisabled(slotEngine, true));
        CHECK(ship->isComponentDisabled(slotEngine));
        CHECK((ship->getComponentFlags(slotEngine) & ShipComponentFlags::F_disabled) != 0);
        CHECK(ship->clientSetComponentActive(slotEngine, true));
        CHECK(ship->isComponentActive(slotEngine));
        CHECK(!ship->isComponentFunctional(slotEngine));               // disabled
        ship->clientSetComponentDisabled(slotEngine, false);
        CHECK(ship->isComponentFunctional(slotEngine));
        ship->clientSetComponentFlags(slotEngine, ShipComponentFlags::F_demolished);
        CHECK(ship->isComponentDemolished(slotEngine));
        CHECK(!ship->isComponentFunctional(slotEngine));

        // armor (the slots must be installed)
        ship->clientSetComponentCrc(ShipChassisSlotType::SCST_armor_0, 0x77u);
        ship->clientSetComponentArmorHitPoints(ShipChassisSlotType::SCST_armor_0, 30.0f, 60.0f);
        CHECK(std::fabs(ship->getArmorHealth() - 0.5f) < 1e-6f);

        // a zero crc erases the entry
        ship->clientSetComponentCrc(slotEngine, 0);
        CHECK(!ship->isSlotInstalled(slotEngine));

        // wing / ship timers
        CHECK(ship->isTimerShieldHitClientExpired());                  // the constructor starts the 1.5 s timer expired (elapsed = expire)
        ship->resetTimerShieldHitClient();
        CHECK(!ship->isTimerShieldHitClientExpired());

        delete ship;
        delete t;
    }

    // targetable slot bit array and look at target slot
    void testTargetableSlots()
    {
        std::printf("-- targetable slots\n");
        ClientShipObjectTemplate *t = 0;
        ShipObject *ship = makeShip(t);
        CHECK(ship != 0);
        if (!ship)
            return;
        CHECK(!ship->getSlotTargetable(ShipChassisSlotType::SCST_weapon_0));
        ship->setSlotTargetable(ShipChassisSlotType::SCST_weapon_0);
        CHECK(ship->getSlotTargetable(ShipChassisSlotType::SCST_weapon_0));
        ship->clearSlotTargetable(ShipChassisSlotType::SCST_weapon_0);
        CHECK(!ship->getSlotTargetable(ShipChassisSlotType::SCST_weapon_0));
        delete ship;
        delete t;
    }

    // weapons: docking ships never fire, pure helpers
    void testWeapons()
    {
        std::printf("-- weapons\n");
        ClientShipObjectTemplate *t = 0;
        ShipObject *ship = makeShip(t);
        CHECK(ship != 0);
        if (!ship)
            return;
        ship->setCondition(ShipObject::C_docking);
        CHECK(!ship->fireWeapon(0));
        CHECK(!ship->fireWeapon(-1));
        ship->clearCondition(ShipObject::C_docking);
        CHECK(!ship->hasAmmoForAShot(0));          // no component installed
        CHECK(!ship->hasAmmoForAShot(-1) && !ship->hasAmmoForAShot(100));
        CHECK(!ship->isTurret(0) && !ship->isCountermeasure(0) && !ship->isMissile(0));
        CHECK_EQ(ship->getTurretCount(), 0);
        float remaining = 0.0f, total = 0.0f;
        CHECK(!ship->getWeaponRefireTimeRemaining(5, remaining, total));   // no status entry yet
        delete ship;
        delete t;
    }

    // lead time of flight (the original only takes the quadratic when the speeds are within 0.001; else distance / projectile speed)
    void testLeadTimeOfFlight()
    {
        std::printf("-- target lead time of flight\n");
        const Vector heading(0.0f, 0.0f, 1.0f);
        const Vector targetHeading(1.0f, 0.0f, 0.0f);
        float tof = static_cast<float>(ShipObject::getTargetLeadTimeOfFlight(heading, targetHeading, 500.0f, 100.0f, 20.0f));
        CHECK(std::fabs(tof - 5.0f) < 1e-5f);
        tof = static_cast<float>(ShipObject::getTargetLeadTimeOfFlight(heading, targetHeading, 300.0f, 60.0f, 0.0f));
        CHECK(std::fabs(tof - 5.0f) < 1e-5f);
    }

    // ShipObjectEffects: the target appearance state machine without a backend
    void testEffectsState()
    {
        std::printf("-- effects state\n");
        ClientShipObjectTemplate *t = 0;
        ShipObject *ship = makeShip(t);
        CHECK(ship != 0);
        if (!ship)
            return;
        ShipObjectEffects &fx = ship->getShipObjectEffects();
        CHECK(!fx.getTargetAppearanceActive());
        CHECK_EQ(fx.getTargetComponentSlot(), 0x70);          // 0x70 = no component slot
        fx.setTargetAppearanceSlot(ShipChassisSlotType::SCST_num_types);
        CHECK_EQ(fx.getTargetComponentSlot(), 0x70);
        fx.removeAllTargetingEffects();
        CHECK(!fx.getTargetAppearanceActive());
        CHECK(!fx.getTargetAcquiredActive());
        delete ship;
        delete t;
    }

    // ShipObjectEffects target sounds through the Backend (target on: when switched on, not gated by the useTargetAppearanceEffects
    //      debug flag; acquiring: on every active call; acquired: on every active call, also when the object exists)
    struct RecordingBackend : public ShipObjectEffects::Backend
    {
        int sounds[3];
        int appearanceEffects;
        RecordingBackend() : appearanceEffects(0) { sounds[0] = sounds[1] = sounds[2] = 0; }
        virtual void initialize(ShipObject &) {}
        virtual void updateComponentState(ShipObject &, TangibleObject &, int, float, float) {}
        virtual void updateEngineEffects(ShipObject &, float, float, bool) {}
        virtual void resetEngineEffects(ShipObject &, ClientObject &, int) {}
        virtual void removeThrusterEffects(ShipObject &) {}
        virtual void removeBoosterEffect(ShipObject &) {}
        virtual void resetContrails(ShipObject &) {}
        virtual void updateFlybySounds(ShipObject &, float) {}
        virtual void updateGlowLists(ShipObject &) {}
        virtual void releaseEffectsForSlot(ShipObject &, int) {}
        virtual Object *createTargetAppearanceObject(ShipObject &, bool) { return 0; }
        virtual Object *createTargetAcquiredObject(ShipObject &, bool) { return 0; }
        virtual bool createAcquiringEffect(ShipObject &) { return false; }
        virtual void destroyAcquiringEffect(ShipObject &) {}
        virtual void playTargetAppearanceEffect(ShipObject &, bool, bool) { ++appearanceEffects; }
        virtual void playTargetSound(ShipObject &, TargetSound sound) { ++sounds[sound]; }
        virtual Object *createComponentBlip(ShipObject &, Object &, const Transform *, float) { return 0; }
    };

    void testEffectsTargetSounds()
    {
        std::printf("-- effects target sounds\n");
        ClientShipObjectTemplate *t = 0;
        ShipObject *ship = makeShip(t);
        CHECK(ship != 0);
        if (!ship)
            return;
        RecordingBackend recorder;
        ShipObjectEffects::setBackend(&recorder);
        ShipObjectEffects &fx = ship->getShipObjectEffects();
        const bool flag = ShipObjectEffects::getUseTargetAppearanceEffects();   // debug flag, off by default
        fx.setTargetAppearanceActive(true);
        CHECK_EQ(recorder.sounds[ShipObjectEffects::Backend::TS_targetOn], 1);
        CHECK_EQ(recorder.appearanceEffects, flag ? 1 : 0);
        fx.setTargetAppearanceActive(true);                                      // no state change: nothing at all (early return)
        CHECK_EQ(recorder.sounds[ShipObjectEffects::Backend::TS_targetOn], 1);
        fx.setTargetAppearanceActive(false);                                     // switching off plays no sound
        CHECK_EQ(recorder.sounds[ShipObjectEffects::Backend::TS_targetOn], 1);
        fx.setTargetAcquiringActive(true, 2.0f);
        fx.setTargetAcquiringActive(true, 2.0f);
        CHECK_EQ(recorder.sounds[ShipObjectEffects::Backend::TS_acquiring], 2);
        fx.setTargetAcquiringActive(false, 0.0f);
        CHECK_EQ(recorder.sounds[ShipObjectEffects::Backend::TS_acquiring], 2);
        fx.setTargetAcquiredActive(true);
        fx.setTargetAcquiredActive(true);
        CHECK_EQ(recorder.sounds[ShipObjectEffects::Backend::TS_acquired], 2);
        fx.removeAllTargetingEffects();                                          // only the off paths
        CHECK_EQ(recorder.sounds[ShipObjectEffects::Backend::TS_acquiring] + recorder.sounds[ShipObjectEffects::Backend::TS_acquired], 4);
        delete ship;
        ShipObjectEffects::setBackend(0);
        delete t;
    }

    // DynamicDebrisObject (constructor, setup, alter)
    void testDebris()
    {
        std::printf("-- DynamicDebrisObject\n");
        DynamicDebrisObject debris;
        CHECK(sameBits(debris.getLifetime(), 10.0f));
        CHECK(!debris.getInfiniteLifetime());
        debris.setup(2.0f, Vector(0.0f, 0.0f, 10.0f), Vector(0.0f, 0.0f, 0.0f));
        CHECK(sameBits(debris.getLifetime(), 2.0f));
        CHECK(sameBits(debris.getVelocity().z, 10.0f));
        CHECK(debris.alter(0.5f) == 0.0f);
        CHECK(std::fabs(debris.getTransform_o2p().getPosition_p().z - 5.0f) < 1e-5f);
        CHECK(sameBits(debris.getLifetime(), 1.5f));
        const float expired = debris.alter(2.0f);                  // lifetime runs out: the alter result asks for removal
        CHECK(expired == AlterResult::cms_kill);
        DynamicDebrisObject forever;
        forever.setup(0.1f, Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 0.0f, 0.0f));
        forever.setInfiniteLifetime(true);
        CHECK(forever.alter(5.0f) == 0.0f);   // altered every frame
    }

    // hideShipPostDestruction: setActive(false) on the ship and recursively on the attached objects that are child objects;
    //      it skips an attached object whose child flag (Object::isChildObject) is clear, together with everything below it
    void testHidePostDestruction()
    {
        std::printf("-- hide after destruction\n");
        ClientShipObjectTemplate *t = 0;
        ShipObject *ship = makeShip(t);
        CHECK(ship != 0);
        if (!ship)
            return;
        Object *const child = new Object;
        child->attachToObject_p(ship, true);
        Object *const grandChild = new Object;
        grandChild->attachToObject_p(child, true);
        Object *const attached = new Object;             // attached without the child flag
        attached->attachToObject_p(ship, false);
        Object *const belowAttached = new Object;
        belowAttached->attachToObject_p(attached, true);
        CHECK(ship->isActive() && child->isActive() && grandChild->isActive() && attached->isActive() && belowAttached->isActive());

        ship->hideShipPostDestruction();
        CHECK(!ship->isActive());
        CHECK(!child->isActive());
        CHECK(!grandChild->isActive());
        CHECK(attached->isActive());                     // not a child object: left alone
        CHECK(belowAttached->isActive());                // the recursion does not descend into it

        attached->detachFromObject(Object::DF_none);
        delete attached;                                 // deletes its child object
        delete ship;                                     // deletes its child objects
        delete t;
    }

    // ---- the seams default to logging stubs, never to success
    void testExternalDefaults()
    {
        std::printf("-- externals\n");
        ShipObjectExternals::resetHooks();
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        CHECK(h.createRemoteShipController != 0 && h.splitObjectIntoDebris != 0 && h.startDestructionSequence != 0);
        CHECK(h.createRemoteShipController(*reinterpret_cast<ShipObject *>(0x1000)) == 0);   // the stub never dereferences the ship
        CHECK(h.getWeaponIndexFromCurrentGroup(0) == -1);
        CHECK(!h.hasClientDataFile(*reinterpret_cast<const ClientObject *>(0x1000)));
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    setUpEnvironment();
    Random::install(12345);
    testTimer();
    testBitArray();
    testFactoryAndPackages();
    testComponentsAndHealth();
    testTargetableSlots();
    testWeapons();
    testLeadTimeOfFlight();
    testEffectsState();
    testEffectsTargetSounds();
    testDebris();
    testHidePostDestruction();
    testExternalDefaults();
    std::printf("ship_object_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
