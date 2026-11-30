// CollisionUtilsWorld.cpp -- see CollisionUtilsWorld.h.
#include "CollisionUtilsWorld.h"

#include "CellProperty.h"
#include "Fatal.h"
#include "Object.h"

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }
}

namespace CollisionUtils
{
    // the centre goes through the vector transform, the radius is copied (the Sphere constructor warns about a negative radius)
    Sphere transformToCell(const CellProperty *cell, const Sphere &sphere, const CellProperty *destinationCell)
    {
        const Vector center = transformToCell(cell, sphere.getCenter(), destinationCell);
        const float radius = sphere.getRadius();
        if (radius < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");
        return Sphere(center, radius);
    }

    // both end points are transformed, the normal and the length are rebuilt from the transformed end points.  The x87 code keeps the x and z
    // differences in registers (unrounded), stores the y difference to a float, adds the squares z, y, x and multiplies the reciprocal of the
    // unrounded square root.
    Capsule transformToCell(const CellProperty *cell, const Capsule &capsule, const CellProperty *destinationCell)
    {
        const Vector a = transformToCell(cell, capsule.getPointA(), destinationCell);
        const Vector b = transformToCell(cell, capsule.getPointB(), destinationCell);
        const double dx = d(b.x) - d(a.x);
        const float dyStored = f(d(b.y) - d(a.y));
        const double dz = d(b.z) - d(a.z);
        const double length = std::sqrt((dz * dz + static_cast<double>(dyStored) * dyStored) + dx * dx);
        const float segmentLength = f(length);
        Vector normal(Vector::zero);
        if (0.0 < length)
        {
            const double reciprocal = 1.0 / length;
            normal = Vector(f(dx * reciprocal), f(static_cast<double>(dyStored) * reciprocal), f(dz * reciprocal));
        }
        return Capsule(a, b, capsule.getRadius(), normal, segmentLength);
    }

    Transform transformToCell(const CellProperty *cell, const Transform &transform, const CellProperty *destinationCell)
    {
        const CellProperty *world = CellProperty::getWorldCellProperty();
        if (cell == nullptr)
            cell = world;
        if (destinationCell == nullptr)
            destinationCell = world;
        if (cell == destinationCell)
            return transform;
        if (cell == world)
        {
            Transform inverse;
            inverse.invert(destinationCell->getOwner().getTransform_o2w());
            Transform result(Transform::identity);
            result.multiply(inverse, transform);
            return result;
        }
        if (destinationCell == world)
        {
            Transform result(Transform::identity);
            result.multiply(cell->getOwner().getTransform_o2w(), transform);
            return result;
        }
        Transform viaWorld(Transform::identity);
        viaWorld.multiply(cell->getOwner().getTransform_o2w(), transform);
        Transform inverse(Transform::identity);
        inverse.invert(destinationCell->getOwner().getTransform_o2w());
        Transform result(Transform::identity);
        result.multiply(inverse, viaWorld);
        return result;
    }

    // the centre is moved to the other cell, the three axes are rotated, the shape is rebuilt with the base type and the extents
    MultiShape transformToCell(const CellProperty *cell, const MultiShape &shape, const CellProperty *destinationCell)
    {
        const Vector center = transformToCell(cell, shape.getCenter(), destinationCell);
        const Vector axisX = rotateToCell(cell, shape.getAxisX(), destinationCell);
        const Vector axisY = rotateToCell(cell, shape.getAxisY(), destinationCell);
        const Vector axisZ = rotateToCell(cell, shape.getAxisZ(), destinationCell);
        return MultiShape(shape.getBaseType(), center, axisX, axisY, axisZ, shape.getExtentX(), shape.getExtentY(), shape.getExtentZ());
    }

    Sphere transformToWorld(const CellProperty *cell, const Sphere &sphere) { return transformToCell(cell, sphere, CellProperty::getWorldCellProperty()); }
    Capsule transformToWorld(const CellProperty *cell, const Capsule &capsule) { return transformToCell(cell, capsule, CellProperty::getWorldCellProperty()); }
    Transform transformToWorld(const CellProperty *cell, const Transform &transform) { return transformToCell(cell, transform, CellProperty::getWorldCellProperty()); }
    Sphere transformFromWorld(const Sphere &sphere, const CellProperty *cell) { return transformToCell(CellProperty::getWorldCellProperty(), sphere, cell); }
    Capsule transformFromWorld(const Capsule &capsule, const CellProperty *cell) { return transformToCell(CellProperty::getWorldCellProperty(), capsule, cell); }
    Transform transformFromWorld(const Transform &transform, const CellProperty *cell) { return transformToCell(CellProperty::getWorldCellProperty(), transform, cell); }
}
