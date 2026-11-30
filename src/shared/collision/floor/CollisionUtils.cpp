// CollisionUtils.cpp -- see CollisionUtils.h.
#include "CollisionUtils.h"

#include "CellProperty.h"
#include "Fatal.h"
#include "Object.h"
#include "Transform.h"
#include "X87Precision.h"

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    inline int previousIndex(int index, int count) { return (index > 0) ? index - 1 : count - 1; }
    inline int nextIndex(int index, int count) { return (index < count - 1) ? index + 1 : 0; }
}

namespace CollisionUtils
{
    // world <-> cell cases use the transform of the cell's owner directly; two different cells go through world space with the
    // intermediate vector stored as floats and the second transform applied with the translation subtracted before the rotation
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

        const Transform &a = cell->getOwner().getTransform_o2w();
        const float wx = f(((d(a.matrix[0][2]) * p.z + d(a.matrix[0][1]) * p.y) + d(a.matrix[0][0]) * p.x) + a.matrix[0][3]);
        const float wy = f(((d(a.matrix[1][2]) * p.z + d(a.matrix[1][0]) * p.x) + d(a.matrix[1][1]) * p.y) + a.matrix[1][3]);
        const float wz = f(((d(a.matrix[2][2]) * p.z + d(a.matrix[2][0]) * p.x) + d(a.matrix[2][1]) * p.y) + a.matrix[2][3]);
        const Transform &n = destinationCell->getOwner().getTransform_o2w();
        const double dx = d(wx) - n.matrix[0][3];
        const double dy = d(wy) - n.matrix[1][3];
        const double dz = d(wz) - n.matrix[2][3];
        // asm: every output sums the z, y, x terms in that order (unlike rotateToCell below)
        return Vector(f((dz * n.matrix[2][0] + dy * n.matrix[1][0]) + dx * n.matrix[0][0]),
                      f((dz * n.matrix[2][1] + dy * n.matrix[1][1]) + dx * n.matrix[0][1]),
                      f((dz * n.matrix[2][2] + dy * n.matrix[1][2]) + dx * n.matrix[0][2]));
    }

    Vector transformToWorld(const CellProperty *cell, const Vector &position) { return transformToCell(cell, position, CellProperty::getWorldCellProperty()); }

    Vector transformFromWorld(const Vector &position, const CellProperty *cell) { return transformToCell(CellProperty::getWorldCellProperty(), position, cell); }

    // the same for a direction (no translation)
    Vector rotateToCell(const CellProperty *cell, const Vector &v, const CellProperty *destinationCell)
    {
        const CellProperty *world = CellProperty::getWorldCellProperty();
        if (cell == nullptr)
            cell = world;
        if (destinationCell == nullptr)
            destinationCell = world;
        if (cell == destinationCell)
            return v;
        if (cell == world)
        {
            // the compiler emitted copy of Transform::rotate_p2l(Vector)
            const Transform &t = destinationCell->getOwner().getTransform_o2w();
            const X87::Rounder r;
            const float z = f(r(r(r(d(t.matrix[2][2]) * v.z) + r(d(t.matrix[0][2]) * v.x)) + r(d(t.matrix[1][2]) * v.y)));
            const float y = f(r(r(r(d(t.matrix[2][1]) * v.z) + r(d(t.matrix[0][1]) * v.x)) + r(d(t.matrix[1][1]) * v.y)));
            const float x = f(r(r(r(d(t.matrix[2][0]) * v.z) + r(d(t.matrix[1][0]) * v.y)) + r(d(v.x) * t.matrix[0][0])));
            return Vector(x, y, z);
        }
        const Transform &a = cell->getOwner().getTransform_o2w();
        const float wx = f((d(a.matrix[0][2]) * v.z + d(a.matrix[0][1]) * v.y) + d(a.matrix[0][0]) * v.x);
        const float wy = f((d(a.matrix[1][2]) * v.z + d(a.matrix[1][0]) * v.x) + d(a.matrix[1][1]) * v.y);
        const float wz = f((d(a.matrix[2][2]) * v.z + d(a.matrix[2][0]) * v.x) + d(a.matrix[2][1]) * v.y);
        if (destinationCell == world)
            return Vector(wx, wy, wz);
        const Transform &n = destinationCell->getOwner().getTransform_o2w();
        return Vector(f((d(wz) * n.matrix[2][0] + d(wy) * n.matrix[1][0]) + d(wx) * n.matrix[0][0]),
                      f((d(wx) * n.matrix[0][1] + d(wz) * n.matrix[2][1]) + d(wy) * n.matrix[1][1]),
                      f((d(wx) * n.matrix[0][2] + d(wz) * n.matrix[2][2]) + d(wy) * n.matrix[1][2]));
    }

    int classify(const Vector &a, const Vector &b, const Vector &c)
    {
        const float abx = f(d(b.x) - a.x), aby = f(d(b.y) - a.y), abz = f(d(b.z) - a.z);
        const float acx = f(d(c.x) - a.x), acy = f(d(c.y) - a.y);
        const double aczExact = d(c.z) - a.z;           // stored with `fst`: the squared length uses the unrounded value once
        const float acz = f(aczExact);
        const float lengthSquaredC = f((aczExact * acz + d(acy) * acy) + d(acx) * acx);

        const double cross = d(aby) * acx - d(abx) * acy;
        const double tolerance = ((d(abz) * abz + d(abx) * abx) + d(aby) * aby) * lengthSquaredC * static_cast<double>(1e-06f);
        if (tolerance < cross * cross)
        {
            if (cross > 0.0)
                return PC_Left;
            if (cross < 0.0)
                return PC_Right;
        }

        const double dot = (d(acz) * abz + d(acy) * aby) + d(abx) * acx;
        if (dot < 0.0)
            return PC_Behind;
        return (dot <= d(lengthSquaredC)) ? PC_Between : PC_Beyond;
    }

    // the polygon edge (index -> next) turns right of the point and the previous edge does not turn left... as the machine code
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
