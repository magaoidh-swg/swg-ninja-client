// CollisionResolve.h -- resolution of the collisions of a moving collider (the footprint of a creature) against the obstacles around it.
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONRESOLVE_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONRESOLVE_H

#include "Contact3d.h"
#include "SpatialDatabase.h"
#include "Vector.h"
#include "WorldCollisionEnums.h"

#include <vector>

class BaseExtent;
class CellProperty;
class FloorContactShape;
class Footprint;
class Object;
class SimpleExtent;

namespace CollisionResolve
{
    void install();
    void remove();

    // the resolution result (RR_NoCollision when nothing was in the way, RR_Resolved when the collider was moved, RR_DontKnowHow)
    ResolutionResult resolve(CollisionProperty *collider, const ColliderList &colliderList);

    int getColliderCount();
    int getObstacleCount();
    int getCollisionCount();
    int getBounceCount();
    void resetStatistics();

    // ---- the pieces the tests drive -----------------------------------------------------------------------------------------------------
    // a movement from (cellA, pointA) to (cellB, pointB) (sizeof 0x20)
    struct MoveSegment
    {
        const CellProperty *m_cellA;
        Vector m_pointA;
        const CellProperty *m_cellB;
        Vector m_pointB;

        MoveSegment() : m_cellA(nullptr), m_pointA(0.0f, 0.0f, 0.0f), m_cellB(nullptr), m_pointB(0.0f, 0.0f, 0.0f) {}
        Vector getBegin(const CellProperty *relativeCell) const;
        Vector getEnd(const CellProperty *relativeCell) const;
        Vector getDelta(const CellProperty *relativeCell) const;
        Vector getDelta_b() const;
        Vector getDelta_a() const;
        Vector atParam(const CellProperty *relativeCell, float time) const;
        double lengthSquared() const;                                      // returned unrounded, as an x87 register value
    };

    // where the collider is after a bounce (sizeof 0x10)
    struct CellPosition
    {
        CellPosition(const CellProperty *cell, const Vector &position) : m_cell(cell), m_position(position) {}
        const CellProperty *m_cell;
        Vector m_position;
    };

    // an extent or a floor contact the collider can run into (sizeof 0xc)
    struct ObstacleInfo
    {
        ObstacleInfo(const CellProperty *cell, const SimpleExtent *extent) : m_cell(cell), m_extent(extent), m_floorContact(nullptr) {}
        ObstacleInfo(const CellProperty *cell, FloorContactShape *floorContact) : m_cell(cell), m_extent(nullptr), m_floorContact(floorContact) {}
        const CellProperty *m_cell;
        const SimpleExtent *m_extent;
        FloorContactShape *m_floorContact;
    };

    typedef std::vector<ObstacleInfo> ObstacleList;
    typedef std::vector<CellPosition> CellPositionList;
    typedef std::vector<FloorContactShape *> FloorContactList;

    // the contact list of a sweep belongs to the collider being resolved and is cleared by explodeCollider; tests that call resolveSweep directly clear it here
    void clearSweepContacts();

    // the iteration.  `extentA` is the mover's extent moved back to the start of the segment; it and the floor contacts are moved along as the resolution
    // proceeds.  The result is RR_NoCollision (0) when the whole segment was free, RR_DontKnowHow (1) when a contact could not be resolved, RR_Resolved (4) otherwise;
    // `outPositions` receives the points the object is moved along.
    ResolutionResult resolveSweep(const CellProperty *cellA, SimpleExtent *extentA, FloorContactList &floorContacts, const MoveSegment &startMoveSeg, ObstacleList &obstacles,
                                  CellPositionList &outPositions);

    bool findFirstContact(const CellProperty *cellA, const SimpleExtent *extentA, const MoveSegment &moveSeg, ObstacleList &obstacles, int &outMinIndex, Contact &outContact);
    Contact findContactWithExtent(const CellProperty *cellA, const SimpleExtent *extentA, const MoveSegment &moveSeg, const CellProperty *cellB, const SimpleExtent *extentB);
    Contact findContactWithFloor(FloorContactShape *floorContact, const MoveSegment &moveSeg);
    Contact findContactWithObstacle(const CellProperty *cellA, const SimpleExtent *extentA, const MoveSegment &moveSeg, const ObstacleInfo &obstacle);
    // the simple extents of an extent (a component extent: all of them, a detail extent: the last one)
    void explodeExtent(const CellProperty *cell, const BaseExtent *extent, ObstacleList &list);
}

#endif
