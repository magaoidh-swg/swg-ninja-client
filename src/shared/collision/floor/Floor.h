// Floor.h -- a floor mesh instance: the shared FloorMesh plus the owner object, the footprints standing on it and the cached bounds.
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOOR_H
#define SWG_SHARED_COLLISION_FLOOR_FLOOR_H

#include "BaseClass.h"
#include "CollisionMesh.h"
#include "FloorEnums.h"
#include "FloorLocator.h"
#include "MultiList.h"
#include "Shapes3d.h"
#include "Sphere.h"

class Appearance;
class BaseExtent;
class CellProperty;
class DebugShapeRenderer;
class FloorEdgeId;
class FloorMesh;
class NetworkId;
class Object;
class SpatialSubdivisionHandle;
class Transform;

class Floor : public BaseClass, public CollisionSurface
{
public:
    Floor(const FloorMesh *pMesh, const Object *owner, const Appearance *appearance, bool objectFloor);
    virtual ~Floor();

    // ---- the CollisionSurface part ----
    const Transform &getTransform_o2p() const;
    const Transform &getTransform_o2w() const;
    float getScale() const;
    const BaseExtent *getExtent_l() const;
    const BaseExtent *getExtent_p() const;

    const FloorMesh *getFloorMesh() const { return m_mesh; }
    const Object *getOwner() const;
    const Appearance *getAppearance() const;
    const CellProperty *getCell() const;
    const NetworkId &getId() const;

    PathWalkResult canMove(const FloorLocator &worldLoc, const Vector &worldDelta, int ignoreTriId, int ignoreEdge, FloorLocator &result) const;
    PathWalkResult moveLocator(const FloorLocator &startLoc, const Vector &worldGoal, int ignoreTriId, int ignoreEdge, FloorLocator &outLoc) const;

    bool findClosestLocation(const Vector &position_p, FloorLocator &outLoc) const;
    bool findFloorTri(const Vector &position_p, float heightTolerance, bool bAllowJump, FloorLocator &outLoc) const;
    bool findFloorTri(const Vector &position_p, bool bAllowJump, FloorLocator &outLoc) const;

    bool dropTest(const Vector &position_p, FloorLocator &outLoc) const;
    bool dropTest(const Vector &position_p, float hopHeight, FloorLocator &outLoc) const;
    bool dropTest(const Vector &position_p, int triID, FloorLocator &outLoc) const;
    bool dropTestBounds(const Vector &position_p) const;
    bool segTestBounds(const Vector &begin, const Vector &end) const;

    void drawDebugShapes(DebugShapeRenderer *renderer, bool drawExtent) const;

    bool findElevatorNeighbors(const FloorLocator &testLoc, FloorLocator &outClosestAbove, FloorLocator &outClosestBelow) const;
    bool findEntryPoint(const FloorLocator &startLoc, const Vector &delta, bool useRadius, FloorLocator &outLoc) const;

    bool intersectClosest(const Ray3d &ray, FloorLocator &outLoc) const;
    bool intersectClosest(const Segment3d &seg, FloorLocator &outLoc) const;
    bool intersectClosest(const Line3d &line, FloorLocator &outLoc) const;

    MultiListHandle &getFootList() { return m_footList; }
    const MultiListHandle &getFootList() const { return m_footList; }

    SpatialSubdivisionHandle *getSpatialSubdivisionHandle() { return m_spatialSubdivisionHandle; }
    void setSpatialSubdivisionHandle(SpatialSubdivisionHandle *newHandle) { m_spatialSubdivisionHandle = newHandle; }

    Sphere getBoundingSphere_l() const;
    Sphere getBoundingSphere_w() const;

    bool isCellFloor() const { return !m_objectFloor; }

    virtual bool getExtentDirty() const;
    virtual void updateExtent() const;

    bool getGoodLocation(float radius, Vector &outLoc) const;

    Vector transform_p2l(const Vector &point) const;
    Vector transform_l2p(const Vector &point) const;
    Vector rotate_p2l(const Vector &dir) const;
    Vector rotate_l2p(const Vector &dir) const;

    bool getDistanceUncrossable2d(const Vector &position_w, float maxDistance, float &outDistance, FloorEdgeId &outEdgeId) const;

private:
    friend class FloorManager;

    const Object *m_owner;
    const Appearance *m_appearance;
    bool m_objectFloor;
    const FloorMesh *m_mesh;
    MultiListHandle m_footList;
    MultiListHandle m_databaseList;
    SpatialSubdivisionHandle *m_spatialSubdivisionHandle;
    mutable BaseExtent *m_extent;
    mutable bool m_extentDirty;
    mutable Sphere m_sphere_l;
    mutable Sphere m_sphere_w;

    Floor(const Floor &);
    Floor &operator=(const Floor &);
};

#endif
