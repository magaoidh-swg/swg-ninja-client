// Triangle3d.h -- IndexedTri and Triangle3d, the triangle records CollisionMesh hands out.
#ifndef SWG_SHARED_COLLISION_TRIANGLE3D_H
#define SWG_SHARED_COLLISION_TRIANGLE3D_H

#include "Shapes3d.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cmath>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct IndexedTri
{
    int m_indices[3];
};
SWG_PORTABLE_LAYOUT(sizeof(IndexedTri) == 12, "IndexedTri is three ints");

class Triangle3d
{
public:
    Triangle3d() : m_corner(), m_normal() {}
    Triangle3d(const Vector &c0, const Vector &c1, const Vector &c2)
        : m_corner(), m_normal()
    {
        m_corner[0] = c0;
        m_corner[1] = c1;
        m_corner[2] = c2;
        calcNormal();
    }

    const Vector &getCorner(int i) const { return m_corner[i % 3]; }
    void setCorner(int i, const Vector &v) { m_corner[i % 3] = v; calcNormal(); }
    const Vector &getNormal() const { return m_normal; }

    const Vector &getCornerA() const { return m_corner[0]; }
    const Vector &getCornerB() const { return m_corner[1]; }
    const Vector &getCornerC() const { return m_corner[2]; }
    void setCornerA(const Vector &v) { m_corner[0] = v; calcNormal(); }
    void setCornerB(const Vector &v) { m_corner[1] = v; calcNormal(); }
    void setCornerC(const Vector &v) { m_corner[2] = v; calcNormal(); }

    // corner(i + 1) - corner(i), one float subtraction per component (fld, fsub, fstp)
    Vector getEdgeDir(int whichEdge) const { return edgeDir(m_corner[(whichEdge + 1) % 3], m_corner[whichEdge % 3]); }
    Vector getEdgeDir0() const { return edgeDir(m_corner[1], m_corner[0]); }
    Vector getEdgeDir1() const { return edgeDir(m_corner[2], m_corner[1]); }
    Vector getEdgeDir2() const { return edgeDir(m_corner[0], m_corner[2]); }
    Line3d getEdgeLine(int whichEdge) const { return Line3d(m_corner[whichEdge % 3], getEdgeDir(whichEdge)); }
    Line3d getEdgeLine0() const { return Line3d(m_corner[0], getEdgeDir0()); }
    Line3d getEdgeLine1() const { return Line3d(m_corner[1], getEdgeDir1()); }
    Line3d getEdgeLine2() const { return Line3d(m_corner[2], getEdgeDir2()); }

    // swaps corners B and C so that the triangle faces the other way; the stored normal is left alone (the original does not recompute it)
    void flip() { const Vector t = m_corner[2]; m_corner[2] = m_corner[1]; m_corner[1] = t; }
    // ((n.z * d.z + n.y * d.y) + n.x * d.x) > 0, the products and sums in the x87 register precision (a NaN gives false)
    bool isFacing(const Vector &dir) const
    {
        const X87::Rounder q;
        const X87::Ext dot = (q.e(m_normal.z) * dir.z + q.e(m_normal.y) * dir.y) + q.e(m_normal.x) * dir.x;
        return dot.v > 0.0;
    }

    // area: half the length of the cross product of (c2 - c0) and (c1 - c0).  The x87 evaluation keeps c2 - c0 unrounded
    // stores c1 - c0 (x and y) and the first two cross product terms as floats, and leaves the last term unrounded.
    double getArea() const
    {
        const Vector &c0 = m_corner[0], &c1 = m_corner[1], &c2 = m_corner[2];
        const double ax = static_cast<double>(c2.x) - c0.x, ay = static_cast<double>(c2.y) - c0.y, az = static_cast<double>(c2.z) - c0.z;
        const float bx = static_cast<float>(static_cast<double>(c1.x) - c0.x);
        const float by = static_cast<float>(static_cast<double>(c1.y) - c0.y);
        const double bz = static_cast<double>(c1.z) - c0.z;
        const float n0 = static_cast<float>(static_cast<double>(by) * az - bz * ay);
        const float n1 = static_cast<float>(bz * ax - az * static_cast<double>(bx));
        const double n2 = ay * static_cast<double>(bx) - static_cast<double>(by) * ax;
        return std::sqrt((n2 * n2 + static_cast<double>(n1) * n1) + static_cast<double>(n0) * n0) * 0.5;
    }
    bool isDegenerate() const { return getArea() < static_cast<double>(1e-06f); }
    void calcNormal()
    {
        const Vector &c0 = m_corner[0], &c1 = m_corner[1], &c2 = m_corner[2];
        const Vector e12(c2.x - c1.x, c2.y - c1.y, c2.z - c1.z);
        const Vector e01(c1.x - c0.x, c1.y - c0.y, c1.z - c0.z);
        // x87: each cross product term is two products and their difference in the register precision (the products are rounded to the precision
        // control: the retail client runs at 24 bits), then stored as a float
        const X87::Rounder q;
        Vector n((q.e(e01.y) * e12.z - q.e(e01.z) * e12.y).toFloat(),
                 (q.e(e12.x) * e01.z - q.e(e01.x) * e12.z).toFloat(),
                 (q.e(e01.x) * e12.y - q.e(e12.x) * e01.y).toFloat());
        n.normalize();
        m_normal = n;
    }

private:
    static Vector edgeDir(const Vector &to, const Vector &from)
    {
        return Vector(static_cast<float>(static_cast<double>(to.x) - from.x), static_cast<float>(static_cast<double>(to.y) - from.y),
                      static_cast<float>(static_cast<double>(to.z) - from.z));
    }

    Vector m_corner[3];
    Vector m_normal;
};

SWG_PORTABLE_LAYOUT(sizeof(Triangle3d) == 0x30, "Triangle3d is 0x30 bytes (CollisionMesh::getTriangle fills a 48 byte local)");

#endif
