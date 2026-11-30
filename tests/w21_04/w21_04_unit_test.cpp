// w21_04_unit_test.cpp -- behaviour worked out by hand:
//   MultiShape              the constructors from OrientedCylinder / YawedBox / OrientedBox, calcAvoidanceRadius,
//                           ShapeUtils::translate, getTransform_p2l, SimpleExtent::getCenter / getRadius (vtable slots 14 / 15)
//   Triangle3d              the named corners, setCornerA / B / C, the edge directions and lines, flip and isFacing
//   MultiFractal            operator==: 1e-5 tolerance per float, the fields that only count in some configurations
//   CrashReportInformation  addStaticText, addDynamicText, removeDynamicText, get
//   ObjectTemplate          the default createObject through the factory sharedObject installs
#include "CrashReportInformation.h"
#include "MultiFractal.h"
#include "MultiShape.h"
#include "ObjectTemplate.h"
#include "ShapeUtils.h"
#include "SimpleExtent.h"
#include "Tag.h"
#include "Transform.h"
#include "Triangle3d.h"
#include "Vector.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    int g_checks = 0;
    int g_failures = 0;

#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_STR(a, b) do { ++g_checks; const std::string _a = (a) ? (a) : "<null>", _b = (b); if (_a != _b) { ++g_failures; std::printf("FAIL %s:%d  '%s' vs '%s'\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); } } while (0)

    bool near(float a, float b, float tolerance = 1e-5f) { return std::fabs(a - b) <= tolerance * (1.0f + std::fabs(a) + std::fabs(b)); }
    bool nearV(const Vector &a, const Vector &b, float tolerance = 1e-5f) { return near(a.x, b.x, tolerance) && near(a.y, b.y, tolerance) && near(a.z, b.z, tolerance); }
    bool exactV(const Vector &a, const Vector &b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testMultiShapeConstructors()
    {
        std::printf("-- MultiShape constructors from the oriented records\n");
        {
            // upright cylinder: the side vector (-z, 0, x) vanishes, so axisX falls back to unitX; axisZ = unitX x unitY = unitZ
            const MultiShape s(OrientedCylinder(Vector(1.0f, 2.0f, 3.0f), Vector(0.0f, 1.0f, 0.0f), 2.0f, 6.0f));
            CHECK(s.getBaseType() == MultiShape::MSBT_Cylinder && s.getShapeType() == MultiShape::MST_OrientedCylinder);
            CHECK(exactV(s.getCenter(), Vector(1.0f, 5.0f, 3.0f)));
            CHECK(exactV(s.getAxisX(), Vector::unitX) && exactV(s.getAxisY(), Vector(0.0f, 1.0f, 0.0f)) && nearV(s.getAxisZ(), Vector::unitZ));
            CHECK(s.getExtentX() == 2.0f && s.getExtentY() == 3.0f && s.getExtentZ() == 2.0f);
        }
        {
            // a cylinder lying along +X: axisX = (0, 0, 1), axisZ = axisX x axisY = (0, 1, 0)
            const MultiShape s(OrientedCylinder(Vector(1.0f, 2.0f, 3.0f), Vector(1.0f, 0.0f, 0.0f), 1.5f, 4.0f));
            CHECK(exactV(s.getCenter(), Vector(3.0f, 2.0f, 3.0f)));
            CHECK(nearV(s.getAxisX(), Vector(0.0f, 0.0f, 1.0f)) && nearV(s.getAxisZ(), Vector(0.0f, 1.0f, 0.0f)));
            CHECK(s.getExtentX() == 1.5f && s.getExtentY() == 2.0f && s.getExtentZ() == 1.5f);
        }
        {
            // a tilted cylinder: an orthonormal frame, the middle of the axis as centre
            Vector axis(1.0f, 1.0f, 0.0f);
            axis.normalize();
            const MultiShape s(OrientedCylinder(Vector(0.0f, 0.0f, 0.0f), axis, 1.0f, 2.0f));
            CHECK(nearV(s.getCenter(), axis));
            CHECK(near(s.getAxisX().magnitude(), 1.0f) && near(s.getAxisZ().magnitude(), 1.0f));
            CHECK(near(s.getAxisX().dot(s.getAxisY()), 0.0f) && near(s.getAxisZ().dot(s.getAxisY()), 0.0f) && near(s.getAxisX().dot(s.getAxisZ()), 0.0f));
        }
        {
            YawedBox yaw;
            yaw.base = Vector(1.0f, 2.0f, 3.0f);
            yaw.axisX = Vector(1.0f, 0.0f, 0.0f);
            yaw.axisZ = Vector(0.0f, 0.0f, 1.0f);
            yaw.extentX = 2.0f;
            yaw.extentZ = 3.0f;
            yaw.height = 4.0f;
            const MultiShape s(yaw);
            CHECK(s.getBaseType() == MultiShape::MSBT_Box && s.getShapeType() == MultiShape::MST_YawedBox);
            CHECK(exactV(s.getCenter(), Vector(1.0f, 4.0f, 3.0f)) && exactV(s.getAxisY(), Vector::unitY));
            CHECK(s.getExtentX() == 2.0f && s.getExtentY() == 2.0f && s.getExtentZ() == 3.0f);
            // the record the shape gives back is the one it was made from
            const YawedBox back = s.getYawedBox();
            CHECK(exactV(back.base, yaw.base) && back.extentX == 2.0f && back.extentZ == 3.0f && back.height == 4.0f);
        }
        {
            const OrientedBox box(Vector(1.0f, 2.0f, 3.0f), Vector(1.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f), Vector(0.0f, 0.0f, 1.0f), 4.0f, 5.0f, 6.0f);
            const MultiShape s(box);
            CHECK(s.getBaseType() == MultiShape::MSBT_Box && s.getShapeType() == MultiShape::MST_OrientedBox);
            CHECK(exactV(s.getCenter(), box.center) && exactV(s.getAxisX(), box.axisX) && exactV(s.getAxisY(), box.axisY) && exactV(s.getAxisZ(), box.axisZ));
            CHECK(s.getExtentX() == 4.0f && s.getExtentY() == 5.0f && s.getExtentZ() == 6.0f);
        }
    }

    void testAvoidanceRadius()
    {
        std::printf("-- MultiShape::calcAvoidanceRadius\n");
        const Vector c(10.0f, 20.0f, 30.0f);
        const Vector x(1.0f, 0.0f, 0.0f), y(0.0f, 1.0f, 0.0f), z(0.0f, 0.0f, 1.0f);
        CHECK(MultiShape(MultiShape::MSBT_Sphere, MultiShape::MST_Sphere, c, x, y, z, 7.0f, 7.0f, 7.0f).calcAvoidanceRadius() == 7.0f);
        CHECK(MultiShape(MultiShape::MSBT_Cylinder, MultiShape::MST_Cylinder, c, x, y, z, 5.0f, 9.0f, 5.0f).calcAvoidanceRadius() == 5.0f);
        // boxes: the planar half diagonal sqrt(3^2 + 4^2)
        CHECK(near(MultiShape(MultiShape::MSBT_Box, MultiShape::MST_AxialBox, c, x, y, z, 3.0f, 8.0f, 4.0f).calcAvoidanceRadius(), 5.0f));
        CHECK(near(MultiShape(MultiShape::MSBT_Box, MultiShape::MST_YawedBox, c, x, y, z, 3.0f, 8.0f, 4.0f).calcAvoidanceRadius(), 5.0f));
        // an upright oriented cylinder: max(|0 + 1 * eY|, sqrt(eX^2 + eY^2)) = sqrt(9 + 16)
        CHECK(near(MultiShape(MultiShape::MSBT_Cylinder, MultiShape::MST_OrientedCylinder, c, x, y, z, 3.0f, 4.0f, 3.0f).calcAvoidanceRadius(), 5.0f));
        // lying along X: sinTheta = 0, the planar length of the axis is 1: radius eX
        CHECK(near(MultiShape(MultiShape::MSBT_Cylinder, MultiShape::MST_OrientedCylinder, c, y, x, z, 3.0f, 4.0f, 3.0f).calcAvoidanceRadius(), 3.0f));
        // an axis aligned oriented box: every upper corner is sqrt(eX^2 + eZ^2) from the Y axis
        CHECK(near(MultiShape(MultiShape::MSBT_Box, MultiShape::MST_OrientedBox, c, x, y, z, 1.0f, 2.0f, 3.0f).calcAvoidanceRadius(), std::sqrt(10.0f)));
        // the same box turned 45 degrees about Z (tilted): the farthest upper corner decides
        {
            const float h = std::sqrt(0.5f);
            const Vector ax(h, h, 0.0f), ay(-h, h, 0.0f);
            const float r = MultiShape(MultiShape::MSBT_Box, MultiShape::MST_OrientedBox, c, ax, ay, z, 1.0f, 2.0f, 3.0f).calcAvoidanceRadius();
            // corners Y +- X +- Z with X = (h, h, 0), Y = (-2h, 2h, 0): planar parts (x, z): (-h, +-3), (-3h, +-3) -> the largest is sqrt(9h^2 + 9)
            CHECK(near(r, std::sqrt(9.0f * h * h + 9.0f)));
        }
        // invalid shape types answer 0
        CHECK(MultiShape(MultiShape::MSBT_Invalid, MultiShape::MST_Invalid, c, x, y, z, 3.0f, 4.0f, 5.0f).calcAvoidanceRadius() == 0.0f);

        // SimpleExtent forwards it (vtable slot 15) and answers its centre (slot 14)
        const SimpleExtent extent(MultiShape(MultiShape::MSBT_Box, MultiShape::MST_AxialBox, c, x, y, z, 3.0f, 8.0f, 4.0f));
        const BaseExtent &base = extent;
        CHECK(near(base.getRadius(), 5.0f));
        CHECK(exactV(base.getCenter(), c));
    }

    void testTranslateAndInverse()
    {
        std::printf("-- ShapeUtils::translate / getTransform_p2l\n");
        const MultiShape s(MultiShape::MSBT_Box, MultiShape::MST_OrientedBox, Vector(1.0f, 2.0f, 3.0f), Vector(1.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f),
                           Vector(0.0f, 0.0f, 1.0f), 4.0f, 5.0f, 6.0f);
        const MultiShape moved = ShapeUtils::translate(s, Vector(10.0f, -20.0f, 0.5f));
        CHECK(exactV(moved.getCenter(), Vector(11.0f, -18.0f, 3.5f)));
        CHECK(moved.getBaseType() == s.getBaseType() && moved.getShapeType() == s.getShapeType());
        CHECK(exactV(moved.getAxisX(), s.getAxisX()) && exactV(moved.getAxisY(), s.getAxisY()) && exactV(moved.getAxisZ(), s.getAxisZ()));
        CHECK(moved.getExtentX() == 4.0f && moved.getExtentY() == 5.0f && moved.getExtentZ() == 6.0f);

        // a rotated shape: p2l after l2p is the identity on points
        const float h = std::sqrt(0.5f);
        const MultiShape t(MultiShape::MSBT_Box, MultiShape::MST_OrientedBox, Vector(5.0f, -3.0f, 8.0f), Vector(h, 0.0f, h), Vector(0.0f, 1.0f, 0.0f), Vector(-h, 0.0f, h), 1.0f, 2.0f, 3.0f);
        const Transform l2p = t.getTransform_l2p();
        const Transform p2l = t.getTransform_p2l();
        const Vector probes[3] = { Vector(0.0f, 0.0f, 0.0f), Vector(1.0f, 2.0f, 3.0f), Vector(-4.0f, 0.5f, 9.0f) };
        for (int i = 0; i < 3; ++i)
            CHECK(nearV(p2l.rotateTranslate_l2p(l2p.rotateTranslate_l2p(probes[i])), probes[i], 1e-4f));
        CHECK(nearV(p2l.rotateTranslate_l2p(t.getCenter()), Vector(0.0f, 0.0f, 0.0f), 1e-4f));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testTriangle()
    {
        std::printf("-- Triangle3d\n");
        const Vector a(0.0f, 0.0f, 0.0f), b(1.0f, 0.0f, 0.0f), c(0.0f, 0.0f, 1.0f);
        Triangle3d t(a, b, c);
        CHECK(nearV(t.getNormal(), Vector(0.0f, -1.0f, 0.0f)));       // clockwise winding: (B - A) x (C - B) = (0, -1, 0)
        CHECK(&t.getCornerA() == &t.getCorner(0) && &t.getCornerB() == &t.getCorner(1) && &t.getCornerC() == &t.getCorner(2));
        CHECK(exactV(t.getCornerB(), b) && exactV(t.getCornerC(), c));

        CHECK(exactV(t.getEdgeDir0(), Vector(1.0f, 0.0f, 0.0f)));
        CHECK(exactV(t.getEdgeDir1(), Vector(-1.0f, 0.0f, 1.0f)));
        CHECK(exactV(t.getEdgeDir2(), Vector(0.0f, 0.0f, -1.0f)));
        for (int i = 0; i < 3; ++i)
        {
            const Line3d line = t.getEdgeLine(i);
            CHECK(exactV(line.getPoint(), t.getCorner(i)));
            CHECK(exactV(line.getNormal(), t.getEdgeDir(i)));
        }
        CHECK(exactV(t.getEdgeLine0().getPoint(), a) && exactV(t.getEdgeLine0().getNormal(), t.getEdgeDir0()));
        CHECK(exactV(t.getEdgeLine1().getPoint(), b) && exactV(t.getEdgeLine1().getNormal(), t.getEdgeDir1()));
        CHECK(exactV(t.getEdgeLine2().getPoint(), c) && exactV(t.getEdgeLine2().getNormal(), t.getEdgeDir2()));
        // the three edge directions close the triangle
        const Vector sum(t.getEdgeDir0().x + t.getEdgeDir1().x + t.getEdgeDir2().x, t.getEdgeDir0().y + t.getEdgeDir1().y + t.getEdgeDir2().y,
                         t.getEdgeDir0().z + t.getEdgeDir1().z + t.getEdgeDir2().z);
        CHECK(exactV(sum, Vector(0.0f, 0.0f, 0.0f)));

        CHECK(t.isFacing(Vector(0.0f, -1.0f, 0.0f)));
        CHECK(!t.isFacing(Vector(0.0f, 1.0f, 0.0f)));
        CHECK(!t.isFacing(Vector(1.0f, 0.0f, 0.0f)));                 // perpendicular: the dot product is not greater than 0
        CHECK(!t.isFacing(Vector(std::nanf(""), -1.0f, 0.0f)));

        // flip swaps B and C and leaves the stored normal alone; the next setCorner recomputes it, now pointing the other way
        t.flip();
        CHECK(exactV(t.getCornerB(), c) && exactV(t.getCornerC(), b));
        CHECK(nearV(t.getNormal(), Vector(0.0f, -1.0f, 0.0f)));
        t.setCornerA(a);
        CHECK(nearV(t.getNormal(), Vector(0.0f, 1.0f, 0.0f)));

        // the setters store the corner and recompute the normal
        Triangle3d u(a, b, c);
        u.setCornerC(Vector(0.0f, 0.0f, 2.0f));
        CHECK(exactV(u.getCornerC(), Vector(0.0f, 0.0f, 2.0f)) && nearV(u.getNormal(), Vector(0.0f, -1.0f, 0.0f)));
        u.setCornerB(Vector(0.0f, 1.0f, 0.0f));
        CHECK(exactV(u.getCornerB(), Vector(0.0f, 1.0f, 0.0f)) && std::fabs(u.getNormal().magnitude() - 1.0f) < 1e-5f && near(u.getNormal().dot(Vector(1.0f, 0.0f, 0.0f)), 1.0f));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    swg::terrain::MultiFractal makeFractal(int octaves = 3)
    {
        swg::terrain::MultiFractal f;
        f.setSeed(5);
        f.setScale(0.01f, 0.02f);
        f.setOffset(0.5f, 0.25f);
        f.setNumberOfOctaves(octaves);
        f.setFrequency(4.0f);
        f.setAmplitude(0.5f);
        f.setBias(false, 0.5f);
        f.setGain(false, 0.7f);
        f.setCombinationRule(swg::terrain::MultiFractal::CR_add);
        return f;
    }

    void testFractalEquality()
    {
        std::printf("-- MultiFractal::operator==\n");
        using swg::terrain::MultiFractal;
        MultiFractal a = makeFractal();
        MultiFractal b = makeFractal();
        CHECK(a == b);
        b.setScale(0.01f + 5e-6f, 0.02f);
        CHECK(a == b);                                // within 1e-5
        b.setScale(0.01f + 2e-5f, 0.02f);
        CHECK(!(a == b));                             // beyond it
        b = makeFractal();
        b.setOffset(0.5f, 0.25f + 5e-6f);
        CHECK(a == b);
        b.setOffset(0.5f, 0.25f - 3e-5f);
        CHECK(!(a == b));

        // frequency and amplitude only count with more than one octave
        MultiFractal one = makeFractal(1), oneOther = makeFractal(1);
        oneOther.setFrequency(5.0f);
        oneOther.setAmplitude(0.25f);
        CHECK(one == oneOther);
        MultiFractal many = makeFractal(3), manyOther = makeFractal(3);
        manyOther.setFrequency(5.0f);
        CHECK(!(many == manyOther));
        manyOther = makeFractal(3);
        manyOther.setAmplitude(0.25f);
        CHECK(!(many == manyOther));
        CHECK(!(makeFractal(1) == makeFractal(2)));   // the octave count itself

        // bias and gain only count when enabled
        MultiFractal p = makeFractal(), q = makeFractal();
        q.setBias(false, 0.9f);
        q.setGain(false, 0.1f);
        CHECK(p == q);
        p.setBias(true, 0.5f);
        CHECK(!(p == q));                             // the flag
        q.setBias(true, 0.5f);
        CHECK(p == q);
        q.setBias(true, 0.6f);
        CHECK(!(p == q));
        q.setBias(true, 0.5f);
        p.setGain(true, 0.7f);
        q.setGain(true, 0.7f + 1e-6f);
        CHECK(p == q);
        q.setGain(true, 0.8f);
        CHECK(!(p == q));

        // rule and seed
        MultiFractal r = makeFractal();
        r.setCombinationRule(MultiFractal::CR_multiply);
        CHECK(!(a == r));
        MultiFractal s = makeFractal();
        s.setSeed(6);
        CHECK(!(a == s));

        // a NaN anywhere fails the comparison
        MultiFractal n = makeFractal();
        n.setScale(std::nanf(""), 0.02f);
        CHECK(!(a == n));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testCrashReportInformation()
    {
        std::printf("-- CrashReportInformation\n");
        CrashReportInformation::clear();
        CHECK(CrashReportInformation::get(0) == 0);
        CrashReportInformation::addStaticText("GameFeatureBits: %s\n", "1011");
        CrashReportInformation::addStaticText("Contact: %d\n", 1);
        CHECK_STR(CrashReportInformation::get(0), "GameFeatureBits: 1011\n");
        CHECK_STR(CrashReportInformation::get(1), "Contact: 1\n");
        CHECK(CrashReportInformation::get(2) == 0);

        // the dynamic lines are the caller's own buffers: the report shows what they hold when it is written
        char cluster[32] = "Cluster: unknown\n";
        char user[32] = "User: 7 unknown\n";
        CrashReportInformation::addDynamicText(cluster);
        CrashReportInformation::addDynamicText(user);
        CHECK(CrashReportInformation::get(2) == cluster && CrashReportInformation::get(3) == user);
        std::strcpy(cluster, "Cluster: bria\n");
        CHECK_STR(CrashReportInformation::get(2), "Cluster: bria\n");
        // a static line added later still comes before the dynamic ones
        CrashReportInformation::addStaticText("Late");
        CHECK_STR(CrashReportInformation::get(2), "Late");
        CHECK(CrashReportInformation::get(3) == cluster && CrashReportInformation::get(4) == user && CrashReportInformation::get(5) == 0);

        // removal takes the first entry of that pointer and moves the rest down
        char stranger[8] = "x";
        CrashReportInformation::removeDynamicText(stranger);           // not registered: nothing changes
        CHECK(CrashReportInformation::get(3) == cluster && CrashReportInformation::get(4) == user);
        CrashReportInformation::removeDynamicText(cluster);
        CHECK(CrashReportInformation::get(3) == user && CrashReportInformation::get(4) == 0);

        // a long formatted line is cut to the 256 byte buffer (255 characters)
        const std::string longText(400, 'z');
        CrashReportInformation::addStaticText("%s", longText.c_str());
        CHECK(CrashReportInformation::get(3) != 0 && std::strlen(CrashReportInformation::get(3)) == 255);

        CrashReportInformation::remove();                              // the exit chain callback
        CHECK(CrashReportInformation::get(0) == 0);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    class TestTemplate : public ObjectTemplate
    {
    public:
        explicit TestTemplate(const std::string &name) : ObjectTemplate(name) {}
        virtual Tag getId() const { return TAG_STR("TEST"); }
    protected:
        virtual void load(Iff &) {}
    };

    const ObjectTemplate *g_factoryTemplate = nullptr;
    Object *fakeFactory(const ObjectTemplate *objectTemplate)
    {
        g_factoryTemplate = objectTemplate;
        return reinterpret_cast<Object *>(static_cast<uintptr_t>(0x1234));
    }

    void testDefaultCreateObject()
    {
        std::printf("-- ObjectTemplate::createObject (default)\n");
        TestTemplate *const t = new TestTemplate("object/test/template.iff");
        ObjectTemplate::setDefaultObjectFactory(0);
        CHECK(t->createObject() == 0);                                 // no factory installed: UNIMPLEMENTED is logged and nothing is made
        ObjectTemplate::setDefaultObjectFactory(&fakeFactory);
        Object *const made = t->createObject();
        CHECK(made == reinterpret_cast<Object *>(static_cast<uintptr_t>(0x1234)) && g_factoryTemplate == t);
        ObjectTemplate::setDefaultObjectFactory(0);
        // the template is leaked on purpose: a reference counted DataResource owned by the template list in the real program
    }
}

int main()
{
    testMultiShapeConstructors();
    testAvoidanceRadius();
    testTranslateAndInverse();
    testTriangle();
    testFractalEquality();
    testCrashReportInformation();
    testDefaultCreateObject();
    std::printf("w21_04_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
