// see WalkReplay.h
#include "WalkReplay.h"
#include "AsynchronousLoader.h"

#include "BaseExtent.h"
#include "CellObject.h"
#include "CellProperty.h"
#include "Clock.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "CollisionDetect.h"
#include "CollisionResolve.h"
#include "CollisionProperty.h"
#include "CreatureObject.h"
#include "CollisionWorld.h"
#include "Floor.h"
#include "Footprint.h"
#include "FreeCamera.h"
#include "FreeChaseCamera.h"
#include "Game.h"
#include "GroundScene.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "IoWinManager.h"
#include "Light.h"
#include "PortalProperty.h"
#include "PortalPropertyTemplate.h"
#include "MessageQueue.h"
#include "Log.h"
#include "MathCommon.h"
#include "Object.h"
#include "PlayerCreatureController.h"
#include "Random.h"
#include "ShapeTests.h"
#include "clientGraphics/Camera.h"
#include "SimpleExtent.h"
#include "SpatialDatabase.h"
#include "Sphere.h"
#include "TerrainObject.h"
#include "World.h"

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <typeinfo>

void WalkReport::clear()
{
    ran = false;
    failure.clear();
    forwardCommand.clear();
    forwardKey = 0;
    keyboard = 0;
    groundFrames = 0;
    groundSeconds = groundDistance = groundSpeed = groundMaxHeightError = 0.0f;
    groundSamples = groundSamplesOnTerrain = groundSamplesOnFloor = 0;
    groundMaxFloorRise = groundMaxFloorMismatch = 0.0f;
    groundStartX = groundStartZ = groundEndX = groundEndZ = groundHeading = 0.0f;
    chaseCameraDistance = 0.0f;
    mouseDx = mouseDy = mouseExpectedYaw = mouseExpectedPitch = mouseYawChange = mousePitchChange = 0.0f;
    fixedFrameTime = 0.0f;
    obstacleFound = false;
    obstacleTemplate.clear();
    obstacleParts = 0;
    candidatesWithFloor = 0;
    obstacleX = obstacleZ = obstacleRadius = obstacleStartDistance = 0.0f;
    blockedTravel = blockedClosest = freeTravel = freeClosest = 0.0f;
    blockedMinClearance = freeMinClearance = 0.0f;
    blockedFramesTouching = 0;
    obstaclesTried = 0;
    cellLightObjects = cellLightAmbient = cellLightParallel = cellLightPoint = cellsWithLights = cellsTotal = cellLightsExpected = 0;
    interiorShot.clear();
    interiorShotTaken = false;
    interiorWalkFrames = interiorFramesInCell = interiorFramesAttached = 0;
    interiorMaxFloorMismatch = interiorTravel = 0.0f;
    interiorLeftToWorld = false;
    interiorCellName.clear();
    followShot.clear();
    followShotTaken = false;
    followCoverage = interiorCoverage = 0.0;
    followColors = interiorColors = 0;
}

namespace
{
    // the frame cap of the timed phases (ground walk 4 s, obstacle passes 8 s, interior walk 5 s): a safety net only, the game time ends a phase.  The client sets no
    // frame rate limit (as the original), so the frame rate is whatever the display / driver allow (about 240 fps on the reference machine).
    const int kMaxPhaseFrames = 6000;

    // the walk runs on a FIXED frame time, so every run of a capture takes the same steps.  A frame that lasts whatever the machine gives it (4 ms
    // alone, 30+ ms under load) changes the player's steps over the steps of a building (the floor samples), the chase camera's settling
    // before the interior shot and the place the obstacle search starts from.  The clock's own clamp
    // does it (Clock::update: frameTime = min(dt, maxFrameTime)): the walk sets the minimum frame rate to kWalkFrameRate (maxFrameTime 1/60 s
    // Clock::setMinFrameRate) and makes every frame last at least kMinFrameMs of the clock's time (sleeping in beforeFrame), so every dt is above the
    // maximum and the frame time is exactly 1/60 s.  The terrain chunks are built in the frame (Options::useWorkerThread is off) and the asynchronous loader is
    // drained before every frame (waitForFixedFrame), so nothing else of the walk depends on the wall clock.  WorldReplay runs the frames before the walk on the same fixed frame time (a
    // --walk run only): with the walk alone on it, the walk's first steps still differed from run to run (the creatures' animation phase at the walk's start
    // came from the wall-clock frames of the replay's shots), and so did a frame without a step 191 frames later.
    const float kWalkFrameRate = 60.0f;
    const int64_t kMinFrameMs = 19;
    const int kSettleFrames = 120;

    // the obstacle and every object attached to it (recursively) that has a collision property: the pieces the blocked pass may run into.  The control pass
    // has to switch all of them off; a child (the banner of a pole, the screen of a terminal) keeps blocking otherwise.
    void collectCollisionFamily(Object *object, std::vector<Object *> &family)
    {
        if (!object)
            return;
        if (object->getCollisionProperty())
            family.push_back(object);
        for (int i = 0; i < object->getNumberOfChildObjects(); ++i)
            collectCollisionFamily(object->getChildObject(i), family);
    }

    // a run-independent order of objects (the spatial queries answer in an order that changes from run to run): by position x, z, y, then by template name
    bool positionOrder(const Object *a, const Object *b)
    {
        if (!a || !b)
            return a == nullptr && b != nullptr;
        const Vector pa = a->getPosition_w(), pb = b->getPosition_w();
        if (pa.x != pb.x)
            return pa.x < pb.x;
        if (pa.z != pb.z)
            return pa.z < pb.z;
        if (pa.y != pb.y)
            return pa.y < pb.y;
        return std::strcmp(a->getObjectTemplateName() ? a->getObjectTemplateName() : "", b->getObjectTemplateName() ? b->getObjectTemplateName() : "") < 0;
    }

    bool familyHasFloor(const std::vector<Object *> &family)
    {
        for (size_t i = 0; i < family.size(); ++i)
            if (family[i]->getCollisionProperty()->getFloor())
                return true;
        return false;
    }

    float distanceXz(const Vector &a, float x, float z) { return std::sqrt((a.x - x) * (a.x - x) + (a.z - z) * (a.z - z)); }

    bool terrainHeightAt(const Vector &position, float &height)
    {
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        return terrain && terrain->getHeight(position, height);
    }

    // a heading facing (dx, dz) with up = +y
    Transform facing(const Vector &position, float dx, float dz)
    {
        Transform t;
        t.setLocalFrameKJ_p(Vector(dx, 0.0f, dz), Vector::unitY);
        t.setPosition_p(position);
        return t;
    }

    // the key the ground input map binds the move forward message to
    bool findForwardKey(InputMap &map, std::string &command, int &key)
    {
        InputMap::CommandBindInfoSet *sets = nullptr;
        const unsigned count = map.getCommandBindings(sets, nullptr);
        bool found = false;
        for (unsigned i = 0; i < count && !found; ++i)
        {
            const InputMap::Command *const cmd = sets[i].cmd;
            if (!cmd)
                continue;
            if (cmd->pressEvent.message == PlayerCreatureController::MSG_moveForward || cmd->repeatEvent.message == PlayerCreatureController::MSG_moveForward ||
                cmd->releaseEvent.message == PlayerCreatureController::MSG_moveForward)
                Log::write("WalkReplay: command %s (press %d, repeat %d, release %d) has %u bindings", cmd->name.c_str(), cmd->pressEvent.message, cmd->repeatEvent.message,
                           cmd->releaseEvent.message, sets[i].numBinds);
            if (cmd->pressEvent.message != PlayerCreatureController::MSG_moveForward && cmd->repeatEvent.message != PlayerCreatureController::MSG_moveForward)
                continue;
            for (unsigned b = 0; b < sets[i].numBinds; ++b)
            {
                const InputMap::BindInfo &bind = sets[i].binds[b];
                if (bind.type == InputMap::IT_Key && bind.shiftState == 0)
                {
                    command = cmd->name;
                    key = bind.value;
                    found = true;
                    break;
                }
            }
        }
        delete[] sets;
        return found;
    }
}

struct WalkReplay::Impl
{
    enum State
    {
        S_init, S_settle, S_groundHold, S_groundStop, S_mouseLook, S_followShot, S_followShotWait,
        S_obstacleSearch, S_blockedSetup, S_blockedHold, S_blockedStop, S_freeSetup, S_freeHold, S_freeStop,
        S_interiorSearch, S_interiorSetup, S_interiorSettle, S_interiorShot, S_interiorShotWait, S_interiorWalk, S_interiorWalkStop, S_done
    };

    struct Candidate
    {
        Object *object;
        float distance;
    };

    Impl(GroundScene &s, WalkReport &r) : scene(s), report(r), state(S_init), counter(0), keyDown(false), shotRequest(0), startElapsed(0.0f), lastElapsed(0.0f), obstacle(nullptr),
                                          candidateIndex(0), passStartDistance(0.0f), passClosest(0.0f), passInside(0), passDetected(0), passClearance(0.0f), cameraBackup(-1), startYaw(0.0f), startPitch(0.0f),
                                          maxFrameTimeWas(FLT_MAX), stallsLogged(0), nearLogged(false) {}

    GroundScene &scene;
    WalkReport &report;
    State state;
    int counter;
    bool keyDown;
    int shotRequest;
    float startElapsed, lastElapsed;
    std::vector<Candidate> candidates;
    Object *obstacle;
    size_t candidateIndex;
    float obstacleCenterX, obstacleCenterZ;
    Vector passStart;
    float passStartDistance, passClosest;
    int passInside, passDetected;
    float passClearance;
    Vector approachPosition;
    float approachDx, approachDz;
    CellObject *interiorCell;
    float interiorCellDistance = 0.0f;
    int cameraBackup;
    float startYaw, startPitch;
    float maxFrameTimeWas;                  // Clock's maximum frame time before the walk (restored by the destructor)
    std::vector<Object *> obstacleFamily;   // the obstacle and its attached objects with a collision property (collectCollisionFamily)
    Vector lastPassPosition;
    int stallsLogged;
    bool nearLogged;

    Object *player() const { return scene.getPlayer(); }

    void setFamilyCollidable(bool collidable)
    {
        for (size_t i = 0; i < obstacleFamily.size(); ++i)
            obstacleFamily[i]->getCollisionProperty()->setCollidable(collidable);
    }

    void keyPress(bool down)
    {
        if (down == keyDown)
            return;
        keyDown = down;
        if (down)
            IoWinManager::queueKeyDown(report.keyboard, report.forwardKey);
        else
            IoWinManager::queueKeyUp(report.keyboard, report.forwardKey);
    }

    void fail(const char *text)
    {
        if (report.failure.empty())
            report.failure = text;
        Log::write("WalkReplay: %s", text);
        keyPress(false);
        state = S_done;
    }

    void teleport(const Vector &position, float dx, float dz)
    {
        Object *const p = player();
        float height = position.y;
        terrainHeightAt(position, height);
        p->setTransform_o2p(facing(Vector(position.x, height, position.z), dx, dz));
        CollisionWorld::objectWarped(p);
    }

    // the nearest objects that could stop a walker
    void gatherCandidates()
    {
        candidates.clear();
        Object *const p = player();
        const Vector origin = p->getPosition_w();
        ObjectVec found;
        CollisionWorld::query(Sphere(origin, 90.0f), &found);
        for (size_t i = 0; i < found.size(); ++i)
        {
            Object *const object = found[i];
            if (!object || object == p || object->getParentCell() != CellProperty::getWorldCellProperty())
                continue;
            CollisionProperty *const collision = object->getCollisionProperty();
            if (!collision || collision->isMobile() || collision->isFlora() || !collision->isCollidable() || !collision->isInCollisionWorld())
                continue;
            const BaseExtent *const extent = collision->getExtent_p();
            if (!extent)
                continue;
            const AxialBox box = extent->getBoundingBox();
            const float width = box.getMax().x - box.getMin().x;
            const float depth = box.getMax().z - box.getMin().z;
            const float height = box.getMax().y - box.getMin().y;
            if (height < 2.0f || width < 1.0f || depth < 1.0f || width > 60.0f || depth > 60.0f)
                continue;
            // the control pass switches the collision of the obstacle and its attached objects off, but a floor stays in the floor tree and its edges keep
            // stopping the walker: the floor of the obstacle itself, and the floor of ANOTHER object it stands on.  The cause of the reverted oriented bounds
            // (1a7b17d1): with the faithful bounds the nearest candidate in the Theed capture became a mission terminal standing on the exterior floor of the Theed
            // hangar (shared_hangar_naboo_theed.iff, y 6.42 over the terrain's 6.00; the control pass logged the player on that floor); the floor's edges around
            // the terminal held the control walk back at 0.835 m from the centre, about as far as the terminal's extent itself did
            // in the blocked pass (0.883 m) -- not the extent, the spatial database or a child (the terminal has no attached object with collision).  A
            // candidate with a floor within 2 m of its extent has no valid control and is skipped.
            Candidate c = { object, distanceXz(origin, extent->getBoundingSphere().getCenter().x, extent->getBoundingSphere().getCenter().z) };
            candidates.push_back(c);
        }
        // the nearest first; equal distances in the order of the positions (not of the query, which follows the spatial tree and changes from run to run)
        std::sort(candidates.begin(), candidates.end(), [](const Candidate &a, const Candidate &b)
        {
            if (a.distance != b.distance)
                return a.distance < b.distance;
            return positionOrder(a.object, b.object);
        });
        std::vector<Candidate> kept;
        for (size_t i = 0; i < candidates.size(); ++i)
        {
            Object *const object = candidates[i].object;
            const BaseExtent *const extent = object->getCollisionProperty()->getExtent_p();
            std::vector<Object *> family;
            collectCollisionFamily(object, family);
            FloorVec floors;
            if (SpatialDatabase *const database = CollisionWorld::getDatabase())
                database->queryFloors(Sphere(extent->getBoundingSphere().getCenter(), extent->getBoundingSphere().getRadius() + 2.0f), &floors);
            if (!familyHasFloor(family) && floors.empty())
            {
                kept.push_back(candidates[i]);
                continue;
            }
            ++report.candidatesWithFloor;
            describe("candidate on or near a floor (no control possible, skipped)", object);
            std::vector<const Object *> owners;
            for (size_t f = 0; f < floors.size(); ++f)
                owners.push_back(floors[f] ? floors[f]->getOwner() : nullptr);
            std::sort(owners.begin(), owners.end(), positionOrder);
            for (size_t f = 0; f < owners.size(); ++f)
                Log::write("WalkReplay:   the floor of '%s' at (%.2f %.2f %.2f)", owners[f] && owners[f]->getObjectTemplateName() ? owners[f]->getObjectTemplateName() : "?",
                           owners[f] ? owners[f]->getPosition_w().x : 0.0f, owners[f] ? owners[f]->getPosition_w().y : 0.0f, owners[f] ? owners[f]->getPosition_w().z : 0.0f);
        }
        candidates.swap(kept);
        Log::write("WalkReplay: %d objects in the query sphere, %d obstacle candidates", static_cast<int>(found.size()), static_cast<int>(candidates.size()));
        for (size_t i = 0; i < candidates.size() && i < 8; ++i)
            describe("candidate", candidates[i].object);
    }

    // puts the player 10 m (plus the radius) before the candidate, facing its centre; false when something else is in the way
    bool prepareApproach(Object *candidate)
    {
        const BaseExtent *const extent = candidate->getCollisionProperty()->getExtent_p();
        const Vector center = extent->getBoundingSphere().getCenter();
        const Vector origin = player()->getPosition_w();
        float dx = center.x - origin.x;
        float dz = center.z - origin.z;
        float length = std::sqrt(dx * dx + dz * dz);
        if (length < 1.0f)
        {
            dx = 0.0f;
            dz = 1.0f;
            length = 1.0f;
        }
        dx /= length;
        dz /= length;
        const float radius = extent->getBoundingSphere().getRadius();
        const Vector start(center.x - dx * (radius + 10.0f), 0.0f, center.z - dz * (radius + 10.0f));
        float height = 0.0f;
        if (!terrainHeightAt(start, height))
            return false;
        // the segment from the start to the centre must meet the candidate first (nothing else of the world in between)
        const Vector from(start.x, height + 1.0f, start.z), to(center.x, height + 1.0f, center.z);
        struct Parameters { int quality; int type; } parameters = { 0, 0 };
        CollisionInfo hit;
        if (!ClientWorld::collide(CellProperty::getWorldCellProperty(), from, to, &parameters, hit, ClientWorld::CF_tangible | ClientWorld::CF_tangibleNotTargetable | ClientWorld::CF_childObjects, player()))
            return false;
        const Object *root = hit.m_object;
        while (root && root != candidate && root->getAttachedTo())
            root = root->getAttachedTo();
        if (root != candidate)
            return false;
        approachPosition = Vector(start.x, height, start.z);
        approachDx = dx;
        approachDz = dz;
        obstacleCenterX = center.x;
        obstacleCenterZ = center.z;
        report.obstacleX = center.x;
        report.obstacleZ = center.z;
        report.obstacleRadius = radius;
        return true;
    }

    void describe(const char *what, Object *object)
    {
        CollisionProperty *const c = object ? object->getCollisionProperty() : nullptr;
        if (!c)
        {
            Log::write("WalkReplay: %s has no collision property", what);
            return;
        }
        const BaseExtent *const extent = c->getExtent_p();
        AxialBox box;
        if (extent)
            box = extent->getBoundingBox();
        Log::write("WalkReplay: %s '%s': mobile %d player %d serverSide %d playerControlled %d flora %d collidable %d inWorld %d idle %d storage %d footprint %d floor %d extent %s box (%.1f %.1f %.1f) - (%.1f %.1f %.1f) position (%.2f %.2f %.2f)",
                   what, object->getObjectTemplateName() ? object->getObjectTemplateName() : "?", c->isMobile() ? 1 : 0, c->isPlayer() ? 1 : 0, c->isServerSide() ? 1 : 0,
                   c->isPlayerControlled() ? 1 : 0, c->isFlora() ? 1 : 0, c->isCollidable() ? 1 : 0,
                   c->isInCollisionWorld() ? 1 : 0, c->isIdle() ? 1 : 0, c->getSpatialDatabaseStorageType(), c->getFootprint() ? 1 : 0, c->getFloor() ? 1 : 0,
                   extent ? typeid(*extent).name() : "none", box.getMin().x, box.getMin().y, box.getMin().z, box.getMax().x, box.getMax().y, box.getMax().z,
                   object->getPosition_w().x, object->getPosition_w().y, object->getPosition_w().z);
    }

    // true once the chase camera looks along the approach direction; otherwise the yaw message that turns it is queued
    bool aimCamera()
    {
        FreeChaseCamera *const chase = scene.getChaseCamera();
        InputMap *const map = scene.getGroundInputMap();
        if (!chase || !map || !map->getMessageQueue())
            return true;
        float error = std::atan2(approachDx, approachDz) - chase->getYaw();
        while (error > SharedMath::PI)
            error -= 2.0f * SharedMath::PI;
        while (error < -SharedMath::PI)
            error += 2.0f * SharedMath::PI;
        if (std::fabs(error) <= 0.02f)
            return true;
        map->getMessageQueue()->appendMessage(0x5a, error, 0u);   // FreeChaseCamera::MSG_yaw: what the mouse look queues
        return false;
    }

    void beginPass()
    {
        teleport(approachPosition, approachDx, approachDz);
        describe("player", player());
        describe("obstacle", obstacle);
        Log::write("WalkReplay: pass starts at (%.2f, %.2f) facing (%.3f, %.3f), obstacle centre (%.2f, %.2f)", approachPosition.x, approachPosition.z, approachDx, approachDz,
                   obstacleCenterX, obstacleCenterZ);
        counter = 0;
        passInside = 0;
        passDetected = 0;
        passClearance = 1.0e9f;
        passClosest = 1.0e9f;
        passStartDistance = 0.0f;
        lastPassPosition = player()->getPosition_w();
        stallsLogged = 0;
        nearLogged = false;
    }

    void samplePass()
    {
        const Vector p = player()->getPosition_w();
        const float d = distanceXz(p, obstacleCenterX, obstacleCenterZ);
        passClosest = (std::min)(passClosest, d);
        CollisionProperty *const playerCollision = player()->getCollisionProperty();
        if (playerCollision->getExtentsDirty())
            playerCollision->updateExtents();
        const BaseExtent *const playerExtent = playerCollision->getExtent_p();
        if (playerExtent && playerExtent->getType() == ET_Simple)
        {
            // the player's sphere against the shapes of the obstacle and of its attached objects (the simple extents the resolution itself uses): how far apart
            // the surfaces are.  The distance is the one to the shape's closest point (ShapeTests::closestPoint: every shape kind, the oriented ones included)
            const MultiShape &sphereShape = static_cast<const SimpleExtent *>(playerExtent)->getShape();
            const Sphere sphere = sphereShape.getSphere();
            for (size_t f = 0; f < obstacleFamily.size(); ++f)
            {
                const BaseExtent *const obstacleExtent = obstacleFamily[f]->getCollisionProperty()->getExtent_p();
                if (!obstacleExtent)
                    continue;
                CollisionResolve::ObstacleList shapes;
                CollisionResolve::explodeExtent(CellProperty::getWorldCellProperty(), obstacleExtent, shapes);
                for (size_t i = 0; i < shapes.size(); ++i)
                {
                    const Vector closest = ShapeTests::closestPoint(sphere.getCenter(), shapes[i].m_extent->getShape());
                    const float clearance = (closest - sphere.getCenter()).magnitude() - sphere.getRadius();
                    passClearance = (std::min)(passClearance, clearance);
                }
            }
        }
        bool touching = false;
        for (size_t f = 0; f < obstacleFamily.size() && !touching; ++f)
            touching = CollisionDetect::testCapsuleObject(playerCollision->getQueryCapsule_w(), obstacleFamily[f]).collided;
        if (touching)
            ++passDetected;

        // diagnostics: the first frame of the CONTROL pass close to the obstacle's centre logs the floors around the obstacle the footprint is attached to (none
        // for a valid candidate, see gatherCandidates)
        if (state == S_freeHold && !nearLogged && d < report.obstacleRadius + 1.0f)
        {
            nearLogged = true;
            const Footprint *const footprint = playerCollision->getFootprint();
            FloorVec floors;
            if (SpatialDatabase *const database = CollisionWorld::getDatabase())
                database->queryFloors(Sphere(Vector(obstacleCenterX, p.y, obstacleCenterZ), report.obstacleRadius + 2.0f), &floors);
            int attached = 0;
            for (size_t f = 0; f < floors.size(); ++f)
                if (floors[f] && footprint && footprint->isAttachedTo(floors[f]))
                {
                    ++attached;
                    const Object *const owner = floors[f]->getOwner();
                    Log::write("WalkReplay: control pass at %.3f m from the obstacle centre on the floor of '%s'", d,
                               owner && owner->getObjectTemplateName() ? owner->getObjectTemplateName() : "?");
                }
            Log::write("WalkReplay: control pass at %.3f m from the obstacle centre: %d floors around the obstacle, %d of them under the player", d,
                       static_cast<int>(floors.size()), attached);
        }

        // diagnostics: a frame of the CONTROL pass in which the key is down and the player does not move is logged (at most three times) with what is around him
        const float moved = distanceXz(p, lastPassPosition.x, lastPassPosition.z);
        lastPassPosition = p;
        if (state == S_freeHold && counter > 10 && moved < 0.001f && stallsLogged < 3)
        {
            ++stallsLogged;
            const Footprint *const footprint = playerCollision->getFootprint();
            float floorHeight = 0.0f;
            const bool onFloor = footprint && footprint->getFloorHeight(floorHeight);
            Log::write("WalkReplay: control pass stalled at (%.3f, %.3f, %.3f), %.3f m from the obstacle centre, footprint attached %d on a floor %d (%.3f)", p.x, p.y, p.z, d,
                       footprint && footprint->isAttached() ? 1 : 0, onFloor ? 1 : 0, floorHeight);
            ObjectVec around;
            CollisionWorld::query(Sphere(p, 4.0f), &around);
            std::sort(around.begin(), around.end(), positionOrder);   // the query's order changes from run to run
            for (size_t i = 0; i < around.size(); ++i)
                if (around[i] != player())
                    describe("  near the stall", around[i]);
        }
    }

    void lightCensus()
    {
        report.cellLightObjects = report.cellLightAmbient = report.cellLightParallel = report.cellLightPoint = report.cellsWithLights = report.cellsTotal = report.cellLightsExpected = 0;
        for (int list = WOL_MarkerObjectsStart; list < WOL_MarkerObjectsEnd; ++list)
        {
            const int n = World::getNumberOfObjects(list);
            for (int i = 0; i < n; ++i)
            {
                Object *const object = World::getObject(list, i);
                CellObject *const cell = object ? dynamic_cast<CellObject *>(object) : nullptr;
                if (!cell)
                    continue;
                ++report.cellsTotal;
                int lights = 0;
                for (int c = 0; c < cell->getNumberOfChildObjects(); ++c)
                {
                    const Light *const light = dynamic_cast<const Light *>(cell->getChildObject(c));
                    if (!light)
                        continue;
                    ++lights;
                    if (light->getType() == Light::T_ambient)
                        ++report.cellLightAmbient;
                    else if (light->getType() == Light::T_parallel)
                        ++report.cellLightParallel;
                    else if (light->getType() == Light::T_point)
                        ++report.cellLightPoint;
                }
                report.cellLightObjects += lights;
                // the lights the layout template of the cell asks for: one for a known type (0 ambient, 1 parallel, 2 point), a second one for a light with a specular colour
                if (const PortalProperty *const portal = cell->getCellProperty() ? cell->getCellProperty()->getPortalProperty() : nullptr)
                {
                    const PortalPropertyTemplateCell::LightList *const templateLights = portal->getPortalPropertyTemplate().getCell(cell->getCellNumber()).getLightList();
                    if (templateLights)
                        for (PortalPropertyTemplateCell::LightList::const_iterator it = templateLights->begin(); it != templateLights->end(); ++it)
                        {
                            if (it->type != PortalPropertyTemplateCellLight::T_ambient && it->type != PortalPropertyTemplateCellLight::T_parallel && it->type != PortalPropertyTemplateCellLight::T_point)
                                continue;
                            ++report.cellLightsExpected;
                            if (it->specularColor.r != 0.0f || it->specularColor.g != 0.0f || it->specularColor.b != 0.0f)
                                ++report.cellLightsExpected;
                        }
                }
                if (lights > 0)
                {
                    ++report.cellsWithLights;
                    // the lit cell with a floor of the building NEAREST to the player (then the lowest cell number), not the first of the world's object
                    // lists, whose order changes from run to run ('foyer' in one run, 'r1' in the next)
                    if (cell->getFloorTriangles() && !cell->getFloorTriangles()->getVertices().empty() && cell->getCellNumber() > 0)
                    {
                        const Vector building = cell->getRootParent() ? cell->getRootParent()->getPosition_w() : cell->getPosition_w();
                        const Vector from = player()->getPosition_w();
                        const float distance = distanceXz(from, building.x, building.z);
                        if (!interiorCell || distance < interiorCellDistance || (distance == interiorCellDistance && cell->getCellNumber() < interiorCell->getCellNumber()))
                        {
                            interiorCell = cell;
                            interiorCellDistance = distance;
                        }
                    }
                }
            }
        }
    }
};

float WalkReplay::beginFixedFrameTime()
{
    const float former = Clock::getMaxFrameTime();
    Clock::setMinFrameRate(kWalkFrameRate);
    return former;
}

void WalkReplay::endFixedFrameTime(float formerMaxFrameTime)
{
    Clock::setMinFrameRate(formerMaxFrameTime >= FLT_MAX ? 0.0f : 1.0f / formerMaxFrameTime);
}

bool WalkReplay::fixedStepRequested()
{
    const char *const value = std::getenv("SWG_REPLAY_FIXED_STEP");
    return value && value[0] == '1';
}

void WalkReplay::waitForFixedFrame()
{
    // the asynchronous loader (installed by Game::install) reads on its own thread; for the walk to stay independent of that thread's
    // timing, every request made so far is completed (its callback run) before the next frame, so an appearance is always ready the frame after it asked
    for (int i = 0; i < 10000 && !AsynchronousLoader::isIdle(); ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        AsynchronousLoader::processCallbacks();
    }
    const int64_t last = Clock::lastFrameTimeMs();
    for (int i = 0; i < 1000 && Clock::timeMs() - last < kMinFrameMs; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    // SWG_REPLAY_FIXED_STEP=1 only: the shared random generator is seeded from the frame's number, so a difference in the draws of one frame does not carry
    // into the next (every draw of two interior walks was traced: all on the main thread, none from the loader or worker threads); the loader is idle here
    if (fixedStepRequested() && Random::isInstalled())
    {
        static uint32_t s_fixedFrames = 0;
        static const bool s_logSeeds = std::getenv("SWG_REPLAY_FIXED_STEP_LOG") != nullptr;    // diagnostics: the generator's state at the end of every frame
        if (s_logSeeds)
            Log::write("FixedStep: frame %u ended with random state %d", s_fixedFrames, static_cast<int>(Random::getSeed()));
        Random::setSeed(20261115u + ++s_fixedFrames);
    }
}

WalkReplay::WalkReplay(GroundScene &scene, WalkReport &report) : m_impl(new Impl(scene, report))
{
    report.clear();
    report.ran = true;
    m_impl->interiorCell = nullptr;
    // the fixed frame time of the walk (see kWalkFrameRate; WorldReplay already set it for the whole run)
    m_impl->maxFrameTimeWas = beginFixedFrameTime();
    report.fixedFrameTime = Clock::getMaxFrameTime();
}

WalkReplay::~WalkReplay()
{
    endFixedFrameTime(m_impl->maxFrameTimeWas);
    delete m_impl;
}

bool WalkReplay::isDone() const { return m_impl->state == Impl::S_done; }

int WalkReplay::takeShotRequest()
{
    const int request = m_impl->shotRequest;
    m_impl->shotRequest = 0;
    return request;
}

void WalkReplay::shotWritten(int which, bool written)
{
    Impl &s = *m_impl;
    if (which == 4)
    {
        s.report.followShotTaken = written;
        s.state = Impl::S_obstacleSearch;
    }
    else if (which == 5)
    {
        s.report.interiorShotTaken = written;
        s.counter = 0;
        s.startElapsed = Game::getElapsedTime();
        s.passStart = s.player() ? s.player()->getPosition_w() : Vector(0.0f, 0.0f, 0.0f);
        s.state = Impl::S_interiorWalk;
    }
}

void WalkReplay::beforeFrame()
{
    waitForFixedFrame();
    Impl &s = *m_impl;
    Object *const player = s.player();
    switch (s.state)
    {
    case Impl::S_init:
    {
        InputMap *const map = s.scene.getGroundInputMap();
        if (!map || !player)
        {
            s.fail("the scene has no ground input map or no player");
            return;
        }
        s.report.keyboard = map->getKeyboardNumber();
        if (!findForwardKey(*map, s.report.forwardCommand, s.report.forwardKey))
        {
            s.fail("no key of the ground input map is bound to the move forward message 0x7c");
            return;
        }
        s.scene.setCurrentCamera(GroundScene::CI_freeChase);
        s.counter = 0;
        s.state = Impl::S_settle;
        break;
    }
    case Impl::S_settle:
        // 2 s of the fixed frame time, a precaution for the creatures standing by the path (the Theed capture has a
        // commoner 0.8 m beside it): one still gliding to its last server position when the stream ended has arrived before the walk
        if (++s.counter >= kSettleFrames)
        {
            const Vector p = player->getPosition_w();
            s.report.groundStartX = p.x;
            s.report.groundStartZ = p.z;
            const Vector k = player->getTransform_o2w().getLocalFrameK_p();
            s.report.groundHeading = std::atan2(k.x, k.z);
            // the state the walk starts from (two runs of a capture must log the same lines): the player, the chase camera, the mobiles around
            {
                const FreeChaseCamera *const chase = s.scene.getChaseCamera();
                Log::write("WalkReplay: the walk starts at (%.6f %.6f %.6f) heading %.6f, chase camera yaw %.6f, elapsed %.6f", p.x, p.y, p.z, s.report.groundHeading,
                           chase ? chase->getYaw() : 0.0f, Game::getElapsedTime());
                ObjectVec around;
                CollisionWorld::query(Sphere(p, 30.0f), &around);
                std::sort(around.begin(), around.end(), positionOrder);   // the query's order changes from run to run
                for (size_t i = 0; i < around.size(); ++i)
                    if (around[i] != player && around[i]->getCollisionProperty() && around[i]->getCollisionProperty()->isMobile())
                        s.describe("mobile near the walk", around[i]);
            }
            s.startElapsed = s.lastElapsed = Game::getElapsedTime();
            s.counter = 0;
            s.keyPress(true);
            s.state = Impl::S_groundHold;
        }
        break;
    case Impl::S_groundHold:
        break;
    case Impl::S_groundStop:
        s.keyPress(false);
        break;
    case Impl::S_mouseLook:
        if (s.counter == 0)
        {
            const Camera *const camera = static_cast<const Camera *>(s.scene.getCurrentCamera());
            float left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
            camera->getViewport(left, top, right, bottom);
            s.report.mouseDx = 100.0f;
            s.report.mouseDy = 50.0f;
            s.report.mouseExpectedYaw = static_cast<float>(static_cast<double>(GroundScene::getMouseSensitivity()) * 3.1415927 * s.report.mouseDx / (right - left));
            s.report.mouseExpectedPitch = static_cast<float>(static_cast<double>(GroundScene::getMouseSensitivity()) * 3.1415927 * s.report.mouseDy * 0.4 / (bottom - top));
            s.startYaw = s.scene.getChaseCamera()->getYaw();
            s.startPitch = FreeChaseCamera::getPitch();
            IoWinManager::queueMouseTranslateX(0, s.report.mouseDx);
            IoWinManager::queueMouseTranslateY(0, s.report.mouseDy);
        }
        break;
    case Impl::S_followShot:
        s.shotRequest = 4;
        s.state = Impl::S_followShotWait;
        break;
    case Impl::S_blockedHold:
    case Impl::S_freeHold:
        s.keyPress(s.counter >= 0);   // the key goes down once the camera looks at the obstacle and the pass has started
        break;
    case Impl::S_blockedStop:
    case Impl::S_freeStop:
        s.keyPress(false);
        break;
    case Impl::S_interiorShot:
        s.shotRequest = 5;
        s.state = Impl::S_interiorShotWait;
        break;
    case Impl::S_interiorWalk:
        s.keyPress(true);
        break;
    case Impl::S_interiorWalkStop:
        s.keyPress(false);
        break;
    default:
        break;
    }
}

void WalkReplay::afterFrame()
{
    Impl &s = *m_impl;
    Object *const player = s.player();
    switch (s.state)
    {
    case Impl::S_groundHold:
    {
        const Vector p = player->getPosition_w();
        float terrainHeight = 0.0f;
        ++s.report.groundSamples;
        // the height the footprint stands at: the terrain height, or the wading height where the water is deeper than the creature's swim height (TerrainObject::getLogicalHeight
        // where the footprint stands on a floor (steps, a ramp of a building) the floor decides
        ClientObject *const clientObject = player->asClientObject();
        CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        float logicalHeight = 0.0f;
        if (player->getParentCell() == CellProperty::getWorldCellProperty() && terrain && creature && terrain->getLogicalHeight(p, creature->getSwimHeight(), logicalHeight, terrainHeight))
        {
            const Footprint *const footprint = player->getCollisionProperty() ? player->getCollisionProperty()->getFootprint() : nullptr;
            float floorHeight = 0.0f;
            if (footprint && footprint->getFloorHeight(floorHeight))
            {
                // the footprint stands on the HIGHER of the floor and the logical terrain height (Footprint::updateHeights: ground height = floor
                // height above the terrain, the terrain's otherwise).  The edge of a ramp lies a few centimetres under the terrain (Theed: the hangar's floor starts
                // at 5.95 under the terrain's 6.00), and the player correctly stays on the terrain there; comparing with the floor alone made the first floor
                // sample's mismatch whatever depth the step of that frame landed on (0.037 .. 0.049 .. over 0.05: the "floor samples implausible" failures)
                ++s.report.groundSamplesOnFloor;
                s.report.groundMaxFloorRise = (std::max)(s.report.groundMaxFloorRise, p.y - logicalHeight);
                s.report.groundMaxFloorMismatch = (std::max)(s.report.groundMaxFloorMismatch, std::fabs(p.y - (std::max)(floorHeight, logicalHeight)));
            }
            else
            {
                ++s.report.groundSamplesOnTerrain;
                s.report.groundMaxHeightError = (std::max)(s.report.groundMaxHeightError, std::fabs(p.y - logicalHeight));
            }
            // every step of the walk (the trace two runs of a capture are compared with)
            Log::write("WalkReplay: ground %d (%.6f %.6f %.6f) floor %d %.6f terrain %.6f", s.counter, p.x, p.y, p.z, footprint && footprint->getFloorHeight(floorHeight) ? 1 : 0,
                       floorHeight, logicalHeight);
        }
        ++s.counter;
        s.lastElapsed = Game::getElapsedTime();
        // the game time decides (4 s); the frame count is only a safety net, because the frame rate is not capped
        // (the reconstructed client sets no frame rate limit)
        if (s.counter >= kMaxPhaseFrames || (s.counter >= 20 && s.lastElapsed - s.startElapsed >= 4.0f))
        {
            s.report.groundFrames = s.counter;
            s.report.groundSeconds = s.lastElapsed - s.startElapsed;
            s.report.groundEndX = p.x;
            s.report.groundEndZ = p.z;
            s.report.groundDistance = distanceXz(p, s.report.groundStartX, s.report.groundStartZ);
            s.report.groundSpeed = s.report.groundSeconds > 0.0f ? s.report.groundDistance / s.report.groundSeconds : 0.0f;
            if (FreeChaseCamera *const chase = s.scene.getChaseCamera())
                s.report.chaseCameraDistance = (chase->getPosition_w() - p).magnitude();
            s.counter = 0;
            s.state = Impl::S_groundStop;
        }
        break;
    }
    case Impl::S_groundStop:
        if (++s.counter >= 12)
        {
            s.counter = 0;
            s.state = Impl::S_mouseLook;
        }
        break;
    case Impl::S_mouseLook:
    {
        // one frame of mouse movement; the camera applies the yaw / pitch messages over the following frames
        ++s.counter;
        if (s.counter >= 12)
        {
            s.report.mouseYawChange = s.scene.getChaseCamera()->getYaw() - s.startYaw;
            s.report.mousePitchChange = FreeChaseCamera::getPitch() - s.startPitch;
            s.state = Impl::S_followShot;
        }
        break;
    }
    case Impl::S_obstacleSearch:
    {
        s.gatherCandidates();
        s.obstacle = nullptr;
        for (s.candidateIndex = 0; s.candidateIndex < s.candidates.size() && s.candidateIndex < 25; ++s.candidateIndex)
        {
            ++s.report.obstaclesTried;
            if (s.prepareApproach(s.candidates[s.candidateIndex].object))
            {
                s.obstacle = s.candidates[s.candidateIndex].object;
                break;
            }
        }
        if (!s.obstacle)
        {
            Log::write("WalkReplay: no obstacle with a clear approach among %d candidates", static_cast<int>(s.candidates.size()));
            s.state = Impl::S_interiorSearch;
            break;
        }
        s.report.obstacleFound = true;
        s.report.obstacleTemplate = s.obstacle->getObjectTemplateName() ? s.obstacle->getObjectTemplateName() : "";
        s.obstacleFamily.clear();
        collectCollisionFamily(s.obstacle, s.obstacleFamily);
        s.report.obstacleParts = static_cast<int>(s.obstacleFamily.size());
        for (size_t i = 1; i < s.obstacleFamily.size(); ++i)
            s.describe("obstacle part", s.obstacleFamily[i]);
        s.state = Impl::S_blockedSetup;
        break;
    }
    case Impl::S_blockedSetup:
        s.beginPass();
        s.state = Impl::S_blockedHold;
        s.counter = -60;   // aiming frames without the key
        s.keyPress(false);
        break;
    case Impl::S_freeSetup:
        s.setFamilyCollidable(false);   // the attached objects too (they would block the control pass)
        s.beginPass();
        s.state = Impl::S_freeHold;
        s.counter = -60;
        s.keyPress(false);
        break;
    case Impl::S_blockedHold:
    case Impl::S_freeHold:
    {
        if (s.counter < 0)
        {
            // the movement of the player is relative to the yaw of the chase camera (PlayerCreatureController::setCameraYaw): turn the camera to the obstacle with the
            // mouse look message 0x5a until it looks there, then the pass starts
            ++s.counter;
            if (s.aimCamera() && s.counter > -50)
                s.counter = 0;
            if (s.counter != 0)
                break;
            s.passStartDistance = distanceXz(player->getPosition_w(), s.obstacleCenterX, s.obstacleCenterZ);
            s.startElapsed = Game::getElapsedTime();
            if (s.state == Impl::S_blockedHold)
                s.report.obstacleStartDistance = s.passStartDistance;
            break;
        }
        ++s.counter;
        s.samplePass();
        if (s.counter % 10 == 0)
        {
            const Vector p = player->getPosition_w();
            Log::write("WalkReplay: %s pass %d (%.6f %.6f %.6f)", s.state == Impl::S_blockedHold ? "blocked" : "control", s.counter, p.x, p.y, p.z);
        }
        if (s.counter >= kMaxPhaseFrames || Game::getElapsedTime() - s.startElapsed >= 8.0f)
        {
            const float end = distanceXz(player->getPosition_w(), s.obstacleCenterX, s.obstacleCenterZ);
            if (s.state == Impl::S_blockedHold)
            {
                s.report.blockedTravel = s.passStartDistance - end;
                s.report.blockedClosest = s.passClosest;
                s.report.blockedMinClearance = s.passClearance;
                s.report.blockedFramesTouching = s.passDetected;
                Log::write("WalkReplay: blocked pass: closest %.3f m from the centre, smallest clearance %.3f m, %d frames touching", s.passClosest, s.passClearance, s.passDetected);
                s.state = Impl::S_blockedStop;
            }
            else
            {
                s.report.freeTravel = s.passStartDistance - end;
                s.report.freeClosest = s.passClosest;
                s.report.freeMinClearance = s.passClearance;
                Log::write("WalkReplay: free pass: closest %.3f m from the centre, smallest clearance %.3f m", s.passClosest, s.passClearance);
                s.state = Impl::S_freeStop;
            }
            s.counter = 0;
        }
        break;
    }
    case Impl::S_blockedStop:
        if (++s.counter >= 6)
            s.state = Impl::S_freeSetup;
        break;
    case Impl::S_freeStop:
        if (++s.counter >= 6)
        {
            s.setFamilyCollidable(true);
            s.state = Impl::S_interiorSearch;
        }
        break;
    case Impl::S_interiorSearch:
        s.lightCensus();
        Log::write("WalkReplay: %d cells, %d with lights (%d lights: %d ambient, %d parallel, %d point)", s.report.cellsTotal, s.report.cellsWithLights, s.report.cellLightObjects,
                   s.report.cellLightAmbient, s.report.cellLightParallel, s.report.cellLightPoint);
        if (s.interiorCell)
            Log::write("WalkReplay: interior cell %d '%s', its building %.2f m away", s.interiorCell->getCellNumber(),
                       s.interiorCell->getCellProperty() && s.interiorCell->getCellProperty()->getCellName() ? s.interiorCell->getCellProperty()->getCellName() : "?",
                       s.interiorCellDistance);
        s.state = s.interiorCell ? Impl::S_interiorSetup : Impl::S_done;
        break;
    case Impl::S_interiorSetup:
    {
        // the player stands in the lit cell (on the first triangle of its floor, in the cell's own space) and the chase camera follows him in: the view of a walker who
        // went through the door
        const IndexedTriangleList *const floorTriangles = s.interiorCell->getFloorTriangles();
        const std::vector<Vector> &vertices = floorTriangles->getVertices();
        const std::vector<int32_t> &indices = floorTriangles->getIndices();
        Vector local(0.0f, 0.0f, 0.0f);
        if (indices.size() >= 3)
        {
            const Vector &a = vertices[static_cast<size_t>(indices[0])];
            const Vector &b = vertices[static_cast<size_t>(indices[1])];
            const Vector &c = vertices[static_cast<size_t>(indices[2])];
            local = Vector((a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f, (a.z + b.z + c.z) / 3.0f);
        }
        CellProperty *const cellProperty = s.interiorCell->getCellProperty();
        s.report.interiorCellName = cellProperty->getCellName() ? cellProperty->getCellName() : "";
        player->setParentCell(cellProperty);
        Transform t = Transform::identity;
        t.setPosition_p(local);
        player->setTransform_o2p(t);
        CollisionWorld::cellChanged(player);
        CollisionWorld::objectWarped(player);
        s.scene.setCurrentCamera(GroundScene::CI_freeChase);
        s.counter = 0;
        s.state = Impl::S_interiorSettle;   // frames for the camera and the portal renderer to see the new cell
        break;
    }
    case Impl::S_interiorSettle:
        if (++s.counter >= 40)
            s.state = Impl::S_interiorShot;
        break;
    case Impl::S_interiorShot:
        break;
    case Impl::S_interiorWalk:
    {
        // the footprint of the player on the floors of the building: attached to a floor at the floor's height while the player is in a cell
        ++s.report.interiorWalkFrames;
        CellProperty *const cell = player->getParentCell();
        const CollisionProperty *const collision = player->getCollisionProperty();
        const Footprint *const footprint = collision ? collision->getFootprint() : nullptr;
        if (cell && cell != CellProperty::getWorldCellProperty())
        {
            ++s.report.interiorFramesInCell;
            float floorHeight = 0.0f;
            if (footprint && footprint->isAttached() && footprint->getFloorHeight(floorHeight))
            {
                ++s.report.interiorFramesAttached;
                s.report.interiorMaxFloorMismatch = (std::max)(s.report.interiorMaxFloorMismatch, std::fabs(player->getPosition_p().y - floorHeight));
            }
        }
        else
            s.report.interiorLeftToWorld = true;
        ++s.counter;
        if (s.counter % 10 == 0)
        {
            const Vector p = player->getPosition_w();
            Log::write("WalkReplay: interior walk %d (%.6f %.6f %.6f)", s.counter, p.x, p.y, p.z);
        }
        if (s.counter >= kMaxPhaseFrames || (s.counter >= 20 && Game::getElapsedTime() - s.startElapsed >= 5.0f))
        {
            s.report.interiorTravel = (player->getPosition_w() - s.passStart).magnitude();
            s.counter = 0;
            s.state = Impl::S_interiorWalkStop;
        }
        break;
    }
    case Impl::S_interiorWalkStop:
        if (++s.counter >= 6)
            s.state = Impl::S_done;
        break;
    default:
        break;
    }
}
