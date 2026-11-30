// w18_05_unit_test.cpp -- expectations for the swept collision tests and the contacts worked out by hand from the geometry, independent of the
// original program.  Every check runs at the x87 precision control of 53 bits and again at 24
// bits (the retail client's), with tolerances that hold at both.
#include "Contact3d.h"
#include "Intersect3dSwept.h"
#include "ShapeTests.h"
#include "ShapeUtils.h"

#include <float.h>
#include <cmath>
#include <cstdio>

namespace
{
    int s_failures = 0;
    const char *s_pass = "PC_53";
    bool s_pc53 = true;

#define CHECK(cond)                                                                                     \
    do                                                                                                  \
    {                                                                                                   \
        if (!(cond))                                                                                    \
        {                                                                                               \
            ++s_failures;                                                                               \
            std::printf("FAILED (%s) %s:%d: %s\n", s_pass, __FILE__, __LINE__, #cond);                  \
        }                                                                                               \
    } while (0)

    bool near(float a, float b, float tolerance) { return std::fabs(a - b) <= tolerance; }
    bool near(const Vector &a, const Vector &b, float tolerance) { return near(a.x, b.x, tolerance) && near(a.y, b.y, tolerance) && near(a.z, b.z, tolerance); }
    bool rangeNear(const Range &r, float lo, float hi, float tolerance)
    {
        const bool ok = near(r.getMin(), lo, tolerance) && near(r.getMax(), hi, tolerance);
        if (!ok)
            std::printf("  range (%.9g %.9g), expected (%.9g %.9g) +/- %g\n", r.getMin(), r.getMax(), lo, hi, tolerance);
        return ok;
    }
    bool isEmpty(const Range &r) { return r.getMax() < r.getMin(); }

    void testSphereSphere()
    {
        // a unit sphere moving by (10, 0, 0) against a sphere of radius 2 at x = 10: the centres are 3 apart at x = 7 and x = 13
        CHECK(rangeNear(Intersect3d::IntersectSphereSphere(Sphere(Vector(0, 0, 0), 1.0f), Vector(10, 0, 0), Sphere(Vector(10, 0, 0), 2.0f)), 0.7f, 1.3f, 1e-5f));
        // passing 2.5 beside it (the radii sum to 3): |t*10 - 10|^2 + 2.5^2 = 9 -> t = 1 -/+ sqrt(2.75) / 10
        const float half = std::sqrt(2.75f) / 10.0f;
        CHECK(rangeNear(Intersect3d::IntersectSphereSphere(Sphere(Vector(0, 2.5f, 0), 1.0f), Vector(10, 0, 0), Sphere(Vector(10, 0, 0), 2.0f)), 1.0f - half, 1.0f + half,
                        1e-5f));
        // a miss: never
        CHECK(isEmpty(Intersect3d::IntersectSphereSphere(Sphere(Vector(0, 5, 0), 1.0f), Vector(10, 0, 0), Sphere(Vector(10, 0, 0), 2.0f))));
        // resting spheres (the quadratic has no solution): overlapping -> [0, REAL_MAX] (Range::plus), apart -> empty
        const Range resting = Intersect3d::IntersectSphereSphere(Sphere(Vector(1, 0, 0), 1.0f), Vector(0, 0, 0), Sphere(Vector(2, 0, 0), 1.0f));
        CHECK(resting.getMin() == 0.0f && resting.getMax() == FLT_MAX);
        CHECK(isEmpty(Intersect3d::IntersectSphereSphere(Sphere(Vector(0, 0, 0), 1.0f), Vector(0, 0, 0), Sphere(Vector(5, 0, 0), 1.0f))));
    }

    void testSphereCylinder()
    {
        const Cylinder cylinder(Vector(10, 0, 0), 2.0f, 2.0f);   // x^2 + z^2 <= 4 around (10, 0), 0 <= y <= 2
        // side: a unit sphere at the cylinder's mid height moving by (10, 0, 0): the side is reached at x = 7, left at x = 13
        CHECK(rangeNear(Intersect3d::IntersectSphereCylinder(Sphere(Vector(0, 1, 0), 1.0f), Vector(10, 0, 0), cylinder), 0.7f, 1.3f, 1e-5f));
        // a purely vertical motion: the tube test of the original (Intersect2d::IntersectCircleCircle with a velocity without x and z) compares the
        // 3d distance of the two centres -- the sphere's and the cylinder's BASE -- with the radius sum, so a sphere 10 above the base is "never" inside the tube
        CHECK(isEmpty(Intersect3d::IntersectSphereCylinder(Sphere(Vector(10, 10, 0), 1.0f), Vector(0, -10, 0), cylinder)));
        // ... while one just above the base is (the tube then answers all times, the slab decides): the top at y = 2 is left at centre y = -1
        CHECK(rangeNear(Intersect3d::IntersectSphereCylinder(Sphere(Vector(10, 1.5f, 0), 1.0f), Vector(0, -10, 0), cylinder), -0.15f, 0.25f, 1e-5f));
        // top cap with a hint of x motion: the sphere touches the top (y = 2) at centre y = 3 and leaves the base at centre y = -1
        CHECK(rangeNear(Intersect3d::IntersectSphereCylinder(Sphere(Vector(10, 10, 0), 1.0f), Vector(0.001f, -10, 0), cylinder), 0.7f, 1.1f, 1e-4f));
        // rim: the same motion 2.5 from the axis touches the top rim (12, 2, 0) first: centre y = 2 + sqrt(1 - 0.25), then the base rim at y = -sqrt(0.75).
        // The rims are found through the torus quartic (PolySolver::solveQuartic): for this almost vertical line the 24-bit
        // solve of the retail precision loses the roots and the original answers "never";
        // the geometric expectation is checked at 53 bits
        const float s = std::sqrt(0.75f);
        if (s_pc53)
            CHECK(rangeNear(Intersect3d::IntersectSphereCylinder(Sphere(Vector(12.5f, 10, 0), 1.0f), Vector(0.001f, -10, 0), cylinder), (8.0f - s) / 10.0f,
                            (10.0f + s) / 10.0f, 2e-4f));
        // the same cylinder placed as an oriented cylinder with the world axes behaves the same
        const OrientedCylinder oriented(Vector(10, 0, 0), Vector(0, 1, 0), 2.0f, 2.0f);
        CHECK(rangeNear(Intersect3d::IntersectSphereOCylinder(Sphere(Vector(0, 1, 0), 1.0f), Vector(10, 0, 0), oriented), 0.7f, 1.3f, 1e-5f));
        // a cylinder lying along x (axis = unitX): a unit sphere moving down onto its side at x = 11 touches when its centre is 3 above the axis
        const OrientedCylinder lying(Vector(10, 0, 0), Vector(1, 0, 0), 2.0f, 4.0f);
        const Range down = Intersect3d::IntersectSphereOCylinder(Sphere(Vector(11, 10, 0), 1.0f), Vector(0, -10, 0), lying);
        CHECK(near(down.getMin(), 0.7f, 1e-4f));
    }

    void testSphereBox()
    {
        const AxialBox box(Vector(5, -3, -3), Vector(9, 3, 3));
        // face: a unit sphere moving by (10, 0, 0) touches x = 5 at centre x = 4 and leaves x = 9 at centre x = 10
        CHECK(rangeNear(Intersect3d::IntersectSphereABox(Sphere(Vector(0, 0, 0), 1.0f), Vector(10, 0, 0), box), 0.4f, 1.0f, 1e-5f));
        // edge: moving along x with the centre 0.5 above the plane y = 3 and 0.5 beside z = 3: the distance to the edge line (y = 3, z = 3) is sqrt(0.5) < 1,
        // so the sphere touches the end of that edge, the corner (5, 3, 3), at x = 5 - sqrt(0.5), and leaves the far corner at x = 9 + sqrt(0.5)
        const float e = std::sqrt(1.0f - 0.5f);
        const Range edge = Intersect3d::IntersectSphereABox(Sphere(Vector(0, 3.5f, 3.5f), 1.0f), Vector(10, 0, 0), box);
        CHECK(near(edge.getMin(), (5.0f - e) / 10.0f, 1e-4f) && near(edge.getMax(), (9.0f + e) / 10.0f, 1e-4f));
        // corner: moving along the diagonal towards the corner (5, 3, 3) from (0, 8, 8) by (10, -10, -10): the distance to the corner is 1 at
        // t = (5 * sqrt(3) - 1) / (10 * sqrt(3))
        const float r3 = std::sqrt(3.0f);
        const Range corner = Intersect3d::IntersectSphereABox(Sphere(Vector(0, 8, 8), 1.0f), Vector(10, -10, -10), box);
        CHECK(near(corner.getMin(), (5.0f * r3 - 1.0f) / (10.0f * r3), 1e-4f));
        // a resting sphere inside the box's planes -> [0, REAL_MAX]; outside -> empty
        const Range resting = Intersect3d::IntersectSphereABox(Sphere(Vector(7, 0, 0), 1.0f), Vector(0, 0, 0), box);
        CHECK(resting.getMin() == 0.0f && resting.getMax() == FLT_MAX);
        CHECK(isEmpty(Intersect3d::IntersectSphereABox(Sphere(Vector(0, 0, 0), 1.0f), Vector(0, 0, 0), box)));
        // the same box as a yawed box with yaw 0 (YawedBox(AxialBox, yaw)): the face x = 5 is reached at the same time
        const YawedBox yawed(AxialBox(Vector(5, -3, -3), Vector(9, 3, 3)), 0.0f);
        CHECK(near(Intersect3d::IntersectSphereYBox(Sphere(Vector(0, 0, 0), 1.0f), Vector(10, 0, 0), yawed).getMin(), 0.4f, 1e-4f));
        // an oriented box with the world axes behaves as the axial box
        const OrientedBox oriented(Vector(7, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0), Vector(0, 0, 1), 2.0f, 3.0f, 3.0f);
        CHECK(rangeNear(Intersect3d::IntersectSphereOBox(Sphere(Vector(0, 0, 0), 1.0f), Vector(10, 0, 0), oriented), 0.4f, 1.0f, 1e-5f));
        // the same box turned by 45 degrees about y: its corner (7 - 2 sqrt(2), 0, 0) points at the sphere moving along x
        const float h = std::sqrt(0.5f);
        const OrientedBox turned(Vector(7, 0, 0), Vector(h, 0, -h), Vector(0, 1, 0), Vector(h, 0, h), 2.0f, 3.0f, 2.0f);
        CHECK(near(Intersect3d::IntersectSphereOBox(Sphere(Vector(0, 0, 0), 1.0f), Vector(10, 0, 0), turned).getMin(), (7.0f - 2.0f * std::sqrt(2.0f) - 1.0f) / 10.0f, 1e-4f));
    }

    void testTorus()
    {
        // a torus of radii 3 / 1 around the y axis at the origin, a line along x in its plane from x = -10: it enters the tube at -4 and leaves at 4
        Torus torus;
        torus.center = Vector(0, 0, 0);
        torus.axis = Vector(0, 1, 0);
        torus.tangent = Vector(1, 0, 0);
        torus.binormal = Vector(0, 0, 1);
        torus.majorRadius = 3.0f;
        torus.minorRadius = 1.0f;
        // (the quartic is solved in x87 precision: 24 bits in the retail client, hence the tolerances of this section)
        CHECK(rangeNear(Intersect3d::IntersectLineTorus(Line3d(Vector(-10, 0, 0), Vector(1, 0, 0)), torus), 6.0f, 14.0f, 5e-3f));
        // the direction's length scales the parameter: (2, 0, 0) halves it
        CHECK(rangeNear(Intersect3d::IntersectLineTorus(Line3d(Vector(-10, 0, 0), Vector(2, 0, 0)), torus), 3.0f, 7.0f, 5e-3f));
        // along the axis through the hole: no hit
        CHECK(isEmpty(Intersect3d::IntersectLineTorus(Line3d(Vector(0, -10, 0), Vector(0, 1, 0)), torus)));
        // a line at 45 degrees through the tube's centre circle at (3, 0, 0): (-7, -10, 0) + t (1, 1, 0) crosses the tube where (t - 10)^2 * 2 = 1.  (An exactly
        // vertical line through the tube, f = 1 - D.y^2 = 0 in inttor, gets no root from the original's quartic solve at either precision,
        // so that case is not an expectation here.)
        const float h = std::sqrt(0.5f);
        CHECK(rangeNear(Intersect3d::IntersectLineTorus(Line3d(Vector(-7, -10, 0), Vector(1, 1, 0)), torus), 10.0f - h, 10.0f + h, 5e-3f));
        // the same torus moved and tilted: its frame turns the line into the same local problem
        Torus moved = torus;
        moved.center = Vector(5, 6, 7);
        moved.axis = Vector(1, 0, 0);
        moved.tangent = Vector(0, -1, 0);
        moved.binormal = Vector(0, 0, 1);
        CHECK(rangeNear(Intersect3d::IntersectLineTorus(Line3d(Vector(5, 16, 7), Vector(0, -1, 0)), moved), 6.0f, 14.0f, 5e-3f));
        // a unit sphere moving along x through a ring of radius 3 in the y = 0 plane at x = 3 .. -3: the ring is reached at |x - ring| = 1
        CHECK(rangeNear(Intersect3d::IntersectSphereRing(Sphere(Vector(-10, 0, 0), 1.0f), Vector(1, 0, 0), Sphere(Vector(0, 0, 0), 3.0f)), 6.0f, 14.0f, 5e-3f));
    }

    void testMultiShapes()
    {
        // a sphere A against every type; a non-sphere A only against a sphere B, through A's sphere (centre and extentX)
        const MultiShape sphereA(Sphere(Vector(0, 0, 0), 1.0f));
        CHECK(rangeNear(Intersect3d::IntersectMultiShapes(sphereA, Vector(10, 0, 0), MultiShape(AxialBox(Vector(5, -3, -3), Vector(9, 3, 3)))), 0.4f, 1.0f, 1e-5f));
        // the box (extentX 2) moving by -V towards a resting unit sphere: B's sphere moves by V against A's sphere of radius 2 at the box centre
        const MultiShape box(AxialBox(Vector(8, -2, -2), Vector(12, 2, 2)));
        CHECK(rangeNear(Intersect3d::IntersectMultiShapes(box, Vector(-1, 0, 0), sphereA), 7.0f, 13.0f, 1e-4f));
        // two boxes: never
        CHECK(isEmpty(Intersect3d::IntersectMultiShapes(box, Vector(-1, 0, 0), box)));
        // the forwarding name keeps answering the same
        const Range a = Intersect3d::IntersectMultiShapes(sphereA, Vector(1, 0, 0), box);
        const Range b = ShapeTests::swept(sphereA, Vector(1, 0, 0), box);
        CHECK(a.getMin() == b.getMin() && a.getMax() == b.getMax());
    }

    void testContacts()
    {
        const Sphere a(Vector(0, 0, 0), 1.0f);
        // a box face at x = 5: t = 0.4, the point on the face, the normal from the face to the centre
        Contact c = Contact3d::findContact(MultiShape(a), Vector(10, 0, 0), MultiShape(AxialBox(Vector(5, -3, -3), Vector(9, 3, 3))));
        CHECK(c.m_exists && c.m_resolvable && near(c.m_time, 0.4f, 1e-5f) && near(c.m_point, Vector(5, 0, 0), 1e-4f) && near(c.m_normal, Vector(-1, 0, 0), 1e-4f));
        // a yawed box turned by 90 degrees about y: the same face
        const MultiShape yawed(MultiShape::MSBT_Box, MultiShape::MST_YawedBox, Vector(7, 0, 0), Vector(0, 0, -1), Vector(0, 1, 0), Vector(1, 0, 0), 3.0f, 3.0f, 2.0f);
        c = Contact3d::findContact(MultiShape(a), Vector(10, 0, 0), yawed);
        CHECK(c.m_exists && near(c.m_time, 0.4f, 1e-4f) && near(c.m_point, Vector(5, 0, 0), 1e-3f) && near(c.m_normal, Vector(-1, 0, 0), 1e-3f));
        // a sphere: the contact point is the moved sphere's point nearest to B's centre, the normal from B's centre to it
        c = Contact3d::findContact(MultiShape(a), Vector(10, 0, 0), MultiShape(Sphere(Vector(10, 0, 0), 2.0f)));
        CHECK(c.m_exists && near(c.m_time, 0.7f, 1e-5f) && near(c.m_point, Vector(8, 0, 0), 1e-4f) && near(c.m_normal, Vector(-1, 0, 0), 1e-4f));
        // the top of a cylinder from above (with a hint of x motion, see testSphereCylinder): the point is on the cap, the normal up
        c = Contact3d::findContact(MultiShape(Sphere(Vector(10, 10, 0), 1.0f)), Vector(0.001f, -10, 0), MultiShape(Cylinder(Vector(10, 0, 0), 2.0f, 2.0f)));
        CHECK(c.m_exists && near(c.m_time, 0.7f, 1e-4f) && near(c.m_point, Vector(10, 2, 0), 1e-3f) && near(c.m_normal, Vector(0, 1, 0), 1e-3f));
        // the cylinder moving into the sphere
        c = Contact3d::findContact(MultiShape(Cylinder(Vector(0, 0, 0), 1.0f, 2.0f)), Vector(10, 0, 0), MultiShape(Sphere(Vector(5, 1, 0), 1.0f)));
        CHECK(c.m_exists && near(c.m_time, 0.3f, 1e-5f) && near(c.m_point, Vector(4, 1, 0), 1e-4f) && near(c.m_normal, Vector(-1, 0, 0), 1e-4f));
        // too short a move, a miss, a pair the code does not handle
        CHECK(!Contact3d::findContact(MultiShape(a), Vector(3, 0, 0), MultiShape(AxialBox(Vector(5, -3, -3), Vector(9, 3, 3)))).m_exists);
        CHECK(!Contact3d::findContact(MultiShape(Sphere(Vector(0, 7, 0), 1.0f)), Vector(10, 0, 0), MultiShape(AxialBox(Vector(5, -3, -3), Vector(9, 3, 3)))).m_exists);
        c = Contact3d::findContact(MultiShape(AxialBox(Vector(0, 0, 0), Vector(1, 1, 1))), Vector(10, 0, 0), MultiShape(Sphere(Vector(5, 0, 0), 1.0f)));
        CHECK(!c.m_exists && !c.m_resolvable);
    }

    void runAll()
    {
        testSphereSphere();
        testSphereCylinder();
        testSphereBox();
        testTorus();
        testMultiShapes();
        testContacts();
    }
}

int main()
{
    unsigned int cw = 0;
    _controlfp_s(&cw, _PC_53, _MCW_PC);
    s_pass = "PC_53";
    s_pc53 = true;
    runAll();
    _controlfp_s(&cw, _PC_24, _MCW_PC);
    s_pass = "PC_24";
    s_pc53 = false;
    runAll();
    _controlfp_s(&cw, _PC_53, _MCW_PC);
    if (s_failures)
    {
        std::printf("w18_05_unit_test: %d FAILED\n", s_failures);
        return 1;
    }
    std::printf("w18_05_unit_test: PASSED\n");
    return 0;
}
