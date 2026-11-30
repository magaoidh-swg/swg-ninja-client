// w30_02_unit_test -- the bindings of the space seams that would otherwise log UNIMPLEMENTED at run time.
//   * the barrel recoil over the object tree: the dynamics of the object and of every descendant are fired, other dynamics are not
//   * SpaceRuntimeStubBindings::install binds the sphere sweep (for the missile, for the autopilot), the barrel recoil and the ship's camera switch
//   * the sphere sweep on a real world: nothing ahead, an obstacle ahead, the swept object ignored, no movement, an obstacle off the path
//   * SpaceRuntimeHosts (CuiSystemMessageManager::sendFakeSystemMessage): the ship's weapon failure text and the controllers' texts reach the CUI as personal
//     system messages, and removing the host puts the previous hooks back
#include "TestHarness.h"

#include "CellProperty.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "CuiSystemMessageManager.h"
#include "MemoryBlockManager.h"
#include "MultiShape.h"
#include "Object.h"
#include "PerThreadData.h"
#include "ScreenHostsInternal.h"
#include "ShipObjectExternals.h"
#include "ShipWeaponBarrelDynamics.h"
#include "SimpleExtent.h"
#include "SpaceAvoidanceManager.h"
#include "SpaceCombatExternals.h"
#include "SpaceControlExternals.h"
#include "SpaceRuntimeStubBindings.h"
#include "SpatialDatabase.h"
#include "Transceiver.h"
#include "Transform.h"
#include "UnicodeUtils.h"
#include "Vector.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
    // an object with a barrel dynamics that recoils 2 units per second to at most 1 unit and returns at 1 unit per second
    struct Barrel
    {
        Barrel() : object(new Object), dynamics(nullptr)
        {
            Transform rest;
            rest.setPosition_p(Vector(0.0f, 0.0f, 5.0f));
            object->setTransform_o2p(rest);
            dynamics = new ShipWeaponBarrelDynamics(object, rest, 1.0f, 2.0f, 1.0f);
            object->setDynamics(dynamics);
        }
        // one alter step: how far the barrel moved back along its local -z
        float recoilAfterAlter(float seconds)
        {
            dynamics->alter(seconds);
            return 5.0f - object->getTransform_o2p().getPosition_p().z;
        }
        Object *object;
        ShipWeaponBarrelDynamics *dynamics;
    };

    void testBarrelTree()
    {
        std::printf("-- ShipWeaponBarrelDynamics over the object tree\n");
        Object &weapon = *new Object;       // no dynamics itself (the objects of the test are never destroyed: the tree owns its children)
        Barrel childBarrel;                  // child of the weapon
        Barrel grandChildBarrel;             // child of a child without dynamics
        Object &plainChild = *new Object;
        Barrel unrelated;                    // not part of the tree
        weapon.addChildObject_o(childBarrel.object);
        weapon.addChildObject_o(&plainChild);
        plainChild.addChildObject_o(grandChildBarrel.object);

        // nothing fired yet: alter leaves the barrels at rest
        CHECK_EQ(childBarrel.recoilAfterAlter(0.1f), 0.0f);

        SpaceRuntimeStubBindings::fireBarrelDynamics(weapon);
        const float child = childBarrel.recoilAfterAlter(0.1f);
        const float grandChild = grandChildBarrel.recoilAfterAlter(0.1f);
        CHECK(std::fabs(child - 0.2f) < 1e-5f);                // recoilRate 2 * 0.1 s
        CHECK(std::fabs(grandChild - 0.2f) < 1e-5f);
        CHECK_EQ(unrelated.recoilAfterAlter(0.1f), 0.0f);      // not in the tree

        // an object without any dynamics, and a leaf, are fine
        Object &bare = *new Object;
        SpaceRuntimeStubBindings::fireBarrelDynamics(bare);

        // the dynamics of the object itself fire too (the root of the tree is tested first)
        SpaceRuntimeStubBindings::fireBarrelDynamics(*unrelated.object);
        CHECK(std::fabs(unrelated.recoilAfterAlter(0.1f) - 0.2f) < 1e-5f);
    }

    void testBindings()
    {
        std::printf("-- SpaceRuntimeStubBindings::install\n");
        SpaceRuntimeStubBindings::install();
        CHECK(SpaceCombatExternals::hooks().sweepSphere == &SpaceAvoidanceManager::getAvoidancePosition);
        CHECK(SpaceControlExternals::hooks().collisionSweepBlocked != nullptr);
        CHECK(ShipObjectExternals::hooks().shipWeaponBarrelFired == &SpaceRuntimeStubBindings::fireBarrelDynamics);
        CHECK(ShipObjectExternals::hooks().setCurrentCamera != nullptr);
        // no scene: the camera switch is a no-op (the original tests Game::ms_scene for null before it switches the camera)
        ShipObjectExternals::hooks().setCurrentCamera(2);
    }

    struct Thing
    {
        Thing(const Vector &position, float radius) : owner(new Object), collision(nullptr)
        {
            Transform placement;
            placement.setPosition_p(position);
            owner->setTransform_o2p(placement);
            collision = new CollisionProperty(*owner);
            owner->addProperty(*collision);
            collision->attachSourceExtent(new SimpleExtent(MultiShape(Sphere(Vector::zero, radius))));
            collision->updateExtents();
            CollisionWorld::getDatabase()->addObject(SpatialDatabase::Q_Static, owner);
        }
        Object *owner;
        CollisionProperty *collision;
    };

    void testSweep()
    {
        std::printf("-- SpaceAvoidanceManager::getAvoidancePosition\n");
        Transform start;
        start.setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        Vector out(1.0f, 2.0f, 3.0f);
        const Vector velocity(0.0f, 0.0f, 10.0f);
        const Vector end(0.0f, 0.0f, 300.0f);

        // an empty world
        CHECK(!SpaceAvoidanceManager::getAvoidancePosition(start, 1.0f, velocity, end, out, nullptr, false));
        CHECK(out.x == 1.0f && out.y == 2.0f && out.z == 3.0f);   // not written without an answer

        Thing wall(Vector(0.0f, 0.0f, 100.0f), 20.0f);
        Thing aside(Vector(200.0f, 0.0f, 100.0f), 20.0f);
        CHECK(SpaceAvoidanceManager::getAvoidancePosition(start, 1.0f, velocity, end, out, nullptr, false));
        CHECK(std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z));
        // the point is beside the obstacle, off the line of flight, ((2 * radius + distance) * 1.5) from the hit
        CHECK(std::fabs(out.x) + std::fabs(out.y) > 1.0f);
        CHECK(!SpaceAvoidanceManager::getAvoidancePosition(start, 1.0f, velocity, end, out, wall.owner, false));   // ignoring the wall leaves only the sphere off the path

        // no movement: nothing to sweep, even with an obstacle on the line
        CHECK(!SpaceAvoidanceManager::getAvoidancePosition(start, 1.0f, Vector(0.0f, 0.0f, 0.0f), end, out, nullptr, false));
        CHECK(!SpaceAvoidanceManager::getAvoidancePosition(start, 1.0f, Vector(1.0e-40f, 0.0f, 0.0f), end, out, nullptr, false));

        // a path that does not touch anything
        const Vector away(0.0f, 300.0f, 0.0f);
        CHECK(!SpaceAvoidanceManager::getAvoidancePosition(start, 1.0f, Vector(0.0f, 10.0f, 0.0f), away, out, nullptr, false));

        // the wrapper sweeps for an object: its own collision is ignored
        Thing ship(Vector(0.0f, 0.0f, 0.0f), 3.0f);
        CHECK(SpaceAvoidanceManager::getAvoidancePositionForObject(*ship.owner, velocity, end, out, false));
        Object &noCollision = *new Object;
        CHECK(!SpaceAvoidanceManager::getAvoidancePositionForObject(noCollision, velocity, end, out, false));

        // the autopilot binding passes the dynamic colliders too (flag 1)
        SpaceRuntimeStubBindings::install();
        CHECK(SpaceControlExternals::hooks().collisionSweepBlocked(*ship.owner, velocity, end, out));
    }

    struct MessageSink : public MessageDispatch::Transceiver<const CuiSystemMessageManagerData &, CuiSystemMessageManager::Messages::Received>
    {
        MessageSink() : count(0) { listenForAny(); }
        virtual void receiveMessage(const CuiSystemMessageManagerData &data)
        {
            ++count;
            last = data.msg;
            lastFlags = data.flags;
        }
        int count;
        Unicode::String last;
        uint32_t lastFlags = 0;
    };

    void testHosts()
    {
        std::printf("-- SpaceRuntimeHosts (CuiSystemMessageManager::sendFakeSystemMessage)\n");
        auto *const shipBefore = ShipObjectExternals::hooks().sendSystemMessage;
        auto *const controlBefore = SpaceControlExternals::hooks().sendSystemMessage;
        CuiSystemMessageManager::install();
        MessageSink sink;

        ScreenHostsInternal::installSpaceRuntimeHosts();
        CHECK(ScreenHostsInternal::isSpaceRuntimeHostsInstalled());
        CHECK(ShipObjectExternals::hooks().sendSystemMessage != shipBefore);
        CHECK(SpaceControlExternals::hooks().sendSystemMessage != controlBefore);

        const Unicode::String text = Unicode::narrowToWide("Weapon recharging");
        ShipObjectExternals::hooks().sendSystemMessage(text);
        CHECK_EQ(sink.count, 1);
        CHECK(sink.last == text);
        CHECK_EQ(sink.lastFlags, static_cast<uint32_t>(CuiSystemMessageManagerData::F_personal));

        const Unicode::String other = Unicode::narrowToWide("Autopilot: obstacle ahead");
        SpaceControlExternals::hooks().sendSystemMessage(SpaceControlExternals::SM_autopilotCollision, other);
        CHECK_EQ(sink.count, 2);
        CHECK(sink.last == other);
        CHECK_EQ(sink.lastFlags, static_cast<uint32_t>(CuiSystemMessageManagerData::F_personal));

        ScreenHostsInternal::removeSpaceRuntimeHosts();
        CHECK(!ScreenHostsInternal::isSpaceRuntimeHostsInstalled());
        CHECK(ShipObjectExternals::hooks().sendSystemMessage == shipBefore);
        CHECK(SpaceControlExternals::hooks().sendSystemMessage == controlBefore);
        CuiSystemMessageManager::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    SimpleExtent::install();
    Object::install(false);
    CellProperty::install();
    CollisionWorld::install(true);

    testBarrelTree();
    testBindings();
    testSweep();
    testHosts();
    std::printf("w30_02_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
