// CollisionUtils.cpp -- see CollisionUtils.h.
#include "CollisionUtils.h"

#include "CellProperty.h"
#include "Fatal.h"
#include "Object.h"
#include "Transform.h"
#include "X87Precision.h"

namespace
{
    inline double d(float v) { return static_cast<double>(v); }

    inline int previousIndex(int index, int count) { return (index > 0) ? index - 1 : count - 1; }
    inline int nextIndex(int index, int count) { return (index < count - 1) ? index + 1 : 0; }
}

namespace CollisionUtils
{
    // world <-> cell cases use the transform of the cell's owner directly; two different cells go through world space with the
    // intermediate vector stored as floats and the second transform applied with the translation subtracted before the rotation.
    // The x87 sequences with every fadd / fsub / fmul rounded to the precision control (24 bits inside
    // CollisionWorld::update, identity at 53)
    Vector transformToCell(const CellProperty *cell, const Vector &p, const CellProperty *destinationCell)
    {
        const CellProperty *world = CellProperty::getWorldCellProperty();
        if (cell == nullptr)
            cell = world;
        if (destinationCell == nullptr)
            destinationCell = world;
        if (cell == destinationCell)
            return p;
        if (cell == world)
            return destinationCell->getOwner().getTransform_o2w().rotateTranslate_p2l(p);
        if (destinationCell == world)
            return cell->getOwner().getTransform_o2w().rotateTranslate_l2p(p);

        const X87::Rounder q;
        const Transform &a = cell->getOwner().getTransform_o2w();
        const float wx = (((q.e(a.matrix[0][2]) * p.z + q.e(a.matrix[0][1]) * p.y) + q.e(a.matrix[0][0]) * p.x) + a.matrix[0][3]).toFloat();
        const float wy = (((q.e(a.matrix[1][2]) * p.z + q.e(a.matrix[1][0]) * p.x) + q.e(a.matrix[1][1]) * p.y) + a.matrix[1][3]).toFloat();
        const float wz = (((q.e(a.matrix[2][2]) * p.z + q.e(a.matrix[2][0]) * p.x) + q.e(a.matrix[2][1]) * p.y) + a.matrix[2][3]).toFloat();
        const Transform &n = destinationCell->getOwner().getTransform_o2w();
        // the three differences stay in registers
        const X87::Ext dx = q.e(wx) - n.matrix[0][3];
        const X87::Ext dy = q.e(wy) - n.matrix[1][3];
        const X87::Ext dz = q.e(wz) - n.matrix[2][3];
        // every output sums the z, y, x terms in that order (unlike rotateToCell below)
        return Vector(((dz * n.matrix[2][0] + dy * n.matrix[1][0]) + dx * n.matrix[0][0]).toFloat(),
                      ((dz * n.matrix[2][1] + dy * n.matrix[1][1]) + dx * n.matrix[0][1]).toFloat(),
                      ((dz * n.matrix[2][2] + dy * n.matrix[1][2]) + dx * n.matrix[0][2]).toFloat());
    }

    Vector transformToWorld(const CellProperty *cell, const Vector &position) { return transformToCell(cell, position, CellProperty::getWorldCellProperty()); }

    Vector transformFromWorld(const Vector &position, const CellProperty *cell) { return transformToCell(CellProperty::getWorldCellProperty(), position, cell); }

    // the same for a direction (no translation); every step rounded to the precision control
    Vector rotateToCell(const CellProperty *cell, const Vector &v, const CellProperty *destinationCell)
    {
        const CellProperty *world = CellProperty::getWorldCellProperty();
        if (cell == nullptr)
            cell = world;
        if (destinationCell == nullptr)
            destinationCell = world;
        if (cell == destinationCell)
            return v;
        const X87::Rounder q;
        if (cell == world)
        {
            // the compiler emitted copy of Transform::rotate_p2l(Vector)
            const Transform &t = destinationCell->getOwner().getTransform_o2w();
            const float z = ((q.e(t.matrix[2][2]) * v.z + q.e(t.matrix[0][2]) * v.x) + q.e(t.matrix[1][2]) * v.y).toFloat();
            const float y = ((q.e(t.matrix[2][1]) * v.z + q.e(t.matrix[0][1]) * v.x) + q.e(t.matrix[1][1]) * v.y).toFloat();
            const float x = ((q.e(t.matrix[2][0]) * v.z + q.e(t.matrix[1][0]) * v.y) + q.e(v.x) * t.matrix[0][0]).toFloat();
            return Vector(x, y, z);
        }
        const Transform &a = cell->getOwner().getTransform_o2w();
        const float wx = ((q.e(a.matrix[0][2]) * v.z + q.e(a.matrix[0][1]) * v.y) + q.e(a.matrix[0][0]) * v.x).toFloat();
        const float wy = ((q.e(a.matrix[1][2]) * v.z + q.e(a.matrix[1][0]) * v.x) + q.e(a.matrix[1][1]) * v.y).toFloat();
        const float wz = ((q.e(a.matrix[2][2]) * v.z + q.e(a.matrix[2][0]) * v.x) + q.e(a.matrix[2][1]) * v.y).toFloat();
        if (destinationCell == world)
            return Vector(wx, wy, wz);
        const Transform &n = destinationCell->getOwner().getTransform_o2w();
        return Vector(((q.e(wz) * n.matrix[2][0] + q.e(wy) * n.matrix[1][0]) + q.e(wx) * n.matrix[0][0]).toFloat(),
                      ((q.e(wx) * n.matrix[0][1] + q.e(wz) * n.matrix[2][1]) + q.e(wy) * n.matrix[1][1]).toFloat(),
                      ((q.e(wx) * n.matrix[0][2] + q.e(wz) * n.matrix[2][2]) + q.e(wy) * n.matrix[1][2]).toFloat());
    }

    // every step rounded to the precision control: the edges are stored as floats, c.z - a.z
    // is stored and also kept in its register (the squared length uses the register value once); the cross term and the tolerance stay in registers
    int classify(const Vector &a, const Vector &b, const Vector &c)
    {
        const X87::Rounder q;
        const float abx = (q.e(b.x) - a.x).toFloat(), aby = (q.e(b.y) - a.y).toFloat(), abz = (q.e(b.z) - a.z).toFloat();
        const float acx = (q.e(c.x) - a.x).toFloat(), acy = (q.e(c.y) - a.y).toFloat();
        const X87::Ext aczRegister = q.e(c.z) - a.z;
        const float acz = aczRegister.toFloat();
        const float lengthSquaredC = ((aczRegister * acz + q.e(acy) * acy) + q.e(acx) * acx).toFloat();

        const X87::Ext cross = q.e(aby) * acx - q.e(abx) * acy;
        const X87::Ext tolerance = (((q.e(abz) * abz + q.e(abx) * abx) + q.e(aby) * aby) * lengthSquaredC) * static_cast<double>(1e-06f);
        if (tolerance < cross * cross)
        {
            if (cross > 0.0)
                return PC_Left;
            if (cross < 0.0)
                return PC_Right;
        }

        const X87::Ext dot = (q.e(acz) * abz + q.e(acy) * aby) + q.e(abx) * acx;
        if (dot < 0.0)
            return PC_Behind;
        return (dot <= d(lengthSquaredC)) ? PC_Between : PC_Beyond;
    }

    // the polygon edge (index -> next) turns right of the point and the previous edge does not turn left, as in the original
    bool isLeftTangentVertex(const Vector &point, const std::vector<Vector> &polygon, int index)
    {
        const int count = static_cast<int>(polygon.size());
        const int prev = previousIndex(index, count);
        const int next = nextIndex(index, count);
        if (classify(point, polygon[static_cast<size_t>(index)], polygon[static_cast<size_t>(next)]) == PC_Right)
            return classify(point, polygon[static_cast<size_t>(prev)], polygon[static_cast<size_t>(index)]) != PC_Left;
        return false;
    }

    bool isRightTangentVertex(const Vector &point, const std::vector<Vector> &polygon, int index)
    {
        const int count = static_cast<int>(polygon.size());
        const int prev = previousIndex(index, count);
        const int next = nextIndex(index, count);
        if (classify(point, polygon[static_cast<size_t>(prev)], polygon[static_cast<size_t>(index)]) == PC_Left)
            return classify(point, polygon[static_cast<size_t>(index)], polygon[static_cast<size_t>(next)]) != PC_Right;
        return false;
    }

    void rightTangent(const Vector &point, const std::vector<Vector> &polygon, int &outIndex)
    {
        const int count = static_cast<int>(polygon.size());
        for (int i = 0; i < count; ++i)
        {
            if (isRightTangentVertex(point, polygon, i))
            {
                outIndex = i;
                return;
            }
        }
        Fatal("CollisionUtils::rightTangent(point,poly) - couldn't find a valid tangent\n");
    }

    void leftTangent(const Vector &point, const std::vector<Vector> &polygon, int &outIndex)
    {
        const int count = static_cast<int>(polygon.size());
        for (int i = 0; i < count; ++i)
        {
            if (isLeftTangentVertex(point, polygon, i))
            {
                outIndex = i;
                return;
            }
        }
        Fatal("CollisionUtils::leftTangent(point,poly) - couldn't find a valid tangent\n");
    }

    // walk the two vertex indices until the tangent line of polygon A through B[indexB] and of B through A[indexA] agree
    void rightTangent(const std::vector<Vector> &polygonA, const std::vector<Vector> &polygonB, int &outIndexA, int &outIndexB)
    {
        const int countA = static_cast<int>(polygonA.size());
        const int countB = static_cast<int>(polygonB.size());
        const int limit = countA + countB;
        outIndexA = 0;
        outIndexB = 0;
        int iterations = 0;
        while (iterations < limit)
        {
            const Vector &pointB = polygonB[static_cast<size_t>(outIndexB)];
            bool advancedA = false;
            if (!isRightTangentVertex(pointB, polygonA, outIndexA))
            {
                advancedA = true;
                do
                {
                    outIndexA = nextIndex(outIndexA, countA);
                } while (!isRightTangentVertex(pointB, polygonA, outIndexA));
            }

            const Vector &pointA = polygonA[static_cast<size_t>(outIndexA)];
            if (!isLeftTangentVertex(pointA, polygonB, outIndexB))
            {
                do
                {
                    outIndexB = ((outIndexB > 0) ? outIndexB : countB) - 1;
                } while (!isLeftTangentVertex(pointA, polygonB, outIndexB));
            }
            else if (!advancedA)
            {
                break;
            }
            ++iterations;
        }
        if (limit <= iterations)
            Fatal("CollisionUtils::rightTangent(poly,poly) - iterated too far without finding a valid tangent\n");
    }
}
