// SpatialDatabase.cpp -- see SpatialDatabase.h.
// code wins.  The vectors the original keeps as function statics (reused result buffers) are function statics here too.
// x87 note: the original forms expressions between two float stores in extended precision; those are evaluated in double and stored through f().
#include "SpatialDatabase.h"

#include "BarrierObject.h"
#include "BaseExtent.h"
#include "CellProperty.h"
#include "CollisionDetect.h"
#include "CollisionSphereTrees.h"
#include "CollisionUtils.h"
#include "CollisionUtilsWorld.h"
#include "CollisionWorldConfig.h"
#include "DoorObject.h"
#include "Fatal.h"
#include "Floor.h"
#include "Footprint.h"
#include "MeshExtent.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "SimpleExtent.h"

#include <algorithm>
#include <cmath>

namespace
{
    SpatialDatabase::ShouldTriggerDoorHitCallback s_shouldTriggerDoorHitCallback = nullptr;

    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    inline Vector makeDelta(const Vector &from, const Vector &to) { return Vector(f(d(to.x) - from.x), f(d(to.y) - from.y), f(d(to.z) - from.z)); }

    // the sphere + delta capsule: point B = center + delta, length = fsqrt
    // ((z*z + x*x) + y*y, unrounded), stored as a float; the zero test uses the unrounded root; the normal is: 1.0f / length stored to a float
    // (fst [ebp+0xc]) and multiplied into each component.  Main's Capsule(Sphere, Vector) divides by the length instead, which can differ in the last bit.
    Capsule capsuleOf(const Sphere &sphere, const Vector &delta)
    {
        const Vector &center = sphere.getCenter();
        const Vector pointB(f(d(center.x) + delta.x), f(d(center.y) + delta.y), f(d(center.z) + delta.z));
        const double root = std::sqrt((d(delta.z) * delta.z + d(delta.x) * delta.x) + d(delta.y) * delta.y);
        const float length = f(root);
        Vector normal(Vector::zero);
        if (root > 0.0)
        {
            const float reciprocal = f(1.0 / d(length));
            normal = Vector(f(d(reciprocal) * delta.x), f(d(reciprocal) * delta.y), f(d(reciprocal) * delta.z));
        }
        return Capsule(center, pointB, sphere.getRadius(), normal, length);
    }

    void appendUnique(std::vector<Object *> *list, Object *object)
    {
        list->push_back(object);
    }
}

// ---- statics ---------------------------------------------------------------------------------------------------------------------------

void SpatialDatabase::setShouldTriggerDoorHitCallback(ShouldTriggerDoorHitCallback callback) { s_shouldTriggerDoorHitCallback = callback; }
SpatialDatabase::ShouldTriggerDoorHitCallback SpatialDatabase::getShouldTriggerDoorHitCallback() { return s_shouldTriggerDoorHitCallback; }

// ---- construction -------------------------------------------------------------------------------------------------------------------

// five sphere trees and the ignore stack
SpatialDatabase::SpatialDatabase()
    : m_staticTree(new CollisionSphereTree), m_dynamicTree(new CollisionSphereTree), m_doorTree(new CollisionSphereTree), m_barrierTree(new CollisionSphereTree),
      m_floorTree(new FloorSphereTree), m_ignoreStack(new std::vector<const Object *>)
{
}

SpatialDatabase::~SpatialDatabase()
{
    delete m_staticTree;
    m_staticTree = nullptr;
    delete m_dynamicTree;
    m_dynamicTree = nullptr;
    delete m_doorTree;
    m_doorTree = nullptr;
    delete m_barrierTree;
    m_barrierTree = nullptr;
    delete m_floorTree;
    m_floorTree = nullptr;
    delete m_ignoreStack;
    m_ignoreStack = nullptr;
}

// ---- who may collide with whom ------------------------------------------------------------------------------------------------------

// remote creatures and players do not collide with statics on the client; a player controlled server side object does not either; an object that
// did not move and is idle needs no test
bool SpatialDatabase::canCollideWithStatics(CollisionProperty *collision) const
{
    if (!collision)
        return false;
    if (!collision->isServerSide() && !collision->isPlayer())
        return false;
    if (collision->isPlayerControlled() && collision->isServerSide())
        return false;

    Object &owner = collision->getOwner();
    CellProperty *ownerCell = owner.getParentCell();
    const Vector lastPosition_p = collision->getLastPos_p();
    const Vector oldPosition = CollisionUtils::transformToCell(collision->getLastCell(), lastPosition_p, ownerCell);
    const Transform &o2p = owner.getTransform_o2p();
    const float newX = o2p.matrix[0][3];
    const float newY = o2p.matrix[1][3];
    const float newZ = o2p.matrix[2][3];
    // asm: dx is stored to a float, dy and dz stay in registers, the squares are added z, y, x
    const float dxStored = f(d(newX) - oldPosition.x);
    const double dy = d(newY) - oldPosition.y;
    const double dz = d(newZ) - oldPosition.z;
    const double sum = (dz * dz + dy * dy) + d(dxStored) * dxStored;
    if (sum < static_cast<double>(1.0000000133514320e-10f))
    {
        if (collision->isIdle())
            return false;
    }
    return true;
}

bool SpatialDatabase::canCollideWithStatic(const Object *mobObject, const Object *staticObject) const
{
    if (!mobObject)
        return false;
    if (!staticObject)
        return false;
    return mobObject != staticObject;
}

bool SpatialDatabase::canCollideWithCreatures(const CollisionProperty *collision) const
{
    if (!collision)
        return false;
    if (collision->isPlayerControlled() && collision->isServerSide())
        return false;
    return CollisionWorldConfig::getEnableCreatureCollision();
}

bool SpatialDatabase::canCollideWithCreature(Object *player, Object *creature) const
{
    if (!player)
        return false;
    if (!creature)
        return false;
    if (player->getParentCell() != creature->getParentCell())
        return false;
    CollisionProperty *playerCollision = player->getCollisionProperty();
    CollisionProperty *creatureCollision = creature->getCollisionProperty();
    if (!playerCollision)
        return false;
    if (!creatureCollision)
        return false;
    return playerCollision->canCollideWith(creatureCollision);
}

bool SpatialDatabase::canWalkOnFloor(CollisionProperty *collision) const
{
    if (!collision)
        return false;
    return collision->getFootprint() != nullptr;
}

// ---- per property collision -----------------------------------------------------------------------------------------------------------

void SpatialDatabase::updateStaticCollision(CollisionProperty *mobCollision, ColliderList &colliderList)
{
    Object *mobObject = &mobCollision->getOwner();
    if (!canCollideWithStatics(mobCollision))
        return;

    const Capsule queryCapsule_w = mobCollision->getQueryCapsule_w();

    {
        static ColliderList queryResults;
        queryResults.clear();
        m_staticTree->findInRange(queryCapsule_w, queryResults);
        m_barrierTree->findInRange(queryCapsule_w, queryResults);
        for (size_t i = 0; i < queryResults.size(); ++i)
        {
            CollisionProperty *staticCollision = queryResults[i];
            Object *staticObject = &staticCollision->getOwner();
            if (!canCollideWithStatic(mobObject, staticObject))
                continue;
            if (!staticCollision->canCollideWith(mobCollision))
                continue;
            if (!mobCollision->canCollideWith(staticCollision))
                continue;
            const Capsule queryCapsule_p = CollisionUtils::transformFromWorld(queryCapsule_w, staticObject->getParentCell());
            const DetectResult result = CollisionDetect::testCapsuleObject(queryCapsule_p, staticObject);
            if (result.collided)
                colliderList.push_back(staticCollision);
        }
    }

    {
        static ColliderList queryResults;
        queryResults.clear();
        m_doorTree->findInRange(queryCapsule_w, queryResults);
        for (size_t i = 0; i < queryResults.size(); ++i)
        {
            CollisionProperty *staticCollision = queryResults[i];
            Object *staticObject = &staticCollision->getOwner();
            if (!canCollideWithStatic(mobObject, staticObject))
                continue;
            if (!staticCollision->canCollideWith(mobCollision))
                continue;
            if (!mobCollision->canCollideWith(staticCollision))
                continue;
            const Capsule queryCapsule_p = CollisionUtils::transformFromWorld(queryCapsule_w, staticObject->getParentCell());
            const DetectResult result = CollisionDetect::testCapsuleObject(queryCapsule_p, staticObject);
            if (result.collided)
            {
                DoorObject *door = static_cast<DoorObject *>(staticObject);
                if (!s_shouldTriggerDoorHitCallback || (*s_shouldTriggerDoorHitCallback)(mobCollision->getOwner(), *door))
                {
                    mobCollision->hit(staticCollision);
                    staticCollision->hitBy(mobCollision);
                }
            }
        }
    }
}

void SpatialDatabase::updateFloorCollision(CollisionProperty *mobCollision, bool attachFromObject)
{
    Object *mobObject = &mobCollision->getOwner();
    if (!canWalkOnFloor(mobCollision))
        return;

    const Capsule queryCapsule_w = mobCollision->getQueryCapsule_w();
    static FloorVec queryResults;
    queryResults.clear();
    m_floorTree->findInRange(queryCapsule_w, queryResults);
    for (size_t i = 0; i < queryResults.size(); ++i)
    {
        Floor *floor = queryResults[i];
        if (!floor)
            continue;
        const Capsule queryCapsule_p = CollisionUtils::transformFromWorld(queryCapsule_w, floor->getCell());
        const DetectResult result = CollisionDetect::testCapsuleExtent(queryCapsule_p, floor->getExtent_p());
        if (result.collided)
        {
            const Object *owner = floor->getOwner();
            if (owner)
            {
                if (mobObject->getParentCell() != owner->getParentCell())
                    continue;
            }
            if (mobCollision->getFootprint())
                mobCollision->getFootprint()->attachTo(floor, attachFromObject);
        }
    }
}

void SpatialDatabase::updateCreatureCollision(CollisionProperty *playerCollision, ColliderList &colliderList)
{
    Object *playerObject = &playerCollision->getOwner();
    if (!canCollideWithCreatures(playerCollision))
        return;

    const Capsule queryCapsule_w = playerCollision->getQueryCapsule_w();
    static ColliderList queryResults;
    queryResults.clear();
    m_dynamicTree->findInRange(queryCapsule_w, queryResults);
    for (size_t i = 0; i < queryResults.size(); ++i)
    {
        CollisionProperty *creatureCollision = queryResults[i];
        Object *creatureObject = &creatureCollision->getOwner();
        if (!canCollideWithCreature(playerObject, creatureObject))
            continue;
        const Capsule queryCapsule_p = CollisionUtils::transformFromWorld(queryCapsule_w, creatureObject->getParentCell());
        const DetectResult result = CollisionDetect::testCapsuleObject(queryCapsule_p, creatureObject);
        if (result.collided)
            colliderList.push_back(creatureCollision);
    }
}

// ---- adding and removing ---------------------------------------------------------------------------------------------------------------

bool SpatialDatabase::addObject(Query query, Object *object)
{
    if (!object)
        return false;
    CollisionProperty *collision = object->getCollisionProperty();
    if (!collision)
        return false;
    if (collision->getSpatialSubdivisionHandle())
    {
        const ObjectTemplate *objectTemplate = object->getObjectTemplate();
        Warning("SpatialDatabase:: %s has already been added and has a SpatialSubdivisionHandle", objectTemplate ? objectTemplate->getName() : "(null)");
        return false;
    }
    switch (query)
    {
    case Q_Static:
        collision->setSpatialSubdivisionHandle(m_staticTree->addObject(collision));
        break;
    case Q_Dynamic:
        collision->setSpatialSubdivisionHandle(m_dynamicTree->addObject(collision));
        break;
    case Q_Barriers:
        collision->setSpatialSubdivisionHandle(m_barrierTree->addObject(collision));
        break;
    case Q_Doors:
        collision->setSpatialSubdivisionHandle(m_doorTree->addObject(collision));
        break;
    case Q_All:
        Fatal("SpatialDatabase::addObject: Q_All is not a valid parameter for add");
        break;
    default:
        break;
    }
    return true;
}

// The Q_All case of the original removes the same handle from all four trees one after the other, which hands the handle back to the free list four
// times; the handle is removed once here (the tree removal does not depend on which tree the handle belongs to).
bool SpatialDatabase::removeObject(Query query, Object *object)
{
    if (!object)
        return false;
    CollisionProperty *collision = object->getCollisionProperty();
    if (!collision)
        return false;
    SpatialSubdivisionHandle *handle = collision->getSpatialSubdivisionHandle();
    if (!handle)
        return false;
    switch (query)
    {
    case Q_Static:
        m_staticTree->removeObject(handle);
        break;
    case Q_Dynamic:
        m_dynamicTree->removeObject(handle);
        break;
    case Q_Barriers:
        m_barrierTree->removeObject(handle);
        break;
    case Q_Doors:
        m_doorTree->removeObject(handle);
        break;
    case Q_All:
        Warning("SpatialDatabase::removeObject: is being called with Q_All");
        m_staticTree->removeObject(handle);
        break;
    default:
        break;
    }
    collision->setSpatialSubdivisionHandle(nullptr);
    return true;
}

int SpatialDatabase::getObjectCount(int queryMask) const
{
    int count = 0;
    if (queryMask & Q_Static)
        count += m_staticTree->getObjectCount();
    if (queryMask & Q_Dynamic)
        count += m_dynamicTree->getObjectCount();
    return count;
}

bool SpatialDatabase::moveObject(CollisionProperty *collision)
{
    if (!collision)
        return false;
    SpatialSubdivisionHandle *handle = collision->getSpatialSubdivisionHandle();
    if (!handle)
        return false;
    if (collision->isMobile())
        m_dynamicTree->move(handle);
    else
        m_staticTree->move(handle);
    if (Floor *floor = collision->getFloor())
        m_floorTree->move(floor->getSpatialSubdivisionHandle());
    return true;
}

bool SpatialDatabase::addFloor(Floor *floor)
{
    if (!floor)
        return false;
    if (floor->getSpatialSubdivisionHandle())
        return false;
    floor->setSpatialSubdivisionHandle(m_floorTree->addObject(floor));
    return true;
}

bool SpatialDatabase::removeFloor(Floor *floor)
{
    if (!floor)
        return false;
    if (!floor->getSpatialSubdivisionHandle())
        return false;
    m_floorTree->removeObject(floor->getSpatialSubdivisionHandle());
    floor->setSpatialSubdivisionHandle(nullptr);
    return true;
}

int SpatialDatabase::getFloorCount() const { return m_floorTree->getObjectCount(); }

// ---- the ignore stack -----------------------------------------------------------------------------------------------------------------

void SpatialDatabase::pushIgnoreObject(const Object *object) { m_ignoreStack->push_back(object); }
void SpatialDatabase::popIgnoreObject() { m_ignoreStack->pop_back(); }

bool SpatialDatabase::checkIgnoreObject(const Object *object) const
{
    for (size_t i = 0; i < m_ignoreStack->size(); ++i)
        if ((*m_ignoreStack)[i] == object)
            return true;
    return false;
}

// ---- queryFor ----------------------------------------------------------------------------------------------------------------------------

void SpatialDatabase::queryFor(int queryMask, const CellProperty *cell_p, bool restrictToSameCell, const Capsule &capsule_p, ColliderList &collidedWith) const
{
    const Capsule capsule_w = CollisionUtils::transformToWorld(cell_p, capsule_p);
    ColliderList temporaryCollidedWith;
    if (queryMask & Q_Static)
        m_staticTree->findInRange(capsule_w, temporaryCollidedWith);
    if (queryMask & Q_Dynamic)
        m_dynamicTree->findInRange(capsule_w, temporaryCollidedWith);
    if (queryMask & Q_Barriers)
        m_barrierTree->findInRange(capsule_w, temporaryCollidedWith);
    if (queryMask & Q_Doors)
        m_doorTree->findInRange(capsule_w, temporaryCollidedWith);
    for (size_t i = 0; i < temporaryCollidedWith.size(); ++i)
    {
        CollisionProperty *toTestCollision = temporaryCollidedWith[i];
        const Object *toTestObject = &toTestCollision->getOwner();
        if (restrictToSameCell && cell_p != toTestObject->getParentCell())
            continue;
        const Capsule toTestCapsule_p = CollisionUtils::transformFromWorld(capsule_w, toTestObject->getParentCell());
        const DetectResult result = CollisionDetect::testCapsuleObjectAgainstAllTypes(toTestCapsule_p, toTestObject);
        if (result.collided)
            collidedWith.push_back(toTestCollision);
    }
}

// ---- statics / dynamics queries --------------------------------------------------------------------------------------------------------

bool SpatialDatabase::queryStatics(const Sphere &sphere, ObjectVec *outList) const { return queryStatics(MultiShape(sphere), outList); }

bool SpatialDatabase::queryStatics(const AxialBox &box, ObjectVec *outList) const { return queryStatics(MultiShape(box), outList); }

bool SpatialDatabase::queryStatics(const MultiShape &shape, ObjectVec *outList) const { return queryStatics(static_cast<const CellProperty *>(nullptr), shape, outList); }

bool SpatialDatabase::queryStatics(const CellProperty *cell, const MultiShape &shape, ObjectVec *outList) const { return queryObjects(cell, shape, outList, nullptr); }

bool SpatialDatabase::queryDynamics(const Sphere &sphere, ObjectVec *outList) const { return queryObjects(nullptr, MultiShape(sphere), nullptr, outList); }

bool SpatialDatabase::queryDynamics(const MultiShape &shape, ObjectVec *outList) const { return queryObjects(nullptr, shape, nullptr, outList); }

bool SpatialDatabase::queryObjects(const CellProperty *cell, const MultiShape &shape, ObjectVec *outStatics, ObjectVec *outCreatures) const
{
    return queryObjects(cell, shape, Vector::zero, outStatics, outCreatures);
}

// the first object on the (normalised) line whose extent the line crosses; with a list every crossed object is reported
bool SpatialDatabase::queryStatics(const Line3d &line, ObjectVec *outList) const
{
    bool result = false;
    Vector normalizedDirection = line.getNormal();
    normalizedDirection.normalize();
    static ColliderList results;
    results.clear();
    m_staticTree->findOnRay(line.getPoint(), normalizedDirection, results);
    m_barrierTree->findOnRay(line.getPoint(), normalizedDirection, results);
    for (size_t i = 0; i < results.size(); ++i)
    {
        CollisionProperty *collision = results[i];
        const BaseExtent *extent = collision->getExtent_p();
        const Range hitRange = extent->rangedIntersect(line);
        if (hitRange.getMin() <= hitRange.getMax())
        {
            result = true;
            if (!outList)
                return true;
            outList->push_back(&collision->getOwner());
        }
    }
    return result;
}

bool SpatialDatabase::queryObjects(const CellProperty *cell, const MultiShape &shape, const Vector &delta, ObjectVec *outStatics, ObjectVec *outCreatures) const
{
    const SimpleExtent tempExtent{shape};
    bool result = false;
    static ColliderList tempResults;
    const Sphere boundingSphere = shape.getBoundingSphere();
    const Capsule capsule = capsuleOf(boundingSphere, delta);

    if (outStatics)
    {
        tempResults.clear();
        m_staticTree->findInRange(capsule, tempResults);
        m_dynamicTree->findInRange(capsule, tempResults);
        m_barrierTree->findInRange(capsule, tempResults);
        for (size_t i = 0; i < tempResults.size(); ++i)
        {
            CollisionProperty *collision = tempResults[i];
            Object *owner = &collision->getOwner();
            if (cell && owner->getParentCell() != cell)
                continue;
            const DetectResult detect = CollisionDetect::testExtents(&tempExtent, delta, collision->getExtent_p());
            if (detect.collided)
            {
                result = true;
                outStatics->push_back(owner);
            }
        }
    }
    if (outCreatures)
    {
        tempResults.clear();
        m_dynamicTree->findInRange(capsule, tempResults);
        for (size_t i = 0; i < tempResults.size(); ++i)
        {
            CollisionProperty *collision = tempResults[i];
            Object *owner = &collision->getOwner();
            if (cell && owner->getParentCell() != cell)
                continue;
            const DetectResult detect = CollisionDetect::testExtents(&tempExtent, delta, collision->getExtent_p());
            if (detect.collided)
            {
                result = true;
                outCreatures->push_back(owner);
            }
        }
    }
    return result;
}

// ---- floor queries ----------------------------------------------------------------------------------------------------------------------

bool SpatialDatabase::queryFloors(const Sphere &sphere_w, FloorVec *outList) const { return queryFloors(sphere_w, Vector::zero, outList); }

bool SpatialDatabase::queryFloors(const Capsule &capsule_w, FloorVec *outList) const
{
    const Vector delta = makeDelta(capsule_w.getPointA(), capsule_w.getPointB());
    const float radius = capsule_w.getRadius();
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    return queryFloors(Sphere(capsule_w.getPointA(), radius), delta, outList);
}

bool SpatialDatabase::queryFloors(const Sphere &sphere_w, const Vector &delta, FloorVec *outList) const
{
    if (outList)
        outList->clear();
    static FloorVec tempResults;
    tempResults.clear();
    m_floorTree->findInRange(capsuleOf(sphere_w, delta), tempResults);
    bool result = false;
    for (size_t i = 0; i < tempResults.size(); ++i)
    {
        Floor *floor = tempResults[i];
        if (!floor)
            continue;
        if (floor->getCell() != CellProperty::getWorldCellProperty())
            continue;
        // the world sphere is tested against the parent space extent, which is the world space for a floor in the world cell
        const DetectResult detect = CollisionDetect::testSphereExtent(sphere_w, delta, floor->getExtent_p());
        if (detect.collided)
        {
            result = true;
            if (outList)
                outList->push_back(floor);
        }
    }
    return result;
}

bool SpatialDatabase::queryFloors(const CellProperty *cell, const Segment3d &seg, FloorVec *outList) const
{
    bool result = false;
    FloorVec tempResults;
    m_floorTree->findOnSegment(seg.getBegin(), seg.getEnd(), tempResults);
    for (size_t i = 0; i < tempResults.size(); ++i)
    {
        Floor *floor = tempResults[i];
        if (!floor)
            continue;
        if (cell && floor->getCell() != cell)
            continue;
        const Range hitRange = floor->getExtent_p()->rangedIntersect(seg);
        if (hitRange.getMin() <= hitRange.getMax())
        {
            result = true;
            if (outList)
                outList->push_back(floor);
        }
    }
    return result;
}

// the closest sphere only gives a distance bound; everything within the farthest distance of that sphere is a candidate
bool SpatialDatabase::queryCloseStatics(const Vector &point_w, float maxDistance, ObjectVec *outList) const
{
    CollisionProperty *closest = nullptr;
    float minClose = 0.0f;
    float maxClose = 0.0f;
    if (m_staticTree->findClosest(point_w, maxDistance, closest, minClose, maxClose))
    {
        if (maxClose < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");
        return queryStatics(Sphere(point_w, maxClose), outList);
    }
    return false;
}

bool SpatialDatabase::queryCloseFloors(const Vector &point_w, float maxDistance, FloorVec *outList) const
{
    Floor *closest = nullptr;
    float minClose = 0.0f;
    float maxClose = 0.0f;
    if (m_floorTree->findClosest(point_w, maxDistance, closest, minClose, maxClose))
    {
        if (maxClose < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");
        return queryFloors(Sphere(point_w, maxClose), outList);
    }
    return false;
}

// ---- interaction / material queries ---------------------------------------------------------------------------------------------------

bool SpatialDatabase::queryInteraction(const CellProperty *cell, const Segment3d &seg_p, const Object *ignoreObject, const Object *&outHitObject, Range &outHitTime) const
{
    static ColliderList results;
    static ColliderList barrierResults;
    results.clear();
    barrierResults.clear();
    const Vector begin_w = CollisionUtils::transformToWorld(cell, seg_p.getBegin());
    const Vector end_w = CollisionUtils::transformToWorld(cell, seg_p.getEnd());
    m_staticTree->findOnSegment(begin_w, end_w, results);
    m_barrierTree->findOnSegment(begin_w, end_w, barrierResults);

    for (size_t i = 0; i < barrierResults.size(); ++i)
    {
        CollisionProperty *collision = barrierResults[i];
        const BarrierObject *barrier = static_cast<const BarrierObject *>(&collision->getOwner());
        if (barrier && barrier->isActive())   // vtable slot 25 of the owner
            results.push_back(collision);
    }

    for (size_t i = 0; i < results.size(); ++i)
    {
        CollisionProperty *collision = results[i];
        Object *owner = &collision->getOwner();
        if (owner == ignoreObject)
            continue;
        if (checkIgnoreObject(owner))
            continue;
        if (cell && owner->getParentCell() != cell)
            continue;
        if (!collision->blocksInteraction(IT_See))   // lairs use the flags to keep from blocking line of sight
            continue;
        const BaseExtent *extent = collision->getExtent_p();
        const Range range = extent->rangedIntersect(seg_p);
        if (range.getMin() <= range.getMax() && !extent->contains(seg_p.getEnd()))
        {
            outHitObject = owner;
            outHitTime = range;
            return true;
        }
    }
    return false;
}

bool SpatialDatabase::queryMaterial(const CellProperty *cell, const Vector &point_p, unsigned material) const
{
    static ColliderList results;
    results.clear();
    const Vector point_w = CollisionUtils::transformToWorld(cell, point_p);
    m_staticTree->findAtPoint(point_w, results);
    m_barrierTree->findAtPoint(point_w, results);
    for (size_t i = 0; i < results.size(); ++i)
    {
        CollisionProperty *collision = results[i];
        Object *owner = &collision->getOwner();
        if (checkIgnoreObject(owner))
            continue;
        if (cell && owner->getParentCell() != cell)
            continue;
        if (!collision->blocksMovement(material))
            continue;
        if (collision->getExtent_p()->contains(point_p))
            return true;
    }
    return false;
}

// mesh extents are not tested
bool SpatialDatabase::queryMaterial(const CellProperty *cell, const Segment3d &seg_p, unsigned material) const
{
    static ColliderList results;
    results.clear();
    const Vector begin_w = CollisionUtils::transformToWorld(cell, seg_p.getBegin());
    const Vector end_w = CollisionUtils::transformToWorld(cell, seg_p.getEnd());
    m_staticTree->findOnSegment(begin_w, end_w, results);
    m_barrierTree->findOnSegment(begin_w, end_w, results);
    for (size_t i = 0; i < results.size(); ++i)
    {
        CollisionProperty *collision = results[i];
        Object *owner = &collision->getOwner();
        if (checkIgnoreObject(owner))
            continue;
        if (cell && owner->getParentCell() != cell)
            continue;
        if (!collision->blocksMovement(material))
            continue;
        const BaseExtent *extent = collision->getExtent_p();
        if (dynamic_cast<const MeshExtent *>(extent) != nullptr)
            continue;
        const Range hitRange = extent->rangedIntersect(seg_p);
        if (hitRange.getMin() <= hitRange.getMax())
            return true;
    }
    return false;
}

bool SpatialDatabase::queryMaterial(const CellProperty *cellA, const Sphere &sphereA_p, const Vector &velocityA_p, unsigned materialA, bool checkFlora, bool checkFauna,
                                    const Object *ignoreObject, float &outCollisionTime) const
{
    const Capsule queryCapsule_w = CollisionUtils::transformToWorld(cellA, capsuleOf(sphereA_p, velocityA_p));
    static ColliderList results;
    results.clear();
    m_staticTree->findInRange(queryCapsule_w, results);
    m_barrierTree->findInRange(queryCapsule_w, results);
    for (size_t i = 0; i < results.size(); ++i)
    {
        CollisionProperty *collisionB = results[i];
        Object *ownerB = &collisionB->getOwner();
        if (ownerB == ignoreObject)
            continue;
        if (checkIgnoreObject(ownerB))
            continue;
        if (!checkFlora && collisionB->isFlora())
            continue;
        if (!collisionB->blocksMovement(materialA))
            continue;
        const CellProperty *cellB = collisionB->getCell();
        const Sphere sphereA_B = CollisionUtils::transformToCell(cellA, sphereA_p, cellB);
        const Vector velocityA_B = CollisionUtils::rotateToCell(cellA, velocityA_p, cellB);
        const DetectResult result = CollisionDetect::testSphereObject(sphereA_B, velocityA_B, ownerB);
        if (result.collided)
        {
            outCollisionTime = result.collisionTime.getMin();
            return true;
        }
    }
    if (checkFauna)
    {
        results.clear();
        m_dynamicTree->findInRange(queryCapsule_w, results);
        for (size_t i = 0; i < results.size(); ++i)
        {
            CollisionProperty *collisionB = results[i];
            if (!collisionB)
                continue;
            Object *ownerB = &collisionB->getOwner();
            if (ownerB == ignoreObject)
                continue;
            if (checkIgnoreObject(ownerB))
                continue;
            const CellProperty *cellB = collisionB->getCell();
            const Sphere sphereA_B = CollisionUtils::transformToCell(cellA, sphereA_p, cellB);
            const Vector velocityA_B = CollisionUtils::rotateToCell(cellA, velocityA_p, cellB);
            const DetectResult result = CollisionDetect::testSphereObject(sphereA_B, velocityA_B, ownerB);
            if (result.collided)
            {
                outCollisionTime = result.collisionTime.getMin();
                return true;
            }
        }
    }
    return false;
}

bool SpatialDatabase::queryMaterial(const CellProperty *cell, const Sphere &sphere_p, unsigned material) const
{
    const Sphere sphere_w = CollisionUtils::transformToWorld(cell, sphere_p);
    static ColliderList results;
    results.clear();
    m_staticTree->findInRange(sphere_w.getCenter(), sphere_w.getRadius(), results);
    m_barrierTree->findInRange(sphere_w.getCenter(), sphere_w.getRadius(), results);
    for (size_t i = 0; i < results.size(); ++i)
    {
        CollisionProperty *collision = results[i];
        Object *owner = &collision->getOwner();
        if (checkIgnoreObject(owner))
            continue;
        if (!collision->blocksMovement(material))
            continue;
        const CellProperty *cellB = collision->getCell();
        const Sphere sphere_B = CollisionUtils::transformToCell(cell, sphere_p, cellB);
        const DetectResult result = CollisionDetect::testSphereObject(sphere_B, owner);
        if (result.collided)
            return true;
    }
    return false;
}
