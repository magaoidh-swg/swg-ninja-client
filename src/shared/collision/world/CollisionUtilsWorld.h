// CollisionUtilsWorld.h -- the Sphere / Capsule / Transform overloads of the CollisionUtils cell transforms (the Vector ones are in
// src/shared/collision/floor/CollisionUtils.h).
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONUTILSWORLD_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONUTILSWORLD_H

#include "Capsule.h"
#include "MultiShape.h"
#include "CollisionUtils.h"
#include "Sphere.h"
#include "Transform.h"

namespace CollisionUtils
{
    Sphere transformToCell(const CellProperty *cell, const Sphere &sphere, const CellProperty *destinationCell);
    Capsule transformToCell(const CellProperty *cell, const Capsule &capsule, const CellProperty *destinationCell);
    Transform transformToCell(const CellProperty *cell, const Transform &transform, const CellProperty *destinationCell);
    MultiShape transformToCell(const CellProperty *cell, const MultiShape &shape, const CellProperty *destinationCell);     // the centre is moved, the axes are rotated

    Sphere transformToWorld(const CellProperty *cell, const Sphere &sphere);
    Capsule transformToWorld(const CellProperty *cell, const Capsule &capsule);
    Transform transformToWorld(const CellProperty *cell, const Transform &transform);
    Sphere transformFromWorld(const Sphere &sphere, const CellProperty *cell);
    Capsule transformFromWorld(const Capsule &capsule, const CellProperty *cell);
    Transform transformFromWorld(const Transform &transform, const CellProperty *cell);
}

#endif
