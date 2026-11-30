// MultiShape.cpp -- see MultiShape.h.
#include "MultiShape.h"

#include "Containment3d.h"
#include "Fatal.h"
#include "ShapeUtils.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const X87::Ext &v) { return v.toFloat(); }
    inline double d(float v) { return static_cast<double>(v); }

    // Vector::operator- / operator+ (and the inline component loops that do the same): one rounded float per component
    inline Vector subFloats(const Vector &a, const Vector &b) { return Vector(f(d(a.x) - b.x), f(d(a.y) - b.y), f(d(a.z) - b.z)); }
    inline Vector addFloats(const Vector &a, const Vector &b) { return Vector(f(d(a.x) + b.x), f(d(a.y) + b.y), f(d(a.z) + b.z)); }
    // a float times every component of a vector, each product stored (the Vector constructor takes three floats)
    inline Vector scaled(const Vector &v, float s) { return Vector(f(d(v.x) * s), f(d(v.y) * s), f(d(v.z) * s)); }

    // the bottom centre of the yawed box / oriented cylinder: centre - extentY * axisY.  The x product stays on the
    // x87 stack for its subtraction, the y and z products are stored floats first
    Vector bottomCenter(const Vector &center, const Vector &axisY, float extentY)
    {
        const X87::Rounder q;
        const float py = f(q.e(extentY) * axisY.y);
        const float pz = f(q.e(extentY) * axisY.z);
        return Vector(f(q.e(center.x) - q.e(extentY) * axisY.x), f(d(center.y) - py), f(d(center.z) - pz));
    }

    // [baseType][orientation] -> shape type; orientation 0 = axis aligned, 1 = yawed (Y axis only), 2 = oriented
    const int kShapeTypeTable[3][3] = {{0, 0, 0}, {1, 1, 2}, {3, 4, 5}};
    const float kAxisEpsilon = 1e-7f;
}

MultiShape::MultiShape()
    : m_baseType(MSBT_Invalid), m_shapeType(MST_Invalid), m_center(Vector::zero), m_axisX(Vector::unitX), m_axisY(Vector::unitY),
      m_axisZ(Vector::unitZ), m_extentX(1.0f), m_extentY(1.0f), m_extentZ(1.0f)
{
}

MultiShape::MultiShape(BaseType baseType, ShapeType shapeType, const Vector &center, const Vector &axisX, const Vector &axisY,
                       const Vector &axisZ, float extentX, float extentY, float extentZ)
    : m_baseType(baseType), m_shapeType(shapeType), m_center(center), m_axisX(axisX), m_axisY(axisY), m_axisZ(axisZ),
      m_extentX(extentX), m_extentY(extentY), m_extentZ(extentZ)
{
}

MultiShape::MultiShape(BaseType baseType, const Vector &center, const Vector &axisX, const Vector &axisY, const Vector &axisZ,
                       float extentX, float extentY, float extentZ)
    : m_baseType(baseType), m_shapeType(MST_Invalid), m_center(center), m_axisX(axisX), m_axisY(axisY), m_axisZ(axisZ),
      m_extentX(extentX), m_extentY(extentY), m_extentZ(extentZ)
{
    updateShapeType();
}

MultiShape::MultiShape(const Sphere &sphere)
    : m_baseType(MSBT_Sphere), m_shapeType(MST_Sphere), m_center(sphere.getCenter()), m_axisX(Vector::unitX), m_axisY(Vector::unitY),
      m_axisZ(Vector::unitZ), m_extentX(sphere.getRadius()), m_extentY(sphere.getRadius()), m_extentZ(sphere.getRadius())
{
}

// the centre of a cylinder shape is the middle of its axis
MultiShape::MultiShape(const Cylinder &cylinder)
    : m_baseType(MSBT_Cylinder), m_shapeType(MST_Cylinder),
      m_center(cylinder.getBase().x, f(static_cast<double>(cylinder.getHeight()) * 0.5 + cylinder.getBase().y), cylinder.getBase().z),
      m_axisX(Vector::unitX), m_axisY(Vector::unitY), m_axisZ(Vector::unitZ), m_extentX(cylinder.getRadius()),
      m_extentY(f(static_cast<double>(cylinder.getHeight()) * 0.5)), m_extentZ(cylinder.getRadius())
{
}

// centre = (max + min) * (1/2), extents = (max - min) * 0.5
MultiShape::MultiShape(const AxialBox &box)
    : m_baseType(MSBT_Box), m_shapeType(MST_AxialBox), m_center(0.0f, 0.0f, 0.0f), m_axisX(Vector::unitX), m_axisY(Vector::unitY),
      m_axisZ(Vector::unitZ), m_extentX(0.0f), m_extentY(0.0f), m_extentZ(0.0f)
{
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    const float sx = mx.x + mn.x, sy = mx.y + mn.y, sz = mx.z + mn.z;
    const double half = 1.0f / 2.0f;
    m_center = Vector(f(half * sx), f(half * sy), f(half * sz));
    m_extentX = f((static_cast<double>(mx.x) - mn.x) * 0.5);
    m_extentY = f((static_cast<double>(mx.y) - mn.y) * 0.5);
    m_extentZ = f((static_cast<double>(mx.z) - mn.z) * 0.5);
}

// an oriented cylinder: baseType 1, shapeType 2.  The centre is base + axis * (height / 2) (the product of the half height with
// each axis component is a stored float, then the float sum with the base); axisY is the cylinder axis, axisX = normalize(-axis.z, 0, axis.x) (unitX
// when that is too short, Vector::normalize returned false), axisZ = normalize(axisX x axisY) (cross, then); the extents are
// radius, height / 2, radius.  The original evaluates the (-z, 0, x) vector twice (once for the stored axisX, once for the cross product): same value.
MultiShape::MultiShape(const OrientedCylinder &cylinder)
    : m_baseType(MSBT_Cylinder), m_shapeType(MST_OrientedCylinder), m_center(), m_axisX(), m_axisY(cylinder.axis), m_axisZ(), m_extentX(cylinder.radius),
      m_extentY(0.0f), m_extentZ(cylinder.radius)
{
    const X87::Rounder q;
    const X87::Ext halfHeight = q.e(cylinder.height) * 0.5;   // fld height; fmul 0.5: stays in the register for the three products
    const Vector toMiddle(f(halfHeight * cylinder.axis.x), f(halfHeight * cylinder.axis.y), f(halfHeight * cylinder.axis.z));
    m_center = Vector(f(d(toMiddle.x) + cylinder.base.x), f(d(toMiddle.y) + cylinder.base.y), f(d(toMiddle.z) + cylinder.base.z));
    Vector side(-cylinder.axis.z, 0.0f, cylinder.axis.x);
    m_axisX = side.normalize() ? side : Vector::unitX;
    m_axisZ = ShapeUtilsDetail::crossX87(m_axisX, cylinder.axis);
    m_axisZ.normalize();
    m_extentY = f(halfHeight);
}

// a yawed box: baseType 2, shapeType 4.  The centre is the base raised by half the height ((height * 0.5) + base.y stays one x87
// expression), axisY = unitY, the extents are extentX, height / 2, extentZ.
MultiShape::MultiShape(const YawedBox &box)
    : m_baseType(MSBT_Box), m_shapeType(MST_YawedBox), m_center(), m_axisX(box.axisX), m_axisY(Vector::unitY), m_axisZ(box.axisZ), m_extentX(box.extentX),
      m_extentY(0.0f), m_extentZ(box.extentZ)
{
    const X87::Rounder q;
    m_center = Vector(box.base.x, f(q.e(box.height) * 0.5 + box.base.y), box.base.z);
    m_extentY = f(q.e(box.height) * 0.5);
}

// an oriented box: baseType 2, shapeType 5, a plain copy of the record
MultiShape::MultiShape(const OrientedBox &box)
    : m_baseType(MSBT_Box), m_shapeType(MST_OrientedBox), m_center(box.center), m_axisX(box.axisX), m_axisY(box.axisY), m_axisZ(box.axisZ),
      m_extentX(box.extentX), m_extentY(box.extentY), m_extentZ(box.extentZ)
{
}

// which of the three local axes still coincide with the world axes decides the shape type.  Each of the three tests
// keeps the differences in registers and compares ((dz*dz + dy*dy) + dx*dx), every step rounded to the precision control
// (24 bits in the retail client's collision update), with the float 1e-7.
void MultiShape::updateShapeType()
{
    const X87::Rounder q;
    auto aligned = [&q](const Vector &axis, const Vector &unit) {
        const X87::Ext dx = q.e(axis.x) - unit.x, dy = q.e(axis.y) - unit.y, dz = q.e(axis.z) - unit.z;
        return ((dz * dz + dy * dy) + dx * dx) < static_cast<double>(kAxisEpsilon);
    };
    const bool x = aligned(m_axisX, Vector::unitX);
    const bool y = aligned(m_axisY, Vector::unitY);
    const bool z = aligned(m_axisZ, Vector::unitZ);
    int orientation = 2;
    if (x)
    {
        if (y)
            orientation = z ? 0 : 1;
    }
    else if (y)
        orientation = 1;
    m_shapeType = kShapeTypeTable[m_baseType][orientation];
}

// radius sqrt((eY*eY + eZ*eZ) + eX*eX) in that order, every step in a register rounded to the precision control
Sphere MultiShape::getBoundingSphere() const
{
    float radius;
    if (m_baseType == MSBT_Sphere)
        radius = m_extentX;
    else
    {
        const X87::Rounder q;
        const X87::Ext ex = q.e(m_extentX), ey = q.e(m_extentY), ez = q.e(m_extentZ);
        radius = f(q.sqrt((ey * ey + ez * ez) + ex * ex));
    }
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius");
    return Sphere(m_center, radius);
}

// The axis aligned shapes answer their own box.  The others grow an empty box
// over eight corners with AxialBox::add, in the corner order of the original (the order only matters for signed zeros)
//   oriented cylinder / oriented box (types 2 and 5): the OrientedBox record and OrientedBox::getCorner
//   yawed box (type 4): the YawedBox record and its corners inline, from the BOTTOM centre
//     X = axisX * extentX, U = unitY * height, Z = axisZ * extentZ (all three rebuilt, as stored floats, in every iteration)
//     corner 0..3 = (base -/+ X) -/+ Z (bit 0 X, bit 1 Z), corners 4..7 the same plus U; every partial sum a stored Vector.
// Any other type gives the empty box.
AxialBox MultiShape::getBoundingBox() const
{
    switch (m_shapeType)
    {
    case MST_Sphere:
    case MST_Cylinder:
    case MST_AxialBox:
        return getAxialBox();
    case MST_OrientedCylinder:
    case MST_OrientedBox:
    {
        const OrientedBox box = getOrientedBox();
        AxialBox result;
        for (int corner = 0; corner < 8; ++corner)
            result.add(box.getCorner(corner));
        return result;
    }
    case MST_YawedBox:
    {
        const YawedBox box = getYawedBox();
        AxialBox result;
        for (int corner = 0; corner < 8; ++corner)
        {
            const Vector x = scaled(box.axisX, box.extentX);
            const Vector up = scaled(Vector::unitY, box.height);
            const Vector z = scaled(box.axisZ, box.extentZ);
            Vector v;
            switch (corner)
            {
            case 0: v = subFloats(subFloats(box.base, x), z); break;
            case 1: v = subFloats(addFloats(box.base, x), z); break;
            case 2: v = addFloats(subFloats(box.base, x), z); break;
            case 3: v = addFloats(addFloats(box.base, x), z); break;
            case 4: v = addFloats(subFloats(subFloats(box.base, x), z), up); break;
            case 5: v = addFloats(subFloats(addFloats(box.base, x), z), up); break;
            case 6: v = addFloats(addFloats(subFloats(box.base, x), z), up); break;
            case 7: v = addFloats(addFloats(addFloats(box.base, x), z), up); break;
            default: v = Vector(0.0f, 0.0f, 0.0f); break;
            }
            result.add(v);
        }
        return result;
    }
    default:
        return AxialBox();
    }
}

OrientedCylinder MultiShape::getOrientedCylinder() const
{
    OrientedCylinder cylinder;
    cylinder.base = bottomCenter(m_center, m_axisY, m_extentY);
    cylinder.axis = m_axisY;
    cylinder.radius = m_extentX;
    cylinder.height = f(d(m_extentY) + m_extentY);   // fadd st(0), st(0)
    cylinder.axis.normalize();
    return cylinder;
}

YawedBox MultiShape::getYawedBox() const
{
    YawedBox box;
    box.base = bottomCenter(m_center, m_axisY, m_extentY);
    box.axisX = m_axisX;
    box.axisZ = m_axisZ;
    box.extentX = m_extentX;
    box.extentZ = m_extentZ;
    box.height = f(d(m_extentY) + m_extentY);
    return box;
}

OrientedBox MultiShape::getOrientedBox() const
{
    return OrientedBox(m_center, m_axisX, m_axisY, m_axisZ, m_extentX, m_extentY, m_extentZ);
}

Sphere MultiShape::getSphere() const
{
    if (m_extentX < 0.0f)
        WarningStrictFatal("Sphere has negative radius");
    return Sphere(m_center, m_extentX);
}

// base = centre - extentY * axisY, height = 2 * extentY.  The y and z products are stored floats before their subtraction,
// only the x product stays on the x87 stack; keeping all three unrounded would
// differ as soon as axisY is not exactly unitY (a cylinder placed by a transform whose Y axis is within the 1e-7 tolerance)
Cylinder MultiShape::getCylinder() const
{
    return Cylinder(bottomCenter(m_center, m_axisY, m_extentY), m_extentX, f(static_cast<double>(m_extentY) + m_extentY));
}

// AxialBox(center - extents, center + extents) with the corner order normalised
AxialBox MultiShape::getAxialBox() const
{
    const Vector lo(m_center.x - m_extentX, m_center.y - m_extentY, m_center.z - m_extentZ);
    const Vector hi(m_extentX + m_center.x, m_extentY + m_center.y, m_extentZ + m_center.z);
    return AxialBox(lo, hi);
}

Sphere MultiShape::getLocalSphere() const
{
    if (m_extentX < 0.0f)
        WarningStrictFatal("Sphere has negative radius");
    return Sphere(Vector::zero, m_extentX);
}

// base (0, -extentY, 0)
Cylinder MultiShape::getLocalCylinder() const
{
    return Cylinder(Vector(0.0f, -m_extentY, 0.0f), m_extentX, f(static_cast<double>(m_extentY) + m_extentY));
}

AxialBox MultiShape::getLocalAxialBox() const
{
    const Vector lo(-m_extentX, -m_extentY, -m_extentZ);
    const Vector hi(m_extentX, m_extentY, m_extentZ);
    return AxialBox(lo, hi);
}

// the columns of the rotation part are the axes
Transform MultiShape::getTransform_l2p() const
{
    Transform t;
    t.matrix[0][0] = m_axisX.x; t.matrix[0][1] = m_axisY.x; t.matrix[0][2] = m_axisZ.x; t.matrix[0][3] = m_center.x;
    t.matrix[1][0] = m_axisX.y; t.matrix[1][1] = m_axisY.y; t.matrix[1][2] = m_axisZ.y; t.matrix[1][3] = m_center.y;
    t.matrix[2][0] = m_axisX.z; t.matrix[2][1] = m_axisY.z; t.matrix[2][2] = m_axisZ.z; t.matrix[2][3] = m_center.z;
    return t;
}

// Every product and sum is an x87 register value rounded to the precision control (X87::Ext: 24 bits
// in the retail client's collision update, identity at 53); only the transformed centre and the rotated axes are stored as floats.
MultiShape ShapeUtils::transform(const MultiShape &s, const Transform &t, float scale)
{
    typedef X87::Ext E;
    const X87::Rounder q;
    const float (&m)[3][4] = t.matrix;
    // the scaled centre stays in registers (never stored as a float)
    const E A = q.e(scale) * s.getCenter().x, B = q.e(scale) * s.getCenter().y, C = q.e(scale) * s.getCenter().z;
    const float nx = f(((A * m[0][0] + C * m[0][2]) + B * m[0][1]) + m[0][3]);
    const float ny = f(((C * m[1][2] + B * m[1][1]) + A * m[1][0]) + m[1][3]);
    const float nz = f(((A * m[2][0] + C * m[2][2]) + B * m[2][1]) + m[2][3]);
    auto d = [&q](float a, float b) { return q.e(a) * b; };
    // axis X is rotated with (m02*z + m01*y) + m00*x etc., the Y and Z axes use the other two orders of the original
    const Vector &ax0 = s.getAxisX(), &ay0 = s.getAxisY(), &az0 = s.getAxisZ();
    Vector ax(f((d(m[0][2], ax0.z) + d(m[0][1], ax0.y)) + d(m[0][0], ax0.x)),
              f((d(m[1][0], ax0.x) + d(m[1][2], ax0.z)) + d(m[1][1], ax0.y)),
              f((d(m[2][0], ax0.x) + d(ax0.z, m[2][2])) + d(ax0.y, m[2][1])));
    Vector ay(f((d(ay0.x, m[0][0]) + d(ay0.z, m[0][2])) + d(ay0.y, m[0][1])),
              f((d(ay0.x, m[1][0]) + d(ay0.z, m[1][2])) + d(ay0.y, m[1][1])),
              f((d(ay0.z, m[2][2]) + d(ay0.y, m[2][1])) + d(ay0.x, m[2][0])));
    Vector az(f((d(az0.z, m[0][2]) + d(az0.y, m[0][1])) + d(az0.x, m[0][0])),
              f((d(az0.x, m[1][0]) + d(az0.z, m[1][2])) + d(az0.y, m[1][1])),
              f((d(az0.z, m[2][2]) + d(az0.y, m[2][1])) + d(az0.x, m[2][0])));
    ax.normalize();
    ay.normalize();
    az.normalize();
    return MultiShape(s.getBaseType(), Vector(nx, ny, nz), ax, ay, az, s.getExtentX() * scale, s.getExtentY() * scale, s.getExtentZ() * scale);
}

// the register expressions follow the x87 precision control (X87::Ext: 24 bits in the retail client)
Line3d ShapeUtils::transform_p2l(const Line3d &line, const Transform &l2p, float scale)
{
    typedef X87::Ext E;
    const X87::Rounder q;
    const float (&t)[3][4] = l2p.matrix;
    const Vector &p = line.getPoint();
    const Vector &n = line.getNormal();
    const E x = q.e(p.x) - t[0][3];
    const E y = q.e(p.y) - t[1][3];
    const E z = q.e(p.z) - t[2][3];
    const float sx = f((x * t[0][0] + z * t[2][0]) + y * t[1][0]);
    const float sy = f((x * t[0][1] + z * t[2][1]) + y * t[1][1]);
    const E sz = (x * t[0][2] + z * t[2][2]) + y * t[1][2];
    const E k = 1.0 / q.e(scale);
    const float px = f(q.e(sx) * k);
    const float py = f(q.e(sy) * k);
    const float pz = f(sz * k);
    const float dx = f((q.e(n.x) * t[0][0] + q.e(n.z) * t[2][0]) + q.e(n.y) * t[1][0]);
    const float dy = f((q.e(t[0][1]) * n.x + q.e(t[2][1]) * n.z) + q.e(t[1][1]) * n.y);
    const float dz = f((q.e(n.z) * t[2][2] + q.e(n.y) * t[1][2]) + q.e(t[0][2]) * n.x);
    return Line3d(Vector(px, py, pz), Vector(dx, dy, dz));
}

// The original returns the result in an x87 register and the caller stores it as a float, so the value returned here is the float of the register.
//   sphere / cylinder     extentX
//   oriented cylinder     max(|sqrt(axisY.x^2 + axisY.z^2) * extentX + axisY.y * extentY|, sqrt(extentX^2 + (axisY.y * extentY)^2)): the product
//                         axisY.y * extentY stays a register value (never stored), the two results are stored floats that are compared (a < b ? b : a)
//   axial / yawed box     sqrt(extentZ^2 + extentX^2)
//   oriented box          the four upper corners Y + X +- Z and Y - X +- Z built the way the code builds them (every product and every sum a stored
//                         float, the same vectors rebuilt for each corner), the largest planar distance sqrt(c.z^2 + c.x^2) of the four: the maxima are
//                         taken between a register value and a stored float (C against D, A against B) and then between the two stored winners
//   other  0
float MultiShape::calcAvoidanceRadius() const
{
    typedef X87::Ext E;
    const X87::Rounder q;
    switch (m_shapeType)
    {
    case MST_Sphere:
    case MST_Cylinder:
        return m_extentX;
    case MST_OrientedCylinder:
    {
        const E vertical = q.e(m_axisY.y) * m_extentY;
        const E planar = q.sqrt(q.e(m_axisY.x) * m_axisY.x + q.e(m_axisY.z) * m_axisY.z);
        const E twoContactReg = planar * m_extentX + vertical;
        const float twoContact = static_cast<float>(std::fabs(twoContactReg.v));   // fabs, fstp dword
        const float fourContact = f(q.sqrt(q.e(m_extentX) * m_extentX + vertical * vertical));
        return twoContact < fourContact ? fourContact : twoContact;
    }
    case MST_AxialBox:
    case MST_YawedBox:
        return f(q.sqrt(q.e(m_extentZ) * m_extentZ + q.e(m_extentX) * m_extentX));
    case MST_OrientedBox:
    {
        const Vector y = scaled(m_axisY, m_extentY);
        const Vector x = scaled(m_axisX, m_extentX);
        const Vector z = scaled(m_axisZ, m_extentZ);
        const Vector xy = addFloats(x, y);
        const Vector a = addFloats(xy, z);          // Y + X + Z
        const Vector b = subFloats(xy, z);          // Y + X - Z
        const Vector yx = subFloats(y, x);
        const Vector c = addFloats(z, yx);          // Y - X + Z
        const Vector dd = subFloats(yx, z);         // Y - X - Z
        auto planar = [&q](const Vector &v) { return q.sqrt(q.e(v.z) * v.z + q.e(v.x) * v.x); };
        const E magA = planar(a);
        const float magB = f(planar(b));
        const E magC = planar(c);
        const float magD = f(planar(dd));
        const float magAStored = f(magA);
        const float magCStored = f(magC);
        const float cd = magC.v < static_cast<double>(magD) ? magD : magCStored;       // compared against the stored D, the winner is a stored float
        const float ab = magA.v < static_cast<double>(magB) ? magB : magAStored;
        return ab < cd ? cd : ab;
    }
    default:
        return 0.0f;
    }
}

// the inverse of getTransform_l2p (a fresh identity-less Transform, Transform::invert)
Transform MultiShape::getTransform_p2l() const
{
    return ShapeUtilsDetail::invertedTransform(getTransform_l2p());
}

// the same shape moved by `t`: centre + t with one float sum per component (translation first: float add commutes)
MultiShape ShapeUtils::translate(const MultiShape &shape, const Vector &t)
{
    const Vector center(f(d(t.x) + shape.getCenter().x), f(d(shape.getCenter().y) + t.y), f(d(shape.getCenter().z) + t.z));
    return MultiShape(shape.getBaseType(), shape.getShapeType(), center, shape.getAxisX(), shape.getAxisY(),
                      shape.getAxisZ(), shape.getExtentX(), shape.getExtentY(), shape.getExtentZ());
}
