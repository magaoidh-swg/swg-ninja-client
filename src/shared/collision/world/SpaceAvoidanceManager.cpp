// SpaceAvoidanceManager.cpp -- see SpaceAvoidanceManager.h.
// x87: the expressions keep the order and the stores of the original (X87::Rounder models the precision control: 24 bit in the retail client, 53 bit in the
// unit tests).  A value the original keeps on the FPU stack is a double here, a value it stores (fstp dword) is rounded to a float.
#include "SpaceAvoidanceManager.h"

#include "BaseExtent.h"
#include "Capsule.h"
#include "CellProperty.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "Fatal.h"
#include "Object.h"
#include "Sphere.h"
#include "SpatialDatabase.h"
#include "Transform.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    bool s_useBoundingSphereCenter = false;
    bool s_warnOnFailure = false;

    const float cs_clearanceScale = 1.5f;
    const float cs_midWeight = 0.34375f;
    const float cs_minWeight = 0.25f;
    const float cs_minimumLength = FLT_MIN;

    // the open coded approximate length of the function (the chain of Vector::approximateMagnitude, kept in the register): the absolute components are sorted,
    // the result is (middle * 0.34375 + smallest * 0.25) + largest
    double approximateLength(const X87::Rounder &r, const Vector &v)
    {
        float lo = std::fabs(v.x);
        float mid = std::fabs(v.y);
        float hi = std::fabs(v.z);
        if (mid < lo)
        {
            const float t = lo;
            lo = mid;
            mid = t;
        }
        if (hi < lo)
        {
            const float t = lo;
            lo = hi;
            hi = t;
        }
        if (hi < mid)
        {
            const float t = mid;
            mid = hi;
            hi = t;
        }
        return r(r(r(D(mid) * D(cs_midWeight)) + r(D(lo) * D(cs_minWeight))) + D(hi));
    }

    // Transform::rotate_l2p, the copy with this evaluation order: every row is (m_i2 * z + m_i0 * x) + m_i1 * y, the first one (m02 * z + m01 * y) + x * m00
    Vector rotateL2P_4361f0(const Transform &t, const Vector &v)
    {
        const X87::Rounder r;
        const float(*m)[4] = t.matrix;
        const float z = F(r(r(r(D(m[2][2]) * v.z) + r(D(m[2][0]) * v.x)) + r(D(m[2][1]) * v.y)));
        const float y = F(r(r(r(D(m[1][2]) * v.z) + r(D(m[1][0]) * v.x)) + r(D(m[1][1]) * v.y)));
        const float x = F(r(r(r(D(m[0][2]) * v.z) + r(D(m[0][1]) * v.y)) + r(D(v.x) * m[0][0])));
        return Vector(x, y, z);
    }

    // Vector::magnitudeBetweenSquared: (dz * dz + dy * dy) + dx * dx with the unrounded differences, left in the register
    double magnitudeBetweenSquared(const X87::Rounder &r, const Vector &a, const Vector &b)
    {
        const double dx = r(D(a.x) - b.x);
        const double dy = r(D(a.y) - b.y);
        const double dz = r(D(a.z) - b.z);
        return r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));
    }

    // a + b and v * s with every component stored
    Vector sum(const X87::Rounder &r, const Vector &a, const Vector &b) { return Vector(F(r(D(b.x) + a.x)), F(r(D(b.y) + a.y)), F(r(D(b.z) + a.z))); }
    Vector scaled(const X87::Rounder &r, const Vector &v, float s) { return Vector(F(r(D(s) * v.x)), F(r(D(s) * v.y)), F(r(D(s) * v.z))); }
    Vector negated(const Vector &v) { return Vector(-v.x, -v.y, -v.z); }
}

bool SpaceAvoidanceManager::getAvoidancePosition(const Transform &start_o2w, float radius, const Vector &velocity, const Vector &end_w, Vector &out, const Object *ignore, bool includeDynamic)
{
    const X87::Rounder r;

    // no movement, nothing to sweep (the length must be above the smallest normal float; NaN fails as well)
    if (!(approximateLength(r, velocity) > D(cs_minimumLength)))
        return false;

    const Vector start(start_o2w.matrix[0][3], start_o2w.matrix[1][3], start_o2w.matrix[2][3]);
    const float capsuleRadius = F(r(D(cs_clearanceScale) * D(radius)));
    if (capsuleRadius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");

    // the capsule start -> end: delta = end - start, the end point delta + start, the length sqrt((z * z + x * x) + y * y) and the normal delta * (1 / length)
    const Vector delta(F(r(D(end_w.x) - start.x)), F(r(D(end_w.y) - start.y)), F(r(D(end_w.z) - start.z)));
    const Vector capsuleEnd = sum(r, start, delta);
    const double lengthExtended = r.sqrt(r.e(r(r(r(D(delta.z) * delta.z) + r(D(delta.x) * delta.x)) + r(D(delta.y) * delta.y)))).v;
    const float length = F(lengthExtended);
    Vector normal(0.0f, 0.0f, 0.0f);
    if (lengthExtended > 0.0)
    {
        // delta * (1 / length): z with the unrounded reciprocal, y and x with the stored float
        const double inverse = r(1.0 / D(length));
        const float inverseFloat = F(inverse);
        normal = Vector(F(r(D(inverseFloat) * delta.x)), F(r(D(inverseFloat) * delta.y)), F(r(inverse * D(delta.z))));
    }
    const Capsule capsule(start, capsuleEnd, capsuleRadius, normal, length);

    SpatialDatabase *const database = CollisionWorld::getDatabase();
    if (!database)
        return false;
    ColliderList colliders;
    database->queryFor(includeDynamic ? SpatialDatabase::Q_Physicals : SpatialDatabase::Q_Static, CellProperty::getWorldCellProperty(), false, capsule, colliders);

    bool found = false;
    float bestDistance = FLT_MAX;
    Vector hitPoint(0.0f, 0.0f, 0.0f);
    Vector sphereCenter(0.0f, 0.0f, 0.0f);
    float sphereRadius = 0.0f;
    Vector hitNormal(0.0f, 0.0f, 0.0f);

    for (size_t i = 0; i < colliders.size(); ++i)
    {
        CollisionProperty *const collider = colliders[i];
        Object *const owner = &collider->getOwner();
        if (owner == ignore)
            continue;
        const Sphere sphere = collider->getBoundingSphere_w();   // updates the dirty extents first
        if (collider->getExtentsDirty())
            collider->updateExtents();
        const BaseExtent *const extent = collider->getExtent_l();
        if (!extent)
            continue;

        const Transform &o2w = owner->getTransform_o2w();
        const Vector start_l = o2w.rotateTranslate_p2l(start);
        const Vector end_l = o2w.rotateTranslate_p2l(end_w);

        Vector normal_l(0.0f, 0.0f, 0.0f);
        float time = 0.0f;
        if (!extent->intersect(end_l, start_l, &normal_l, &time))   // from the end back to the start
            continue;

        // the hit point start + (end - start) * time and its distance from the start
        const Vector toEnd(F(r(D(end_w.x) - start.x)), F(r(D(end_w.y) - start.y)), F(r(D(end_w.z) - start.z)));
        const Vector hit = sum(r, start, scaled(r, toEnd, time));
        const Vector hitDelta(F(r(D(hit.x) - start.x)), F(r(D(hit.y) - start.y)), F(r(D(hit.z) - start.z)));
        const double distance = approximateLength(r, hitDelta);
        if (distance < D(bestDistance) && distance > D(radius))
        {
            bestDistance = F(distance);
            hitPoint = hit;
            sphereCenter = sphere.getCenter();
            sphereRadius = sphere.getRadius();
            hitNormal = rotateL2P_4361f0(o2w, normal_l);
            found = true;
        }
    }
    if (!found)
        return false;

    if (!s_useBoundingSphereCenter)
    {
        // the way around the hit point: perpendicular to (end - start) + the normal of the hit
        Vector around(F(r(D(delta.x) + hitNormal.x)), F(r(D(delta.y) + hitNormal.y)), F(r(D(delta.z) + hitNormal.z)));
        if (!around.normalize())
        {
            if (s_warnOnFailure)
                WarningStrictFatal("SpaceAvoidanceManager::getAvoidancePosition() - perpendicular.approximateNormalize() failed.");
            return false;
        }
        const Vector perpendicular = Vector::perpendicular(around);
        const Vector opposite = negated(perpendicular);
        const float distance = F(r(r(r(2.0 * D(radius)) + D(bestDistance)) * D(cs_clearanceScale)));
        const Vector side1 = sum(r, hitPoint, scaled(r, perpendicular, distance));
        const Vector side2 = sum(r, hitPoint, scaled(r, opposite, distance));
        const float first = F(magnitudeBetweenSquared(r, side1, end_w));   // stored as a float before the second call
        const double second = magnitudeBetweenSquared(r, side2, end_w);
        out = (D(first) < second) ? side1 : side2;   // only "first below second" picks the first side
        return true;
    }

    // the debug variant: around the centre of the bounding sphere of the collider
    const Vector toCenter(F(r(D(sphereCenter.x) - start.x)), F(r(D(sphereCenter.y) - start.y)), F(r(D(sphereCenter.z) - start.z)));
    Vector direction = Vector::perpendicular(toCenter);
    Vector opposite = negated(direction);
    if (!direction.approximateNormalize() || !opposite.approximateNormalize())
        return false;
    const float distance = F(r(r(2.0 * r(D(cs_clearanceScale) * D(radius))) + D(sphereRadius)));
    const Vector side1 = sum(r, sphereCenter, scaled(r, direction, distance));
    const Vector side2 = sum(r, sphereCenter, scaled(r, opposite, distance));
    const double first = magnitudeBetweenSquared(r, side1, end_w);   // kept in the register (inline code)
    const double second = magnitudeBetweenSquared(r, side2, end_w);
    out = (first < second) ? side1 : side2;
    return true;
}

bool SpaceAvoidanceManager::getAvoidancePositionForObject(Object &ship, const Vector &velocity, const Vector &end_w, Vector &out, bool includeDynamic)
{
    const CollisionProperty *const collision = ship.getCollisionProperty();
    if (!collision)
        return false;
    const float radius = collision->getBoundingSphere_w().getRadius();
    return getAvoidancePosition(ship.getTransform_o2w(), radius, velocity, end_w, out, &ship, includeDynamic);
}

void SpaceAvoidanceManager::setDebugFlags(bool useBoundingSphereCenter, bool warnOnFailure)
{
    s_useBoundingSphereCenter = useBoundingSphereCenter;
    s_warnOnFailure = warnOnFailure;
}
