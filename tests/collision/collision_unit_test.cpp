// collision_unit_test.cpp -- behavioural tests of the sharedCollision extent classes on hand-built inputs.
// The expected values are derived by hand from the logic of the original (each case names the original function); the
// implementation is never compared with itself.
#include "BoxExtent.h"
#include "ComponentExtent.h"
#include "CylinderExtent.h"
#include "DetailExtent.h"
#include "Extent.h"
#include "ExtentList.h"
#include "CollisionIff.h"
#include "Containment3d.h"
#include "Intersect3d.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "PerThreadData.h"
#include "BoxTree.h"
#include "Bresenham.h"
#include "CollisionBuckets.h"
#include "ContactPoint.h"
#include "MeshExtent.h"
#include "MultiShape.h"
#include "SetupSharedCollision.h"
#include "SimpleExtent.h"
#include "TriangleTests.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static int s_failures = 0;
static int s_checks = 0;

#define CHECK(cond)                                                                                  \
    do                                                                                               \
    {                                                                                                \
        ++s_checks;                                                                                  \
        if (!(cond))                                                                                 \
        {                                                                                            \
            ++s_failures;                                                                            \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                              \
        }                                                                                            \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                                        \
    do                                                                                               \
    {                                                                                                \
        ++s_checks;                                                                                  \
        if (!(std::fabs(static_cast<double>(a) - static_cast<double>(b)) <= (eps)))                  \
        {                                                                                            \
            ++s_failures;                                                                            \
            std::printf("FAIL %s:%d  %s (%g) != %s (%g)\n", __FILE__, __LINE__, #a, static_cast<double>(a), #b, static_cast<double>(b)); \
        }                                                                                            \
    } while (0)

// ---- tiny IFF writer (big-endian sizes, little-endian payload) -------------------------------------------------
typedef std::vector<unsigned char> Bytes;
static void putTag(Bytes &b, Tag t) { for (int i = 3; i >= 0; --i) b.push_back(static_cast<unsigned char>(t >> (8 * i))); }
static void putU32be(Bytes &b, unsigned v) { for (int i = 3; i >= 0; --i) b.push_back(static_cast<unsigned char>(v >> (8 * i))); }
static void putFloat(Bytes &b, float f) { unsigned u; std::memcpy(&u, &f, 4); for (int i = 0; i < 4; ++i) b.push_back(static_cast<unsigned char>(u >> (8 * i))); }
static Bytes chunk(Tag tag, const Bytes &payload) { Bytes b; putTag(b, tag); putU32be(b, static_cast<unsigned>(payload.size())); b.insert(b.end(), payload.begin(), payload.end()); return b; }
static Bytes form(Tag name, const Bytes &children) { Bytes b; putTag(b, TAG_FORM); putU32be(b, static_cast<unsigned>(children.size() + 4)); putTag(b, name); b.insert(b.end(), children.begin(), children.end()); return b; }
static Bytes cat(const Bytes &a, const Bytes &b) { Bytes r = a; r.insert(r.end(), b.begin(), b.end()); return r; }
static Bytes vec3(float x, float y, float z) { Bytes b; putFloat(b, x); putFloat(b, y); putFloat(b, z); return b; }

static const Tag T0000 = TAG_STR("0000");
static const Tag T0001 = TAG_STR("0001");

static Bytes exspBytes(float x, float y, float z, float r)    // FORM EXSP > 0001 > SPHR
{
    Bytes p = vec3(x, y, z); putFloat(p, r);
    return form(TAG(E, X, S, P), form(T0001, chunk(TAG(S, P, H, R), p)));
}
static Bytes exbxBytes(const Vector &mn, const Vector &mx, const Bytes &exsp)   // FORM EXBX > 0001 > { EXSP, BOX }
{
    Bytes box = vec3(mx.x, mx.y, mx.z); const Bytes lo = vec3(mn.x, mn.y, mn.z); box.insert(box.end(), lo.begin(), lo.end());
    return form(TAG(E, X, B, X), form(T0001, cat(exsp, chunk(TAG_STR("BOX "), box))));
}
static Bytes xcylBytes(float x, float y, float z, float r, float h)
{
    Bytes p = vec3(x, y, z); putFloat(p, r); putFloat(p, h);
    return form(TAG(X, C, Y, L), form(T0000, chunk(TAG(C, Y, L, N), p)));
}
static Bytes compositeBytes(Tag outer, const Bytes &children)   // FORM <outer> > 0000 > CPST > 0000 > children
{
    return form(outer, form(T0000, form(TAG(C, P, S, T), form(T0000, children))));
}

static Extent *loadFrom(const Bytes &bytes)
{
    Iff iff(bytes);
    return ExtentList::create(iff);
}

// ----------------------------------------------------------------------------------------------------------------
static void testExtent()
{
    Extent e(Sphere(Vector(1, 2, 3), 2.0f));
    CHECK(e.getType() == ET_Sphere);
    CHECK(e.getReferenceCount() == 0);
    CHECK(e.contains(Vector(1, 2, 3)));
    CHECK(e.contains(Vector(2, 2, 3)));                 // inside
    CHECK(e.contains(Vector(3, 2, 3)));                 // exactly on the surface: dist^2 == r^2 -> contained
    CHECK(!e.contains(Vector(3.01f, 2, 3)));
    CHECK(e.contains(Vector(1, 2, 3), Vector(2, 2, 3)));
    CHECK(!e.contains(Vector(1, 2, 3), Vector(10, 2, 3)));

    // realIntersect: a segment from x=-5 to x=5 through a unit sphere at the origin hits at x=-1
    Extent unit(Sphere(Vector(0, 0, 0), 1.0f));
    Vector normal; float t = -1;
    CHECK(unit.intersect(Vector(-5, 0, 0), Vector(5, 0, 0), &normal, &t));
    CHECK_NEAR(t, 0.4f, 1e-6);
    CHECK_NEAR(normal.x, -1.0f, 1e-6);
    CHECK(!unit.intersect(Vector(-5, 2, 0), Vector(5, 2, 0)));
    CHECK(!unit.intersect(Vector(-5, 0, 0), Vector(-3, 0, 0)));            // segment ends before the sphere
    // begin inside: time 0 and the normal points out of the centre
    CHECK(unit.intersect(Vector(0.5f, 0, 0), Vector(5, 0, 0), &normal, &t));
    CHECK(t == 0.0f);
    CHECK_NEAR(normal.x, 1.0f, 1e-6);
    // degenerate (zero length) segment: inside -> hit with time 0, outside -> miss
    CHECK(unit.intersect(Vector(0.5f, 0, 0), Vector(0.5f, 0, 0), &normal, &t));
    CHECK(t == 0.0f);
    CHECK(!unit.intersect(Vector(3, 0, 0), Vector(3, 0, 0)));

    // ranged intersection
    const Range line = unit.rangedIntersect(Line3d(Vector(-5, 0, 0), Vector(1, 0, 0)));
    CHECK_NEAR(line.getMin(), 4.0f, 1e-5); CHECK_NEAR(line.getMax(), 6.0f, 1e-5);
    const Range ray = unit.rangedIntersect(Ray3d(Vector(0, 0, 0), Vector(1, 0, 0)));     // starts inside: clamp the min to 0
    CHECK_NEAR(ray.getMin(), 0.0f, 1e-6); CHECK_NEAR(ray.getMax(), 1.0f, 1e-5);
    const Range seg = unit.rangedIntersect(Segment3d(Vector(-5, 0, 0), Vector(5, 0, 0)));
    CHECK_NEAR(seg.getMin(), 0.4f, 1e-5); CHECK_NEAR(seg.getMax(), 0.6f, 1e-5);
    const Range miss = unit.rangedIntersect(Line3d(Vector(-5, 3, 0), Vector(1, 0, 0)));
    CHECK(miss.getMax() < miss.getMin());

    // clone / copy / transform / bounds
    BaseExtent *clone = e.clone();
    CHECK(clone->getBoundingSphere().getRadius() == 2.0f);
    CHECK(clone->getCenter() == Vector(1, 2, 3));
    CHECK(clone->getRadius() == 2.0f);
    CHECK(clone->validate());
    Extent target;
    target.copy(&e);
    CHECK(target.getSphere() == e.getSphere());
    Transform tform;
    tform.setPosition_p(10, 0, 0);
    target.transform(&e, tform, 2.0f);                   // scale first (x2) then move: centre (2,4,6)+(10,0,0), radius 4
    CHECK_NEAR(target.getSphere().getCenter().x, 12.0f, 1e-6);
    CHECK_NEAR(target.getSphere().getCenter().y, 4.0f, 1e-6);
    CHECK_NEAR(target.getSphere().getRadius(), 4.0f, 1e-6);
    const AxialBox box = e.getBoundingBox();
    CHECK(box.getMin() == Vector(-1, 0, 1) && box.getMax() == Vector(3, 4, 5));
    delete clone;

    // reference counting through ExtentList
    const Extent *counted = ExtentList::fetch(new Extent(Sphere(Vector(0, 0, 0), 1.0f)));
    CHECK(counted->getReferenceCount() == 1);
    ExtentList::fetch(counted);
    CHECK(counted->getReferenceCount() == 2);
    ExtentList::release(counted);
    CHECK(counted->getReferenceCount() == 1);
    ExtentList::release(counted);                         // count drops to 0 -> deleted
    ExtentList::release(nullptr);
    CHECK(ExtentList::fetch(static_cast<const Extent *>(nullptr)) == nullptr);
}

static void testLoading()
{
    // EXSP version 0001 (SPHR) and 0000 (CNTR + RADI)
    {
        Extent *e = loadFrom(exspBytes(1, 2, 3, 4));
        CHECK(e && e->getSphere().getCenter() == Vector(1, 2, 3) && e->getSphere().getRadius() == 4.0f);
        delete e;
        Bytes cntr = chunk(TAG(C, N, T, R), vec3(5, 6, 7)); Bytes radi; putFloat(radi, 9.0f);
        Bytes old = form(TAG(E, X, S, P), form(T0000, cat(cntr, chunk(TAG(R, A, D, I), radi))));
        e = loadFrom(old);
        CHECK(e && e->getSphere().getCenter() == Vector(5, 6, 7) && e->getSphere().getRadius() == 9.0f);
        delete e;
    }
    // EXBX
    {
        const Bytes bytes = exbxBytes(Vector(-1, -2, -3), Vector(1, 2, 3), exspBytes(0, 0, 0, 3.75f));
        Extent *e = loadFrom(bytes);
        BoxExtent *box = dynamic_cast<BoxExtent *>(e);
        CHECK(box != nullptr);
        if (box)
        {
            CHECK(box->getType() == ET_Box);
            CHECK(box->getMin() == Vector(-1, -2, -3) && box->getMax() == Vector(1, 2, 3));
            CHECK(box->getSphere().getRadius() == 3.75f);
            CHECK(box->contains(Vector(0.5f, 0.5f, 0.5f)));
            CHECK(!box->contains(Vector(1.5f, 0, 0)));
            CHECK(box->getRight() == 1.0f && box->getTop() == 2.0f && box->getFront() == 3.0f);
            CHECK(box->getLeft() == -1.0f && box->getBottom() == -2.0f && box->getBack() == -3.0f);
        }
        delete e;
        // inside-out box: replaced by the unit box, sphere centre zero, radius sqrt(3)
        const Bytes bad = exbxBytes(Vector(5, 5, 5), Vector(1, 1, 1), exspBytes(9, 9, 9, 9));
        e = loadFrom(bad);
        box = dynamic_cast<BoxExtent *>(e);
        CHECK(box && box->getMin() == Vector(-1, -1, -1) && box->getMax() == Vector(1, 1, 1));
        CHECK(box && box->getSphere().getCenter() == Vector(0, 0, 0));
        CHECK(box && box->getSphere().getRadius() == static_cast<float>(std::sqrt(3.0)));
        delete e;
    }
    // XCYL
    {
        Extent *e = loadFrom(xcylBytes(1, 2, 3, 4, 5));
        CylinderExtent *c = dynamic_cast<CylinderExtent *>(e);
        CHECK(c && c->getType() == ET_Cylinder);
        if (c)
        {
            CHECK(c->getCylinder().getBase() == Vector(1, 2, 3) && c->getCylinder().getRadius() == 4.0f && c->getCylinder().getHeight() == 5.0f);
            CHECK(c->contains(Vector(1, 3, 3)));
            CHECK(!c->contains(Vector(1, 8, 3)));              // above the top (y 2..7)
            CHECK(!c->contains(Vector(6, 3, 3)));              // outside the radius
            CHECK(c->contains(Vector(5, 3, 3)));               // exactly on the tube: boundary counts as contained
            const AxialBox b = c->getBoundingBox();
            CHECK(b.getMin() == Vector(-3, 2, -1) && b.getMax() == Vector(5, 7, 7));
            const Sphere s = c->getBoundingSphere();
            CHECK(s.getCenter() == Vector(1, 4.5f, 3));
            CHECK_NEAR(s.getRadius(), std::sqrt(16.0 + 6.25), 1e-6);
        }
        delete e;
    }
    // FORM NULL -> no extent, form skipped
    {
        const Bytes nullForm = form(TAG(N, U, L, L), Bytes());
        Iff iff(cat(nullForm, exspBytes(0, 0, 0, 1)));
        CHECK(ExtentList::create(iff) == nullptr);
        Extent *e = ExtentList::create(iff);
        CHECK(e != nullptr);
        delete e;
        CHECK(iff.atEndOfForm());
    }
    // unbound tag -> NULL, unsupported version -> fatal
    {
        Iff iff(form(TAG(Z, Z, Z, Z), Bytes()));
        CHECK(ExtentList::create(iff) == nullptr);
        bool threw = false;
        try { Iff bad(form(TAG(E, X, S, P), form(TAG_STR("0009"), Bytes()))); delete ExtentList::create(bad); }
        catch (const FatalException &) { threw = true; }
        CHECK(threw);
    }
    // strict consumption mode catches trailing junk
    {
        CollisionIff::strictConsumption() = true;
        Bytes p = vec3(0, 0, 0); putFloat(p, 1.0f); putFloat(p, 99.0f);          // one float too many in SPHR
        Bytes junk = form(TAG(E, X, S, P), form(T0001, chunk(TAG(S, P, H, R), p)));
        bool threw = false;
        try { Iff iff(junk); delete ExtentList::create(iff); } catch (const FatalException &) { threw = true; }
        CHECK(threw);
        CollisionIff::strictConsumption() = false;
    }
}

static void testBoxGeometry()
{
    BoxExtent box(Vector(-1, -1, -1), Vector(1, 1, 1), Sphere(Vector(0, 0, 0), 1.7320508f));
    Vector n; float t;
    CHECK(box.intersect(Vector(-5, 0, 0), Vector(5, 0, 0), &n, &t));
    CHECK_NEAR(t, 0.4f, 1e-6);
    CHECK(n == Vector(-1, 0, 0));
    CHECK(box.intersect(Vector(0, 5, 0), Vector(0, -5, 0), &n, &t));
    CHECK(n == Vector(0, 1, 0));
    CHECK(!box.intersect(Vector(-5, 1.5f, 0), Vector(5, 1.5f, 0)));
    CHECK(!box.intersect(Vector(-5, 0, 0), Vector(-2, 0, 0)));
    CHECK(box.intersect(Vector(0, 0, 0), Vector(5, 0, 0), &n, &t));           // origin inside
    CHECK(t == 0.0f && n == Vector(-1, 0, 0));                                  // normal of the wall that is exited, negated
    const Range r = box.rangedIntersect(Line3d(Vector(-5, 0, 0), Vector(1, 0, 0)));
    CHECK_NEAR(r.getMin(), 4.0f, 1e-6); CHECK_NEAR(r.getMax(), 6.0f, 1e-6);
    const Range rs = box.rangedIntersect(Segment3d(Vector(-5, 0, 0), Vector(5, 0, 0)));
    CHECK_NEAR(rs.getMin(), 0.4f, 1e-6); CHECK_NEAR(rs.getMax(), 0.6f, 1e-6);
    // grow / setBox recompute the sphere
    BoxExtent g;
    g.grow(Vector(0, 0, 0), false);
    g.grow(Vector(2, 4, 4), true);
    CHECK(g.getMin() == Vector(0, 0, 0) && g.getMax() == Vector(2, 4, 4));
    CHECK(g.getSphere().getCenter() == Vector(1, 2, 2));
    CHECK_NEAR(g.getSphere().getRadius(), 3.0f, 1e-6);
    BaseExtent *c = g.clone();
    CHECK(c->getBoundingBox().getMax() == Vector(2, 4, 4));
    CHECK(c->getBoundingSphere().getRadius() == 0.0f);          // clone copies only the box
    delete c;
    g.setNegative();
    CHECK(g.getMin() == Vector::maxXYZ && g.getMax() == Vector::negativeMaxXYZ);
}

static void testComposites()
{
    const Bytes a = exbxBytes(Vector(0, 0, 0), Vector(1, 1, 1), exspBytes(0.5f, 0.5f, 0.5f, 0.9f));
    const Bytes b = exbxBytes(Vector(4, 0, 0), Vector(5, 1, 1), exspBytes(4.5f, 0.5f, 0.5f, 0.9f));
    {
        Extent *e = loadFrom(compositeBytes(TAG(C, M, P, T), cat(a, b)));
        ComponentExtent *comp = dynamic_cast<ComponentExtent *>(e);
        CHECK(comp && comp->getType() == ET_Component && comp->getExtentCount() == 2);
        if (comp)
        {
            CHECK(comp->contains(Vector(0.5f, 0.5f, 0.5f)));
            CHECK(comp->contains(Vector(4.5f, 0.5f, 0.5f)));
            CHECK(!comp->contains(Vector(2.5f, 0.5f, 0.5f)));
            CHECK(comp->getBoundingBox().getMin() == Vector(0, 0, 0) && comp->getBoundingBox().getMax() == Vector(5, 1, 1));
            Vector n; float t;
            CHECK(comp->intersect(Vector(-1, 0.5f, 0.5f), Vector(6, 0.5f, 0.5f), &n, &t));    // nearest hit: first box
            CHECK_NEAR(t, 1.0 / 7.0, 1e-6);
            const Range r = comp->rangedIntersect(Line3d(Vector(-1, 0.5f, 0.5f), Vector(1, 0, 0)));
            CHECK_NEAR(r.getMin(), 1.0f, 1e-6); CHECK_NEAR(r.getMax(), 6.0f, 1e-6);           // enclose of [1,2] and [5,6]
            BaseExtent *cl = comp->clone();
            CHECK(cl->getType() == ET_Component && static_cast<CompositeExtent *>(cl)->getExtentCount() == 2);
            delete cl;
        }
        delete e;
    }
    {
        // detail: coarse box first, then the finer boxes; contains() needs every level
        const Bytes coarse = exbxBytes(Vector(0, 0, 0), Vector(5, 1, 1), exspBytes(2.5f, 0.5f, 0.5f, 2.6f));
        Extent *e = loadFrom(compositeBytes(TAG(D, T, A, L), cat(coarse, a)));
        DetailExtent *det = dynamic_cast<DetailExtent *>(e);
        CHECK(det && det->getType() == ET_Detail && det->getExtentCount() == 2);
        if (det)
        {
            CHECK(det->contains(Vector(0.5f, 0.5f, 0.5f)));
            CHECK(!det->contains(Vector(4.5f, 0.5f, 0.5f)));          // inside the coarse box but not the fine one
            Vector n; float t;
            CHECK(det->intersect(Vector(-1, 0.5f, 0.5f), Vector(6, 0.5f, 0.5f), &n, &t));    // child 0 is only a pre-test
            CHECK_NEAR(t, 1.0 / 7.0, 1e-6);
            CHECK(!det->intersect(Vector(3, 3, 0.5f), Vector(6, 3, 0.5f)));
            CHECK(DetailExtent::countExtents(det) == 2);
            CHECK(det->validate() == false);                          // leaf counts 1 and 1 are not strictly increasing
        }
        delete e;
    }
}

static void testContainmentPrimitives()
{
    // TestRangeRange / ComposeAxisTests: exhaustive tables
    CHECK(Containment1d::TestRangeRange(Range(0, 1), Range(2, 3)) == CR_Outside);
    CHECK(Containment1d::TestRangeRange(Range(0, 2), Range(2, 3)) == CR_TouchingOutside);
    CHECK(Containment1d::TestRangeRange(Range(2, 2), Range(2, 3)) == CR_Boundary);
    CHECK(Containment1d::TestRangeRange(Range(2.5f, 2.6f), Range(2, 3)) == CR_Inside);
    CHECK(Containment1d::TestRangeRange(Range(2, 2.6f), Range(2, 3)) == CR_TouchingInside);
    CHECK(Containment1d::TestRangeRange(Range(1, 2.6f), Range(2, 3)) == CR_Overlap);
    CHECK(Containment1d::TestRangeRange(Range(2.5f, 3), Range(2, 3)) == CR_TouchingInside);
    CHECK(Containment1d::TestRangeRange(Range(3, 4), Range(2, 3)) == CR_TouchingOutside);
    CHECK(Containment::ComposeAxisTests(1, 1) == 1);
    CHECK(Containment::ComposeAxisTests(0, 1) == 0);
    CHECK(Containment::ComposeAxisTests(5, 1) == 5);
    CHECK(Containment::ComposeAxisTests(1, 4) == 4);
    CHECK(Containment::ComposeAxisTests(1, 2) == 2);
    CHECK(Containment::ComposeAxisTests(3, 2) == 5);
    CHECK(Containment::ComposeAxisTests(3, 1) == 2);
    // EncloseSphere: containment short cuts and the general merge
    const Sphere big(Vector(0, 0, 0), 10.0f), small(Vector(1, 0, 0), 1.0f);
    CHECK(Containment3d::EncloseSphere(small, big).getRadius() == 10.0f);
    CHECK(Containment3d::EncloseSphere(big, small).getRadius() == 10.0f);
    const Sphere merged = Containment3d::EncloseSphere(Sphere(Vector(0, 0, 0), 1.0f), Sphere(Vector(10, 0, 0), 1.0f));
    CHECK_NEAR(merged.getCenter().x, 5.0f, 1e-5); CHECK_NEAR(merged.getRadius(), 6.0f, 1e-5);
}


// ----------------------------------------------------------------------------------------------------------------
// mesh side: MultiShape / SimpleExtent / CollisionMesh / MeshExtent / BoxTree / CollisionBuckets / triangle tests
// ----------------------------------------------------------------------------------------------------------------
static Bytes int32Bytes(const std::vector<int> &v) { Bytes b; for (size_t i = 0; i < v.size(); ++i) for (int k = 0; k < 4; ++k) b.push_back(static_cast<unsigned char>(static_cast<unsigned>(v[i]) >> (8 * k))); return b; }
static Bytes idtlBytes(const std::vector<Vector> &verts, const std::vector<int> &indices)   // FORM IDTL > 0000 > { VERT, INDX }
{
    Bytes vb;
    for (size_t i = 0; i < verts.size(); ++i) { const Bytes v = vec3(verts[i].x, verts[i].y, verts[i].z); vb.insert(vb.end(), v.begin(), v.end()); }
    return form(TAG(I, D, T, L), form(T0000, cat(chunk(TAG(V, E, R, T), vb), chunk(TAG(I, N, D, X), int32Bytes(indices)))));
}
static Bytes cmshBytes(const std::vector<Vector> &verts, const std::vector<int> &indices)   // FORM CMSH > 0000 > IDTL
{
    return form(TAG(C, M, S, H), form(T0000, idtlBytes(verts, indices)));
}

// the triangle (0,0,0) (10,0,0) (0,0,10): its normal points to -y (calcNormal: e01 x e12 = (0,-100,0))
static std::vector<Vector> flatTriangleVertices() { std::vector<Vector> v; v.push_back(Vector(0, 0, 0)); v.push_back(Vector(10, 0, 0)); v.push_back(Vector(0, 0, 10)); return v; }

static void testTriangleTests()
{
    const Triangle3d tri(Vector(0, 0, 0), Vector(10, 0, 0), Vector(0, 0, 10));
    CHECK(tri.getNormal() == Vector(0, -1, 0));
    const Plane3d plane = Overlap3d::TriangleToPlane(tri);
    CHECK(plane.point == Vector(0, 0, 0) && plane.normal == Vector(0, -1, 0));
    // "inside" == behind the plane (negative signed distance); the front of this plane is -y
    CHECK(!Overlap3d::TestPointPlaneInside(Vector(1, -1, 1), plane));
    CHECK(Overlap3d::TestPointPlaneInside(Vector(1, 1, 1), plane));
    CHECK(Overlap3d::TestSegPlane(Segment3d(Vector(1, -1, 1), Vector(1, 1, 1)), plane) == HR_HitFront);
    CHECK(Overlap3d::TestSegPlane(Segment3d(Vector(1, 1, 1), Vector(1, -1, 1)), plane) == HR_HitBack);
    CHECK(Overlap3d::TestSegPlane(Segment3d(Vector(1, 1, 1), Vector(2, 2, 2)), plane) == HR_Miss);

    // a ray through the interior, from the front (-y side) going +y
    const Ray3d up(Vector(2, -5, 2), Vector(0, 1, 0));
    CHECK(Overlap3d::TestRayTri(up, tri) == HR_HitFront);
    CHECK(Overlap3d::TestRayTriSided(up, tri) && Overlap3d::TestRayTriUnsided(up, tri));
    Vector point; float t = -1;
    CHECK(Intersect3d::IntersectRayTriSided(up, tri, point, t));
    CHECK(point == Vector(2, 0, 2));
    CHECK_NEAR(t, 5.0f, 1e-6);
    // the same ray from behind: sided misses, unsided hits
    const Ray3d down(Vector(2, 5, 2), Vector(0, -1, 0));
    CHECK(Overlap3d::TestRayTri(down, tri) == HR_HitBack);
    CHECK(!Overlap3d::TestRayTriSided(down, tri) && Overlap3d::TestRayTriUnsided(down, tri));
    CHECK(!Intersect3d::IntersectRayTriSided(down, tri, point, t));
    CHECK(Intersect3d::IntersectRayTriUnsided(down, tri, point, t) && point == Vector(2, 0, 2));
    // a ray that starts beyond the triangle misses (the line would hit, the ray does not)
    CHECK(Overlap3d::TestLineTri(Line3d(Vector(2, 5, 2), Vector(0, 1, 0)), tri) != HR_Miss);
    CHECK(Overlap3d::TestRayTri(Ray3d(Vector(2, 5, 2), Vector(0, 1, 0)), tri) == HR_Miss);
    // outside the triangle (x + z > 10)
    CHECK(Overlap3d::TestRayTri(Ray3d(Vector(8, -5, 8), Vector(0, 1, 0)), tri) == HR_Miss);
    // segments: must reach the plane
    CHECK(Overlap3d::TestSegTriSided(Segment3d(Vector(2, -5, 2), Vector(2, 5, 2)), tri));
    CHECK(!Overlap3d::TestSegTriSided(Segment3d(Vector(2, -5, 2), Vector(2, -1, 2)), tri));
    CHECK(Intersect3d::IntersectSegTriSided(Segment3d(Vector(2, -5, 2), Vector(2, 5, 2)), tri, point, t) && t == 0.5f);
    // parallel line: no plane intersection
    CHECK(!Intersect3d::IntersectLinePlane(Line3d(Vector(0, 1, 0), Vector(1, 0, 0)), plane, point, t));

    // skew lines through opposite sides of a segment
    CHECK(Overlap3d::TestLineLineTwist(Line3d(Vector(0, 1, 0), Vector(1, 0, 0)), Line3d(Vector(0, 0, -1), Vector(0, 0, 1))) == -Overlap3d::TestLineLineTwist(Line3d(Vector(0, 1, 0), Vector(1, 0, 0)), Line3d(Vector(0, 0, 1), Vector(0, 0, -1))));
    CHECK(Overlap3d::TestLineLineTwist(Line3d(Vector(0, 1, 0), Vector(1, 0, 0)), Line3d(Vector(0, 0, -1), Vector(0, 0, 1))) != 0);
    CHECK(Overlap3d::TestLineLineTwist(Line3d(Vector(0, 0, 0), Vector(1, 0, 0)), Line3d(Vector(0, 0, 0), Vector(0, 0, 1))) == 0);   // intersecting lines

    // triangle against boxes
    const AxialBox cell(Vector(4, -1, 4), Vector(6, 1, 6));                       // the plane y = 0 runs through it, the triangle covers x + z <= 10
    CHECK(Intersect3d::intersectTriangleBox(cell, tri.getCorner(0), tri.getCorner(1), tri.getCorner(2)));
    CHECK(!Intersect3d::intersectTriangleBox(AxialBox(Vector(4, 1, 4), Vector(6, 2, 6)), tri.getCorner(0), tri.getCorner(1), tri.getCorner(2)));   // above the plane
    CHECK(!Intersect3d::intersectTriangleBox(AxialBox(Vector(8, -1, 8), Vector(9, 1, 9)), tri.getCorner(0), tri.getCorner(1), tri.getCorner(2)));  // beyond the hypotenuse
    CHECK(Intersect3d::intersectTriangleBox(AxialBox(Vector(-1, -1, -1), Vector(1, 1, 1)), tri.getCorner(0), tri.getCorner(1), tri.getCorner(2)));  // a corner inside
    CHECK(Intersect3d::pointInTriangle(Vector(2, 0, 2), tri.getCorner(0), tri.getCorner(1), tri.getCorner(2)));
    CHECK(!Intersect3d::pointInTriangle(Vector(8, 0, 8), tri.getCorner(0), tri.getCorner(1), tri.getCorner(2)));
}

static void testBresenham()
{
    struct Collect : Bresenham::PointSetter3d
    {
        std::vector<int> pts;
        virtual void realSet(const Bresenham::Point3D &p) { pts.push_back(p.x); pts.push_back(p.y); pts.push_back(p.z); }
    };
    {
        Collect c;
        Bresenham::FindPointsAlong(Bresenham::Point3D(0, 0, 0), Bresenham::Point3D(3, 0, 0), false, c);
        CHECK(c.pts.size() == 12);
        for (int i = 0; i < 4; ++i) CHECK(c.pts[static_cast<size_t>(i) * 3] == i && c.pts[static_cast<size_t>(i) * 3 + 1] == 0);
    }
    {   // diagonal, derived by hand (errors 2 and -2): (0,0,0) (1,1,0) (2,2,0)
        Collect c;
        Bresenham::FindPointsAlong(Bresenham::Point3D(0, 0, 0), Bresenham::Point3D(2, 2, 0), false, c);
        const int expect[9] = {0, 0, 0, 1, 1, 0, 2, 2, 0};
        CHECK(c.pts.size() == 9);
        for (size_t i = 0; i < 9 && i < c.pts.size(); ++i) CHECK(c.pts[i] == expect[i]);
    }
    {   // sloppy stepping adds the two neighbours at each diagonal step
        Collect c;
        Bresenham::FindPointsAlong(Bresenham::Point3D(0, 0, 0), Bresenham::Point3D(2, 2, 0), true, c);
        CHECK(c.pts.size() == 27);   // three steps, each the point plus its two sloppy neighbours: 9 points
    }
    {   // reversed direction
        Collect c;
        Bresenham::FindPointsAlong(Bresenham::Point3D(0, 0, 3), Bresenham::Point3D(0, 0, 0), false, c);
        CHECK(c.pts.size() == 12 && c.pts[2] == 3 && c.pts[11] == 0);
    }
}

static void testBoxTree()
{
    std::vector<AxialBox> boxes;
    boxes.push_back(AxialBox(Vector(0, 0, 0), Vector(1, 1, 1)));       // id 0
    boxes.push_back(AxialBox(Vector(1, 0, 0), Vector(2, 1, 1)));       // id 1: merges with 0 first (union volume 2)
    boxes.push_back(AxialBox(Vector(10, 0, 0), Vector(11, 1, 1)));     // id 2
    BoxTree tree;
    tree.build(boxes);
    CHECK(tree.getNodeCount() == 5);
    CHECK(tree.getRoot() != nullptr);
    CHECK(tree.getRoot()->m_box.getMin() == Vector(0, 0, 0) && tree.getRoot()->m_box.getMax() == Vector(11, 1, 1));
    CHECK(tree.getRoot()->m_userId == -1 && tree.getRoot()->m_index == 0);
    CHECK(tree.calcWeight() == 3.0f);
    std::vector<int> ids;
    CHECK(tree.testOverlap(AxialBox(Vector(0.2f, 0.2f, 0.2f), Vector(0.3f, 0.3f, 0.3f)), ids));
    CHECK(ids.size() == 1 && ids[0] == 0);
    ids.clear();
    CHECK(tree.testOverlap(AxialBox(Vector(0.5f, 0.5f, 0.5f), Vector(10.5f, 0.6f, 0.6f)), ids));
    CHECK(ids.size() == 3);
    ids.clear();
    CHECK(!tree.testOverlap(AxialBox(Vector(5, 5, 5), Vector(6, 6, 6)), ids) && ids.empty());
    ids.clear();
    CHECK(tree.testOverlap(Segment3d(Vector(-1, 0.5f, 0.5f), Vector(12, 0.5f, 0.5f)), ids) && ids.size() == 3);
    ids.clear();
    CHECK(tree.testOverlap(Ray3d(Vector(5, 0.5f, 0.5f), Vector(1, 0, 0)), ids) && ids.size() == 1 && ids[0] == 2);
    float distance = -1; int id = -1;
    CHECK(tree.findClosest(Vector(0.5f, 0.5f, 3), 100.0f, distance, id));         // squared distance 4 to box 0
    CHECK(id == 0 && distance == 4.0f);
    CHECK(!tree.findClosest(Vector(0.5f, 0.5f, 3), 3.0f, distance, id));          // nothing closer than 3 (squared)

    // BTRE > 0000 > NODS: root (-1) with children 1 and 2, two leaves; node record = max, min, index, userId, indexA, indexB
    Bytes nods;
    const int count = 3;
    const Bytes n = int32Bytes(std::vector<int>(1, count));
    nods.insert(nods.end(), n.begin(), n.end());
    struct NodeSpec { Vector mn, mx; int index, userId, a, b; };
    const NodeSpec specs[3] = {{Vector(0, 0, 0), Vector(4, 1, 1), 0, -1, 1, 2}, {Vector(0, 0, 0), Vector(1, 1, 1), 1, 7, -1, -1}, {Vector(3, 0, 0), Vector(4, 1, 1), 2, 9, -1, -1}};
    for (int i = 0; i < 3; ++i)
    {
        const Bytes mx = vec3(specs[i].mx.x, specs[i].mx.y, specs[i].mx.z), mn = vec3(specs[i].mn.x, specs[i].mn.y, specs[i].mn.z);
        nods.insert(nods.end(), mx.begin(), mx.end());
        nods.insert(nods.end(), mn.begin(), mn.end());
        std::vector<int> fields;
        fields.push_back(specs[i].index); fields.push_back(specs[i].userId); fields.push_back(specs[i].a); fields.push_back(specs[i].b);
        const Bytes f = int32Bytes(fields);
        nods.insert(nods.end(), f.begin(), f.end());
    }
    Iff iff(form(TAG(B, T, R, E), form(T0000, chunk(TAG(N, O, D, S), nods))));
    BoxTree loaded;
    loaded.read(iff);
    CHECK(loaded.getNodeCount() == 3);
    ids.clear();
    CHECK(loaded.testOverlap(AxialBox(Vector(3.5f, 0.5f, 0.5f), Vector(3.6f, 0.6f, 0.6f)), ids) && ids.size() == 1 && ids[0] == 9);
    ids.clear();
    CHECK(loaded.testOverlap(AxialBox(Vector(-1, -1, -1), Vector(5, 2, 2)), ids) && ids.size() == 2 && ids[0] == 7 && ids[1] == 9);

    // the helper that grows a triangle box
    const AxialBox grown = BoxTree::grow(AxialBox(Vector(0, 0, 0), Vector(1, 1, 1)), 0.5f);
    CHECK(grown.getMin() == Vector(-0.5f, -0.5f, -0.5f) && grown.getMax() == Vector(1.5f, 1.5f, 1.5f));
}

static void testMultiShapeAndSimpleExtent()
{
    const MultiShape sphere(Sphere(Vector(1, 2, 3), 4.0f));
    CHECK(sphere.getBaseType() == MultiShape::MSBT_Sphere && sphere.getShapeType() == MultiShape::MST_Sphere);
    CHECK(sphere.getSphere().getCenter() == Vector(1, 2, 3) && sphere.getSphere().getRadius() == 4.0f);
    const MultiShape box(AxialBox(Vector(-1, -2, -3), Vector(1, 2, 3)));
    CHECK(box.getBaseType() == MultiShape::MSBT_Box && box.getShapeType() == MultiShape::MST_AxialBox);
    CHECK(box.getAxialBox().getMin() == Vector(-1, -2, -3) && box.getAxialBox().getMax() == Vector(1, 2, 3));
    CHECK(box.getCenter() == Vector(0, 0, 0) && box.getExtentX() == 1.0f && box.getExtentY() == 2.0f && box.getExtentZ() == 3.0f);
    const MultiShape cyl(Cylinder(Vector(0, 0, 0), 2.0f, 6.0f));
    CHECK(cyl.getBaseType() == MultiShape::MSBT_Cylinder && cyl.getShapeType() == MultiShape::MST_Cylinder);
    CHECK(cyl.getCylinder().getBase() == Vector(0, 0, 0) && cyl.getCylinder().getRadius() == 2.0f && cyl.getCylinder().getHeight() == 6.0f);

    SimpleExtent ext(box);
    CHECK(ext.getType() == ET_Simple);
    CHECK(ext.contains(Vector(0.5f, 1.5f, 2.5f)) && !ext.contains(Vector(1.5f, 0, 0)));
    Vector normal; float t = -1;
    CHECK(ext.intersect(Vector(-5, 0, 0), Vector(5, 0, 0), &normal, &t));
    CHECK_NEAR(t, 0.4f, 1e-6);
    CHECK(normal == Vector(-1, 0, 0));
    CHECK(ext.getBoundingBox().getMin() == Vector(-1, -2, -3));
    BaseExtent *clone = ext.clone();
    CHECK(clone->getBoundingBox().getMax() == Vector(1, 2, 3));
    delete clone;
    // transform: scale 2 and a translation of (10, 0, 0) -> centre (10,0,0), extents doubled
    Transform tf;
    tf.setPosition_p(Vector(10, 0, 0));
    SimpleExtent moved;
    moved.transform(&ext, tf, 2.0f);
    CHECK(moved.getShape().getCenter() == Vector(10, 0, 0));
    CHECK(moved.getShape().getExtentX() == 2.0f && moved.getShape().getExtentY() == 4.0f && moved.getShape().getExtentZ() == 6.0f);
}

static void testMeshExtent()
{
    CHECK(SetupSharedCollision::isInstalled());           // installed by main: SimpleExtent + BoxTreeNode block managers
    CHECK(SetupSharedCollision::getSpatialSweepAndResolveDefaultMask() == 3);

    const std::vector<Vector> verts = flatTriangleVertices();
    std::vector<int> indices;
    indices.push_back(0); indices.push_back(1); indices.push_back(2);
    Iff iff(cmshBytes(verts, indices));
    Extent *loaded = ExtentList::create(iff);            // FORM CMSH is bound by ExtentList::install
    CHECK(loaded && loaded->getType() == ET_Mesh);
    MeshExtent *mesh = static_cast<MeshExtent *>(loaded);
    CHECK(mesh->getMesh()->getVertexCount() == 3 && mesh->getMesh()->getTriCount() == 1);
    CHECK(mesh->getBoundingBox().getMin() == Vector(0, 0, 0) && mesh->getBoundingBox().getMax() == Vector(10, 0, 10));
    CHECK(mesh->getBoundingSphere().getRadius() >= 7.07f - 1e-3f);
    CHECK(mesh->getMesh()->getBuckets()->isBuilt());
    CHECK(mesh->getMesh()->getBuckets()->getBucketsAlongX() == 2 && mesh->getMesh()->getBuckets()->getBucketsAlongY() == 1 && mesh->getMesh()->getBuckets()->getBucketsAlongZ() == 2);
    CHECK(mesh->getMesh()->getBuckets()->getSizeOfNode() == Vector(5, 0, 5));
    CHECK(!mesh->contains(Vector(1, 0, 1)));              // MeshExtent::contains is always false

    // buckets (default) and brute force agree on a front facing hit; from the back there is none
    for (int bucketsOn = 0; bucketsOn < 2; ++bucketsOn)
    {
        SimpleCollisionMesh::setUseBuckets(bucketsOn != 0);
        Vector normal; float t = -1;
        CHECK(mesh->intersect(Vector(2, -5, 2), Vector(2, 5, 2), &normal, &t));
        CHECK_NEAR(t, 0.5f, 1e-6);
        CHECK(normal == Vector(0, -1, 0));
        CHECK(!mesh->intersect(Vector(2, 5, 2), Vector(2, -5, 2)));
        CHECK(!mesh->intersect(Vector(8, -5, 8), Vector(8, 5, 8)));          // outside the triangle
    }
    SimpleCollisionMesh::setUseBuckets(true);
    // ranged queries (unsided): the range of hit times along the line
    const Range r = mesh->rangedIntersect(Line3d(Vector(2, -5, 2), Vector(0, 1, 0)));
    CHECK(r.getMin() == 5.0f && r.getMax() == 5.0f);
    const Range none = mesh->rangedIntersect(Ray3d(Vector(2, 5, 2), Vector(0, 1, 0)));
    CHECK(none.getMax() < none.getMin());

    // CollisionMesh queries
    SimpleCollisionMesh *cm = mesh->getMesh();
    ContactPoint contact;
    CHECK(cm->intersectAny(Ray3d(Vector(2, -5, 2), Vector(0, 1, 0)), contact));
    CHECK(contact.getId() == 0 && contact.getPosition_l() == Vector(2, 0, 2) && contact.getOffset() == 5.0f && contact.getSurface() == cm && contact.isAttached());
    CHECK(!cm->intersectAny(Ray3d(Vector(2, 5, 2), Vector(0, -1, 0)), contact));
    std::vector<LineIntersectResult> all;
    CHECK(cm->intersectAll(Line3d(Vector(2, -5, 2), Vector(0, 1, 0)), all) == 1 && all.size() == 1 && all[0].m_hit && all[0].m_param == 5.0f);
    CHECK(cm->testIntersect(Ray3d(Vector(2, -5, 2), Vector(0, 1, 0))) && !cm->testIntersect(Ray3d(Vector(2, 5, 2), Vector(0, -1, 0))));
    CHECK(cm->testBounds(Ray3d(Vector(2, -5, 2), Vector(0, 1, 0))) && !cm->testBounds(Ray3d(Vector(20, -5, 2), Vector(0, 1, 0))));
    cm->buildBoxTree();
    CHECK(cm->hasBoxTree() && cm->getBoxTree()->getNodeCount() == 1);
    CHECK(cm->testIntersect(Ray3d(Vector(2, -5, 2), Vector(0, 1, 0))));
    CHECK(!cm->testIntersect(Ray3d(Vector(20, -5, 2), Vector(0, 1, 0))));

    // transform: scale 2, translate (0, 3, 0); the bounds follow (mesh transform -> updateBounds)
    MeshExtent moved;
    {
        std::vector<int> idx;
        idx.push_back(0); idx.push_back(1); idx.push_back(2);
        IndexedTriangleList *list = new IndexedTriangleList();
        list->getVertices() = verts;
        list->getIndices().assign(idx.begin(), idx.end());
        moved.setMesh(list);
    }
    Transform tf;
    tf.setPosition_p(Vector(0, 3, 0));
    moved.transform(mesh, tf, 2.0f);
    CHECK(moved.getBoundingBox().getMin() == Vector(0, 3, 0) && moved.getBoundingBox().getMax() == Vector(20, 3, 20));
    CHECK(moved.getMesh()->getVertex(1) == Vector(20, 3, 0));
    // clone: a mesh copy whose bounds are not computed yet (clone does not call updateBounds)
    BaseExtent *clone = mesh->clone();
    CHECK(static_cast<MeshExtent *>(clone)->getMesh()->getTriCount() == 1);
    CHECK(clone->getBoundingBox().getMax().x < clone->getBoundingBox().getMin().x);
    delete clone;
    ExtentList::release(ExtentList::fetch(loaded));
}

static void testContactPoint()
{
    ContactPoint c;
    CHECK(c.getId() == -1 && c.getSurface() == nullptr && !c.isAttached() && c.getOffset() == 0.0f && c.getPosition_l() == Vector(0, 0, 0));
    c.setPosition_l(Vector(1, 2, 3));
    c.setOffset(0.5f);
    CHECK(c.getOffsetPosition_l() == Vector(1, 2.5f, 3));
    Bytes payload = vec3(4, 5, 6);
    putFloat(payload, 0.25f);
    const Bytes idBytes = int32Bytes(std::vector<int>(1, 17));
    payload.insert(payload.end(), idBytes.begin(), idBytes.end());
    Iff iff(form(TAG(C, N, T, C), chunk(TAG(D, A, T, A), payload)));
    iff.enterForm(TAG(C, N, T, C));
    iff.enterChunk(TAG(D, A, T, A));
    c.read_0000(iff);
    iff.exitChunk();
    CHECK(c.getPosition_l() == Vector(4, 5, 6) && c.getOffset() == 0.25f && c.getId() == 17);
}

int main()
{
    PerThreadData::install();
    FoundationDebug::setThrowOnFatal(true);
    ExtentList::install();
    SetupSharedCollision::Data setup;
    SetupSharedCollision::install(setup);

    struct Test { const char *name; void (*run)(); };
    const Test tests[] = {{"extent", testExtent}, {"loading", testLoading}, {"box geometry", testBoxGeometry}, {"composites", testComposites},
                          {"containment primitives", testContainmentPrimitives}, {"triangle tests", testTriangleTests}, {"bresenham", testBresenham},
                          {"box tree", testBoxTree}, {"multishape / simple extent", testMultiShapeAndSimpleExtent}, {"mesh extent", testMeshExtent},
                          {"contact point", testContactPoint}};
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i)
    {
        try
        {
            tests[i].run();
        }
        catch (const std::exception &ex)
        {
            ++s_failures;
            std::printf("FAIL: test '%s' threw: %s\n", tests[i].name, ex.what());
        }
    }

    ExitChain::run();
    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
