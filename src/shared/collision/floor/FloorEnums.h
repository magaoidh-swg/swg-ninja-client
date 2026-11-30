// FloorEnums.h -- enumerations of the floor / footprint code.
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOORENUMS_H
#define SWG_SHARED_COLLISION_FLOOR_FLOORENUMS_H

enum FloorEdgeType
{
    FET_Uncrossable = 0,
    FET_Crossable = 1,
    FET_WallBase = 2,
    FET_WallTop = 3,
    FET_Invalid
};

enum PathWalkResult
{
    PWR_MissedStartTri,    // the walk failed because the path didn't enter the mesh at the starting triangle
    PWR_CantEnter,         // the walk failed because the path couldn't enter the starting triangle
    PWR_DoesntEnter,       // the walk didn't enter the floor
    PWR_HitBeforeEnter,    // the footprint circle hit an edge of the floor before the center entered the floor
    PWR_WalkOk,            // the walk succeeded
    PWR_WalkFailed,        // the walk failed (probably an error)
    PWR_HitEdge,           // the walk hit an edge of the mesh
    PWR_HitPortalEdge,     // the walk hit a portal-adjacent edge of the mesh
    PWR_HitPast,           // the walk hit an edge some time in the past
    PWR_InContact,         // the walk was unable to move because the point/circle was already in contact with something
    PWR_ExitedMesh,        // the walk exited the mesh
    PWR_CenterHitEdge,     // the center of the circle hit an edge
    PWR_CenterInContact,   // the center of the circle is in contact with an edge
    PWR_StartLocInvalid,   // bad starting point for the walk (embedded in a wall or something)
    PWR_Invalid
};

enum CanMoveResult
{
    CMR_MoveOK,
    CMR_HitFloorEdge,
    CMR_HitObstacle,
    CMR_MissedGoal,
    CMR_Error,
    CMR_Invalid
};

enum EdgeIntersectResult
{
    EIR_MissedEdge,
    EIR_HitEdge,
    EIR_PassesEdge,
    EIR_GrazesEdge,
    EIR_Invalid
};

#endif
