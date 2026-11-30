// SpatialDatabase.h -- the sphere trees the collision world keeps its colliders in (static, dynamic, door, barrier) and its floors, and the queries on them.
//
#ifndef SWG_SHARED_COLLISION_WORLD_SPATIALDATABASE_H
#define SWG_SHARED_COLLISION_WORLD_SPATIALDATABASE_H

#include "AxialBox.h"
#include "Capsule.h"
#include "CollisionEnums.h"
#include "CollisionProperty.h"
#include "CollisionSphereTrees.h"
#include "MultiShape.h"
#include "Shapes3d.h"
#include "Sphere.h"
#include "Vector.h"
#include "WorldCollisionEnums.h"

#include <vector>

class CellProperty;
class DoorObject;
class Floor;
class Object;


typedef std::vector<Floor *> FloorVec;
typedef std::vector<Object *> ObjectVec;
typedef std::vector<CollisionProperty *> ColliderList;

class SpatialDatabase
{
public:
    enum Query
    {
        Q_None = 0,
        Q_Static = 1,
        Q_Dynamic = 2,
        Q_Barriers = 4,
        Q_Doors = 8,
        Q_Physicals = Q_Static | Q_Dynamic,
        Q_All = Q_Static | Q_Dynamic | Q_Barriers | Q_Doors
    };

    typedef bool (*ShouldTriggerDoorHitCallback)(const Object &mobileObject, const DoorObject &doorObject);

    static void setShouldTriggerDoorHitCallback(ShouldTriggerDoorHitCallback callback);
    static ShouldTriggerDoorHitCallback getShouldTriggerDoorHitCallback();

    SpatialDatabase();
    ~SpatialDatabase();

    // ---- objects ---------------------------------------------------------------------------------------------------------------
    bool addObject(Query query, Object *object);
    bool removeObject(Query query, Object *object);
    int getObjectCount(int queryMask) const;            // static and dynamic trees only
    bool moveObject(CollisionProperty *collision);

    void queryFor(int queryMask, const CellProperty *cell_p, bool restrictToSameCell, const Capsule &capsule_p, ColliderList &collidedWith) const;

    // ---- floors ----------------------------------------------------------------------------------------------------------------
    bool addFloor(Floor *floor);
    bool removeFloor(Floor *floor);
    int getFloorCount() const;

    // ---- per property collision ----------------------------------------------------------------------------------------------------
    void updateStaticCollision(CollisionProperty *mobCollision, ColliderList &colliderList);
    void updateFloorCollision(CollisionProperty *mobCollision, bool attachFromObject);
    void updateCreatureCollision(CollisionProperty *playerCollision, ColliderList &colliderList);

    // ---- queries ---------------------------------------------------------------------------------------------------------------
    bool queryStatics(const Sphere &sphere, ObjectVec *outList) const;
    bool queryStatics(const AxialBox &box, ObjectVec *outList) const;
    bool queryStatics(const MultiShape &shape, ObjectVec *outList) const;
    bool queryStatics(const Line3d &line, ObjectVec *outList) const;
    bool queryStatics(const CellProperty *cell, const MultiShape &shape, ObjectVec *outList) const;
    bool queryDynamics(const Sphere &sphere, ObjectVec *outList) const;
    bool queryDynamics(const MultiShape &shape, ObjectVec *outList) const;
    bool queryObjects(const CellProperty *cell, const MultiShape &shape, ObjectVec *outStatics, ObjectVec *outCreatures) const;
    bool queryObjects(const CellProperty *cell, const MultiShape &shape, const Vector &delta, ObjectVec *outStatics, ObjectVec *outCreatures) const;

    bool queryFloors(const Sphere &sphere_w, FloorVec *outList) const;
    bool queryFloors(const Capsule &capsule_w, FloorVec *outList) const;
    bool queryFloors(const Sphere &sphere_w, const Vector &delta, FloorVec *outList) const;
    bool queryFloors(const CellProperty *cell, const Segment3d &seg, FloorVec *outList) const;

    bool queryCloseStatics(const Vector &point_w, float maxDistance, ObjectVec *outList) const;
    bool queryCloseFloors(const Vector &point_w, float maxDistance, FloorVec *outList) const;

    // Reports the first object whose extent the segment crosses (not the closest); outHitTime is the range of the crossing
    bool queryInteraction(const CellProperty *cell, const Segment3d &seg_p, const Object *ignoreObject, const Object *&outHitObject, Range &outHitTime) const;
    bool queryMaterial(const CellProperty *cell, const Vector &point_p, unsigned material) const;
    bool queryMaterial(const CellProperty *cell, const Segment3d &seg_p, unsigned material) const;
    bool queryMaterial(const CellProperty *cellA, const Sphere &sphereA_p, const Vector &velocityA_p, unsigned materialA, bool checkFlora, bool checkFauna,
                       const Object *ignoreObject, float &outCollisionTime) const;
    bool queryMaterial(const CellProperty *cell, const Sphere &sphere_p, unsigned material) const;

    // ---- the ignore stack (objects hidden from queryInteraction / queryMaterial) ---------------------------------------------------
    void pushIgnoreObject(const Object *object);
    void popIgnoreObject();
    bool checkIgnoreObject(const Object *object) const;

    // tree access for tests and the world
    CollisionSphereTree *getStaticTree() const { return m_staticTree; }
    CollisionSphereTree *getDynamicTree() const { return m_dynamicTree; }
    CollisionSphereTree *getDoorTree() const { return m_doorTree; }
    CollisionSphereTree *getBarrierTree() const { return m_barrierTree; }
    FloorSphereTree *getFloorTree() const { return m_floorTree; }

private:
    SpatialDatabase(const SpatialDatabase &);
    SpatialDatabase &operator=(const SpatialDatabase &);

    bool canCollideWithStatics(CollisionProperty *collision) const;
    bool canCollideWithStatic(const Object *mobObject, const Object *staticObject) const;
    bool canCollideWithCreatures(const CollisionProperty *collision) const;
    bool canCollideWithCreature(Object *player, Object *creature) const;
    bool canWalkOnFloor(CollisionProperty *collision) const;

    CollisionSphereTree *m_staticTree;        // +0
    CollisionSphereTree *m_dynamicTree;       // +4
    CollisionSphereTree *m_doorTree;          // +8
    CollisionSphereTree *m_barrierTree;       // +0xc
    FloorSphereTree *m_floorTree;             // +0x10
    std::vector<const Object *> *m_ignoreStack;   // +0x14
};

#endif
