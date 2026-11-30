// CollisionWorld.cpp -- see CollisionWorld.h.
// wins.
// x87 note: the original runs under PC_53 (here) and keeps expression temporaries in extended precision; sums of squares are formed z, y, x in double and stored
// through f() exactly where the original stores a float.
#include "CollisionWorld.h"

#include "BarrierObject.h"
#include "BaseExtent.h"
#include "CellProperty.h"
#include "Clock.h"
#include "CollisionDetect.h"
#include "CollisionNotification.h"
#include "CollisionProperty.h"
#include "CollisionResolve.h"
#include "CollisionUtils.h"
#include "CollisionUtilsWorld.h"
#include "CollisionWorldConfig.h"
#include "CollisionWorldExternals.h"
#include "DoorObject.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LogManager.h"
#include "Extent.h"
#include "FloatingPointUnit.h"
#include "Intersect3dSwept.h"
#include "Floor.h"
#include "FloorGeometry.h"
#include "FloorMesh.h"
#include "FloorTri.h"
#include "Footprint.h"
#include "NetworkId.h"
#include "Object.h"
#include "PerformanceTimer.h"
#include "Portal.h"
#include "SimpleExtent.h"
#include "Transform.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

namespace
{
    SpatialDatabase *s_database = nullptr;
    bool s_updating = false;
    bool s_serverSide = false;

    CollisionWorld::WarpWarningCallback s_nearWarpWarningCallback = nullptr;
    CollisionWorld::WarpWarningCallback s_farWarpWarningCallback = nullptr;

    CollisionWorld::CanTestCollisionDetectionOnObjectThisFrameFunction s_canTestCollisionDetectionOnObjectThisFrame = nullptr;
    CollisionWorld::NoCollisionDetectionThisFrameFunction s_noCollisionDetectionThisFrame = nullptr;
    CollisionWorld::CollisionDetectionOnHitFunction s_doCollisionDetectionOnHit = nullptr;
    CollisionWorld::DoCollisionWithTerrainFunction s_doCollisionWithTerrain = nullptr;

    int s_queryInteractionDepth = 0;
    int s_canMoveDepth = 0;
    int s_canMoveOnFloorDepth = 0;

    std::string s_reportString;
    CollisionWorld::Statistics s_statistics;

    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    // ((dz * dz) + (dy * dy)) + (dx * dx): the order of the compiler's sums of squares
    inline double sumOfSquares(double dx, double dy, double dz) { return (dz * dz + dy * dy) + dx * dx; }

    // the default warnings of the segment count
    void warnWarp(const Object &object, const Vector &oldPosition_w, const Vector &newPosition_w, int segmentCount, bool nearWarp)
    {
        if (!CollisionWorldConfig::getEnableCollisionWarnings())
            return;
        const std::string id = object.getNetworkId().getValueString();
        const char *format = nearWarp ? "CollisionWorld::update() had %d segments for object id=[%s], template=[%s], start position=[%.2f,%.2f,%.2f], end position=[%.2f,%.2f,%.2f], object probably should have warped but collision system is not warping it."
                                      : "CollisionWorld::update() had %d segments for object id=[%s], template=[%s], start position=[%.2f,%.2f,%.2f], end position=[%.2f,%.2f,%.2f], collision system will consider this a warp and adjust accordingly.";
        Warning(format, segmentCount, id.c_str(), object.getObjectTemplateName(), d(oldPosition_w.x), d(oldPosition_w.y), d(oldPosition_w.z), d(newPosition_w.x),
                d(newPosition_w.y), d(newPosition_w.z));
    }

    void defaultNearWarpWarning(Object const &object, Vector const &oldPosition_w, Vector const &newPosition_w, int segmentCount)
    {
        warnWarp(object, oldPosition_w, newPosition_w, segmentCount, true);
    }

    void defaultFarWarpWarning(Object const &object, Vector const &oldPosition_w, Vector const &newPosition_w, int segmentCount)
    {
        warnWarp(object, oldPosition_w, newPosition_w, segmentCount, false);
    }

    // the terrain changed in the rectangle x0, z0, x1, z1: everything standing on it has to look again
    void terrainChanged(const float *rectangle)
    {
        const Vector minimum(rectangle[0], -2000.0f, rectangle[1]);
        const Vector maximum(rectangle[2], 2000.0f, rectangle[3]);
        AxialBox box(minimum, maximum);
        CollisionWorld::environmentChanged(MultiShape(box));
    }

    // the registered callbacks with their defaults
    bool canTestCollisionDetectionOnObjectThisFrame(Object *object) { return s_canTestCollisionDetectionOnObjectThisFrame ? (*s_canTestCollisionDetectionOnObjectThisFrame)(object) : true; }
    void noCollisionDetectionThisFrame(Object *object) { if (s_noCollisionDetectionThisFrame) (*s_noCollisionDetectionThisFrame)(object); }
    bool doCollisionDetectionOnHit(Object *object, Object *wasHitByThisObject) { return s_doCollisionDetectionOnHit ? (*s_doCollisionDetectionOnHit)(object, wasHitByThisObject) : false; }
    bool doCollisionWithTerrain(Object *object) { return s_doCollisionWithTerrain ? (*s_doCollisionWithTerrain)(object) : false; }

    bool hasTerrain() { return FootprintExternals::hooks().hasTerrain && FootprintExternals::hooks().hasTerrain(); }

    // the four trailing sections of the statistics report all use "msec" values
    void appendReport(const char *text) { s_reportString += text; }
}

CollisionWorld::Statistics::Statistics()
    : updateCount(0), floorTime(0.0f), staticTime(0.0f), preResolveTime(0.0f), resolveTime(0.0f), postResolveTime(0.0f), totalTime(0.0f), canMoveCount(0)
{
}

// ---- the callbacks ---------------------------------------------------------------------------------------------------------------------------

void CollisionWorld::registerCanTestCollisionDetectionOnObjectThisFrame(CanTestCollisionDetectionOnObjectThisFrameFunction function) { s_canTestCollisionDetectionOnObjectThisFrame = function; }
void CollisionWorld::registerNoCollisionDetectionThisFrame(NoCollisionDetectionThisFrameFunction function) { s_noCollisionDetectionThisFrame = function; }
void CollisionWorld::registerDoCollisionDetectionOnHit(CollisionDetectionOnHitFunction function) { s_doCollisionDetectionOnHit = function; }
void CollisionWorld::registerDoCollisionWithTerrain(DoCollisionWithTerrainFunction function) { s_doCollisionWithTerrain = function; }
CollisionWorld::RegisteredCallbacks CollisionWorld::getRegisteredCallbacks()
{
    const RegisteredCallbacks callbacks = { s_canTestCollisionDetectionOnObjectThisFrame, s_noCollisionDetectionThisFrame, s_doCollisionDetectionOnHit, s_doCollisionWithTerrain };
    return callbacks;
}

// ---- install / remove ----------------------------------------------------------------------------------------------------------------------

// ConfigSharedCollision::install, FloorMesh::install (the 'FLOR' binding) and the counter source install are done by the callers of this package
// (SetupSharedCollision wiring); here: the warning defaults, the terrain callback, the database.
void CollisionWorld::install(bool serverSide)
{
    s_nearWarpWarningCallback = defaultNearWarpWarning;
    s_farWarpWarningCallback = defaultFarWarpWarning;
    CollisionResolve::install();
    s_serverSide = serverSide;
    if (!serverSide)
        CollisionWorldExternals::hooks().terrainAddChangedCallback(terrainChanged);
    s_database = new SpatialDatabase;
}

// ExitChain "CollisionWorld::remove()"
void CollisionWorld::remove()
{
    delete s_database;
    s_database = nullptr;
}

bool CollisionWorld::isServerSide() { return s_serverSide; }
void CollisionWorld::setServerSide(bool serverSide) { s_serverSide = serverSide; }
SpatialDatabase *CollisionWorld::getDatabase() { return s_database; }
bool CollisionWorld::isUpdating() { return s_updating; }

void CollisionWorld::setNearWarpWarningCallback(WarpWarningCallback callback) { s_nearWarpWarningCallback = callback ? callback : defaultNearWarpWarning; }
void CollisionWorld::setFarWarpWarningCallback(WarpWarningCallback callback) { s_farWarpWarningCallback = callback ? callback : defaultFarWarpWarning; }

const CollisionWorld::Statistics &CollisionWorld::getStatistics() { return s_statistics; }

// ---- the update -------------------------------------------------------------------------------------------------------------------------------

// every active mobile collider moves one frame
void CollisionWorld::update(float)
{
    CollisionNotification::processQueuedNotifications();
    s_updating = true;
    s_statistics.staticTime = 0.0f;
    s_statistics.floorTime = 0.0f;
    s_statistics.preResolveTime = 0.0f;
    s_statistics.resolveTime = 0.0f;
    s_statistics.postResolveTime = 0.0f;
    s_statistics.totalTime = 0.0f;
    // resets, cac8, cac0, cad4, cadc, cacc
    PerformanceTimer timer;
    timer.start();
    const int savedPrecision = FloatingPointUnit::getPrecisionMode();
    FloatingPointUnit::setPrecision(2);   // 53 bit
    CollisionResolve::resetStatistics();

    static std::vector<CollisionProperty *> colliders;
    colliders.clear();
    for (CollisionProperty *collider = CollisionProperty::getActiveHead(); collider; collider = collider->getNext())
        colliders.push_back(collider);
    const size_t count = colliders.size();
    if (count > 3000)
        Warning("CollisionWorld::update - Updating more than 3000 objects this frame - something's probably wrong\n");
    for (size_t i = 0; i < count; ++i)
        update(colliders[i]);
    s_statistics.updateCount = static_cast<int>(count);
    FloatingPointUnit::setPrecision(savedPrecision);
    timer.stop();
    s_statistics.totalTime = timer.getElapsedTime();
    updateReportString();
    // a slow frame (0.1f s or more, a float constant) writes the report to the "Collision" log channel when the statistics logging flag
    // is set.  The report is passed as the format string, like the original (it contains no '%').
    if (0.1f <= s_statistics.totalTime && CollisionWorldConfig::getLogCollisionStatistics())
    {
        LogManager::setArgs(std::string("Collision"));
        LogManager::log(s_reportString.c_str());
    }
    s_updating = false;
}

void CollisionWorld::update(CollisionProperty *collider)
{
    if (!collider)
        Fatal("CollisionWorld::update(): collider is NULL.");
    Footprint *footprint = collider->getFootprint();
    Object &owner = collider->getOwner();
    if (footprint)
    {
        const CellProperty *const lastCell = collider->getLastCell();   // kept in [ebp-8]
        CellProperty *ownerCell = owner.getParentCell();
        const Vector lastPosition_p = collider->getLastPos_p();
        const Vector lastPosition_w = CollisionUtils::transformToWorld(lastCell, lastPosition_p);
        const Transform &o2w = owner.getTransform_o2w();
        const Vector position_w(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);

        // one segment per two meters of movement (x and z only)
        const double dx = d(position_w.x) - lastPosition_w.x;
        const double dz = d(position_w.z) - lastPosition_w.z;
        const double distance = std::sqrt(dx * dx + dz * dz) * 0.5;
        // the half distance goes through the CRT ceil (_ctrlfp with the round-up control word 0x1b3f, then frndint)
        // before __ftol, so 2.2 m of movement already makes two segments
        int segmentCount = static_cast<int>(std::ceil(distance));
        if (segmentCount < 2)
        {
            updateSegment(collider);
        }
        else
        {
            if (segmentCount > 20 && s_nearWarpWarningCallback)
                (*s_nearWarpWarningCallback)(owner, lastPosition_w, position_w, segmentCount);
            if (segmentCount > 250)
            {
                if (s_farWarpWarningCallback)
                    (*s_farWarpWarningCallback)(owner, lastPosition_w, position_w, segmentCount);
                objectWarped(&owner);
                segmentCount = 1;
            }
            // back to where it was last frame (in the cell of the object) and then forward in equal steps
            const Vector start = CollisionUtils::transformFromWorld(lastPosition_w, ownerCell);
            owner.setPosition_p(start);
            // compared with the cell of last frame, not with the cell the object was in before the move back
            if (owner.getParentCell() != lastCell && CollisionWorldConfig::getReportCellMismatch())
                FoundationDebug::report(FoundationDebug::RF_log, "CollisionWorld::update - Tried to move the object back to where it was last frame, but it ended up in a different cell\n");

            // the reciprocal (fild n / fdivr 1.0) is stored to a float ([ebp+0xc]) before it is used; the y and z differences are
            // stored as floats too, only the x difference stays on the x87 stack unrounded
            const float reciprocal = f(1.0 / static_cast<double>(segmentCount));
            const float stepDy = f(d(position_w.y) - lastPosition_w.y);
            const float stepDz = f(d(position_w.z) - lastPosition_w.z);
            const Vector stepDelta_w(f((d(position_w.x) - lastPosition_w.x) * reciprocal), f(d(stepDy) * reciprocal), f(d(stepDz) * reciprocal));
            for (int i = 0; i < segmentCount; ++i)
            {
                const Vector step = CollisionUtils::rotateToCell(CellProperty::getWorldCellProperty(), stepDelta_w, owner.getParentCell());
                const Transform &current = owner.getTransform_o2p();
                owner.setPosition_p(Vector(f(d(current.matrix[0][3]) + step.x), f(d(current.matrix[1][3]) + step.y), f(d(current.matrix[2][3]) + step.z)));
                updateSegment(collider);
            }
        }
        collider->updateIdle();
        CellProperty *cell = owner.getParentCell();
        if (cell && cell != CellProperty::getWorldCellProperty() && !footprint->isAttached())
            footprint->snapToCellFloor();
        return;
    }
    spatialSweepAndResolve(collider);
    collider->storePosition();
    collider->updateIdle();
}

// bring the object onto the ground plane of its footprint and run the steps of one segment
void CollisionWorld::updateSegment(CollisionProperty *collider)
{
    Object &owner = collider->getOwner();
    Footprint *footprint = collider->getFootprint();
    const Vector lastPosition = CollisionUtils::transformToCell(collider->getLastCell(), collider->getLastPos_p(), owner.getParentCell());
    const Transform &o2p = owner.getTransform_o2p();
    const float x = o2p.matrix[0][3];
    const float y = o2p.matrix[1][3];
    const float z = o2p.matrix[2][3];
    const float dyStored = f(d(y) - lastPosition.y);
    if (d(x) - lastPosition.x != 0.0 || dyStored != 0.0f)
    {
        const Vector footPosition = footprint->getPosition_p();
        const Vector normal = footprint->getGroundNormal_p();
        if (normal.y != 0.0f)
        {
            const double fz = d(z) - footPosition.z;
            const double fx = d(x) - footPosition.x;
            const double reciprocal = 1.0 / d(normal.y);
            owner.setPosition_p(Vector(x, f(fx * -(reciprocal * normal.x) + fz * -(normal.z * reciprocal) + d(y)), z));
        }
    }
    updateStep(collider);
    for (int i = 0; i < 10; ++i)
    {
        footprint->snapObjectToGround();
        if (updateStep(collider) == RR_NoCollision)
            return;
    }
}

ResolutionResult CollisionWorld::updateStep(CollisionProperty *collider)
{
    Footprint *footprint = collider->getFootprint();
    if (footprint->isFloating())
    {
        Object &owner = collider->getOwner();
        owner.setPosition_p(footprint->getAddToWorldPosition());
        footprint->checkFloating();
        return RR_NoCollision;
    }

    static ColliderList colliderList;
    PerformanceTimer timer;
    timer.start();
    s_database->updateFloorCollision(collider, false);
    timer.stop();
    s_statistics.floorTime = f(d(timer.getElapsedTime()) + s_statistics.floorTime);

    timer.start();
    s_database->updateStaticCollision(collider, colliderList);
    timer.stop();
    s_statistics.staticTime = f(d(timer.getElapsedTime()) + s_statistics.staticTime);

    timer.start();
    footprint->updatePreResolve(0.0f);
    timer.stop();
    s_statistics.preResolveTime = f(d(timer.getElapsedTime()) + s_statistics.preResolveTime);

    timer.start();
    const ResolutionResult result = CollisionResolve::resolve(collider, colliderList);
    timer.stop();
    s_statistics.resolveTime = f(d(timer.getElapsedTime()) + s_statistics.resolveTime);

    timer.start();
    footprint->updatePostResolve(0.0f);
    timer.stop();
    s_statistics.postResolveTime = f(d(timer.getElapsedTime()) + s_statistics.postResolveTime);

    collider->storePosition();
    colliderList.clear();
    return result;
}

// colliders without a footprint (ships) only look for what they hit
bool CollisionWorld::spatialSweepAndResolve(CollisionProperty *collider)
{
    Object &owner = collider->getOwner();
    bool hit = false;
    if (canTestCollisionDetectionOnObjectThisFrame(&owner))
    {
        const CellProperty *worldCell = CellProperty::getWorldCellProperty();
        const Capsule queryCapsule_w = collider->getQueryCapsule_w();
        ColliderList results;
        s_database->queryFor(static_cast<int>(CollisionWorldConfig::getSpatialSweepAndResolveDefaultMask()), worldCell, true, queryCapsule_w, results);
        for (size_t i = 0; i < results.size(); ++i)
        {
            if (results[i] && results[i] != collider)
                if (doCollisionDetectionOnHit(&owner, &results[i]->getOwner()))
                    hit = true;
        }
        if (doCollisionWithTerrain(&owner))
            hit = true;
        else if (!hit)
            noCollisionDetectionThisFrame(&owner);
    }
    return hit;
}

// push a collider away from the others (no caller in the client)
void CollisionWorld::shoveAway(CollisionProperty *collider, const ColliderList &colliderList, float time)
{
    Object &owner = collider->getOwner();
    const Transform &o2p = owner.getTransform_o2p();
    Vector sum(0.0f, 0.0f, 0.0f);
    const Vector position(o2p.matrix[0][3], o2p.matrix[1][3], o2p.matrix[2][3]);
    for (size_t i = 0; i < colliderList.size(); ++i)
    {
        const Transform &other = colliderList[i]->getOwner().getTransform_o2p();
        Vector away(f(d(position.x) - other.matrix[0][3]), 0.0f, f(d(position.z) - other.matrix[2][3]));
        away.normalize();
        sum = Vector(f(d(away.x) + sum.x), f(d(away.y) + sum.y), f(d(away.z) + sum.z));
    }
    sum.normalize();
    const double scale = d(time) * 8.0;
    sum = Vector(f(sum.x * scale), f(sum.y * scale), f(sum.z * scale));
    owner.setPosition_p(Vector(f(d(position.x) + sum.x), f(d(position.y) + sum.y), f(d(position.z) + sum.z)));
}

// an object that ended up on impassable terrain is moved back along one axis, or back to where it was (no caller in the client)
void CollisionWorld::revertBlockedTerrainMove(CollisionProperty *collider)
{
    Object &owner = collider->getOwner();
    if (collider->getLastCell() != CellProperty::getWorldCellProperty())
        return;
    if (owner.getParentCell() != CellProperty::getWorldCellProperty())
        return;
    const Vector last = collider->getLastPos_p();
    const Transform &o2w = owner.getTransform_o2w();
    const Vector current(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
    if (!hasTerrain())
        return;
    CollisionWorldExternals::Hooks &hooks = CollisionWorldExternals::hooks();
    if (hooks.terrainIsPassable(current))
        return;
    const Vector delta(f(d(current.x) - last.x), f(d(current.y) - last.y), f(d(current.z) - last.z));
    // first slide along x and y, then along y and z, else back to where the object was
    Vector candidate(f(d(last.x) + delta.x), f(d(last.y) + delta.y), last.z);
    if (!hooks.terrainIsPassable(candidate))
    {
        candidate = Vector(last.x, f(d(last.y) + delta.y), f(d(last.z) + delta.z));
        if (!hooks.terrainIsPassable(candidate))
            candidate = last;
    }
    owner.setPosition_w(candidate);
    collider->storePosition();
}

// ---- the statistics text --------------------------------------------------------------------------------------------------------------------

const std::string &CollisionWorld::getReportString() { return s_reportString; }

// the text is rebuilt from the statistics and the counters are cleared
void CollisionWorld::updateReportString()
{
    s_reportString.clear();
    char buffer[260];
    const float msec = 1000.0f;
    std::snprintf(buffer, sizeof buffer, "CollsionWorld::update -\n");
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Database : %d S / %d D / %d F\n", s_database->getObjectCount(1), s_database->getObjectCount(2), s_database->getFloorCount());
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Resolution : %d colliders, %d obstacles, %d collisions, %d bounces\n", CollisionResolve::getColliderCount(),
                  CollisionResolve::getObstacleCount(), CollisionResolve::getCollisionCount(), CollisionResolve::getBounceCount());
    appendReport(buffer);
    appendReport("C     E     F     P     L     T     O\n");
    appendReport(buffer);   // the original appends the same buffer once more before it formats the next line
    // lines of the statistics that other packages feed (behaviour, AI controller, can move, path finding): zero here
    std::snprintf(buffer, sizeof buffer, "Behavior             : %d, %1.3f total, %1.3f avg, %1.3f max\n", 0, 0.0, 0.0, 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "AiController         : %d, %1.3f total, %1.3f avg, %1.3f max\n", 0, 0.0, 0.0, 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Can move             : %d, %1.3f total, %1.3f avg, %1.3f max\n", s_statistics.canMoveCount, 0.0, 0.0, 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Extent updates       : %d\n", 0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Path scrub time      : %1.3f msec\n", 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Pathfinding time     : %1.3f msec\n", 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Path build time      : %1.3f msec\n", 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Path search time     : %1.3f msec\n", 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Path search alloc    : %d allocs\n", 0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Footprint updates    : %d updates\n", s_statistics.updateCount);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "All collision        : %1.3f msec\n", d(s_statistics.totalTime) * msec);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Floor update         : %1.3f msec\n", d(s_statistics.floorTime) * msec);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Footprint update     : %1.3f msec\n", d(s_statistics.preResolveTime) * msec);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Collision detection  : %1.3f msec\n", d(s_statistics.staticTime) * msec);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Collision resolution : %1.3f msec\n", d(s_statistics.resolveTime) * msec);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Terrain height       : %1.3f msec\n", 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Get cell             : %1.3f msec\n", 0.0);
    appendReport(buffer);
    std::snprintf(buffer, sizeof buffer, "Post update          : %1.3f msec\n", d(s_statistics.postResolveTime) * msec);
    appendReport(buffer);
    s_statistics.canMoveCount = 0;
}

// ---- adding and removing objects -----------------------------------------------------------------------------------------------------------

void CollisionWorld::addObject(Object *object)
{
    if (!object)
        return;
    CollisionProperty *collision = object->getCollisionProperty();
    if (!collision)
        return;
    if (collision->getDisableCollisionWorldAddRemove())
        return;
    if (collision->isInCollisionWorld())
        return;
    collision->addToCollisionWorld();
    int storage = collision->getSpatialDatabaseStorageType();
    bool added = false;
    if (!collision->isMobile())
    {
        Floor *floor = collision->getFloor();
        if (floor && !floor->isCellFloor())
            added = s_database->addFloor(floor);
        if (collision->getExtent_l())
        {
            if (dynamic_cast<DoorObject *>(object))
                storage = SpatialDatabase::Q_Doors;
            else if (dynamic_cast<BarrierObject *>(object))
                storage = SpatialDatabase::Q_Barriers;
            const bool addedObject = s_database->addObject(static_cast<SpatialDatabase::Query>(storage), object);
            added = added || addedObject;
        }
        environmentChanged(MultiShape(collision->getBoundingSphere_w()));
    }
    else
        added = s_database->addObject(static_cast<SpatialDatabase::Query>(storage), object);
    (void)added;
}

// The original removes with Q_Static whatever kind of tree the object is in (the removal goes through the handle).
void CollisionWorld::removeObject(Object *object)
{
    if (!object)
        return;
    CollisionProperty *collision = object->getCollisionProperty();
    if (!collision)
        return;
    if (collision->getDisableCollisionWorldAddRemove())
        return;
    if (!collision->isInCollisionWorld())
        return;
    if (collision->isMobile())
    {
        s_database->removeObject(SpatialDatabase::Q_Dynamic, object);
        collision->removeFromCollisionWorld();
        return;
    }
    Floor *floor = collision->getFloor();
    if (floor && !floor->isCellFloor())
        s_database->removeFloor(floor);
    if (collision->getExtent_l())
        s_database->removeObject(SpatialDatabase::Q_Static, object);
    environmentChanged(MultiShape(collision->getBoundingSphere_w()));
    collision->removeFromCollisionWorld();
}

// a moved object changes its place in the trees (and wakes up what stands near a static one)
void CollisionWorld::moveObject(Object *object)
{
    if (!object)
        return;
    CollisionProperty *collision = object->getCollisionProperty();
    if (!collision)
        return;
    if (!collision->isInCollisionWorld())
        return;
    if (!(object->getTransform_o2w() == collision->getLastTransform_w()))
    {
        collision->setIdle(false);
        collision->setExtentsDirty(true);
        s_database->moveObject(collision);
        if (!collision->isMobile())
            environmentChanged(MultiShape(collision->getBoundingSphere_w()));
    }
}

void CollisionWorld::cellChanged(Object *object)
{
    if (!object)
        return;
    CollisionProperty *collision = object->getCollisionProperty();
    if (collision && collision->isInCollisionWorld())
    {
        collision->setIdle(false);
        collision->cellChanged();
    }
}

void CollisionWorld::appearanceChanged(Object *object)
{
    if (!object)
        return;
    CollisionProperty *collision = object->getCollisionProperty();
    if (collision && collision->isInCollisionWorld() && !collision->isMobile())
    {
        s_database->moveObject(collision);
        collision->initFloor();
    }
}

// the creatures inside a changed region have to take another look at their surroundings
void CollisionWorld::environmentChanged(const MultiShape &shape)
{
    static ObjectVec creatures;
    creatures.clear();
    s_database->queryDynamics(shape, &creatures);
    if (creatures.size() > 500)
        Warning("CollisionWorld::environmentChanged - Changing environment wakes up over 500 AIs. This is probably bad. (%f,%f,%f), (%f,%f,%f)\n",
                d(shape.getCenter().x), d(shape.getCenter().y), d(shape.getCenter().z), d(shape.getExtentX()) + shape.getExtentX(), d(shape.getExtentY()) + shape.getExtentY(),
                d(shape.getExtentZ()) + shape.getExtentZ());
    for (size_t i = 0; i < creatures.size(); ++i)
        creatures[i]->getCollisionProperty()->setIdle(false);
}

void CollisionWorld::objectWarped(Object *object)
{
    if (!object)
        return;
    CollisionProperty *collision = object->getCollisionProperty();
    if (collision && collision->isInCollisionWorld())
        collision->objectWarped();
}

// ---- queries ------------------------------------------------------------------------------------------------------------------------------------

bool CollisionWorld::query(const Line3d &line, ObjectVec *outList) { return s_database->queryStatics(line, outList); }

bool CollisionWorld::query(const Sphere &sphere, ObjectVec *outList) { return s_database->queryStatics(sphere, outList); }

// a line of sight / interaction test across cells: the cell extent, the objects, the terrain, then on through the portal the segment leaves the cell by
QueryInteractionResult CollisionWorld::queryInteraction(const CellProperty *cellA, const Vector &pointA, const CellProperty *cellB, const Vector &pointB,
                                                        const Object *ignoreObject, bool useTerrainLos, bool generateTerrainLos, float terrainLosMinDistance,
                                                        float terrainLosMaxDistance, float &outHitTime, const Object *&outHitObject)
{
    const Vector pointB_A = CollisionUtils::transformToCell(cellB, pointB, cellA);
    const Segment3d segment(pointA, pointB_A);
    float exitTime = FLT_MAX;
    const CellProperty *destinationCell = cellA->getDestinationCell(pointA, pointB_A, exitTime, false);

    const Extent *cellExtent = cellA->getCollisionExtent();
    if (cellExtent)
    {
        const Range range = cellExtent->rangedIntersect(segment);
        if (range.getMin() <= range.getMax() && range.getMin() < exitTime)
        {
            outHitTime = range.getMin();
            outHitObject = &cellA->getOwner();
            return QIR_HitCellExtent;
        }
    }

    Range databaseRange = RangeConstants::empty();
    const Object *hitObject = nullptr;
    if (s_database->queryInteraction(cellA, segment, ignoreObject, hitObject, databaseRange) && databaseRange.getMin() < exitTime)
    {
        outHitTime = databaseRange.getMin();
        outHitObject = hitObject;
        return QIR_HitObjectExtent;
    }

    const Vector delta(f(d(pointB_A.x) - pointA.x), f(d(pointB_A.y) - pointA.y), f(d(pointB_A.z) - pointA.z));
    const double length = std::sqrt(sumOfSquares(delta.x, delta.y, delta.z) + 0.0);
    // the length must not be below the minimum (fcomp, test ah 1) nor above the maximum (test ah 0x41, jp): both ends are inclusive
    if (useTerrainLos && terrainLosMinDistance <= length && length <= terrainLosMaxDistance && cellA == CellProperty::getWorldCellProperty())
    {
        if (hasTerrain())
        {
            CollisionWorldExternals::TerrainHit hit;
            CollisionWorldExternals::Hooks &hooks = CollisionWorldExternals::hooks();
            const bool collided = generateTerrainLos ? hooks.terrainCollideGenerate(pointA, pointB_A, hit) : hooks.terrainCollide(pointA, pointB_A, hit);
            if (collided)
            {
                const Vector toHit(f(d(hit.point.x) - pointA.x), f(d(hit.point.y) - pointA.y), f(d(hit.point.z) - pointA.z));
                const Vector toEnd(f(d(pointB_A.x) - pointA.x), f(d(pointB_A.y) - pointA.y), f(d(pointB_A.z) - pointA.z));
                // the original calls the 3d Collision3d::ComponentAlong (x, y and z); the 2d one (x and z only) would give a
                // sloped line of sight a wrong hit time
                const double projected = Intersect3d::ComponentAlong3d(toHit, toEnd);
                if (projected < static_cast<double>(exitTime))
                {
                    outHitTime = f(projected);
                    outHitObject = nullptr;
                    return QIR_HitTerrain;
                }
            }
        }
    }

    if (!destinationCell)
    {
        if (cellA != cellB)
        {
            outHitTime = 1.0f;
            outHitObject = nullptr;
            return QIR_MissedTarget;
        }
    }
    else
    {
        // the z difference and the x product are stored as floats, the y product stays on the x87 stack
        const float crossingDz = f(d(pointB_A.z) - pointA.z);
        const float crossingDxT = f((d(pointB_A.x) - pointA.x) * exitTime);
        const Vector crossing(f(d(crossingDxT) + pointA.x), f((d(pointB_A.y) - pointA.y) * exitTime + pointA.y), f(d(crossingDz) * exitTime + pointA.z));
        const double remaining = std::sqrt(sumOfSquares(d(crossing.x) - pointB_A.x, d(crossing.y) - pointB_A.y, d(crossing.z) - pointB_A.z));
        if (remaining > 0.01f)
        {
            const Vector crossing_dest = CollisionUtils::transformToCell(cellA, crossing, destinationCell);
            if (s_queryInteractionDepth < 10)
            {
                ++s_queryInteractionDepth;
                const QueryInteractionResult result = queryInteraction(destinationCell, crossing_dest, cellB, pointB, ignoreObject, useTerrainLos, generateTerrainLos,
                                                                       terrainLosMinDistance, terrainLosMaxDistance, outHitTime, outHitObject);
                --s_queryInteractionDepth;
                // the remaining length is stored as a float (fstp [ebp+0x30]) before the division, the whole length is not
                const double whole = std::sqrt(sumOfSquares(d(pointA.x) - pointB_A.x, d(pointA.y) - pointB_A.y, d(pointA.z) - pointB_A.z));
                outHitTime = f((d(f(remaining)) / whole) * outHitTime + exitTime);
                return result;
            }
            return QIR_None;
        }
    }
    return QIR_None;
}

// ---- movement tests ------------------------------------------------------------------------------------------------------------------------

// the locator of the highest floor below the point, or a plain locator at the point
FloorLocator CollisionWorld::makeLocator(const CellProperty *cell, const Vector &point)
{
    static std::vector<FloorLocator> locators;
    locators.clear();
    if (findLocators(cell, point, locators))
    {
        float highest = -FLT_MAX;
        int best = -1;
        for (size_t i = 0; i < locators.size(); ++i)
        {
            const Vector position = locators[i].getPosition_p();
            if (highest < position.y)
            {
                best = static_cast<int>(i);
                highest = position.y;
            }
        }
        if (best != -1)
            return locators[static_cast<size_t>(best)];
    }
    return FloorLocator(point, 0.0f);
}

// every floor with a point below `point`
bool CollisionWorld::findLocators(const CellProperty *cell, const Vector &point, std::vector<FloorLocator> &outLocs)
{
    outLocs.clear();
    if (cell && cell != CellProperty::getWorldCellProperty())
    {
        const Floor *floor = static_cast<const Floor *>(cell->getFloor());
        FloorLocator locator;
        if (floor && floor->dropTest(point, locator))
        {
            outLocs.push_back(locator);
            return true;
        }
        return false;
    }
    if (s_database)
    {
        FloorVec floors;
        // a ten meter segment straight down from the point
        const Segment3d segment(point, Vector(f(d(point.x) - 0.0 * 10.0), f(d(point.y) - 1.0 * 10.0), f(d(point.z) - 0.0 * 10.0)));
        s_database->queryFloors(cell, segment, &floors);
        for (size_t i = 0; i < floors.size(); ++i)
        {
            Floor *floor = floors[i];
            FloorLocator locator;
            if (floor && floor->dropTest(point, locator))
                outLocs.push_back(locator);
        }
    }
    return !outLocs.empty();
}

CanMoveResult CollisionWorld::canMoveInCell(const Object *object, const CellProperty *startCell, const FloorLocator &startLoc, const Vector &goalPos, bool checkY,
                                            bool checkFlora, bool checkFauna, FloorLocator &outLoc, int &outHitPortalId)
{
    FloorLocator goalLoc;
    if (!checkY)
    {
        goalLoc.setFloor(static_cast<const Floor *>(startCell->getFloor()));
        goalLoc.setPosition_p(goalPos);
    }
    else
        goalLoc = makeLocator(startCell, goalPos);
    return canMoveInCell(object, startCell, startLoc, goalLoc, checkY, checkFlora, checkFauna, outLoc, outHitPortalId);
}

CanMoveResult CollisionWorld::canMoveInCell(const Object *object, const CellProperty *startCell, const FloorLocator &startLoc, const FloorLocator &goalLoc, bool checkY,
                                            bool checkFlora, bool checkFauna, FloorLocator &outLoc, int &outHitPortalId)
{
    const Vector startPos = startLoc.getPosition_p();
    const Vector goalPos = goalLoc.getPosition_p();
    const Segment3d querySegment(startPos, goalPos);

    if (startCell == CellProperty::getWorldCellProperty())
    {
        // the creature as a sphere on its feet, swept along the move
        const float radius = startLoc.getRadius();
        const Sphere sphere(Vector(startPos.x, f(d(startPos.y) + radius), startPos.z), radius);
        if (radius < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");
        const Vector delta(f(d(goalPos.x) - startPos.x), f(d(goalPos.y) - startPos.y), f(d(goalPos.z) - startPos.z));
        float collisionTime = 0.0f;
        if (s_database->queryMaterial(startCell, sphere, delta, MT_Solid, checkFlora, checkFauna, object, collisionTime))
        {
            if (-(0.05 / std::sqrt(sumOfSquares(delta.x, delta.y, delta.z))) < static_cast<double>(collisionTime))
                return CMR_HitObstacle;
        }
    }

    bool hasOutLoc = false;
    if (startCell == CellProperty::getWorldCellProperty() && s_database)
    {
        FloorVec floors;
        s_database->queryFloors(startCell, querySegment, &floors);
        for (size_t i = 0; i < floors.size(); ++i)
        {
            const CanMoveResult result = canMoveOnFloor(object, startLoc, floors[i], goalLoc, checkY, checkFlora, checkFauna, outLoc, outHitPortalId);
            if (result != CMR_MoveOK)
                return result;
            if (outHitPortalId != -1)
                hasOutLoc = true;
        }
    }

    const Floor *cellFloor = static_cast<const Floor *>(startCell->getFloor());
    if (cellFloor)
        return canMoveOnFloor(object, startLoc, cellFloor, goalLoc, checkY, checkFlora, checkFauna, outLoc, outHitPortalId);
    if (!hasOutLoc)
        outLoc = goalLoc;
    return CMR_MoveOK;
}

CanMoveResult CollisionWorld::canMove(const CellProperty *startCell, const Vector &startPos, const Vector &goalPos, float moveRadius, bool checkY, bool checkFlora,
                                      bool checkFauna)
{
    ++s_statistics.canMoveCount;
    const FloorLocator startLoc(startPos, moveRadius);
    FloorLocator dummy;
    return canMove(nullptr, startCell, startLoc, goalPos, checkY, checkFlora, checkFauna, dummy);
}

CanMoveResult CollisionWorld::canMove(const Object *object, const Vector &goalPos, float moveRadius, bool checkY, bool checkFlora, bool checkFauna)
{
    if (!object)
        return CMR_Error;
    const CollisionProperty *collision = object->getCollisionProperty();
    if (collision)
    {
        const Footprint *footprint = collision->getFootprint();
        if (footprint && footprint->isObjectInSync())
        {
            const FloorLocator *contact = footprint->getAnyContact();
            if (contact && contact->isAttached())
            {
                FloorLocator objectLoc(*contact);
                objectLoc.setPosition_p(object->getPosition_p());
                objectLoc.setRadius(moveRadius);
                FloorLocator dummy;
                return canMove(object, object->getParentCell(), objectLoc, goalPos, checkY, checkFlora, checkFauna, dummy);
            }
        }
    }
    const FloorLocator startLoc(object->getPosition_p(), moveRadius);
    FloorLocator dummy;
    return canMove(object, object->getParentCell(), startLoc, goalPos, checkY, checkFlora, checkFauna, dummy);
}

// across the portals the move leaves its cell by
CanMoveResult CollisionWorld::canMove(const Object *object, const CellProperty *startCell, const FloorLocator &startLoc, const Vector &goalPos, bool checkY,
                                      bool checkFlora, bool checkFauna, FloorLocator &endLoc)
{
    const CellProperty *cell = startCell ? startCell : CellProperty::getWorldCellProperty();
    int portalId = -1;
    const CanMoveResult result = canMoveInCell(object, cell, startLoc, goalPos, checkY, checkFlora, checkFauna, endLoc, portalId);
    if (result != CMR_MoveOK)
        return result;
    if (portalId == -1)
        return CMR_MoveOK;

    const Floor *floor = endLoc.getFloor();
    if (!floor)
        return CMR_Error;
    const Object *floorOwner = floor->getOwner();
    if (!floorOwner)
        return CMR_Error;
    const CellProperty *destinationCell = cell->getDestinationCell(floorOwner, portalId);
    if (!destinationCell)
        return CMR_Error;

    const Vector exitPosition = CollisionUtils::transformToCell(cell, endLoc.getPosition_p(), destinationCell);
    const FloorLocator newStart(exitPosition, startLoc.getRadius());
    const Vector goalInDestination = CollisionUtils::transformToCell(cell, goalPos, destinationCell);
    if (sumOfSquares(d(exitPosition.x) - goalInDestination.x, d(exitPosition.y) - goalInDestination.y, d(exitPosition.z) - goalInDestination.z) <
        static_cast<double>(1.0000000133514320e-10f))
        return CMR_MoveOK;

    if (s_canMoveDepth == 10)
    {
        const Vector position_w = startLoc.getPosition_w();
        if (CollisionWorldConfig::getEnableCollisionWarnings())
            WarningStrictFatal("CollisionWorld::canMove - infinite recursion detected (%f,%f,%f)", d(position_w.x), d(position_w.y), d(position_w.z));
        endLoc = FloorLocator::getInvalid();
        return CMR_Error;
    }
    ++s_canMoveDepth;
    const CanMoveResult recursed = canMove(object, destinationCell, newStart, goalInDestination, checkY, checkFlora, checkFauna, endLoc);
    --s_canMoveDepth;
    return recursed;
}

CanMoveResult CollisionWorld::canMove(const Object *object, const CellProperty *startCell, const FloorLocator &startLoc, const CellProperty *goalCell,
                                      const FloorLocator &goalLoc, bool checkY, bool checkFlora, bool checkFauna)
{
    const CellProperty *cell = startCell ? startCell : CellProperty::getWorldCellProperty();
    if (!goalCell)
    {
        FloorLocator dummy;
        return canMove(object, cell, startLoc, goalLoc.getPosition_p(), checkY, checkFlora, checkFauna, dummy);
    }

    int portalId = -1;
    FloorLocator outLoc;
    if (cell == goalCell)
    {
        const CanMoveResult result = canMoveInCell(object, cell, startLoc, goalLoc, checkY, checkFlora, checkFauna, outLoc, portalId);
        if (result == CMR_MoveOK && portalId != -1)
            return CMR_MissedGoal;
        return result;
    }

    const Vector goalInStartCell = CollisionUtils::transformToCell(goalCell, goalLoc.getPosition_p(), cell);
    const CanMoveResult result = canMoveInCell(object, cell, startLoc, goalInStartCell, checkY, checkFlora, checkFauna, outLoc, portalId);
    if (result != CMR_MoveOK)
        return result;
    if (portalId == -1)
        return CMR_MissedGoal;
    const Floor *floor = outLoc.getFloor();
    if (!floor)
        return CMR_Error;
    const Object *floorOwner = floor->getOwner();
    if (!floorOwner)
        return CMR_Error;
    const CellProperty *destinationCell = cell->getDestinationCell(floorOwner, portalId);
    if (!destinationCell)
        return CMR_Error;
    const Vector exitPosition = CollisionUtils::transformToCell(cell, outLoc.getPosition_p(), destinationCell);
    const FloorLocator newStart(exitPosition, startLoc.getRadius());
    return canMove(object, destinationCell, newStart, goalCell, goalLoc, checkY, checkFlora, checkFauna);
}

// the start position is not on this floor: find where the move enters it
CanMoveResult CollisionWorld::canMoveOnFloor(const Object *object, const Vector &startPos, float moveRadius, const Floor *floor, const FloorLocator &goalLoc, bool checkY,
                                             bool checkFlora, bool checkFauna, FloorLocator &outLoc, int &outHitPortalId)
{
    bool entered = false;
    FloorLocator startLoc;
    FloorLocator goal(goalLoc);
    if (goal.getFloor() != floor)
    {
        const Vector goalInFloorCell = goal.getPosition_p(floor->getCell());
        FloorLocator dropped;
        if (floor->dropTest(goalInFloorCell, dropped))
            goal = dropped;
    }
    if (!floor->dropTest(startPos, startLoc))
    {
        const Vector goalPosition = goal.getPosition_p();
        const Vector delta(f(d(goalPosition.x) - startPos.x), f(d(goalPosition.y) - startPos.y), f(d(goalPosition.z) - startPos.z));
        const FloorLocator startAsLocator(startPos, moveRadius);
        if (floor->findEntryPoint(startAsLocator, delta, false, startLoc))
        {
            const FloorTri &tri = floor->getFloorMesh()->getFloorTri(startLoc.getTriId());
            const int edge = startLoc.getEdgeId() % 3;
            if (tri.getPortalId(edge) == -1 && tri.getEdgeType(edge) != FET_Crossable)
                return CMR_HitFloorEdge;
            entered = true;
        }
        if (!entered)
            return CMR_MoveOK;
    }
    startLoc.setRadius(moveRadius);
    return canMoveOnFloor(object, startLoc, floor, goal, checkY, checkFlora, checkFauna, outLoc, outHitPortalId);
}

CanMoveResult CollisionWorld::canMoveOnFloor(const Object *object, const FloorLocator &startLoc, const Floor *floor, const FloorLocator &goalLoc, bool checkY,
                                             bool checkFlora, bool checkFauna, FloorLocator &outLoc, int &outHitPortalId)
{
    const FloorMesh *mesh = floor->getFloorMesh();
    const Vector startPos = startLoc.getPosition_p();
    const double startHeight = d(startPos.y) + startLoc.getOffset();   // the locator's position plus its offset above the surface
    const Vector goalPos = goalLoc.getPosition_p();
    const float goalHeight = f(d(goalLoc.getOffset()) + goalPos.y);
    const float radius = startLoc.getRadius();
    const Vector start(startPos.x, f(startHeight), startPos.z);
    const Vector delta(f(d(goalPos.x) - start.x), 0.0f, f(d(goalPos.z) - start.z));

    if (!startLoc.isAttachedTo(floor))
        return canMoveOnFloor(object, start, radius, floor, goalLoc, checkY, checkFlora, checkFauna, outLoc, outHitPortalId);

    FloorLocator result;
    const PathWalkResult walk = floor->canMove(startLoc, delta, -1, -1, result);
    outLoc = result;
    outHitPortalId = -1;
    if (result.getTriId() >= 0 && result.getEdgeId() >= 0)
    {
        const FloorTri &tri = mesh->getFloorTri(result.getTriId());
        outHitPortalId = tri.getPortalId(result.getEdgeId());
    }

    if (walk == PWR_HitPortalEdge)
        return CMR_MoveOK;

    if (walk == PWR_ExitedMesh)
    {
        if (!floor->isCellFloor())
        {
            // an object floor: slide on to the point where the remaining move enters a floor again
            const float t = result.getTime();
            // t * x and t * y are stored as floats before the subtraction, t * z stays on the x87 stack
            const Vector remaining(f(d(delta.x) - f(d(t) * delta.x)), f(d(delta.y) - f(d(t) * delta.y)), f(d(delta.z) - d(t) * delta.z));
            FloorLocator entry;
            if (floor->findEntryPoint(result, remaining, false, entry) && 0.0f < entry.getTime())
            {
                entry.setRadius(radius);
                if (s_canMoveOnFloorDepth != 5)
                {
                    ++s_canMoveOnFloorDepth;
                    const CanMoveResult recursed = canMoveOnFloor(object, entry, floor, goalLoc, checkY, checkFlora, checkFauna, outLoc, outHitPortalId);
                    --s_canMoveOnFloorDepth;
                    return recursed;
                }
                if (CollisionWorldConfig::getEnableCollisionWarnings())
                {
                    const Vector position_w = startLoc.getPosition_w();
                    WarningStrictFatal("CollisionWorld::canMoveOnFloor - infinite recursion detected (%f,%f,%f)", d(position_w.x), d(position_w.y), d(position_w.z));
                }
                outLoc = FloorLocator::getInvalid();
                outHitPortalId = -1;
                return CMR_Error;
            }
            return CMR_MoveOK;
        }
        return CMR_HitFloorEdge;
    }

    if (walk == PWR_WalkOk)
    {
        if (floor->getCell() != CellProperty::getWorldCellProperty() || !result.isFallthrough())
        {
            outLoc = result;
            outHitPortalId = -1;
            if (startLoc.getFloor() != floor || goalLoc.getFloor() != floor)
            {
                if (result.getFloor() == floor)
                {
                    const Vector position = result.getPosition_p();
                    if (3.0 < d(position.y) - goalHeight)
                        return CMR_MissedGoal;
                }
                return CMR_MoveOK;
            }
            if (checkY && goalLoc.getTriId() != -1)
            {
                if (result.getTriId() != goalLoc.getTriId())
                    return CMR_MissedGoal;
            }
        }
        return CMR_MoveOK;
    }
    return CMR_HitFloorEdge;
}

// ---- obstacle searches ------------------------------------------------------------------------------------------------------------------------

// the first thing a creature walking from its position to `testPos` runs into
bool CollisionWorld::findFirstObstacle(const Object *creature, float, const Vector &testPos, const Vector &goalPos, bool testStatics, bool testCreatures,
                                       const Object *&outObject)
{
    const Vector creaturePosition = creature->getPosition_p();
    const Vector delta(f(d(testPos.x) - creaturePosition.x), f(d(testPos.y) - creaturePosition.y), f(d(testPos.z) - creaturePosition.z));
    const CollisionProperty *collision = creature->getCollisionProperty();
    if (!collision)
        return false;
    const SimpleExtent *simpleExtent = dynamic_cast<const SimpleExtent *>(collision->getExtent_p());
    if (!simpleExtent)
        return false;
    const MultiShape &shape = simpleExtent->getShape();
    if (shape.getShapeType() != MultiShape::MST_Sphere)
        return false;

    DetectResult minResult;
    const Object *minObject = nullptr;
    static ObjectVec statics;
    static ObjectVec creatures;
    statics.clear();
    creatures.clear();
    if (s_database->queryObjects(creature->getParentCell(), shape, delta, testStatics ? &statics : nullptr, testCreatures ? &creatures : nullptr))
    {
        const ObjectVec *lists[2] = { &statics, &creatures };
        for (int which = 0; which < 2; ++which)
            for (size_t i = 0; i < lists[which]->size(); ++i)
            {
                const Object *obstacle = (*lists[which])[i];
                if (!obstacle || obstacle == creature)
                    continue;
                const Transform &o2w = obstacle->getTransform_o2w();
                const Vector obstaclePosition(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
                if (FloorGeometry::Distance2d::Distance2PointPoint(obstaclePosition, goalPos) < 1e-06)
                    continue;
                const DetectResult result = CollisionDetect::testObjects(creature, delta, obstacle);
                if (result.collided)
                {
                    const bool better = result.collisionTime.getMin() < minResult.collisionTime.getMin() ||
                                        (result.collisionTime.getMin() == minResult.collisionTime.getMin() && result.collisionTime.getMax() < minResult.collisionTime.getMax());
                    if (better)
                    {
                        minResult = result;
                        minObject = obstacle;
                    }
                }
            }
    }

    // floors
    const Footprint *footprint = collision->getFootprint();
    const FloorLocator *contact = footprint ? footprint->getAnyContact() : nullptr;
    if (contact)
    {
        const Object *floorHitOwner = nullptr;
        Vector floorHitPosition(0.0f, 0.0f, 0.0f);
        const Vector delta_w = creature->getTransform_p2w().rotate_l2p(delta);
        if (testFloorCollision(*contact, delta_w, floorHitPosition, floorHitOwner) && floorHitOwner)
        {
            if (!minResult.collided)
            {
                outObject = floorHitOwner;
                return true;
            }
            // the offsets to the obstacle centre are stored as floats; of the offsets to the floor hit only x is stored
            const Vector center = minResult.extentB->getCenter();
            const double objectDistance = sumOfSquares(f(d(creaturePosition.x) - center.x), f(d(creaturePosition.y) - center.y), f(d(creaturePosition.z) - center.z));
            const Transform &o2w = creature->getTransform_o2w();
            const double floorDistance = sumOfSquares(f(d(o2w.matrix[0][3]) - floorHitPosition.x), d(o2w.matrix[1][3]) - floorHitPosition.y, d(o2w.matrix[2][3]) - floorHitPosition.z);
            if (objectDistance > floorDistance)
            {
                outObject = floorHitOwner;
                return true;
            }
        }
    }
    if (minResult.collided)
    {
        outObject = minObject;
        return true;
    }
    return false;
}

// the first thing a sphere moving to `goalPos` runs into
bool CollisionWorld::findFirstObstacle(const Sphere &sphere, const Vector &goalPos, bool testStatics, bool testCreatures, const Object *&outObject)
{
    const Vector start = sphere.getCenter();
    const Vector delta(f(d(goalPos.x) - start.x), f(d(goalPos.y) - start.y), f(d(goalPos.z) - start.z));
    const MultiShape shape(sphere);
    DetectResult minResult;
    const Object *minObject = nullptr;
    static ObjectVec statics;
    static ObjectVec creatures;
    statics.clear();
    creatures.clear();
    if (s_database->queryObjects(CellProperty::getWorldCellProperty(), shape, delta, testStatics ? &statics : nullptr, testCreatures ? &creatures : nullptr))
    {
        for (size_t i = 0; i < statics.size(); ++i)
        {
            const Object *obstacle = statics[i];
            if (!obstacle)
                continue;
            const DetectResult result = CollisionDetect::testSphereObject(sphere, delta, obstacle);
            if (result.collided)
            {
                const bool better = result.collisionTime.getMin() < minResult.collisionTime.getMin() ||
                                    (result.collisionTime.getMin() == minResult.collisionTime.getMin() && result.collisionTime.getMax() < minResult.collisionTime.getMax());
                if (better)
                {
                    minResult = result;
                    minObject = obstacle;
                }
            }
        }
        for (size_t i = 0; i < creatures.size(); ++i)
        {
            const Object *obstacle = creatures[i];
            if (!obstacle)
                continue;
            const Transform &o2w = obstacle->getTransform_o2w();
            const Vector obstaclePosition(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
            if (FloorGeometry::Distance2d::Distance2PointPoint(obstaclePosition, goalPos) < 1e-06)
                continue;
            const DetectResult result = CollisionDetect::testSphereObject(sphere, delta, obstacle);
            if (result.collided)
            {
                const bool better = result.collisionTime.getMin() < minResult.collisionTime.getMin() ||
                                    (result.collisionTime.getMin() == minResult.collisionTime.getMin() && result.collisionTime.getMax() < minResult.collisionTime.getMax());
                if (better)
                {
                    minResult = result;
                    minObject = obstacle;
                }
            }
        }
    }
    if (minResult.collided)
    {
        outObject = minObject;
        return true;
    }
    return false;
}

bool CollisionWorld::calcBubble(const CellProperty *cell, const Vector &point_p, float maxDistance, float &outRadius) { return calcBubble(cell, point_p, nullptr, maxDistance, outRadius); }

// the radius of the largest sphere around the point that hits nothing (limited to maxDistance)
bool CollisionWorld::calcBubble(const CellProperty *cell, const Vector &point_p, const Object *ignoreObject, float maxDistance, float &outRadius)
{
    const Vector point_w = CollisionUtils::transformToWorld(cell, point_p);
    float closest = maxDistance;
    static ObjectVec statics;
    statics.clear();
    if (s_database->queryCloseStatics(point_w, closest, &statics) && !statics.empty())
    {
        for (size_t i = 0; i < statics.size(); ++i)
        {
            const Object *object = statics[i];
            if (object == ignoreObject)
                continue;
            float distance = FLT_MAX;
            if (object->getCollisionProperty()->getDistance(point_w, closest, distance) && distance < closest)
                closest = distance;
        }
    }
    static FloorVec floors;
    floors.clear();
    if (s_database->queryCloseFloors(point_w, closest, &floors) && !floors.empty())
    {
        for (size_t i = 0; i < floors.size(); ++i)
        {
            const Floor *floor = floors[i];
            if (floor->getOwner() == ignoreObject)
                continue;
            float distance = FLT_MAX;
            FloorEdgeId edge;
            if (floor->getDistanceUncrossable2d(point_w, closest, distance, edge) && distance < closest)
                closest = distance;
        }
    }
    if (cell && cell != CellProperty::getWorldCellProperty())
    {
        const Floor *floor = static_cast<const Floor *>(cell->getFloor());
        if (floor)
        {
            float distance = FLT_MAX;
            FloorEdgeId edge;
            if (floor->getDistanceUncrossable2d(point_w, closest, distance, edge) && distance < closest)
                closest = distance;
        }
    }
    if (closest < maxDistance)
    {
        outRadius = closest;
        return true;
    }
    return false;
}

bool CollisionWorld::testClear(const CellProperty *cell, const Sphere &sphere_p) { return !s_database->queryMaterial(cell, sphere_p, MT_Solid); }

bool CollisionWorld::canMoveInSpace(const Object *object, const Sphere &sphere, const Vector &goalPos)
{
    const Vector delta(f(d(goalPos.x) - sphere.getCenter().x), f(d(goalPos.y) - sphere.getCenter().y), f(d(goalPos.z) - sphere.getCenter().z));
    float collisionTime = 0.0f;
    if (s_database->queryMaterial(CellProperty::getWorldCellProperty(), sphere, delta, MT_Solid, false, false, object, collisionTime))
    {
        if (-(0.05 / std::sqrt(sumOfSquares(delta.x, delta.y, delta.z))) < static_cast<double>(collisionTime))
            return false;
    }
    return true;
}

// walk the floor of the locator along `delta`; reports where and on whose floor the walk ended when it hit something
bool CollisionWorld::testFloorCollision(const FloorLocator &startLoc, const Vector &delta, Vector &outPosition_w, const Object *&outFloorOwner)
{
    const Floor *floor = startLoc.getFloor();
    if (!floor)
    {
        Warning("testFloorCollision(): attempted to test floor with a starting floor locator that had a NULL floor, unexpected.  Check calling code's assumptions.");
        return true;
    }
    FloorLocator result;
    const PathWalkResult walk = floor->canMove(startLoc, delta, -1, -1, result);
    if (walk != PWR_DoesntEnter && walk != PWR_WalkOk && walk != PWR_ExitedMesh)
    {
        outPosition_w = result.getPosition_w();
        if (!result.getFloor())
        {
            const Object *owner = floor->getOwner();
            const std::string id = owner ? owner->getNetworkId().getValueString() : std::string();
            Warning("testFloorCollision(): floor collision occurred while checking for floor collisions for floor of object id [%s] but collision floor location has no associated floor.  Calling this a non-collision.  PathWalkResult was [%d].",
                    owner ? id.c_str() : "<NULL floor owner>", static_cast<int>(walk));
        }
        else
        {
            const Object *owner = result.getFloor()->getOwner();
            outFloorOwner = owner;
            if (owner)
                return true;
            Warning("testFloorCollision(): floor collision occurred, destination collision floor location had a floor but floor reported a NULL owner.  Calling this a non-collision.");
        }
    }
    return false;
}
