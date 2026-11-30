// w8_23_collision_test.cpp -- behaviour tests of the collision resolution that lets the player walk into things: the slides of CollisionSlide,
// the contacts of Contact3d (and its pair functions), the iteration of CollisionResolve::resolveSweep with hand built walls, the
// MoveSegment arithmetic, the extents the resolution explodes and the ClientCollisionProperty.
// The expectations are worked out by hand in the comments (independent of the code under test).
#include "TestHarness.h"

#include "BoxExtent.h"
#include "CellProperty.h"
#include "ClientCollisionProperty.h"
#include "CollisionProperty.h"
#include "CollisionResolve.h"
#include "CollisionSlide.h"
#include "CollisionWorld.h"
#include "ComponentExtent.h"
#include "Contact3d.h"
#include "DetailExtent.h"
#include "MemoryBlockManager.h"
#include "MultiShape.h"
#include "Object.h"
#include "PerThreadData.h"
#include "SimpleExtent.h"
#include "Sphere.h"
#include "Transform.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>
#include <memory>
#include <vector>

namespace
{
    bool near(float a, float b, float tolerance = 1e-4f) { return std::fabs(a - b) <= tolerance; }
    bool near(const Vector &a, const Vector &b, float tolerance = 1e-4f) { return near(a.x, b.x, tolerance) && near(a.y, b.y, tolerance) && near(a.z, b.z, tolerance); }

    // ---- CollisionSlide -------------------------------------------------------------------------------------------------------------------------------
    void testSlide()
    {
        const float h = 0.70710678f;
        // a movement that leaves the surface is kept (V . N > 0)
        CHECK(near(CollisionSlide::singleSlide(Vector(1, 2, 3), Vector(0, 1, 0)), Vector(1, 2, 3)));
        CHECK(near(CollisionSlide::singleSlide(Vector(1, 0, 0), Vector(1, 0, 0)), Vector(1, 0, 0)));
        // into a wall (normal -x): everything goes
        CHECK(near(CollisionSlide::singleSlide(Vector(1, 0, 0), Vector(-1, 0, 0)), Vector(0, 0, 0)));
        // diagonally into the wall: the part along the wall stays (B = N x up = (0, 0, -1): x = V . B = -h, out = B * x)
        CHECK(near(CollisionSlide::singleSlide(Vector(h, 0, h), Vector(-1, 0, 0)), Vector(0, 0, h)));
        // onto a (nearly) horizontal floor: only the vertical part is lost
        CHECK(near(CollisionSlide::singleSlide(Vector(1, -1, 0), Vector(0, 1, 0)), Vector(1, 0, 0)));
        // a wall that leans over the player (normal facing down by more than 30 degrees) stops everything
        {
            Vector n(0.2f, -0.98f, 0.0f);
            n.normalize();
            CHECK(near(CollisionSlide::singleSlide(Vector(0, 1, 0), n), Vector(0, 0, 0)));
        }
        // a 45 degree slope: the upward part of the slide along it is dropped (nobody climbs rocks by walking into them): walking into it ends at zero
        CHECK(near(CollisionSlide::singleSlide(Vector(1, 0, 0), Vector(-h, h, 0)), Vector(0, 0, 0)));
        // a gentle slope (cos 5.7 degrees = 0.995): the slide along it goes up.  T = B x N with B = (0, 0, -1): T = (ny, -nx, 0) = (0.995, 0.0995, 0); out = T * (V . T)
        {
            Vector n(-0.1f, 0.995f, 0.0f);
            n.normalize();
            const Vector t(n.y, -n.x, 0.0f);
            const float along = 1.0f * t.x;
            CHECK(near(CollisionSlide::singleSlide(Vector(1, 0, 0), Vector(-0.1f, 0.995f, 0.0f)), Vector(t.x * along, t.y * along, 0.0f), 1e-3f));
        }

        // two walls: away from both the movement is kept
        CHECK(near(CollisionSlide::doubleSlide(Vector(1, 0, 1), Vector(1, 0, 0), Vector(0, 0, 1)), Vector(1, 0, 1)));
        // a right angle corner (A . B = 0 < 1/10 degree) stops it
        CHECK(near(CollisionSlide::doubleSlide(Vector(1, 0, 1), Vector(-1, 0, 0), Vector(0, 0, -1)), Vector(0, 0, 0)));
        // an obtuse corner: A = -z, B = (-0.5, 0, -0.866), V = +x.  C = A x B = (0, 0.5, 0) -> up; A2 = C x A = (-1, 0, 0), B2 = B x C = (0.866, 0, -0.5): V leans
        // towards B2 (0.866), away from A2: it slides along wall B: V - B * (B . V) = (1, 0, 0) + 0.5 * B = (0.75, 0, -0.433)
        {
            Vector b(-0.5f, 0.0f, -0.8660254f);
            CHECK(near(CollisionSlide::doubleSlide(Vector(1, 0, 0), Vector(0, 0, -1), b), Vector(0.75f, 0.0f, -0.4330127f), 1e-4f));
        }
    }

    // ---- Contact3d --------------------------------------------------------------------------------------------------------------------------------------
    void testContacts()
    {
        const Sphere a(Vector(0, 0, 0), 1.0f);
        // a sphere moving by (10, 0, 0) against a box x in [5, 9]: the surface of the sphere touches at x = 4 -> t = 0.4, the contact point is on the box face, the normal -x
        {
            const Contact c = Contact3d::findContact(MultiShape(a), Vector(10, 0, 0), MultiShape(AxialBox(Vector(5, -3, -3), Vector(9, 3, 3))));
            CHECK(c.m_exists && c.m_resolvable);
            CHECK(near(c.m_time, 0.4f, 1e-3f));
            CHECK(near(c.m_point, Vector(5, 0, 0), 1e-3f));
            CHECK(near(c.m_normal, Vector(-1, 0, 0), 1e-3f));
            CHECK(c.m_surfaceId1 == -1 && c.m_surfaceId2 == -1 && c.m_cell == nullptr && c.m_extent == nullptr);
        }
        // against a sphere of radius 2 at x = 10: the centres are 3 apart at x = 7 (t = 0.7); the point is the nearest point of the moved sphere (8, 0, 0), the normal -x
        {
            const Contact c = Contact3d::findContact(MultiShape(a), Vector(10, 0, 0), MultiShape(Sphere(Vector(10, 0, 0), 2.0f)));
            CHECK(c.m_exists);
            CHECK(near(c.m_time, 0.7f, 1e-3f) && near(c.m_point, Vector(8, 0, 0), 1e-3f) && near(c.m_normal, Vector(-1, 0, 0), 1e-3f));
        }
        // against an upright cylinder (base (10, -1, 0), radius 2, height 2): the same numbers, the point is on the rim (8, 0, 0)
        {
            const Contact c = Contact3d::findContact(MultiShape(a), Vector(10, 0, 0), MultiShape(Cylinder(Vector(10, -1, 0), 2.0f, 2.0f)));
            CHECK(c.m_exists);
            CHECK(near(c.m_time, 0.7f, 1e-3f) && near(c.m_point, Vector(8, 0, 0), 1e-3f) && near(c.m_normal, Vector(-1, 0, 0), 1e-3f));
        }
        // a miss beside the box, a contact after the end of the movement, a contact behind the start that is moving away: no contact, resolvable
        CHECK(!Contact3d::findContact(MultiShape(Sphere(Vector(0, 7, 0), 1.0f)), Vector(10, 0, 0), MultiShape(AxialBox(Vector(5, -3, -3), Vector(9, 3, 3)))).m_exists);
        {
            const Contact late = Contact3d::findContact(MultiShape(a), Vector(3, 0, 0), MultiShape(AxialBox(Vector(5, -3, -3), Vector(9, 3, 3))));
            CHECK(!late.m_exists && late.m_resolvable && late.m_time == FLT_MAX);
        }
        // a cylinder moving into a sphere: cylinder base (0, 0, 0), radius 1, height 2 by (10, 0, 0) against a sphere (5, 1, 0) radius 1: the axes are 2 apart at x = 3 (t = 0.3),
        // the sphere's centre is at the height of the middle of the cylinder; the point is the nearest point of the moved cylinder (4, 1, 0), the normal -x
        {
            const Contact c = Contact3d::findContact(MultiShape(Cylinder(Vector(0, 0, 0), 1.0f, 2.0f)), Vector(10, 0, 0), MultiShape(Sphere(Vector(5, 1, 0), 1.0f)));
            CHECK(c.m_exists);
            CHECK(near(c.m_time, 0.3f, 1e-3f) && near(c.m_point, Vector(4, 1, 0), 1e-3f) && near(c.m_normal, Vector(-1, 0, 0), 1e-3f));
        }
        // a pair the code does not handle (a box moving) cannot be resolved
        {
            const Contact c = Contact3d::findContact(MultiShape(AxialBox(Vector(0, 0, 0), Vector(1, 1, 1))), Vector(10, 0, 0), MultiShape(Sphere(Vector(5, 0, 0), 1.0f)));
            CHECK(!c.m_exists && !c.m_resolvable);
        }
        // the oriented cylinder is a cylinder in its own frame: a vertical one (axes = the world axes) behaves like the upright cylinder
        {
            const MultiShape oriented(MultiShape::MSBT_Cylinder, MultiShape::MST_OrientedCylinder, Vector(10, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0), Vector(0, 0, 1), 2.0f, 1.0f, 2.0f);
            const Contact c = Contact3d::findContact(MultiShape(a), Vector(10, 0, 0), oriented);
            CHECK(c.m_exists);
            CHECK(near(c.m_time, 0.7f, 1e-3f) && near(c.m_point, Vector(8, 0, 0), 1e-3f) && near(c.m_normal, Vector(-1, 0, 0), 1e-3f));
        }
    }

    // ---- CollisionResolve::resolveSweep -------------------------------------------------------------------------------------------------------------
    struct Fixture
    {
        Fixture() : mover(new SimpleExtent(MultiShape(Sphere(Vector(0, 0, 0), 0.5f)))) {}
        ~Fixture()
        {
            for (size_t i = 0; i < walls.size(); ++i)
                delete walls[i];
        }
        const SimpleExtent *wall(const Vector &lo, const Vector &hi)
        {
            walls.push_back(new SimpleExtent(MultiShape(AxialBox(lo, hi))));
            return walls.back();
        }
        std::unique_ptr<SimpleExtent> mover;
        std::vector<SimpleExtent *> walls;
    };

    CollisionResolve::MoveSegment segment(const Vector &from, const Vector &to)
    {
        CollisionResolve::MoveSegment s;
        s.m_pointA = from;
        s.m_pointB = to;
        return s;
    }

    void testMoveSegment()
    {
        const CollisionResolve::MoveSegment s = segment(Vector(1, 2, 3), Vector(4, 6, 8));
        CHECK(near(s.getBegin(nullptr), Vector(1, 2, 3)) && near(s.getEnd(nullptr), Vector(4, 6, 8)));
        CHECK(near(s.getDelta(nullptr), Vector(3, 4, 5)) && near(s.getDelta_a(), Vector(3, 4, 5)) && near(s.getDelta_b(), Vector(3, 4, 5)));
        CHECK(near(s.atParam(nullptr, 0.5f), Vector(2.5f, 4, 5.5f)));
        CHECK(s.lengthSquared() == 50.0);
        CHECK(segment(Vector(1, 1, 1), Vector(1, 1, 1)).lengthSquared() == 0.0);
        // the sum is not rounded to a float: a step of 1e-25 m still counts (its square 1e-50 is below the float range)
        CHECK(segment(Vector(0, 0, 0), Vector(1e-25f, 0, 0)).lengthSquared() > 0.0);
    }

    void testResolve()
    {
        using namespace CollisionResolve;
        // a free walk (parallel to the wall): no collision, the result lists the end point
        {
            Fixture f;
            ObstacleList obstacles;
            obstacles.push_back(ObstacleInfo(nullptr, f.wall(Vector(5, -2, -10), Vector(6, 2, 10))));
            FloorContactList floors;
            CellPositionList positions;
            clearSweepContacts();
            const ResolutionResult r = resolveSweep(nullptr, f.mover.get(), floors, segment(Vector(0, 0, 0), Vector(0, 0, 10)), obstacles, positions);
            CHECK(r == RR_NoCollision && positions.size() == 1 && near(positions[0].m_position, Vector(0, 0, 10)));
        }
        // straight into the wall x in [5, 6]: the centre of the radius 0.5 sphere stops at x = 4.5
        {
            Fixture f;
            ObstacleList obstacles;
            obstacles.push_back(ObstacleInfo(nullptr, f.wall(Vector(5, -2, -10), Vector(6, 2, 10))));
            FloorContactList floors;
            CellPositionList positions;
            clearSweepContacts();
            const ResolutionResult r = resolveSweep(nullptr, f.mover.get(), floors, segment(Vector(0, 0, 0), Vector(10, 0, 0)), obstacles, positions);
            CHECK(r == RR_Resolved);
            CHECK(positions.size() == 1 && near(positions[0].m_position, Vector(4.5f, 0, 0), 2e-3f));
        }
        // diagonally into it: it stops at the wall (4.5, 0, 4.5) and slides on along z to (4.5, 0, 10)
        {
            Fixture f;
            ObstacleList obstacles;
            obstacles.push_back(ObstacleInfo(nullptr, f.wall(Vector(5, -2, -10), Vector(6, 2, 20))));
            FloorContactList floors;
            CellPositionList positions;
            clearSweepContacts();
            const ResolutionResult r = resolveSweep(nullptr, f.mover.get(), floors, segment(Vector(0, 0, 0), Vector(10, 0, 10)), obstacles, positions);
            CHECK(r == RR_Resolved);
            CHECK(positions.size() == 2 && near(positions[0].m_position, Vector(4.5f, 0, 4.5f), 2e-3f) && near(positions[1].m_position, Vector(4.5f, 0, 10.0f), 2e-3f));
        }
        // a corner of two walls: wall 1 x in [5, 6], wall 2 z in [8, 9].  The segment (0, 0, 0) -> (10, 0, 20) meets wall 2 first (centre z = 7.5 at t = 0.375, x = 3.75), slides
        // along x until wall 1 (x = 4.5) and stops there: the right angle corner leaves nothing
        {
            Fixture f;
            ObstacleList obstacles;
            obstacles.push_back(ObstacleInfo(nullptr, f.wall(Vector(5, -2, -10), Vector(6, 2, 10))));
            obstacles.push_back(ObstacleInfo(nullptr, f.wall(Vector(-10, -2, 8), Vector(10, 2, 9))));
            FloorContactList floors;
            CellPositionList positions;
            clearSweepContacts();
            const ResolutionResult r = resolveSweep(nullptr, f.mover.get(), floors, segment(Vector(0, 0, 0), Vector(10, 0, 20)), obstacles, positions);
            CHECK(r == RR_Resolved);
            CHECK(positions.size() == 2 && near(positions[0].m_position, Vector(3.75f, 0, 7.5f), 2e-3f) && near(positions[1].m_position, Vector(4.5f, 0, 7.5f), 2e-3f));
        }
        // the extents the resolution explodes: a simple one is itself, a component one all of them, a detail one the last
        {
            ObstacleList list;
            SimpleExtent a(MultiShape(Sphere(Vector(0, 0, 0), 1.0f))), b(MultiShape(Sphere(Vector(5, 0, 0), 1.0f)));
            explodeExtent(nullptr, &a, list);
            CHECK(list.size() == 1 && list[0].m_extent == &a && list[0].m_floorContact == nullptr);
            BoxExtent box;
            list.clear();
            explodeExtent(nullptr, &box, list);   // a box extent is not an obstacle of the resolution
            CHECK(list.empty());
        }
    }

    // ---- ClientCollisionProperty --------------------------------------------------------------------------------------------------------------------
    void testClientCollisionProperty()
    {
        Object owner;
        Property *const property = ClientCollisionProperty::create(owner);
        CHECK(property != nullptr);
        CollisionProperty *const collision = dynamic_cast<CollisionProperty *>(property);
        CHECK(collision != nullptr && dynamic_cast<ClientCollisionProperty *>(property) != nullptr);
        CHECK(property->getPropertyId() == CollisionProperty::getClassPropertyId());   // the base class' id, the client subclass adds none
        CHECK(&collision->Property::getOwner() == &owner);
        CHECK(collision->isCollidable() && !collision->isMobile() && !collision->isPlayer() && !collision->isInCollisionWorld());   // the base constructor's state
        owner.addProperty(*property);
        CHECK(owner.getCollisionProperty() == collision);   // Object finds it through the class id (+0x8c)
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
    std::puts("slide");
    testSlide();
    std::puts("contacts");
    testContacts();
    std::puts("move segment");
    testMoveSegment();
    std::puts("resolve");
    testResolve();
    std::puts("client collision property");
    testClientCollisionProperty();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
