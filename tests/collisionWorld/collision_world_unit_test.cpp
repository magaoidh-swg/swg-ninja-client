// collision_world_unit_test.cpp -- behaviour tests of the collision world (src/shared/collision/world, ClientWorld::collide).
// Expectations: ShapeTests / SpatialDatabase against brute force references, the CollisionFlagSet masks and the CollisionProperty
// active / idle lists of the original, ClientWorld::collide through its terrain seam.
#include "TestHarness.h"

#include "Capsule.h"
#include "CellProperty.h"
#include "ClientWorld.h"
#include "ClientWorldExternals.h"
#include "CollisionEnums.h"
#include "CollisionFlagSet.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "CollisionWorldExternals.h"
#include "Extent.h"
#include "SimpleExtent.h"
#include "MemoryBlockManager.h"
#include "MultiShape.h"
#include "PerThreadData.h"
#include "Transform.h"
#include "Object.h"
#include "ShapeTests.h"
#include "SpatialDatabase.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <memory>
#include <set>
#include <vector>

namespace
{
    // deterministic generator (the tests must not depend on the platform rand)
    unsigned g_seed = 12345u;
    float frand(float lo, float hi)
    {
        g_seed = g_seed * 1664525u + 1013904223u;
        return lo + (hi - lo) * static_cast<float>((g_seed >> 8) & 0xffff) / 65535.0f;
    }

    void testFlagSet()
    {
        // plain mask tests
        const CollisionFlagSet f(0x5, 0x2, 0x8, 0x10, 0x20, 0x40);
        CHECK(f.blocksAction(0x40) && !f.blocksAction(0x10));
        CHECK(f.blocksMaterial(0x8) && !f.blocksMaterial(0x4));
        CHECK(f.hasMaterial(0x1) && !f.hasMaterial(0x2));
        const CollisionFlagSet zero;
        CHECK(zero.getMaterialFlags() == 0 && zero.getActionBlockFlags() == 0);

        // blocked when this set's material is in the other's block mask, unless the other's material is in this set's pass mask
        const CollisionFlagSet mover(0x1, 0x4, 0x0, 0x0, 0x0, 0x0);
        const CollisionFlagSet moverNoPass(0x1, 0x0, 0x0, 0x0, 0x0, 0x0);
        const CollisionFlagSet wall(0x4, 0x0, 0x1, 0x0, 0x0, 0x0);
        const CollisionFlagSet open(0x4, 0x0, 0x2, 0x0, 0x0, 0x0);
        CHECK(mover.passesMaterial(wall));
        CHECK(!moverNoPass.passesMaterial(wall));
        CHECK(moverNoPass.passesMaterial(open));

        // the actor must have the action bit (1 << (action & 31)); then it passes unless the other set blocks the bit, and a block is
        // overridden when the other's material is in this set's action pass mask
        const CollisionFlagSet self(0x0, 0x0, 0x0, 0x0, 0x8, 0x0);
        const CollisionFlagSet selfNoPass(0x0, 0x0, 0x0, 0x0, 0x0, 0x0);
        const CollisionFlagSet blocker(0x8, 0x0, 0x0, 0x0, 0x0, 0x4);
        const CollisionFlagSet nonBlocker(0x8, 0x0, 0x0, 0x0, 0x0, 0x0);
        const CollisionFlagSet actor(0x0, 0x0, 0x0, 0x4, 0x0, 0x0);
        CHECK(self.passesAction(2, blocker, actor));
        CHECK(!selfNoPass.passesAction(2, blocker, actor));
        CHECK(selfNoPass.passesAction(2, nonBlocker, actor));
        CHECK(!self.passesAction(3, nonBlocker, actor));    // the actor lacks bit 3
        CHECK(self.passesAction(34, blocker, actor));       // 34 & 31 == 2
        CHECK(CollisionFlagSet::hasAction(2, actor) && !CollisionFlagSet::hasAction(3, actor) && CollisionFlagSet::hasAction(34, actor));
    }

    void testShapeTests()
    {
        // sphere / cylinder
        const Cylinder cyl(Vector(0.0f, 0.0f, 0.0f), 2.0f, 4.0f);
        CHECK(ShapeTests::overlapSphereCylinder(Sphere(Vector(3.0f, 2.0f, 0.0f), 1.0f), cyl) != 0);   // touching the side
        CHECK(ShapeTests::overlapSphereCylinder(Sphere(Vector(3.5f, 2.0f, 0.0f), 1.0f), cyl) == 0);
        CHECK(ShapeTests::overlapSphereCylinder(Sphere(Vector(0.0f, 4.9f, 0.0f), 1.0f), cyl) != 0);   // over the lid
        CHECK(ShapeTests::overlapSphereCylinder(Sphere(Vector(0.0f, 5.5f, 0.0f), 1.0f), cyl) == 0);
        // cylinder / cylinder
        CHECK(ShapeTests::overlapCylinderCylinder(cyl, Cylinder(Vector(3.0f, 3.0f, 0.0f), 1.5f, 2.0f)) != 0);
        CHECK(ShapeTests::overlapCylinderCylinder(cyl, Cylinder(Vector(3.9f, 3.0f, 0.0f), 1.5f, 2.0f)) == 0);
        CHECK(ShapeTests::overlapCylinderCylinder(cyl, Cylinder(Vector(0.0f, 4.5f, 0.0f), 1.5f, 2.0f)) == 0);
        // the containment codes of the decision table (composed from Containment1d range tests)
        CHECK(ShapeTests::overlapSphereCylinder(Sphere(Vector(3.0f, 2.0f, 0.0f), 1.0f), cyl) == CR_TouchingOutside);   // radially touching, centre beside the side
        CHECK(ShapeTests::overlapSphereCylinder(Sphere(Vector(3.0f, 4.5f, 0.0f), 1.0f), cyl) == CR_Outside);           // radially touching, centre above the top
        CHECK(ShapeTests::overlapSphereCylinder(Sphere(Vector(2.5f, 4.5f, 0.0f), 1.0f), cyl) == CR_Overlap);           // corner: rim point (2, 4, 0) inside
        CHECK(ShapeTests::overlapSphereCylinder(Sphere(Vector(2.9f, 4.9f, 0.0f), 1.0f), cyl) == CR_Outside);           // corner: rim point outside
        CHECK(ShapeTests::overlapCylinderCylinder(cyl, cyl) == CR_TouchingInside);
        // closest point on a cylinder: inside stays, outside is clamped to the rim
        const Vector in = ShapeTests::closestPointCylinder(Vector(0.5f, 1.0f, 0.5f), cyl);
        CHECK(std::fabs(in.x - 0.5f) < 1e-5f && std::fabs(in.y - 1.0f) < 1e-5f && std::fabs(in.z - 0.5f) < 1e-5f);
        const Vector out = ShapeTests::closestPointCylinder(Vector(10.0f, 9.0f, 0.0f), cyl);
        CHECK(std::fabs(out.x - 2.0f) < 1e-5f && std::fabs(out.y - 4.0f) < 1e-5f && std::fabs(out.z) < 1e-5f);
        // distances: clamped at zero
        CHECK(ShapeTests::distancePointSphere(Vector(0, 0, 0), Sphere(Vector(1, 0, 0), 3.0f)) == 0.0);
        CHECK(std::fabs(ShapeTests::distancePointSphere(Vector(5, 0, 0), Sphere(Vector(1, 0, 0), 3.0f)) - 1.0) < 1e-9);

        // swept: a unit sphere moving along +x towards a sphere of radius 2 at x = 10: contact for 7 <= x <= 13
        const Range r = ShapeTests::swept(MultiShape(Sphere(Vector(0, 0, 0), 1.0f)), Vector(1, 0, 0), MultiShape(Sphere(Vector(10, 0, 0), 2.0f)));
        CHECK(std::fabs(r.getMin() - 7.0f) < 1e-3f && std::fabs(r.getMax() - 13.0f) < 1e-3f);
        // a miss
        const Range miss = ShapeTests::swept(MultiShape(Sphere(Vector(0, 5, 0), 1.0f)), Vector(1, 0, 0), MultiShape(Sphere(Vector(10, 0, 0), 2.0f)));
        CHECK(miss.getMin() > miss.getMax());
        // against a box: the sphere face at x = 8 contacts when its centre reaches 7
        const AxialBox box(Vector(8, -2, -2), Vector(12, 2, 2));
        const Range b = ShapeTests::swept(MultiShape(Sphere(Vector(0, 0, 0), 1.0f)), Vector(1, 0, 0), MultiShape(box));
        CHECK(std::fabs(b.getMin() - 7.0f) < 1e-3f && std::fabs(b.getMax() - 13.0f) < 1e-3f);
        // the roles swap when only the second shape is a sphere
        const Range swapped = ShapeTests::swept(MultiShape(box), Vector(-1, 0, 0), MultiShape(Sphere(Vector(0, 0, 0), 1.0f)));
        CHECK(std::fabs(swapped.getMin() - 7.0f) < 1e-3f && std::fabs(swapped.getMax() - 13.0f) < 1e-3f);
    }

    // an object with a sphere extent as its collision extent, standing at `position`
    struct Thing
    {
        Thing(const Vector &position, float radius) : owner(), center(position), radius(radius)
        {
            owner.setPosition_p(position);
            collision = new CollisionProperty(owner);
            owner.addProperty(*collision);
            collision->attachSourceExtent(new SimpleExtent(MultiShape(Sphere(Vector::zero, radius))));
        }
        Object owner;
        CollisionProperty *collision;
        Vector center;
        float radius;
    };

    bool sphereHitsSphere(const Thing &t, const Sphere &s)
    {
        const Vector d = t.center - s.getCenter();
        const float rr = t.radius + s.getRadius();
        return d.magnitudeSquared() <= rr * rr;
    }

    void testSpatialDatabase()
    {
        SpatialDatabase database;
        std::vector<std::unique_ptr<Thing>> things;
        for (int i = 0; i < 80; ++i)
            things.emplace_back(new Thing(Vector(frand(-100, 100), frand(0, 10), frand(-100, 100)), frand(0.5f, 6.0f)));
        for (size_t i = 0; i < things.size(); ++i)
            CHECK(database.addObject(i % 2 ? SpatialDatabase::Q_Dynamic : SpatialDatabase::Q_Static, &things[i]->owner));
        CHECK(database.getObjectCount(SpatialDatabase::Q_Static) + database.getObjectCount(SpatialDatabase::Q_Dynamic) >= 80);

        // adding twice is refused (warns, returns false)
        CHECK(!database.addObject(SpatialDatabase::Q_Static, &things[0]->owner));

        int checked = 0;
        for (int q = 0; q < 60; ++q)
        {
            const Sphere sphere(Vector(frand(-100, 100), frand(0, 10), frand(-100, 100)), frand(2.0f, 30.0f));
            ObjectVec statics, dynamics;
            database.queryStatics(sphere, &statics);
            database.queryDynamics(sphere, &dynamics);
            std::set<const Object *> gotStatic(statics.begin(), statics.end()), gotDynamic(dynamics.begin(), dynamics.end());
            for (size_t i = 0; i < things.size(); ++i)
            {
                // the tree answers with the bounding spheres: everything whose sphere touches the query must be there
                const bool expected = sphereHitsSphere(*things[i], sphere);
                const bool got = (i % 2 ? gotDynamic : gotStatic).count(&things[i]->owner) != 0;
                if (expected)
                {
                    CHECK(got);
                    ++checked;
                }
                // the "statics" query searches the static, dynamic and barrier trees; the dynamics query only the dynamic tree
                CHECK(expected == (gotStatic.count(&things[i]->owner) != 0));
                if (i % 2 == 0)
                    CHECK(gotDynamic.count(&things[i]->owner) == 0);
                else
                    CHECK(expected == (gotDynamic.count(&things[i]->owner) != 0));
            }
        }
        CHECK(checked > 20);

        // removal
        for (size_t i = 0; i < things.size(); i += 2)
            CHECK(database.removeObject(SpatialDatabase::Q_Static, &things[i]->owner));
        ObjectVec all;
        database.queryStatics(Sphere(Vector(0, 5, 0), 1000.0f), &all);
        for (size_t i = 0; i < all.size(); ++i)
            CHECK(std::find_if(things.begin(), things.end(), [&](const std::unique_ptr<Thing> &t) { return &t->owner == all[i]; }) - things.begin() & 1);   // only the dynamic ones are left
        for (size_t i = 1; i < things.size(); i += 2)
            CHECK(database.removeObject(SpatialDatabase::Q_Dynamic, &things[i]->owner));
        CHECK(!database.removeObject(SpatialDatabase::Q_Dynamic, &things[1]->owner));
    }

    void testPropertyLists()
    {
        // only mobile properties live on the active / idle lists; a static one just remembers the flag
        Object o;
        CollisionProperty *p = new CollisionProperty(o);
        o.addProperty(*p);
        CHECK(p->isCollidable() && !p->isMobile() && !p->isFlora());
        CollisionProperty *const activeBefore = CollisionProperty::getActiveHead();
        p->setIdle(true);
        CHECK(p->isIdle() && CollisionProperty::getIdleHead() != p && CollisionProperty::getActiveHead() == activeBefore);
        p->setIdle(false);
        p->setMobile(true);
        p->setIdle(false);
        CHECK(!p->isIdle() && CollisionProperty::getActiveHead() == p);   // attachList: head insertion
        p->setIdle(true);
        CHECK(p->isIdle() && CollisionProperty::getIdleHead() == p && CollisionProperty::getActiveHead() != p);
        p->setIdle(false);
        CHECK(CollisionProperty::getActiveHead() == p && CollisionProperty::getIdleHead() != p);
    }

    // the terrain seam of ClientWorld::collide: a hit on the segment is reported with the terrain's point, a miss leaves the result alone
    bool fakeHasTerrain() { return true; }
    bool fakeTerrainCollide(const float *start, const float *end, float *info)
    {
        // a flat terrain at y = 0
        if (start[1] <= 0.0f || end[1] >= 0.0f)
            return false;
        const float t = start[1] / (start[1] - end[1]);
        info[0] = 0.0f;
        info[1] = start[0] + (end[0] - start[0]) * t;
        info[2] = 0.0f;
        info[3] = start[2] + (end[2] - start[2]) * t;
        info[4] = 0.0f;
        info[5] = 1.0f;
        info[6] = 0.0f;
        return true;
    }

    void testClientWorldCollide()
    {
        CellProperty::install();
        ClientWorldExternals::resetHooks();
        ClientWorldExternals::hooks().hasTerrain = fakeHasTerrain;
        ClientWorldExternals::hooks().terrainCollide = fakeTerrainCollide;
        CollisionInfo info;
        const CellProperty *world = CellProperty::getWorldCellProperty();
        CHECK(ClientWorld::collide(world, Vector(0, 10, 0), Vector(10, -10, 0), nullptr, info, ClientWorld::CF_terrain));
        CHECK(std::fabs(info.m_point.x - 5.0f) < 1e-4f && std::fabs(info.m_point.y) < 1e-4f && info.m_normal.y == 1.0f);
        CollisionInfo none;
        CHECK(!ClientWorld::collide(world, Vector(0, 10, 0), Vector(10, 5, 0), nullptr, none, ClientWorld::CF_terrain));
        CHECK(!ClientWorld::collide(world, Vector(1, 1, 1), Vector(1, 1, 1), nullptr, none, ClientWorld::CF_terrain));   // the empty segment
        // without the terrain flag the terrain is not asked
        CHECK(!ClientWorld::collide(world, Vector(0, 10, 0), Vector(10, -10, 0), nullptr, none, ClientWorld::CF_tangible));
        ClientWorldExternals::resetHooks();
        CellProperty::remove();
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
    std::puts("flagset");
    testFlagSet();
    std::puts("ShapeTests");
    testShapeTests();
    std::puts("SpatialDatabase");
    testSpatialDatabase();
    std::puts("PropertyLists");
    testPropertyLists();
    std::puts("ClientWorldCollide");
    testClientWorldCollide();
    Object::remove();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
