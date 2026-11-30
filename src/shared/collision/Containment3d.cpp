// Containment3d.cpp -- see Containment3d.h.
#include "Containment3d.h"

#include "Fatal.h"
#include "ShapeUtils.h"
#include "X87Precision.h"

#include <cmath>

// Precision: the x87 register expressions are replayed with X87::Ext, rounded to the precision control of the calling thread after every
// fadd / fsub / fmul / fdiv / fsqrt -- 24 bits in the retail client, whose collision update CollisionWorld::update runs under
// FloatingPointUnit::setPrecision at PC_24; identity at 53 bits (tests that install nothing).  This covers the point / sphere
// tests, ShapeUtils::transform and the EncloseSphere helpers.  Only the values the
// original stores (fstp dword) are floats; everything else stays a register value.

namespace
{
    typedef X87::Ext E;
    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const E &v) { return v.toFloat(); }

    // "Sphere has negative radius" check that the Sphere constructors / shape helpers of the original perform
    inline void checkRadius(float radius)
    {
        if (radius < 0.0f)
            WarningStrictFatal("Sphere has negative radius");
    }
}

// ======================================================================
// Containment1d

int Containment1d::TestFloatBelow(float a, float b)
{
    if (a < b)
        return CR_Inside;
    if (a == b)
        return CR_Boundary;
    return CR_Outside;
}

int Containment1d::TestFloatAbove(float a, float b)
{
    if (b < a)
        return CR_Inside;
    if (a == b)
        return CR_Boundary;
    return CR_Outside;
}

int Containment1d::TestFloatRange(float value, const Range &range)
{
    if (range.getMax() <= value)
        return (value == range.getMax()) ? CR_Boundary : CR_Outside;
    if (range.getMin() < value)
        return CR_Inside;
    return (value == range.getMin()) ? CR_Boundary : CR_Outside;
}

// classifies range a against range b
int Containment1d::TestRangeRange(const Range &a, const Range &b)
{
    const float a0 = a.getMin(), a1 = a.getMax(), b0 = b.getMin(), b1 = b.getMax();
    if (a1 < b0)
        return CR_Outside;
    if (a1 == b0)
    {
        if (a0 < b0) return CR_TouchingOutside;
        if (a0 == b0) return CR_Boundary;
        return CR_Outside;
    }
    if (a1 < b1)
    {
        if (a0 < b0) return CR_Overlap;
        if (a0 == b0) return CR_TouchingInside;
        return CR_Inside;
    }
    if (a1 == b1)
    {
        if (a0 < b0) return CR_Overlap;
        return CR_TouchingInside;
    }
    if (a0 < b1) return CR_Overlap;
    if (a0 == b1) return CR_TouchingOutside;
    return CR_Outside;
}

int Containment::ComposeAxisTests(int a, int b)
{
    if (a != b)
    {
        if (a != 0 && b != 0)
        {
            if (a == 5 || b == 5)
                return 5;
            if (a == 3 || b == 3)
            {
                if (a == 2) return 5;
                if (b == 2) return 5;
            }
            else if (a != 2 && b != 2)
            {
                if (a != 4 && b != 4)
                    return 1;
                return 4;
            }
            return 2;
        }
        a = 0;
    }
    return a;
}

int Containment::ComposeAxisTests(int a, int b, int c)
{
    return ComposeAxisTests(ComposeAxisTests(a, b), c);
}

// ======================================================================
// Containment3d

// the offsets and both squared values are stored floats here
int Containment3d::TestPointSphere(const Vector &p, const Sphere &s)
{
    const X87::Rounder q;
    const Vector &c = p;
    const float dx = f(q.e(c.x) - s.getCenter().x);
    const float dy = f(q.e(c.y) - s.getCenter().y);
    const float dz = f(q.e(c.z) - s.getCenter().z);
    const float r2 = f(q.e(s.getRadius()) * s.getRadius());
    const float d2 = f((q.e(dz) * dz + q.e(dx) * dx) + q.e(dy) * dy);
    return Containment1d::TestFloatBelow(d2, r2);
}

// the horizontal offsets stay on the x87 stack, sqrt(dz dz + dx dx) is stored to a float
int Containment3d::TestPointCylinder(const Vector &p, const Cylinder &cyl)
{
    const X87::Rounder q;
    const E dx = q.e(p.x) - cyl.getBase().x;
    const E dz = q.e(p.z) - cyl.getBase().z;
    const float radial = f(q.sqrt(dz * dz + dx * dx));
    const int tube = Containment1d::TestFloatBelow(radial, cyl.getRadius());
    const Range rangeY(cyl.getBase().y, f(q.e(cyl.getHeight()) + cyl.getBase().y));
    const int slab = Containment1d::TestFloatRange(p.y, rangeY);
    return Containment::ComposeAxisTests(tube, slab);
}

// classifies sphere a against sphere b (the squared distance is stored, the squared radius sum
// stays a register value)
int Containment3d::TestSphereSphere(const Sphere &a, const Sphere &b)
{
    const X87::Rounder q;
    const E dx = q.e(b.getCenter().x) - a.getCenter().x;
    const E dy = q.e(b.getCenter().y) - a.getCenter().y;
    const E dz = q.e(b.getCenter().z) - a.getCenter().z;
    const float distSquared = f((dz * dz + dy * dy) + dx * dx);
    const E sum = q.e(a.getRadius()) + b.getRadius();
    const E sumSquared = sum * sum;
    if (distSquared > sumSquared.v)
        return CR_Outside;
    if (distSquared == sumSquared.v)
        return CR_TouchingOutside;
    const E root = q.sqrt(q.e(distSquared));
    const Range ra(f(root - a.getRadius()), f(q.e(a.getRadius()) + root));
    const Range rb(-b.getRadius(), b.getRadius());
    return Containment1d::TestRangeRange(ra, rb);
}

int Containment3d::TestPointABox(const Vector &p, const AxialBox &box)
{
    const int x = Containment1d::TestFloatRange(p.x, Range(box.getMin().x, box.getMax().x));
    const int y = Containment1d::TestFloatRange(p.y, Range(box.getMin().y, box.getMax().y));
    const int z = Containment1d::TestFloatRange(p.z, Range(box.getMin().z, box.getMax().z));
    return Containment::ComposeAxisTests(x, y, z);
}

// the point in the box's frame (YawedBox::transformToLocal, relative to the box centre) against the local box
int Containment3d::TestPointYBox(const Vector &p, const YawedBox &box)
{
    return TestPointABox(box.transformToLocal(p), box.getLocalShape());
}

// the same with OrientedBox::transformToLocal and getLocalShape
int Containment3d::TestPointOBox(const Vector &p, const OrientedBox &box)
{
    return TestPointABox(box.transformToLocal(p), box.getLocalShape());
}

// dispatch on the shape type; the oriented cylinder (type 2) and the invalid types answer 0 (outside)
int Containment3d::TestPointShape(const Vector &p, const MultiShape &shape)
{
    switch (shape.getShapeType())
    {
    case MultiShape::MST_Sphere: return TestPointSphere(p, shape.getSphere());
    case MultiShape::MST_Cylinder: return TestPointCylinder(p, shape.getCylinder());
    case MultiShape::MST_AxialBox: return TestPointABox(p, shape.getAxialBox());
    case MultiShape::MST_YawedBox: return TestPointYBox(p, shape.getYawedBox());
    case MultiShape::MST_OrientedBox: return TestPointOBox(p, shape.getOrientedBox());
    default:
        return CR_Outside;
    }
}

AxialBox Containment3d::EncloseABox(const std::vector<Vector> &vertices)
{
    AxialBox box;
    for (size_t i = 0; i < vertices.size(); ++i)
        box.add(vertices[i]);
    return box;
}

AxialBox Containment3d::EncloseABox(const Sphere &s)
{
    const float x = s.getCenter().x, y = s.getCenter().y, z = s.getCenter().z, r = s.getRadius();
    const Vector mn(x - r, y - r, z - r);
    const Vector mx(x + r, y + r, z + r);
    return AxialBox(mx, mn);
}

AxialBox Containment3d::EncloseABox(const Cylinder &c)
{
    const float cx = c.getBase().x;
    const float cy = f(static_cast<double>(c.getHeight()) * 0.5 + c.getBase().y);
    const float cz = c.getBase().z;
    const float r = c.getRadius();
    const Vector mx(f(static_cast<double>(r) + cx), f(static_cast<double>(cy) + static_cast<double>(c.getHeight()) * 0.5), f(static_cast<double>(cz) + r));
    const Vector mn(f(static_cast<double>(cx) - r), f(static_cast<double>(cy) - static_cast<double>(c.getHeight()) * 0.5), f(static_cast<double>(cz) - r));
    return AxialBox(mx, mn);
}

AxialBox Containment3d::EncloseABox(const AxialBox &a, const AxialBox &b)
{
    AxialBox result = a;
    result.add(b);
    return result;
}

// the half height is formed twice (fld height; fmul 0.5), one copy for the centre's y (stored), the
// other stays in a register for the radius sqrt(hh*hh + r*r) (faddp: the squared half height plus the squared radius)
Sphere Containment3d::EncloseSphere(const Cylinder &c)
{
    const X87::Rounder q;
    const E r = q.e(c.getRadius());
    const E hh = q.e(c.getHeight()) * 0.5;
    const float cy = f(hh + c.getBase().y);
    const float radius = f(q.sqrt(hh * hh + r * r));
    checkRadius(radius);
    return Sphere(Vector(c.getBase().x, cy, c.getBase().z), radius);
}

// the half extents (max - min) * 0.5 stay in registers, the centre sums (max + min) * 0.5 are stored (the z sum
// once more as a float before its halving), and the radius is sqrt((ez*ez + ey*ey) + ex*ex) -- z first
Sphere Containment3d::EncloseSphere(const AxialBox &box)
{
    const X87::Rounder q;
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    const E ex = (q.e(mx.x) - mn.x) * 0.5;
    const E ey = (q.e(mx.y) - mn.y) * 0.5;
    const E ez = (q.e(mx.z) - mn.z) * 0.5;
    const float sz = f(q.e(mx.z) + mn.z);
    const float cx = f((q.e(mx.x) + mn.x) * 0.5);
    const float cy = f((q.e(mx.y) + mn.y) * 0.5);
    const float cz = f(q.e(sz) * 0.5);
    const float radius = f(q.sqrt((ez * ez + ey * ey) + ex * ex));
    checkRadius(radius);
    return Sphere(Vector(cx, cy, cz), radius);
}

// the x and y sums stay in registers, the z sum is stored as a float before it is halved; the differences
// b - a stay in registers for sqrt((dz*dz + dy*dy) + dx*dx) * 0.5
Sphere Containment3d::EncloseSphere(const Vector &a, const Vector &b)
{
    const X87::Rounder q;
    const E sx = q.e(a.x) + b.x;
    const E sy = q.e(a.y) + b.y;
    const float sz = f(q.e(a.z) + b.z);
    const float cx = f(sx * 0.5), cy = f(sy * 0.5), cz = f(q.e(sz) * 0.5);
    const E dx = q.e(b.x) - a.x, dy = q.e(b.y) - a.y, dz = q.e(b.z) - a.z;
    const float radius = f(q.sqrt((dz * dz + dy * dy) + dx * dx) * 0.5);
    checkRadius(radius);
    return Sphere(Vector(cx, cy, cz), radius);
}

// the direction v - centre is stored and normalised (Vector::normalize); r * n.x stays in a register
// r * n.y and r * n.z are stored; the far point p = centre - r n keeps x and y in registers and stores z; the new centre is (p + v) * 0.5 per
// component, the radius sqrt((dz*dz + dy*dy) + dx*dx) * 0.5 with dx = v.x - p.x stored and dy, dz in registers
Sphere Containment3d::EncloseSphere(const Sphere &s, const Vector &v)
{
    const int test = TestPointSphere(v, s);
    if (test == CR_Inside || test == CR_TouchingInside || test == CR_Boundary)
        return s;
    const X87::Rounder q;
    Vector normal(f(q.e(v.x) - s.getCenter().x), f(q.e(v.y) - s.getCenter().y), f(q.e(v.z) - s.getCenter().z));
    normal.normalize();
    const E r = q.e(s.getRadius());
    const E nxr = q.e(normal.x) * r;                       // stays in a register
    const float nyr = f(q.e(normal.y) * r);                // stored
    const float nzr = f(q.e(normal.z) * r);                // stored
    const E px = q.e(s.getCenter().x) - nxr;
    const E py = q.e(s.getCenter().y) - nyr;
    const float pz = f(q.e(s.getCenter().z) - nzr);
    const float cx = f((px + v.x) * 0.5);
    const float cy = f((py + v.y) * 0.5);
    const float cz = f((q.e(pz) + v.z) * 0.5);
    const float dx = f(q.e(v.x) - px);
    const E dy = q.e(v.y) - py;
    const E dz = q.e(v.z) - pz;
    const float radius = f(q.sqrt((dz * dz + dy * dy) + q.e(dx) * dx) * 0.5);
    checkRadius(radius);
    return Sphere(Vector(cx, cy, cz), radius);
}

Sphere Containment3d::EncloseSphere(const Sphere &a, const Sphere &b)
{
    int test = TestSphereSphere(a, b);
    if (test == CR_Inside || test == CR_TouchingInside || test == CR_Boundary)
        return b;
    test = TestSphereSphere(b, a);
    if (test == CR_Inside || test == CR_TouchingInside || test == CR_Boundary)
        return a;
    const X87::Rounder q;
    Vector normal(f(q.e(b.getCenter().x) - a.getCenter().x), f(q.e(b.getCenter().y) - a.getCenter().y), f(q.e(b.getCenter().z) - a.getCenter().z));
    normal.normalize();
    // point on A opposite to B
    const E ra = q.e(a.getRadius());
    const E ax = q.e(a.getCenter().x) - q.e(normal.x) * ra;                                   // register
    const float anyr = f(q.e(normal.y) * ra), anzr = f(q.e(normal.z) * ra);                   // stored products
    const E ay = q.e(a.getCenter().y) - anyr;                                                  // register
    const float az = f(q.e(a.getCenter().z) - anzr);                                           // stored
    // point on B beyond B
    const E rb = q.e(b.getRadius());
    const E bnx = q.e(normal.x) * rb;                                                          // register
    const float bnyr = f(rb * normal.y), bnzr = f(q.e(normal.z) * rb);                         // stored products
    const E bx = bnx + b.getCenter().x;                                                        // register
    const float by = f(q.e(bnyr) + b.getCenter().y);                                           // stored
    const float bz = f(q.e(bnzr) + b.getCenter().z);                                           // stored
    const float cx = f((bx + ax) * 0.5);
    const float cy = f((q.e(by) + ay) * 0.5);
    const float cz = f((q.e(bz) + az) * 0.5);
    const float dx = f(bx - ax);
    const E dy = q.e(by) - ay;
    const E dz = q.e(bz) - az;
    const float radius = f(q.sqrt((dz * dz + dy * dy) + q.e(dx) * dx) * 0.5);
    checkRadius(radius);
    return Sphere(Vector(cx, cy, cz), radius);
}

Sphere Containment3d::EncloseSphere(const std::vector<Vector> &v)
{
    if (v.empty())
        return Sphere(Vector(0.0f, 0.0f, 0.0f), 0.0f);      // Sphere::zero
    if (v.size() == 1)
        return Sphere(v[0], 0.0f);
    Sphere s = EncloseSphere(v[0], v[1]);
    for (size_t i = 2; i < v.size(); ++i)
        s = EncloseSphere(s, v[i]);
    return s;
}

// ======================================================================
// ShapeUtils

namespace
{
    // The rigid part of transform(Sphere) / transform(Cylinder): x = ((m01 y + m02 z) + x m00) + m03, y and z as
    // ((m_i1 y + m_i0 x) + m_i2 z) + m_i3, each stored to a float.  The order matters: another
    // summation order only agrees with the original for rotations about one axis (one product zero).
    Vector rigidTransformPoint(const Vector &p, const Transform &t)
    {
        const X87::Rounder q;
        const float (&m)[3][4] = t.matrix;
        const float x = f(((q.e(m[0][1]) * p.y + q.e(m[0][2]) * p.z) + q.e(p.x) * m[0][0]) + m[0][3]);
        const float y = f(((q.e(m[1][1]) * p.y + q.e(m[1][0]) * p.x) + q.e(m[1][2]) * p.z) + m[1][3]);
        const float z = f(((q.e(m[2][1]) * p.y + q.e(m[2][0]) * p.x) + q.e(m[2][2]) * p.z) + m[2][3]);
        return Vector(x, y, z);
    }
}

// scale then rigid transform; both parts check the radius
Sphere ShapeUtils::transform(const Sphere &sphere, const Transform &t, float scale)
{
    const float sx = scale * sphere.getCenter().x, sy = scale * sphere.getCenter().y, sz = scale * sphere.getCenter().z;
    const float sr = sphere.getRadius() * scale;
    if (sr < 0.0f)
        WarningStrictFatal("Sphere has negative radius");
    const Vector c = rigidTransformPoint(Vector(sx, sy, sz), t);
    if (sr < 0.0f)
        WarningStrictFatal("Sphere has negative radius");
    return Sphere(c, sr);
}

// scale then translation
AxialBox ShapeUtils::transform(const AxialBox &box, const Transform &t, float scale)
{
    const Vector smin(scale * box.getMin().x, scale * box.getMin().y, scale * box.getMin().z);
    const Vector smax(scale * box.getMax().x, scale * box.getMax().y, scale * box.getMax().z);
    const AxialBox scaled(smin, smax);                   // normalises the corner order
    const Vector tmin(t.matrix[0][3] + scaled.getMin().x, t.matrix[1][3] + scaled.getMin().y, t.matrix[2][3] + scaled.getMin().z);
    const Vector tmax(t.matrix[0][3] + scaled.getMax().x, t.matrix[1][3] + scaled.getMax().y, t.matrix[2][3] + scaled.getMax().z);
    return AxialBox(tmin, tmax);
}

// scale then rigid transform of the base point
Cylinder ShapeUtils::transform(const Cylinder &c, const Transform &t, float scale)
{
    const float sx = scale * c.getBase().x, sy = scale * c.getBase().y, sz = scale * c.getBase().z;
    const float sr = c.getRadius() * scale, sh = c.getHeight() * scale;
    return Cylinder(rigidTransformPoint(Vector(sx, sy, sz), t), sr, sh);
}
