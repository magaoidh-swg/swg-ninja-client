// CollisionInfo.h -- the result record of the collision queries (sharedCollision CollisionInfo).
//
//
// this one class replaces the two layout-identical definitions that had grown in separate packages (struct CollisionInfo in
// src/client/game/world/ClientWorld.h with object / point / normal / unused, class CollisionInfo in src/client/graphics/shaderPrimitiveSet/
// ShaderPrimitiveSetTemplate.h with m_unknown0 / m_point / m_normal / m_time), which gave two different types the same name (C4099, an ODR violation).
#ifndef SWG_SHARED_COLLISION_COLLISIONINFO_H
#define SWG_SHARED_COLLISION_COLLISIONINFO_H

#include "Vector.h"

class Object;

class CollisionInfo
{
public:
    CollisionInfo() : m_object(nullptr), m_point(), m_normal(), m_time(0.0f) {}

    const Object *m_object;   // +0x00
    Vector m_point;           // +0x04
    Vector m_normal;          // +0x10
    float m_time;             // +0x1c
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(CollisionInfo) == 0x20, "CollisionInfo is 0x20 bytes (8 words)");
#endif

#endif
