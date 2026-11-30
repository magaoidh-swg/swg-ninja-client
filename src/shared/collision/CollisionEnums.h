// CollisionEnums.h -- ExtentType and the sharedCollision containment result codes used by the extent classes.
#ifndef SWG_SHARED_COLLISION_COLLISIONENUMS_H
#define SWG_SHARED_COLLISION_COLLISIONENUMS_H

enum ExtentType
{
    ET_Sphere = 0,
    ET_Cylinder = 1,
    ET_Box = 2,
    ET_Detail = 3,
    ET_Component = 4,
    ET_Mesh = 5,
    ET_Terrain = 6,
    ET_OrientedBox = 7,
    ET_OrientedCylinder = 8,
    ET_Simple = 9,
    ET_Null = 10,
    ET_Floor = 11,
    ET_ExtentTypeCount
};

enum ContainmentResult
{
    CR_Outside = 0,
    CR_Inside = 1,
    CR_Boundary = 2,
    CR_Overlap = 3,
    CR_TouchingInside = 4,
    CR_TouchingOutside = 5,
    CR_Invalid = 6
};

#endif
