// Intersect3dSwept.cpp -- see Intersect3dSwept.h.  The comments name the instructions whose order,
// stores and compare directions the code follows.
#include "Intersect3dSwept.h"

#include "Fatal.h"
#include "FloorGeometry.h"
#include "PolySolver.h"
#include "ShapeTests.h"
#include "X87Precision.h"

#include <cfloat>
#include <cstdint>
#include <cstring>

namespace
{
    typedef X87::Ext E;

    const float kRealMax = SharedMath::REAL_MAX;

    // cs_boxPlaneNormals (+X -X +Y -Y +Z -Z)
    const Vector kBoxNormals[6] = {Vector(1.0f, 0.0f, 0.0f), Vector(-1.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f),
                                   Vector(0.0f, -1.0f, 0.0f), Vector(0.0f, 0.0f, 1.0f), Vector(0.0f, 0.0f, -1.0f)};

    inline float f(const E &v) { return v.toFloat(); }

    inline Range emptyRange() { return RangeConstants::empty(); }
    inline Range infRange() { return RangeConstants::inf(); }
    inline Range plusRange() { return RangeConstants::plus(); }

    // the "Sphere has negative radius" check of the Sphere constructor inlined into the callers (WarningStrictFatal; fcomp / test ah,5 / jp
    // only an ordered negative radius)
    inline void checkRadius(float radius)
    {
        if (radius < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");
    }

    // Vector::dot as, this = the normal: (p.z n.z + p.y n.y) + p.x n.x in the x87 register
    E dotNormal(const Vector &n, const Vector &p)
    {
        const X87::Rounder q;
        return (q.e(p.z) * n.z + q.e(p.y) * n.y) + q.e(p.x) * n.x;
    }

    // Vector::operator/(float): r = 1 / s kept in the register for z and stored (fst) for y and x
    Vector divide(const Vector &v, float s)
    {
        const X87::Rounder q;
        const E r = 1.0 / q.e(s);
        const float rf = f(r);
        return Vector(f(q.e(rf) * v.x), f(q.e(rf) * v.y), f(r * v.z));
    }

    // inline Range::contains as the swept box test compiles it (fcomp min / test ah,5 / jnp, fcomp max / test ah,0x41 / je): only an ordered compare
    // excludes, so a NaN value counts as contained
    inline bool containsValue(const Range &r, float t) { return !(t < r.getMin()) && !(t > r.getMax()); }

    // the centre and the half extents of an axial box as the original computes them: (max + min) / 2 and (max - min) / 2 through
    // the Vector constructor (each sum stored) and Vector::operator/(float)
    void centerAndDelta(const AxialBox &box, Vector &center, Vector &delta)
    {
        const X87::Rounder q;
        const Vector &mn = box.getMin();
        const Vector &mx = box.getMax();
        center = divide(Vector(f(q.e(mx.x) + mn.x), f(q.e(mx.y) + mn.y), f(q.e(mx.z) + mn.z)), 2.0f);
        delta = divide(Vector(f(q.e(mx.x) - mn.x), f(q.e(mx.y) - mn.y), f(q.e(mx.z) - mn.z)), 2.0f);
    }

    inline float add(float a, float b) { const X87::Rounder q; return f(q.e(a) + b); }   // one fadd of two floats, stored
}

// ---- Range helpers ------------------------------------------------------------------------------------------------------------------------

// the bodies are sharedMath's RangeUtils::enclose (one copy; the same calls in the same order)
Range Intersect3d::EncloseRanges(const Range &a, const Range &b, const Range &c)
{
    return RangeUtils::enclose(a, b, c);
}

Range Intersect3d::EncloseRanges(const Range &a, const Range &b, const Range &c, const Range &d)
{
    return RangeUtils::enclose(a, b, c, d);
}

// Intersect1d::IntersectRangeRange: the leading end of a reaches b.min, the trailing end has not passed b.max
Range Intersect3d::IntersectRangeRange(const Range &a, float v, const Range &b)
{
    const Range lower = HalfLineAtLeast(a.getMax(), v, b.getMin());
    const Range upper = HalfLineAtMost(a.getMin(), v, b.getMax());
    return IntersectRanges(lower, upper);
}

// Intersect1d::IntersectFloatRange
Range Intersect3d::IntersectFloatRange(float p, float v, const Range &b)
{
    return IntersectRanges(HalfLineAtLeast(p, v, b.getMin()), HalfLineAtMost(p, v, b.getMax()));
}

// ---- moving point / sphere against points and lines ---------------------------------------------------------------------------------

// |P + tV - C| = r through QuadraticPointPoint and SolveQuadratic (r * r stored to a float)
Range Intersect3d::IntersectPointSphere(const Vector &point, const Vector &velocity, const Sphere &sphere)
{
    const X87::Rounder q;
    float c[3];
    QuadraticPointPoint(c, point, velocity, sphere.getCenter());
    float t0, t1;
    if (SolveQuadratic(c, f(q.e(sphere.getRadius()) * sphere.getRadius()), &t0, &t1))
        return Range(t0, t1);
    return emptyRange();
}

// the point moving by -V against the sphere (the negated velocity stored, fchs per component)
Range Intersect3d::IntersectSpherePoint(const Sphere &sphere, const Vector &velocity, const Vector &point)
{
    return IntersectPointSphere(point, Vector(-velocity.x, -velocity.y, -velocity.z), sphere);
}

// Intersect2d::IntersectCirclePoint is defined in sharedCollision's Intersect3d.cpp (one body for this file and FloorGeometry)

// the line runs along x; the problem moves into the y / z plane: circle (c.y, 0, c.z) radius r, velocity (v.y, 0, v.z), point (p.y, 0, p.z)
Range Intersect3d::IntersectSphereXLine(const Sphere &sphere, const Vector &velocity, const Vector &linePoint)
{
    const Vector &c = sphere.getCenter();
    return IntersectCirclePoint(Sphere(Vector(c.y, 0.0f, c.z), sphere.getRadius()), Vector(velocity.y, 0.0f, velocity.z),
                                Vector(linePoint.y, 0.0f, linePoint.z));
}

// the line runs along y: the sphere as a circle (copies centre and radius), the velocity and the point unchanged
Range Intersect3d::IntersectSphereYLine(const Sphere &sphere, const Vector &velocity, const Vector &linePoint)
{
    return IntersectCirclePoint(sphere, velocity, linePoint);
}

// the line runs along z: circle (c.x, 0, c.y), velocity (v.x, 0, v.y), point (p.x, 0, p.y)
Range Intersect3d::IntersectSphereZLine(const Sphere &sphere, const Vector &velocity, const Vector &linePoint)
{
    const Vector &c = sphere.getCenter();
    return IntersectCirclePoint(Sphere(Vector(c.x, 0.0f, c.y), sphere.getRadius()), Vector(velocity.x, 0.0f, velocity.y),
                                Vector(linePoint.x, 0.0f, linePoint.y));
}

// the four box edges parallel to x, through (C.x, C.y +/- D.y, C.z +/- D.z) in the order ++ +- -+ -- (asm)
Range Intersect3d::IntersectBoxEdgesX(const Sphere &sphere, const Vector &velocity, const AxialBox &box)
{
    Vector C, D;
    centerAndDelta(box, C, D);
    const Range pp = IntersectSphereXLine(sphere, velocity, Vector(C.x, add(C.y, D.y), add(C.z, D.z)));
    const Range pn = IntersectSphereXLine(sphere, velocity, Vector(C.x, add(C.y, D.y), add(C.z, -D.z)));
    const Range np = IntersectSphereXLine(sphere, velocity, Vector(C.x, add(C.y, -D.y), add(C.z, D.z)));
    const Range nn = IntersectSphereXLine(sphere, velocity, Vector(C.x, add(C.y, -D.y), add(C.z, -D.z)));
    return EncloseRanges(pp, pn, np, nn);
}

// the edges parallel to y, through (C.x +/- D.x, C.y, C.z +/- D.z)
Range Intersect3d::IntersectBoxEdgesY(const Sphere &sphere, const Vector &velocity, const AxialBox &box)
{
    Vector C, D;
    centerAndDelta(box, C, D);
    const Range pp = IntersectSphereYLine(sphere, velocity, Vector(add(C.x, D.x), C.y, add(C.z, D.z)));
    const Range pn = IntersectSphereYLine(sphere, velocity, Vector(add(D.x, C.x), C.y, add(C.z, -D.z)));
    const Range np = IntersectSphereYLine(sphere, velocity, Vector(add(-D.x, C.x), C.y, add(C.z, D.z)));
    const Range nn = IntersectSphereYLine(sphere, velocity, Vector(add(-D.x, C.x), C.y, add(C.z, -D.z)));
    return EncloseRanges(pp, pn, np, nn);
}

// the edges parallel to z, through (C.x +/- D.x, C.y +/- D.y, C.z)
Range Intersect3d::IntersectBoxEdgesZ(const Sphere &sphere, const Vector &velocity, const AxialBox &box)
{
    Vector C, D;
    centerAndDelta(box, C, D);
    const Range pp = IntersectSphereZLine(sphere, velocity, Vector(add(C.x, D.x), add(C.y, D.y), C.z));
    const Range pn = IntersectSphereZLine(sphere, velocity, Vector(add(D.x, C.x), add(C.y, -D.y), C.z));
    const Range np = IntersectSphereZLine(sphere, velocity, Vector(add(-D.x, C.x), add(C.y, D.y), C.z));
    const Range nn = IntersectSphereZLine(sphere, velocity, Vector(add(-D.x, C.x), add(C.y, -D.y), C.z));
    return EncloseRanges(pp, pn, np, nn);
}

// ---- the torus ----------------------------------------------------------------------------------------------------------------------------

// rho = rplane^2 / rnorm^2, a0 = 4 R^2, b0 = R^2 - rplane^2; f = 1 - D.y^2, l = 2 (D.z B.z + B.x D.x), t = B.x^2 + B.z^2, g = rho D.y^2 + f
// q = a0 / g^2, m = (2 rho B.y D.y + l) / g and u = (rho B.y^2 + b0 + t) / g, both multiplied by the reciprocal of g (asm fdivr 1.0)
// C = {u^2 - q t, 2 u m - q l, (m^2 + 2u) - q f, 2m, 1} (asm), solved; the root pairs come back reversed and are swapped
bool Intersect3d::inttor(const Vector &base, const Vector &dcos, double radius, double rplane, double rnorm, int *nhits, double rhits[4])
{
    const X87::Rounder q;
    const E rp2 = q.e(rplane) * rplane;                         // stored as a double (fst [ebp-0x10])
    *nhits = 0;
    const E rho = rp2 / (q.e(rnorm) * rnorm);
    const E fco = 1.0 - q.e(dcos.y) * dcos.y;
    const E sumL = q.e(dcos.z) * base.z + q.e(base.x) * dcos.x;
    const double l = (sumL + sumL).v;                            // fadd st0,st0 / fstp qword
    const E t = q.e(base.x) * base.x + q.e(base.z) * base.z;
    const E g = (q.e(dcos.y) * dcos.y) * rho + fco;
    const E radius2 = q.e(radius) * radius;                      // fst qword (stored over the radius argument)
    const E qq = (radius2 * 4.0) / (g * g);                      // fdivp: a0 / g^2
    const E ginv = 1.0 / g;
    const E twoRho = ((q.e(base.y) * dcos.y) * rho);
    const E m = ((twoRho + twoRho) + l) * ginv;
    const E u = ((((q.e(base.y) * base.y) * rho) + (radius2 - rp2)) + t) * ginv;
    double c[5];
    c[4] = 1.0;
    c[3] = (m + m).v;
    c[2] = ((m * m + (u + u)) - qq * fco).v;
    const E um = u * m;
    c[1] = ((um + um) - qq * l).v;
    c[0] = (u * u - qq * t).v;
    *nhits = PolySolver::solveQuartic(c, rhits);
    double swap = rhits[0];
    rhits[0] = rhits[1];
    rhits[1] = swap;
    swap = rhits[2];
    rhits[2] = rhits[3];
    rhits[3] = swap;
    return *nhits != 0;
}

// N| = sqrt((N.z^2 + N.y^2) + N.x^2) as a double, N normalised, the roots of divided by |N|; NaN roots are skipped
// (asm fcomp st(0) / test ah,0x44 / jp), the others enclosed in double (min: hit < dmin, max: dmax < hit) and stored to floats at the end
Range Intersect3d::IntersectLineTorus_local(const Line3d &line, const Torus &torus)
{
    const X87::Rounder q;
    const Vector point = line.getPoint();
    Vector n = line.getNormal();
    const double nmag = q.sqrt((q.e(n.z) * n.z + q.e(n.y) * n.y) + q.e(n.x) * n.x).v;
    n.normalize();
    const double minor = torus.minorRadius;
    int count = 0;
    double hits[4] = {0.0, 0.0, 0.0, 0.0};
    inttor(point, n, torus.majorRadius, minor, minor, &count, hits);
    if (count == 0)
        return emptyRange();
    double dmin = kRealMax;
    double dmax = -static_cast<double>(kRealMax);
    for (int i = 0; i < count; ++i)
    {
        if (hits[i] != hits[i])
            continue;
        const double hit = (q.e(hits[i]) / nmag).v;
        if (hit < dmin)
            dmin = hit;
        if (dmax < hit)
            dmax = hit;
    }
    return Range(static_cast<float>(dmin), static_cast<float>(dmax));
}

// the line into the torus frame (transformToLocal, rotateToLocal); the local torus has the zero centre, the axis
// (0, 1, 0), the tangent (1, 0, 0), the binormal (0, 0, 1) and the same radii
Range Intersect3d::IntersectLineTorus(const Line3d &line, const Torus &torus)
{
    const Vector p = torus.transformToLocal(line.getPoint());
    const Vector n = torus.rotateToLocal(line.getNormal());
    Torus local;
    local.center = Vector::zero;
    local.axis = Vector(0.0f, 1.0f, 0.0f);
    local.tangent = Vector(1.0f, 0.0f, 0.0f);
    local.binormal = Vector(0.0f, 0.0f, 1.0f);
    local.majorRadius = torus.majorRadius;
    local.minorRadius = torus.minorRadius;
    return IntersectLineTorus_local(Line3d(p, n), local);
}

// the line of the sphere's centre along V against the torus around the ring whose tube is the sphere's radius
Range Intersect3d::IntersectSphereRing(const Sphere &sphere, const Vector &velocity, const Sphere &ring)
{
    Torus torus;
    torus.center = ring.getCenter();
    torus.axis = Vector(0.0f, 1.0f, 0.0f);
    torus.tangent = Vector(1.0f, 0.0f, 0.0f);
    torus.binormal = Vector(0.0f, 0.0f, 1.0f);
    torus.majorRadius = ring.getRadius();
    torus.minorRadius = sphere.getRadius();
    return IntersectLineTorus(Line3d(sphere.getCenter(), velocity), torus);
}

// ---- moving sphere against volumes --------------------------------------------------------------------------------------------------------

// Intersect2d::IntersectCircleCircle: rA + rB stored, its square stored; a velocity without x and z answers inf when the 3d distance of the
// centres (dz^2 + dy^2 + dx^2 in the register) is below or equal to the sum, else empty; otherwise the quadratic
Range Intersect3d::IntersectCircleCircle(const Sphere &a, const Vector &velocity, const Sphere &b)
{
    const X87::Rounder q;
    const E sum = q.e(a.getRadius()) + b.getRadius();
    const float sumF = f(sum);
    const float sum2 = f(sum * sumF);
    if (velocity.x == 0.0f && velocity.z == 0.0f)
    {
        const Vector &ca = a.getCenter();
        const Vector &cb = b.getCenter();
        const E dx = q.e(cb.x) - ca.x;
        const E dy = q.e(cb.y) - ca.y;
        const E dz = q.e(cb.z) - ca.z;
        const E distance = q.sqrt((dz * dz + dy * dy) + dx * dx);
        if (distance < sumF || distance.v == sumF)
            return infRange();
        return emptyRange();
    }
    float c[3];
    QuadraticPointPointXZ(c, a.getCenter(), velocity, b.getCenter());
    float t0, t1;
    if (SolveQuadratic(c, sum2, &t0, &t1))
        return Range(t0, t1);
    return emptyRange();
}

Range Intersect3d::IntersectSphereSphere(const Sphere &a, const Vector &velocity, const Sphere &b)
{
    const X87::Rounder q;
    float c[3];
    QuadraticPointPoint(c, a.getCenter(), velocity, b.getCenter());
    const E sum = q.e(a.getRadius()) + b.getRadius();
    float t0, t1;
    if (SolveQuadratic(c, f(sum * sum), &t0, &t1))
        return Range(t0, t1);

    // no solution (a resting sphere, or a miss): the point of the segment A .. A + V closest to B, against rA + rB (asm)
    const float radiusA = a.getRadius();
    const E length = q.sqrt((q.e(velocity.y) * velocity.y + q.e(velocity.z) * velocity.z) + q.e(velocity.x) * velocity.x);
    const float lengthF = f(length);
    Vector dir = Vector::zero;
    if (length > 0.0)
    {
        const E inv = 1.0 / q.e(lengthF);
        dir = Vector(f(inv * velocity.x), f(inv * velocity.y), f(inv * velocity.z));
    }
    const Vector &ca = a.getCenter();
    const Vector &cb = b.getCenter();
    const Vector delta(f(q.e(cb.x) - ca.x), f(q.e(cb.y) - ca.y), f(q.e(cb.z) - ca.z));
    E t = (q.e(delta.z) * dir.z + q.e(delta.y) * dir.y) + q.e(dir.x) * delta.x;
    if (t < 0.0)
        t = q.e(0.0);
    else if (t > lengthF)
        t = q.e(lengthF);
    const E sum2 = q.e(b.getRadius()) + radiusA;
    const float pz = f(q.e(dir.z) * t);
    const float ex = f(q.e(delta.x) - q.e(dir.x) * t);
    const E ey = q.e(delta.y) - q.e(dir.y) * t;
    const E ez = q.e(delta.z) - pz;
    const E distance2 = (ez * ez + ey * ey) + q.e(ex) * ex;
    if (sum2 * sum2 > distance2)
        return plusRange();
    return emptyRange();
}

Range Intersect3d::IntersectSphereCylinder(const Sphere &a, const Vector &velocity, const Cylinder &b)
{
    const X87::Rounder q;
    const Range tube = IntersectCircleCircle(a, velocity, Sphere(b.getBase(), b.getRadius()));
    const Range cylinderY(b.getBase().y, f(q.e(b.getHeight()) + b.getBase().y));
    const Range sphereY = a.getRangeY();
    const Range slab = IntersectRangeRange(sphereY, velocity.y, cylinderY);
    // IntersectRanges(tube, slab) inlined (asm)
    float volumeMin = (tube.getMin() < slab.getMin()) ? slab.getMin() : tube.getMin();
    float volumeMax = (slab.getMax() < tube.getMax()) ? slab.getMax() : tube.getMax();
    if (volumeMax < volumeMin)
        return emptyRange();

    // the rings at the top and at the base (each computed twice by the original, the second results kept)
    const Sphere topRing(Vector(b.getBase().x, f(q.e(b.getHeight()) + b.getBase().y), b.getBase().z), b.getRadius());
    const Sphere baseRing(b.getBase(), b.getRadius());
    const Range ringA = IntersectSphereRing(a, velocity, topRing);
    const Range ringB = IntersectSphereRing(a, velocity, baseRing);
    const Range boundary = EncloseRanges(ringA, ringB);

    // the sphere at the start of the range: centre = min * V + A (x and y unrounded products, min * V.z stored), the radius checked
    {
        const float t = volumeMin;
        const Vector center(f(q.e(t) * velocity.x + a.getCenter().x), f(q.e(t) * velocity.y + a.getCenter().y),
                            f(q.e(f(q.e(t) * velocity.z)) + a.getCenter().z));
        checkRadius(a.getRadius());
        if (q.e(ShapeTests::distanceSphereCylinder(Sphere(center, a.getRadius()), b)) > 0.01f)
        {
            if (boundary.getMax() < boundary.getMin())
                return emptyRange();
            volumeMin = boundary.getMin();
        }
    }
    {
        const float t = volumeMax;
        const Vector center(f(q.e(t) * velocity.x + a.getCenter().x), f(q.e(t) * velocity.y + a.getCenter().y),
                            f(q.e(f(q.e(t) * velocity.z)) + a.getCenter().z));
        checkRadius(a.getRadius());
        if (q.e(ShapeTests::distanceSphereCylinder(Sphere(center, a.getRadius()), b)) > 0.01f)
        {
            if (boundary.getMax() < boundary.getMin())
                return emptyRange();
            volumeMax = boundary.getMax();
        }
    }
    return Range(volumeMin, volumeMax);
}

// the centre into the cylinder's frame, the radius checked, the local cylinder, the velocity rotated
Range Intersect3d::IntersectSphereOCylinder(const Sphere &a, const Vector &velocity, const OrientedCylinder &b)
{
    const Vector center = b.transformToLocal(a.getCenter());
    checkRadius(a.getRadius());
    const Cylinder local = b.getLocalShape<Cylinder>();
    const Vector v = b.rotateToLocal(velocity);
    return IntersectSphereCylinder(Sphere(center, a.getRadius()), v, local);
}

Range Intersect3d::IntersectSphereABox(const Sphere &s, const Vector &v, const AxialBox &box)
{
    if (v.x == Vector::zero.x && v.y == Vector::zero.y && v.z == Vector::zero.z)
    {
        // a resting sphere: inside every face plane (distance at most the radius) -> [0, REAL_MAX], else empty (asm)
        const Vector *points[6] = {&box.getMax(), &box.getMin(), &box.getMax(), &box.getMin(), &box.getMax(), &box.getMin()};
        float planeD[6];
        for (int i = 0; i < 6; ++i)
            planeD[i] = f(-dotNormal(kBoxNormals[i], *points[i]));
        const float radius = s.getRadius();
        for (int i = 0; i < 6; ++i)
        {
            if ((dotNormal(kBoxNormals[i], s.getCenter()) + planeD[i]) > radius)
                return emptyRange();
        }
        return plusRange();
    }

    Range result = emptyRange();
    const Range slabX = box.getRangeX();
    const Range slabY = box.getRangeY();
    const Range slabZ = box.getRangeZ();
    const Range hitX = IntersectRangeRange(s.getRangeX(), v.x, slabX);
    const Range hitY = IntersectRangeRange(s.getRangeY(), v.y, slabY);
    const Range hitZ = IntersectRangeRange(s.getRangeZ(), v.z, slabZ);
    const Range allSlabs = IntersectRanges(IntersectRanges(hitX, hitY), hitZ);   // inlined (asm)
    const float hitMin = allSlabs.getMin();
    const float hitMax = allSlabs.getMax();
    if (hitMax < hitMin)
        return emptyRange();

    // the times at which the centre is inside each slab
    const Vector &c = s.getCenter();
    const Range centerX = IntersectFloatRange(c.x, v.x, slabX);
    const Range centerY = IntersectFloatRange(c.y, v.y, slabY);
    const Range centerZ = IntersectFloatRange(c.z, v.z, slabZ);

    // faces: the hit time is a contact time when the centre is inside two slabs then
    const int minCount = (containsValue(centerX, hitMin) ? 1 : 0) + (containsValue(centerY, hitMin) ? 1 : 0) + (containsValue(centerZ, hitMin) ? 1 : 0);
    const int maxCount = (containsValue(centerX, hitMax) ? 1 : 0) + (containsValue(centerY, hitMax) ? 1 : 0) + (containsValue(centerZ, hitMax) ? 1 : 0);
    if (minCount == 3 || maxCount == 3)
        return infRange();
    bool foundMin = false;
    bool foundMax = false;
    if (minCount == 2)
    {
        result.setMin(hitMin);
        foundMin = true;
    }
    if (maxCount == 2)
    {
        result.setMax(hitMax);
        foundMax = true;
    }
    if (foundMin && foundMax)
        return result;

    // edges: the first edge hit while the centre is inside the edge's slab
    float maxEdge = -kRealMax;
    float minEdge = kRealMax;
    const Range edgeX = IntersectBoxEdgesX(s, v, box);
    const Range edgeY = IntersectBoxEdgesY(s, v, box);
    const Range edgeZ = IntersectBoxEdgesZ(s, v, box);
    if (!foundMin)
    {
        if (containsValue(centerX, edgeX.getMin()) && edgeX.getMin() < minEdge)
            minEdge = edgeX.getMin();
        if (containsValue(centerY, edgeY.getMin()) && edgeY.getMin() < minEdge)
            minEdge = edgeY.getMin();
        if (containsValue(centerZ, edgeZ.getMin()) && edgeZ.getMin() < minEdge)
            minEdge = edgeZ.getMin();
    }
    if (!foundMax)
    {
        if (containsValue(centerX, edgeX.getMax()) && edgeX.getMax() > maxEdge)
            maxEdge = edgeX.getMax();
        if (containsValue(centerY, edgeY.getMax()) && edgeY.getMax() > maxEdge)
            maxEdge = edgeY.getMax();
        if (containsValue(centerZ, edgeZ.getMax()) && edgeZ.getMax() > maxEdge)
            maxEdge = edgeZ.getMax();
    }
    if (minEdge != kRealMax)
    {
        result.setMin(minEdge);
        foundMin = true;
    }
    if (-kRealMax != maxEdge)
    {
        result.setMax(maxEdge);
        foundMax = true;
    }
    if (foundMin && foundMax)
        return result;

    // corners (the jump table at visits them in AxialBox::getCorner order)
    Range corners = emptyRange();
    for (int i = 0; i < 8; ++i)
        corners = EncloseRanges(corners, IntersectSpherePoint(s, v, box.getCorner(i)));
    if (!(corners.getMax() < corners.getMin()))
    {
        if (!foundMin)
        {
            result.setMin(corners.getMin());
            foundMin = true;
        }
        if (!foundMax)
        {
            result.setMax(corners.getMax());
            foundMax = true;
        }
    }
    if (foundMin != foundMax)
        return emptyRange();
    return result;
}

// the centre into the box's frame, the radius checked, the local box, the velocity rotated
Range Intersect3d::IntersectSphereYBox(const Sphere &a, const Vector &velocity, const YawedBox &b)
{
    const Vector center = b.transformToLocal(a.getCenter());
    checkRadius(a.getRadius());
    const AxialBox local = b.getLocalShape();
    const Vector v = b.rotateToLocal(velocity);
    return IntersectSphereABox(Sphere(center, a.getRadius()), v, local);
}

Range Intersect3d::IntersectSphereOBox(const Sphere &a, const Vector &velocity, const OrientedBox &b)
{
    const Vector center = b.transformToLocal(a.getCenter());
    checkRadius(a.getRadius());
    const AxialBox local = b.getLocalShape();
    const Vector v = b.rotateToLocal(velocity);
    return IntersectSphereABox(Sphere(center, a.getRadius()), v, local);
}

Range Intersect3d::IntersectMultiShapes(const MultiShape &a, const Vector &velocity, const MultiShape &b)
{
    const MultiShape::ShapeType typeB = b.getShapeType();
    if (a.getShapeType() == MultiShape::MST_Sphere)
    {
        const Sphere sphereA = a.getSphere();
        switch (typeB)
        {
        case MultiShape::MST_Sphere:           return IntersectSphereSphere(sphereA, velocity, b.getSphere());
        case MultiShape::MST_Cylinder:         return IntersectSphereCylinder(sphereA, velocity, b.getCylinder());
        case MultiShape::MST_OrientedCylinder: return IntersectSphereOCylinder(sphereA, velocity, b.getOrientedCylinder());
        case MultiShape::MST_AxialBox:         return IntersectSphereABox(sphereA, velocity, b.getAxialBox());
        case MultiShape::MST_YawedBox:         return IntersectSphereYBox(sphereA, velocity, b.getYawedBox());
        case MultiShape::MST_OrientedBox:      return IntersectSphereOBox(sphereA, velocity, b.getOrientedBox());
        default:                               break;
        }
    }
    else if (typeB == MultiShape::MST_Sphere)
    {
        // B moves by -V against the sphere of A, whatever A is (MultiShape::getSphere: centre and extentX)
        const Sphere sphereB = b.getSphere();
        const Vector negative(-velocity.x, -velocity.y, -velocity.z);
        return IntersectSphereSphere(sphereB, negative, a.getSphere());
    }
    return emptyRange();
}

// ---- the rest of the swept family (no caller in this client) ------------------------------------------------------------------------------

namespace
{
    // the original passes its own argument slots (which hold pointers) as the output parameters; when that function writes nothing
    // (parallel lines) the "parameter" is the pointer's bit pattern read as a float
    float pointerBitsAsFloat(const void *p)
    {
        const uint32_t bits = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
        float v;
        std::memcpy(&v, &bits, sizeof(v));
        return v;
    }

    // Segment3d::getLine: {begin, end - begin}, each difference stored
    Line3d segmentLineOf(const Segment3d &s)
    {
        const X87::Rounder q;
        return Line3d(s.getBegin(), Vector(f(q.e(s.getEnd().x) - s.getBegin().x), f(q.e(s.getEnd().y) - s.getBegin().y), f(q.e(s.getEnd().z) - s.getBegin().z)));
    }

    // a line's point moved to time t (asm): t V.x + p.x and t V.y + p.y in the register, t V.z stored first
    Vector movedPoint(const Vector &p, const Vector &v, float t)
    {
        const X87::Rounder q;
        return Vector(f(q.e(t) * v.x + p.x), f(q.e(t) * v.y + p.y), f(q.e(f(q.e(t) * v.z)) + p.z));
    }
}

// Collision3d::ComponentAlong: (v. n) / (n. n) with the sums (z + x) + y and (z + y) + x of the machine code; 0 unless n. n > 0
double Intersect3d::ComponentAlong3d(const Vector &v, const Vector &n)
{
    const X87::Rounder q;
    const E s = (q.e(n.z) * n.z + q.e(n.x) * n.x) + q.e(n.y) * n.y;
    if (!(s > 0.0))
        return 0.0;
    return (((q.e(v.z) * n.z + q.e(v.y) * n.y) + q.e(v.x) * n.x) / s).v;
}

// the point relative to the line's point (stored floats) along the line's direction
double Intersect3d::ProjectAxis(const Line3d &line, const Vector &point)
{
    const X87::Rounder q;
    const Vector &p = line.getPoint();
    return ComponentAlong3d(Vector(f(q.e(point.x) - p.x), f(q.e(point.y) - p.y), f(q.e(point.z) - p.z)), line.getNormal());
}

// the centre's parameter -/+ radius / |n| (|n| = sqrt((n.y^2 + n.x^2) + n.z^2), the quotient stored)
Range Intersect3d::ProjectAxis(const Line3d &line, const Sphere &sphere)
{
    const X87::Rounder q;
    const Vector &n = line.getNormal();
    const E length = q.sqrt((q.e(n.y) * n.y + q.e(n.x) * n.x) + q.e(n.z) * n.z);
    const float r = f(q.e(sphere.getRadius()) / length);
    const E c = q.e(ProjectAxis(line, sphere.getCenter()));
    return Range(f(c - r), f(c + r));
}

// the begin's parameter (stored) and the end's; when the begin's is the smaller the range is (end, begin) (asm)
Range Intersect3d::ProjectAxis(const Line3d &line, const Segment3d &segment)
{
    const float a = static_cast<float>(ProjectAxis(line, segment.getBegin()));
    const double b = ProjectAxis(line, segment.getEnd());
    if (a < b)
        return Range(static_cast<float>(b), a);
    return Range(a, static_cast<float>(b));
}

// dist = (dz n.z + dy n.y) + dx n.x of the point relative to the plane's point, the velocity along the normal (n.z V.z + n.y V.y) + V.x n.x
// a velocity in the plane asks (which answers 0 or 1, never the "boundary" 2 that would give inf) and answers empty
Range Intersect3d::IntersectPointPlane(const Vector &point, const Vector &velocity, const Plane3d &plane)
{
    const X87::Rounder q;
    const Vector &n = plane.normal;
    const E dist = ((q.e(point.z) - plane.point.z) * n.z + (q.e(point.y) - plane.point.y) * n.y) + (q.e(point.x) - plane.point.x) * n.x;
    const E along = (q.e(n.z) * velocity.z + q.e(n.y) * velocity.y) + q.e(velocity.x) * n.x;
    if (along.v == 0.0)
    {
        const int result = Overlap3d::TestPointPlaneInside(point, plane) ? 1 : 0;
        return (result == 2) ? infRange() : emptyRange();
    }
    const float t = f(-(dist / along));
    return Range(t, t);
}

// the common normal N = normalize(A.n x B.n) (each component stored), the velocity along it (N. V) and the distance along it (N. (B - A))
// t = distance / velocity, empty for a velocity across N
Range Intersect3d::IntersectLineLine(const Line3d &a, const Vector &velocity, const Line3d &b)
{
    const X87::Rounder q;
    const Vector &an = a.getNormal();
    const Vector &bn = b.getNormal();
    const Vector d(f(q.e(b.getPoint().x) - a.getPoint().x), f(q.e(b.getPoint().y) - a.getPoint().y), f(q.e(b.getPoint().z) - a.getPoint().z));
    Vector n(f(q.e(an.y) * bn.z - q.e(bn.y) * an.z), f(q.e(bn.x) * an.z - q.e(an.x) * bn.z), f(q.e(bn.y) * an.x - q.e(an.y) * bn.x));
    n.normalize();
    const E along = (q.e(n.z) * velocity.z + q.e(n.y) * velocity.y) + q.e(n.x) * velocity.x;
    if (along.v == 0.0)
        return emptyRange();
    const E distance = (q.e(n.z) * d.z + q.e(n.y) * d.y) + q.e(n.x) * d.x;
    const float t = f(distance / along);
    return Range(t, t);
}

// the line against the segment's line, then the segment parameter of the closest approach of the moved line must be within [0, 1]
Range Intersect3d::IntersectLineSeg(const Line3d &a, const Vector &velocity, const Segment3d &b)
{
    const Range hit = IntersectLineLine(a, velocity, segmentLineOf(b));
    if (hit.getMax() < hit.getMin())
        return hit;
    const Line3d moved(movedPoint(a.getPoint(), velocity, hit.getMin()), a.getNormal());
    float u = pointerBitsAsFloat(&velocity);
    float v = pointerBitsAsFloat(&b);
    FloorGeometry::Distance3d::ClosestParamsLineLine(moved, segmentLineOf(b), u, v);
    if (v < 0.0f || v > 1.0f)
        return emptyRange();
    return hit;
}

// the same for a ray (as its line), whose own parameter must not be negative
Range Intersect3d::IntersectRaySeg(const Ray3d &a, const Vector &velocity, const Segment3d &b)
{
    const Range hit = IntersectLineLine(Line3d(a.getPoint(), a.getNormal()), velocity, segmentLineOf(b));
    if (hit.getMax() < hit.getMin())
        return hit;
    const Line3d moved(movedPoint(a.getPoint(), velocity, hit.getMin()), a.getNormal());
    float u = pointerBitsAsFloat(&velocity);
    float v = pointerBitsAsFloat(&b);
    FloorGeometry::Distance3d::ClosestParamsLineLine(moved, segmentLineOf(b), u, v);
    if (u < 0.0f || v < 0.0f || v > 1.0f)
        return emptyRange();
    return hit;
}

// the three edges (corner 0-1, 1-2, 2-0) enclosed
Range Intersect3d::IntersectLineTri(const Line3d &a, const Vector &velocity, const Triangle3d &t)
{
    const Range e0 = IntersectLineSeg(a, velocity, Segment3d(t.getCorner(0), t.getCorner(1)));
    const Range e1 = IntersectLineSeg(a, velocity, Segment3d(t.getCorner(1), t.getCorner(2)));
    const Range e2 = IntersectLineSeg(a, velocity, Segment3d(t.getCorner(2), t.getCorner(0)));
    return EncloseRanges(e0, e1, e2);
}

// the ray's point against the plane, then by the motion along the ray's direction (v = n_ray. V, register) and the direction
// 0 not) stands for the containment result
Range Intersect3d::IntersectRayPlane(const Ray3d &a, const Vector &velocity, const Plane3d &plane)
{
    const X87::Rounder q;
    const Range hitPointPlane = IntersectPointPlane(a.getPoint(), velocity, plane);
    const float hitTime = hitPointPlane.getMin();
    const Vector &rn = a.getNormal();
    const Vector &pn = plane.normal;
    const E along = (q.e(rn.z) * velocity.z + q.e(rn.y) * velocity.y) + q.e(rn.x) * velocity.x;
    const float d = f((q.e(pn.z) * rn.z + q.e(pn.y) * rn.y) + q.e(pn.x) * rn.x);
    if (along.v == 0.0)
    {
        const bool behind = Overlap3d::TestPointPlaneInside(a.getPoint(), plane);
        if (d == 0.0f)
            return emptyRange();
        if (d < 0.0f)
            return behind ? emptyRange() : infRange();
        return behind ? infRange() : emptyRange();
    }
    if (along < 0.0)
    {
        if (d == 0.0f)
            return hitPointPlane;
        if (d < 0.0f)
            return Range(-kRealMax, hitTime);
        return Range(hitTime, kRealMax);
    }
    if (d == 0.0f)
        return hitPointPlane;
    if (d < 0.0f)
        return Range(hitTime, kRealMax);
    return Range(-kRealMax, hitTime);
}

// the segment projected on the plane's normal line, the velocity along the normal in the x / z plane (stored), then
// Intersect1d::IntersectFloatRange(0, -velocity, projection) inlined
Range Intersect3d::IntersectSegPlane(const Segment3d &a, const Vector &velocity, const Plane3d &plane)
{
    const Line3d axis(plane.point, plane.normal);
    const float along = static_cast<float>(FloorGeometry::Collision2d::ComponentAlong(velocity, plane.normal));
    const Range projection = ProjectAxis(axis, a);
    return IntersectFloatRange(0.0f, -along, projection);
}

// the ray against the triangle's plane intersected with the line against its edges
Range Intersect3d::IntersectRayTri(const Ray3d &a, const Vector &velocity, const Triangle3d &t)
{
    const Range hitPlane = IntersectRayPlane(a, velocity, Overlap3d::TriangleToPlane(t));
    const Range hitEdges = IntersectLineTri(Line3d(a.getPoint(), a.getNormal()), velocity, t);
    return IntersectRanges(hitPlane, hitEdges);
}

// the same for a segment
Range Intersect3d::IntersectSegTri(const Segment3d &a, const Vector &velocity, const Triangle3d &t)
{
    const Range hitPlane = IntersectSegPlane(a, velocity, Overlap3d::TriangleToPlane(t));
    const Range hitEdges = IntersectLineTri(segmentLineOf(a), velocity, t);
    return IntersectRanges(hitPlane, hitEdges);
}

// as IntersectSegPlane, with the sphere projected
Range Intersect3d::IntersectSpherePlane(const Sphere &a, const Vector &velocity, const Plane3d &plane)
{
    const Line3d axis(plane.point, plane.normal);
    const float along = static_cast<float>(FloorGeometry::Collision2d::ComponentAlong(velocity, plane.normal));
    const Range projection = ProjectAxis(axis, a);
    return IntersectFloatRange(0.0f, -along, projection);
}

// the line of the centre against the torus grown by the sphere's radius; the Torus(centre, axis, R, r) constructor inlined: the tangent is
// axis x (0, 0, 1) with its multiplications by zero (asm), the binormal tangent x axis, each component stored
Range Intersect3d::IntersectSphereTorus(const Sphere &a, const Vector &velocity, const Torus &torus)
{
    const X87::Rounder q;
    const Vector &ax = torus.axis;
    const E zeroZ = q.e(ax.z) * 0.0;
    const Vector tangent(f(q.e(ax.y) - zeroZ), f(zeroZ - ax.x), f(q.e(ax.x) * 0.0 - q.e(ax.y) * 0.0));
    Torus grown;
    grown.center = torus.center;
    grown.axis = ax;
    grown.tangent = tangent;
    grown.binormal = Vector(f(q.e(ax.z) * tangent.y - q.e(ax.y) * tangent.z), f(q.e(ax.x) * tangent.z - q.e(ax.z) * tangent.x),
                            f(q.e(ax.y) * tangent.x - q.e(ax.x) * tangent.y));
    grown.majorRadius = torus.majorRadius;
    grown.minorRadius = f(q.e(torus.minorRadius) + a.getRadius());
    return IntersectLineTorus(Line3d(a.getCenter(), velocity), grown);
}

Range Intersect3d::IntersectABoxABox(const AxialBox &a, const Vector &velocity, const AxialBox &b)
{
    const Range x = IntersectRangeRange(a.getRangeX(), velocity.x, b.getRangeX());
    const Range y = IntersectRangeRange(a.getRangeY(), velocity.x, b.getRangeY());
    const Range z = IntersectRangeRange(a.getRangeZ(), velocity.x, b.getRangeZ());
    return IntersectRanges(IntersectRanges(x, y), z);
}
