// CollisionSlide.h -- what is left of a movement after it hit one surface (a slide along it) or two surfaces (a slide along their crease).
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONSLIDE_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONSLIDE_H

#include "Vector.h"

namespace CollisionSlide
{
    Vector singleSlide(const Vector &velocity, const Vector &normal);
    Vector doubleSlide(const Vector &velocity, const Vector &normalA, const Vector &normalB);
}

#endif
