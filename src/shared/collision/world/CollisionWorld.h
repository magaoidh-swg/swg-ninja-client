// CollisionWorld.h -- the collision world: the spatial database, the per-frame update of every active collider, the movement tests (canMove), the line of
// sight / interaction query and the notifications that keep the database in step with the objects.
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONWORLD_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONWORLD_H

#include "FloorLocator.h"
#include "MultiShape.h"
#include "Shapes3d.h"
#include "Sphere.h"
#include "SpatialDatabase.h"
#include "Vector.h"
#include "WorldCollisionEnums.h"

#include <string>
#include <vector>

class CellProperty;
class CollisionProperty;
class Floor;
class Object;

class CollisionWorld
{
public:
    typedef void (*WarpWarningCallback)(Object const &object, Vector const &oldPosition_w, Vector const &newPosition_w, int segmentCount);
    // the collision callbacks of objects that are not creatures on floors (ships)
    typedef bool (*CanTestCollisionDetectionOnObjectThisFrameFunction)(Object *object);
    typedef void (*NoCollisionDetectionThisFrameFunction)(Object *object);
    typedef bool (*CollisionDetectionOnHitFunction)(Object *object, Object *wasHitByThisObject);
    typedef bool (*DoCollisionWithTerrainFunction)(Object *object);

    static void registerCanTestCollisionDetectionOnObjectThisFrame(CanTestCollisionDetectionOnObjectThisFrameFunction function);
    static void registerNoCollisionDetectionThisFrame(NoCollisionDetectionThisFrameFunction function);
    static void registerDoCollisionDetectionOnHit(CollisionDetectionOnHitFunction function);
    static void registerDoCollisionWithTerrain(DoCollisionWithTerrainFunction function);

    // test support (not in the original): the four callbacks that the register* calls above stored (file statics of the original)
    struct RegisteredCallbacks
    {
        CanTestCollisionDetectionOnObjectThisFrameFunction canTestCollisionDetectionOnObjectThisFrame;
        NoCollisionDetectionThisFrameFunction noCollisionDetectionThisFrame;
        CollisionDetectionOnHitFunction doCollisionDetectionOnHit;
        DoCollisionWithTerrainFunction doCollisionWithTerrain;
    };
    static RegisteredCallbacks getRegisteredCallbacks();

    static void install(bool serverSide);
    static void remove();                   // ExitChain "CollisionWorld::remove"
    static void update(float time = 0.0f);  // the original takes no argument; the client passes it as a void (*)(float) detection function
    static bool isUpdating();
    static void updateReportString();       // the statistics text
    static const std::string &getReportString();
    static void setNearWarpWarningCallback(WarpWarningCallback callback);
    static void setFarWarpWarningCallback(WarpWarningCallback callback);

    static void addObject(Object *object);
    static void removeObject(Object *object);
    static void moveObject(Object *object);
    static void cellChanged(Object *object);
    static void appearanceChanged(Object *object);
    static void environmentChanged(const MultiShape &shape);
    static void objectWarped(Object *object);
    static SpatialDatabase *getDatabase();

    // ---- queries ------------------------------------------------------------------------------------------------------------------
    static bool query(const Line3d &line, ObjectVec *outList);
    static bool query(const Sphere &sphere, ObjectVec *outList);
    static QueryInteractionResult queryInteraction(const CellProperty *cellA, const Vector &pointA, const CellProperty *cellB, const Vector &pointB,
                                                   const Object *ignoreObject, bool useTerrainLos, bool generateTerrainLos, float terrainLosMinDistance,
                                                   float terrainLosMaxDistance, float &outHitTime, const Object *&outHitObject);

    static CanMoveResult canMove(const CellProperty *startCell, const Vector &startPos, const Vector &goalPos, float moveRadius, bool checkY, bool checkFlora, bool checkFauna);
    static CanMoveResult canMove(const Object *object, const Vector &goalPos, float moveRadius, bool checkY, bool checkFlora, bool checkFauna);
    static bool findFirstObstacle(const Object *object, float radius, const Vector &testPos, const Vector &goalPos, bool testStatics, bool testCreatures, const Object *&outObject);
    static bool findFirstObstacle(const Sphere &sphere, const Vector &goalPos, bool testStatics, bool testCreatures, const Object *&outObject);
    static bool calcBubble(const CellProperty *cell, const Vector &point_p, float maxDistance, float &outRadius);
    static bool calcBubble(const CellProperty *cell, const Vector &point_p, const Object *ignoreObject, float maxDistance, float &outRadius);
    static bool testClear(const CellProperty *cell, const Sphere &sphere_p);
    static bool canMoveInSpace(const Object *object, const Sphere &sphere, const Vector &goalPos);
    static bool findLocators(const CellProperty *cell, const Vector &point, std::vector<FloorLocator> &outLocs);
    static FloorLocator makeLocator(const CellProperty *cell, const Vector &point);   // the locator with the highest floor below the point, else a plain one

    static bool isServerSide();
    static void setServerSide(bool serverSide);

    // the protected movement tests of the original (exposed for the differential tests)
    static CanMoveResult canMove(const Object *object, const CellProperty *startCell, const FloorLocator &startLoc, const CellProperty *goalCell, const FloorLocator &goalLoc,
                                 bool checkY, bool checkFlora, bool checkFauna);
    static CanMoveResult canMove(const Object *object, const CellProperty *startCell, const FloorLocator &startLoc, const Vector &goalPos, bool checkY, bool checkFlora,
                                 bool checkFauna, FloorLocator &endLoc);
    static CanMoveResult canMoveOnFloor(const Object *object, const Vector &startPos, float moveRadius, const Floor *floor, const FloorLocator &goalLoc, bool checkY,
                                        bool checkFlora, bool checkFauna, FloorLocator &outLoc, int &outHitPortalId);
    static CanMoveResult canMoveOnFloor(const Object *object, const FloorLocator &startLoc, const Floor *floor, const FloorLocator &goalLoc, bool checkY, bool checkFlora,
                                        bool checkFauna, FloorLocator &outLoc, int &outHitPortalId);
    static CanMoveResult canMoveInCell(const Object *object, const CellProperty *startCell, const FloorLocator &startLoc, const Vector &goalPos, bool checkY,
                                       bool checkFlora, bool checkFauna, FloorLocator &outLoc, int &outHitPortalId);
    static CanMoveResult canMoveInCell(const Object *object, const CellProperty *startCell, const FloorLocator &startLoc, const FloorLocator &goalLoc, bool checkY,
                                       bool checkFlora, bool checkFauna, FloorLocator &outLoc, int &outHitPortalId);

    // the update of one collider, its segments and steps
    static void update(CollisionProperty *collider);
    static void updateSegment(CollisionProperty *collider);
    static ResolutionResult updateStep(CollisionProperty *collider);
    static bool spatialSweepAndResolve(CollisionProperty *collider);
    static void shoveAway(CollisionProperty *collider, const ColliderList &colliderList, float time);
    static void revertBlockedTerrainMove(CollisionProperty *collider);

    // the three-part floor test: is the position of `startLoc` + `delta` on the floor of the locator, and what did it hit
    static bool testFloorCollision(const FloorLocator &startLoc, const Vector &delta, Vector &outPosition_w, const Object *&outFloorOwner);

    // statistics
    struct Statistics
    {
        Statistics();
        int updateCount;        // the colliders updated by the last update
        float floorTime;
        float staticTime;
        float preResolveTime;
        float resolveTime;
        float postResolveTime;
        float totalTime;
        int canMoveCount;
    };
    static const Statistics &getStatistics();
};

#endif
