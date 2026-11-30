// ShapeFrames.cpp -- member functions of the sharedMath core shape records declared in ShapeUtils.h (Torus, OrientedBox, YawedBox,
// OrientedCylinder, Ribbon3d).  See ShapeUtils.cpp for the x87 conventions: sums keep the
// association of the original, extended temporaries are doubles, values are rounded to float where the original stored them.
#include "ShapeUtils.h"
#include "X87Precision.h"

namespace
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const X87::Ext &v) { return v.toFloat(); }   // fstp dword of an x87 register value
    // height * 0.5 + y in one x87 expression (fmul, fadd rounded to the precision control)
    inline float halfPlus(float height, float y) { const X87::Rounder q; return f(q.e(height) * 0.5 + y); }

    inline Vector subFloats(const Vector &a, const Vector &b) { return Vector(f(d(a.x) - b.x), f(d(a.y) - b.y), f(d(a.z) - b.z)); }
    inline Vector addFloats(const Vector &a, const Vector &b) { return Vector(f(d(a.x) + b.x), f(d(a.y) + b.y), f(d(a.z) + b.z)); }

    // frame of an OrientedCylinder: X = normalize(-axis.z, 0, axis.x) (unitX when too short), Z = normalize(X x axis)
    void cylinderFrame(const Vector &axis, Vector &x, Vector &z)
    {
        Vector t(-axis.z, 0.0f, axis.x);
        x = t.normalize() ? t : Vector::unitX;
        z = ShapeUtilsDetail::crossX87(x, axis);
        z.normalize();
    }
}

// ==================================================================================================================================
// Frame helpers
// ==================================================================================================================================

// a x b, the two products of every component in extended precision, the difference stored to a float
Vector ShapeUtilsDetail::crossX87(const Vector &a, const Vector &b)
{
    const X87::Rounder q;
    return Vector(f(q.e(a.y) * b.z - q.e(a.z) * b.y), f(q.e(a.z) * b.x - q.e(a.x) * b.z), f(q.e(a.x) * b.y - q.e(a.y) * b.x));
}

// Vector temp = zero; temp += a1 * v.x; temp += a2 * v.y; temp += a3 * v.z as compiled by the original:
// the x product of each stage stays extended, the y and z products and the z accumulator are stored to floats in between.
Vector ShapeUtilsDetail::rotateToWorldChain(const Vector &a1, const Vector &a2, const Vector &a3, const Vector &v)
{
    const X87::Rounder q;
    const Vector &zero = Vector::zero;
    const X87::Ext xAcc = q.e(v.x) * a1.x + zero.x;
    const X87::Ext yAcc = q.e(zero.y) + f(q.e(v.x) * a1.y);
    const float zStored = f(q.e(zero.z) + f(q.e(v.x) * a1.z));

    const float xStored = f(q.e(v.y) * a2.x + xAcc);
    const X87::Ext yAcc2 = yAcc + f(q.e(v.y) * a2.y);
    const X87::Ext zAcc2 = q.e(zStored) + f(q.e(v.y) * a2.z);

    const float x = f(q.e(v.z) * a3.x + xStored);
    const float y = f(yAcc2 + f(q.e(v.z) * a3.y));
    const float z = f(zAcc2 + f(q.e(v.z) * a3.z));
    return Vector(x, y, z);
}

// out.i = (a_i.z * v.z + a_i.y * v.y) + a_i.x * v.x
Vector ShapeUtilsDetail::rotateToLocalZYX(const Vector &a1, const Vector &a2, const Vector &a3, const Vector &v)
{
    const X87::Rounder q;
    return Vector(f((q.e(a1.z) * v.z + q.e(a1.y) * v.y) + q.e(a1.x) * v.x),
                  f((q.e(a2.z) * v.z + q.e(a2.y) * v.y) + q.e(a2.x) * v.x),
                  f((q.e(a3.z) * v.z + q.e(a3.y) * v.y) + q.e(a3.x) * v.x));
}

// out.i = (a_i.z * v.z + a_i.x * v.x) + a_i.y * v.y
Vector ShapeUtilsDetail::rotateToLocalZXY(const Vector &a1, const Vector &a2, const Vector &a3, const Vector &v)
{
    const X87::Rounder q;
    return Vector(f((q.e(a1.z) * v.z + q.e(a1.x) * v.x) + q.e(a1.y) * v.y),
                  f((q.e(a2.z) * v.z + q.e(a2.x) * v.x) + q.e(a2.y) * v.y),
                  f((q.e(a3.z) * v.z + q.e(a3.x) * v.x) + q.e(a3.y) * v.y));
}

Transform ShapeUtilsDetail::frameTransform(const Vector &a1, const Vector &a2, const Vector &a3, const Vector &t)
{
    Transform r;
    r.matrix[0][0] = a1.x; r.matrix[0][1] = a2.x; r.matrix[0][2] = a3.x; r.matrix[0][3] = t.x;
    r.matrix[1][0] = a1.y; r.matrix[1][1] = a2.y; r.matrix[1][2] = a3.y; r.matrix[1][3] = t.y;
    r.matrix[2][0] = a1.z; r.matrix[2][1] = a2.z; r.matrix[2][2] = a3.z; r.matrix[2][3] = t.z;
    return r;
}

// the p2l getters build an identity Transform and invert the l2p one
Transform ShapeUtilsDetail::invertedTransform(const Transform &l2p)
{
    Transform r;
    r.invert(l2p);
    return r;
}

// ==================================================================================================================================
// Torus
// ==================================================================================================================================

Vector Torus::transformToLocal(const Vector &v) const { return rotateToLocal(subFloats(v, center)); }
Vector Torus::transformToWorld(const Vector &v) const { return addFloats(rotateToWorld(v), center); }
// tangent, axis, binormal
Vector Torus::rotateToLocal(const Vector &v) const { return ShapeUtilsDetail::rotateToLocalZYX(tangent, axis, binormal, v); }
Vector Torus::rotateToWorld(const Vector &v) const { return ShapeUtilsDetail::rotateToWorldChain(tangent, axis, binormal, v); }

// ==================================================================================================================================
// OrientedBox
// ==================================================================================================================================

OrientedBox::OrientedBox(const AxialBox &box, const Transform &t)
    : center(), axisX(), axisY(), axisZ(), extentX(0.0f), extentY(0.0f), extentZ(0.0f)
{
    const X87::Rounder q;
    const float(*m)[4] = t.matrix;
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    const Vector sum(f(q.e(mx.x) + mn.x), f(q.e(mx.y) + mn.y), f(q.e(mx.z) + mn.z));
    const Vector h(f(q.e(sum.x) * 0.5), f(q.e(sum.y) * 0.5), f(q.e(sum.z) * 0.5));
    center = Vector(f(((q.e(h.x) * m[0][0] + q.e(h.z) * m[0][2]) + q.e(h.y) * m[0][1]) + m[0][3]),
                    f(((q.e(h.x) * m[1][0] + q.e(h.z) * m[1][2]) + q.e(h.y) * m[1][1]) + m[1][3]),
                    f(((q.e(h.x) * m[2][0] + q.e(h.z) * m[2][2]) + q.e(h.y) * m[2][1]) + m[2][3]));
    const Vector *units[3] = {&Vector::unitX, &Vector::unitY, &Vector::unitZ};
    Vector *axes[3] = {&axisX, &axisY, &axisZ};
    for (int i = 0; i < 3; ++i)
    {
        const Vector &u = *units[i];
        *axes[i] = Vector(f((q.e(u.x) * m[0][0] + q.e(u.z) * m[0][2]) + q.e(u.y) * m[0][1]),
                          f((q.e(u.x) * m[1][0] + q.e(u.z) * m[1][2]) + q.e(u.y) * m[1][1]),
                          f((q.e(u.x) * m[2][0] + q.e(u.z) * m[2][2]) + q.e(u.y) * m[2][1]));
    }
    extentX = f((q.e(mx.x) - mn.x) * 0.5);
    extentY = f((q.e(mx.y) - mn.y) * 0.5);
    extentZ = f((q.e(mx.z) - mn.z) * 0.5);
}

OrientedBox::OrientedBox(const AxialBox &box)
    : center(), axisX(Vector::unitX), axisY(Vector::unitY), axisZ(Vector::unitZ), extentX(0.0f), extentY(0.0f), extentZ(0.0f)
{
    const X87::Rounder q;
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    const Vector sum(f(q.e(mx.x) + mn.x), f(q.e(mx.y) + mn.y), f(q.e(mx.z) + mn.z));
    center = Vector(f(q.e(sum.x) * 0.5), f(q.e(sum.y) * 0.5), f(q.e(sum.z) * 0.5));
    extentX = f((q.e(mx.x) - mn.x) * 0.5);
    extentY = f((q.e(mx.y) - mn.y) * 0.5);
    extentZ = f((q.e(mx.z) - mn.z) * 0.5);
}

OrientedBox::OrientedBox(const YawedBox &box)
    : center(box.base.x, halfPlus(box.height, box.base.y), box.base.z), axisX(box.axisX), axisY(Vector::unitY), axisZ(box.axisZ),
      extentX(box.extentX), extentY(f(d(box.height) * 0.5)), extentZ(box.extentZ)
{
}

// The plane point is the face centre, centre +/- f(extent * axis); the normal is the outward axis, normalised in place.
void OrientedBox::facePlane(int whichFace, Vector &point, Vector &normal) const
{
    if (whichFace < 0 || whichFace > 5)
    {
        point = Vector::zero;
        normal = Vector::zero;
        normal.normalize();
        return;
    }
    const Vector *axes[3] = {&axisX, &axisY, &axisZ};
    const float extents[3] = {extentX, extentY, extentZ};
    const int which = whichFace % 3;
    const Vector &a = *axes[which];
    const float e = extents[which];
    const Vector v(f(d(e) * a.x), f(d(e) * a.y), f(d(e) * a.z));
    if (whichFace < 3)
    {
        point = Vector(f(d(v.x) + center.x), f(d(v.y) + center.y), f(d(v.z) + center.z));
        normal = a;
    }
    else
    {
        point = Vector(f(d(center.x) - v.x), f(d(center.y) - v.y), f(d(center.z) - v.z));
        normal = Vector(-a.x, -a.y, -a.z);
    }
    normal.normalize();
}

// AxialBox(-extents, extents)
AxialBox OrientedBox::getLocalShape() const
{
    return AxialBox(Vector(-extentX, -extentY, -extentZ), Vector(extentX, extentY, extentZ));
}

Transform OrientedBox::getTransform_l2p() const { return ShapeUtilsDetail::frameTransform(axisX, axisY, axisZ, center); }
Transform OrientedBox::getTransform_p2l() const { return ShapeUtilsDetail::invertedTransform(getTransform_l2p()); }
Vector OrientedBox::transformToLocal(const Vector &v) const { return rotateToLocal(subFloats(v, center)); }
Vector OrientedBox::transformToWorld(const Vector &v) const { return addFloats(rotateToWorld(v), center); }
Vector OrientedBox::rotateToLocal(const Vector &v) const { return ShapeUtilsDetail::rotateToLocalZYX(axisX, axisY, axisZ, v); }
Vector OrientedBox::rotateToWorld(const Vector &v) const { return ShapeUtilsDetail::rotateToWorldChain(axisX, axisY, axisZ, v); }

// The three scaled axes are built first (extent * axis component, each product stored as a float);
// every partial sum is a stored Vector (Vector::operator+ / operator- or the inline component loops of cases 0..3), in the
// association of the original's jump table.  Cases 1 and 3 add the centre to X (fld x; fadd centre), which is the same float sum.
Vector OrientedBox::getCorner(int whichCorner) const
{
    const Vector x(f(d(extentX) * axisX.x), f(d(extentX) * axisX.y), f(d(extentX) * axisX.z));
    const Vector y(f(d(extentY) * axisY.x), f(d(extentY) * axisY.y), f(d(extentY) * axisY.z));
    const Vector z(f(d(extentZ) * axisZ.x), f(d(extentZ) * axisZ.y), f(d(extentZ) * axisZ.z));
    switch (whichCorner)
    {
    case 0: return subFloats(subFloats(subFloats(center, x), y), z);
    case 1: return subFloats(subFloats(addFloats(x, center), y), z);
    case 2: return addFloats(subFloats(subFloats(center, x), y), z);
    case 3: return addFloats(subFloats(addFloats(x, center), y), z);
    case 4: return subFloats(addFloats(subFloats(center, x), y), z);
    case 5: return subFloats(addFloats(addFloats(center, x), y), z);
    case 6: return addFloats(addFloats(subFloats(center, x), y), z);
    case 7: return addFloats(addFloats(addFloats(center, x), y), z);
    default: return Vector(0.0f, 0.0f, 0.0f);
    }
}

// ==================================================================================================================================
// YawedBox
// ==================================================================================================================================

// {base.y, height + base.y}
Range YawedBox::getRangeY() const { return Range(base.y, f(d(height) + base.y)); }

// AxialBox((-extentX, -height/2, -extentZ), (extentX, height/2, extentZ))
AxialBox YawedBox::getLocalShape() const
{
    const Vector hi(extentX, f(d(height) * 0.5), extentZ);
    const Vector lo(-extentX, f(d(height) * -0.5), -extentZ);
    return AxialBox(lo, hi);
}

// columns axisX, unitY, axisZ; the translation is the BASE of the box
Transform YawedBox::getTransform_l2p() const { return ShapeUtilsDetail::frameTransform(axisX, Vector::unitY, axisZ, base); }
Transform YawedBox::getTransform_p2l() const { return ShapeUtilsDetail::invertedTransform(getTransform_l2p()); }

// relative to the centre (base + height/2 up)
Vector YawedBox::transformToLocal(const Vector &v) const
{
    const X87::Rounder q;
    const float cy = f(q.e(height) * 0.5 + base.y);
    return rotateToLocal(Vector(f(q.e(v.x) - base.x), f(q.e(v.y) - cy), f(q.e(v.z) - base.z)));
}

Vector YawedBox::transformToWorld(const Vector &v) const
{
    const X87::Rounder q;
    const float cy = f(q.e(height) * 0.5 + base.y);
    const Vector w = rotateToWorld(v);
    return Vector(f(q.e(base.x) + w.x), f(q.e(cy) + w.y), f(q.e(base.z) + w.z));
}

// out = (axisX. v, unitY. v, axisZ. v)
Vector YawedBox::rotateToLocal(const Vector &v) const { return ShapeUtilsDetail::rotateToLocalZYX(axisX, Vector::unitY, axisZ, v); }
Vector YawedBox::rotateToWorld(const Vector &v) const { return ShapeUtilsDetail::rotateToWorldChain(axisX, Vector::unitY, axisZ, v); }

// ==================================================================================================================================
// OrientedCylinder
// ==================================================================================================================================

// the association of the sums differs
void OrientedCylinder::init(const Vector &c, const Transform &t)
{
    const X87::Rounder q;
    const float(*m)[4] = t.matrix;
    base = Vector(f(((q.e(c.x) * m[0][0] + q.e(c.z) * m[0][2]) + q.e(c.y) * m[0][1]) + m[0][3]),
                  f(((q.e(m[1][1]) * c.y + q.e(m[1][0]) * c.x) + q.e(c.z) * m[1][2]) + m[1][3]),
                  f(((q.e(m[2][1]) * c.y + q.e(m[2][0]) * c.x) + q.e(c.z) * m[2][2]) + m[2][3]));
    const Vector &u = Vector::unitY;
    axis = Vector(f((q.e(u.x) * m[0][0] + q.e(u.z) * m[0][2]) + q.e(u.y) * m[0][1]),
                  f((q.e(u.x) * m[1][0] + q.e(u.z) * m[1][2]) + q.e(u.y) * m[1][1]),
                  f((q.e(u.y) * m[2][1] + q.e(u.x) * m[2][0]) + q.e(u.z) * m[2][2]));
}

// end = base + axis * height (the x product stays extended, y and z products are stored)
void OrientedCylinder::axisSegmentEnd(Vector &end) const
{
    const X87::Rounder q;
    end = Vector(f(q.e(height) * axis.x + base.x), f(q.e(f(q.e(height) * axis.y)) + base.y), f(q.e(f(q.e(height) * axis.z)) + base.z));
}

OrientedCircle OrientedCylinder::getBaseCircle() const { return OrientedCircle(base, axis, radius); }

OrientedCircle OrientedCylinder::getTopCircle() const
{
    Vector top;
    axisSegmentEnd(top);
    return OrientedCircle(top, axis, radius);
}

// Cylinder((0, -height/2, 0), radius, 2 * (height/2))
void OrientedCylinder::localShape(Vector &outBase, float &outRadius, float &outHeight) const
{
    const double e = d(height) * 0.5;
    outBase = Vector(0.0f, f(-e), 0.0f);
    outRadius = radius;
    outHeight = f(e + e);
}

// columns X, axis, Z and the centre base + axis * (height / 2) (all products extended)
Transform OrientedCylinder::getTransform_l2p() const
{
    const X87::Rounder q;
    Vector x, z;
    cylinderFrame(axis, x, z);
    const X87::Ext e = q.e(height) * 0.5;
    const Vector center(f(e * axis.x + base.x), f(e * axis.y + base.y), f(e * axis.z + base.z));
    return ShapeUtilsDetail::frameTransform(x, axis, z, center);
}

Transform OrientedCylinder::getTransform_p2l() const { return ShapeUtilsDetail::invertedTransform(getTransform_l2p()); }

// relative to the centre; x and y differences use the unrounded centre sums, z the stored one
Vector OrientedCylinder::transformToLocal(const Vector &v) const
{
    const X87::Rounder q;
    const X87::Ext e = q.e(height) * 0.5;
    const X87::Ext cx = e * axis.x + base.x;
    const X87::Ext cy = q.e(f(e * axis.y)) + base.y;
    const float cz = f(q.e(f(e * axis.z)) + base.z);
    return rotateToLocal(Vector(f(q.e(v.x) - cx), f(q.e(v.y) - cy), f(q.e(v.z) - cz)));
}

Vector OrientedCylinder::transformToWorld(const Vector &v) const
{
    const X87::Rounder q;
    const X87::Ext e = q.e(height) * 0.5;
    const Vector c(f(e * axis.x + base.x), f(q.e(f(e * axis.y)) + base.y), f(q.e(f(e * axis.z)) + base.z));
    const Vector w = rotateToWorld(v);
    return Vector(f(q.e(c.x) + w.x), f(q.e(c.y) + w.y), f(q.e(c.z) + w.z));
}

// out = (X. v, axis. v, Z. v) with the sums ((z + x) + y)
Vector OrientedCylinder::rotateToLocal(const Vector &v) const
{
    Vector x, z;
    cylinderFrame(axis, x, z);
    return ShapeUtilsDetail::rotateToLocalZXY(x, axis, z, v);
}

Vector OrientedCylinder::rotateToWorld(const Vector &v) const
{
    Vector x, z;
    cylinderFrame(axis, x, z);
    return ShapeUtilsDetail::rotateToWorldChain(x, axis, z, v);
}

// ==================================================================================================================================
// Ribbon3d
// ==================================================================================================================================

// pointB = line point + delta
void Ribbon3d::setBFromDelta(const Vector &point, const Vector &delta)
{
    pointB = Vector(f(d(point.x) + delta.x), f(d(point.y) + delta.y), f(d(point.z) + delta.z));
}

// E = B - A (extended), normal = normalize(E x dir) with the products extended and the difference stored
void Ribbon3d::planeParts(Vector &point, Vector &normal) const
{
    const X87::Rounder q;
    const X87::Ext ex = q.e(pointB.x) - pointA.x, ey = q.e(pointB.y) - pointA.y, ez = q.e(pointB.z) - pointA.z;
    point = pointA;
    normal = Vector(f(ey * dir.z - ez * dir.y), f(ez * dir.x - ex * dir.z), f(ex * dir.y - ey * dir.x));
    normal.normalize();
}
