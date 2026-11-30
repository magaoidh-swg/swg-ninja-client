// CollisionInfo.h -- the result record of the collision queries (sharedCollision CollisionInfo).
//
//
// This is the one CollisionInfo of the program: the world queries (src/client/game/world/ClientWorld.h) and the shader primitive collide functions
// (src/client/graphics/shaderPrimitiveSet/ShaderPrimitiveSetTemplate.h) share it, so the type has a single definition.
#ifndef SWG_SHARED_COLLISION_COLLISIONINFO_H
#define SWG_SHARED_COLLISION_COLLISIONINFO_H

#include "Vector.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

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

SWG_ORIGINAL_LAYOUT(sizeof(CollisionInfo) == 0x20, "CollisionInfo is 0x20 bytes (8 words)");

#endif
