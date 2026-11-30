// Contact3d.cpp -- see Contact3d.h.  The pair functions run on the original swept tests
// (Intersect3dSwept.cpp) and their roundings follow the x87 precision control (X87::Ext).
#include "Contact3d.h"

#include "Fatal.h"
#include "Intersect3dSwept.h"
#include "ShapeTests.h"
#include "ShapeUtils.h"
#include "X87Precision.h"

#include <cfloat>

namespace
{
    typedef X87::Ext E;
    inline float f(const E &v) { return v.toFloat(); }

    Contact makeContact(float time, const Vector &point, const Vector &normal)
    {
        Contact c;
        c.m_exists = true;
        c.m_resolvable = true;
        c.m_time = time;
        c.m_point = point;
        c.m_normal = normal;
        return c;
    }

    // the time test of every pair: min < 1 (fcomp 1.0 / test ah,5 / jp) and max > 0 (fcomp 0.0 / test ah,0x41 / jne); a NaN end fails it
    inline bool touchesWithinMove(const Range &hitTime) { return hitTime.getMin() < 1.0f && hitTime.getMax() > 0.0f; }

    // a - b stored per component, then (the result of a failed normalisation is kept as it is)
    Vector subtractNormalized(const Vector &a, const Vector &b)
    {
        const X87::Rounder q;
        Vector n(f(q.e(a.x) - b.x), f(q.e(a.y) - b.y), f(q.e(a.z) - b.z));
        n.normalize();
        return n;
    }

    // the centre (or base) moved to time t as compute it: t V.x + p.x and t V.y + p.y in the register, t V.z stored first
    Vector movedPointRegister(const Vector &p, const Vector &v, float t)
    {
        const X87::Rounder q;
        return Vector(f(q.e(t) * v.x + p.x), f(q.e(t) * v.y + p.y), f(q.e(f(q.e(t) * v.z)) + p.z));
    }

    // the sphere moved to time t as the convex-shape pairs compute it: t V stored as a vector (asm), then ShapeUtils::translate
    // each sum stored, the radius checked
    Sphere movedSphere(const Sphere &a, const Vector &v, float t)
    {
        const X87::Rounder q;
        const Vector delta(f(q.e(t) * v.x), f(q.e(t) * v.y), f(q.e(t) * v.z));
        return ShapeUtils::translate(a, delta);
    }

    // the common tail: the sphere at the start of the range, the point of the shape closest to its
    // centre, the normal from that point to the centre
    template <class ClosestPoint>
    Contact contactSphereConvex(const Sphere &a, const Vector &v, const Range &hitTime, ClosestPoint closestPoint)
    {
        if (!touchesWithinMove(hitTime))
            return Contact::noContact;
        const Sphere moved = movedSphere(a, v, hitTime.getMin());
        const Vector closest = closestPoint(moved.getCenter());
        return makeContact(hitTime.getMin(), closest, subtractNormalized(moved.getCenter(), closest));
    }
}

const Contact Contact::noContact = []() { Contact c; return c; }();
const Contact Contact::cantResolve = []() { Contact c; c.m_resolvable = false; return c; }();

Contact::Contact()
    : m_exists(false), m_resolvable(true), m_time(FLT_MAX), m_point(0.0f, 0.0f, 0.0f), m_normal(0.0f, 0.0f, 0.0f), m_surfaceId1(-1), m_surfaceId2(-1), m_cell(nullptr),
      m_extent(nullptr), m_surface(nullptr)
{
}

// The sphere against a sphere; the moved sphere (its radius checked as the Sphere constructor does), the point of it nearest to B's
// centre, the normal from B's centre to that point.
Contact Contact3d::contactSphereSphere(const Sphere &a, const Vector &v, const Sphere &b)
{
    const Range hitTime = Intersect3d::IntersectSphereSphere(a, v, b);
    if (!touchesWithinMove(hitTime))
        return Contact::noContact;
    const Vector center = movedPointRegister(a.getCenter(), v, hitTime.getMin());
    if (a.getRadius() < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    const Vector closest = ShapeTests::closestPointSphere(b.getCenter(), Sphere(center, a.getRadius()));
    return makeContact(hitTime.getMin(), closest, subtractNormalized(closest, b.getCenter()));
}

// the closest point
Contact Contact3d::contactSphereCylinder(const Sphere &a, const Vector &v, const Cylinder &b)
{
    return contactSphereConvex(a, v, Intersect3d::IntersectSphereCylinder(a, v, b),
                               [&b](const Vector &center) { return ShapeTests::closestPointCylinder(center, b); });
}

// The oriented cylinder is a cylinder in its own frame: the centre and the motion go into that frame, the radius is
// checked, the contact is found against the local cylinder and its point and normal come back -- also for "no
// contact", whose zero point and normal are transformed as well.
Contact Contact3d::contactSphereOrientedCylinder(const Sphere &a, const Vector &v, const OrientedCylinder &b)
{
    const Vector center = b.transformToLocal(a.getCenter());
    const Vector localV = b.rotateToLocal(v);
    if (a.getRadius() < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    Contact contact = contactSphereCylinder(Sphere(center, a.getRadius()), localV, b.getLocalShape<Cylinder>());
    contact.m_point = b.transformToWorld(contact.m_point);
    contact.m_normal = b.rotateToWorld(contact.m_normal);
    return contact;
}

// the closest point
Contact Contact3d::contactSphereAxialBox(const Sphere &a, const Vector &v, const AxialBox &b)
{
    return contactSphereConvex(a, v, Intersect3d::IntersectSphereABox(a, v, b), [&b](const Vector &center) { return ShapeTests::closestPointABox(center, b); });
}

// the closest point
Contact Contact3d::contactSphereYawedBox(const Sphere &a, const Vector &v, const YawedBox &b)
{
    return contactSphereConvex(a, v, Intersect3d::IntersectSphereYBox(a, v, b), [&b](const Vector &center) { return ShapeTests::closestPointYBox(center, b); });
}

// the closest point
Contact Contact3d::contactSphereOrientedBox(const Sphere &a, const Vector &v, const OrientedBox &b)
{
    return contactSphereConvex(a, v, Intersect3d::IntersectSphereOBox(a, v, b), [&b](const Vector &center) { return ShapeTests::closestPointOBox(center, b); });
}

// The cylinder moves by V against the sphere B: the sphere moves by -V (stored, fchs) against the cylinder; the cylinder is
// moved to the start of the range, its point closest to the sphere's centre and the normal from B's centre to it
Contact Contact3d::contactCylinderSphere(const Cylinder &a, const Vector &v, const Sphere &b)
{
    const Range hitTime = Intersect3d::IntersectSphereCylinder(b, Vector(-v.x, -v.y, -v.z), a);
    if (!touchesWithinMove(hitTime))
        return Contact::noContact;
    const float t = hitTime.getMin();
    const Cylinder moved(movedPointRegister(a.getBase(), v, t), a.getRadius(), a.getHeight());
    const Vector closest = ShapeTests::closestPointCylinder(b.getCenter(), moved);
    return makeContact(t, closest, subtractNormalized(closest, b.getCenter()));
}

Contact Contact3d::findContact(const MultiShape &a, const Vector &velocity, const MultiShape &b)
{
    const MultiShape::ShapeType typeA = a.getShapeType();
    const MultiShape::ShapeType typeB = b.getShapeType();
    if (typeA == MultiShape::MST_Sphere)
    {
        const Sphere sphereA = a.getSphere();
        switch (typeB)
        {
        case MultiShape::MST_Sphere:           return contactSphereSphere(sphereA, velocity, b.getSphere());
        case MultiShape::MST_Cylinder:         return contactSphereCylinder(sphereA, velocity, b.getCylinder());
        case MultiShape::MST_OrientedCylinder: return contactSphereOrientedCylinder(sphereA, velocity, b.getOrientedCylinder());
        case MultiShape::MST_AxialBox:         return contactSphereAxialBox(sphereA, velocity, b.getAxialBox());
        case MultiShape::MST_YawedBox:         return contactSphereYawedBox(sphereA, velocity, b.getYawedBox());
        case MultiShape::MST_OrientedBox:      return contactSphereOrientedBox(sphereA, velocity, b.getOrientedBox());
        default:                               break;
        }
    }
    else if (typeA == MultiShape::MST_Cylinder)
    {
        const Cylinder cylinderA = a.getCylinder();   // before B's type is looked at
        if (typeB == MultiShape::MST_Sphere)
            return contactCylinderSphere(cylinderA, velocity, b.getSphere());
    }
    return Contact::cantResolve;
}
