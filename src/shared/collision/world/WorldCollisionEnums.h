// WorldCollisionEnums.h -- result codes and masks of the sharedCollision world layer (CollisionWorld, SpatialDatabase, CollisionResolve).
//
#ifndef SWG_SHARED_COLLISION_WORLD_WORLDCOLLISIONENUMS_H
#define SWG_SHARED_COLLISION_WORLD_WORLDCOLLISIONENUMS_H

#include "FloorEnums.h"   // CanMoveResult (identical values)

enum QueryInteractionResult
{
    QIR_None = 0,
    QIR_HitTerrain = 1,
    QIR_HitObjectExtent = 2,
    QIR_HitObjectFloor = 3,
    QIR_HitCellExtent = 4,
    QIR_HitCellFloor = 5,
    QIR_MissedTarget = 6,
    QIR_Invalid = 7
};

enum ResolutionResult
{
    RR_NoCollision = 0,
    RR_DontKnowHow = 1,
    RR_Past = 2,
    RR_Future = 3,
    RR_Resolved = 4,
    RR_Failed = 5,
    RR_Invalid = 6
};

// the values are SharedObjectTemplate's collisionAction* bit positions (CollisionProperty::blocksInteraction takes a mask)
enum InteractionType
{
    IT_See = 0x0001,
    IT_Target = 0x0002,
    IT_CombatRanged = 0x0004,
    IT_CombatMelee = 0x0008,
    IT_Manipulate = 0x0010,
    IT_Talk = 0x0020,
    IT_RadialDamage = 0x0040,
    IT_Camera = 0x0080,
    IT_All = 0x00ff,
    IT_Any = static_cast<int>(0xffffffff)
};

// SharedObjectTemplate collisionMaterial* bits
enum MaterialType
{
    MT_Solid = 0x0001,
    MT_Meat = 0x0002,
    MT_Metal = 0x0004,
    MT_Energy = 0x0008,
    MT_Brush = 0x0010,
    MT_Door = 0x0020,
    MT_Monster = 0x0040,
    MT_Player = 0x0080,
    MT_NPC = 0x0100,
    MT_Any = static_cast<int>(0xffffffff)
};

#endif
