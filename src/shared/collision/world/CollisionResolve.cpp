// CollisionResolve.cpp -- see CollisionResolve.h.  The expressions follow the original's evaluation order (x87 intermediates in double,
// every float store rounds).
#include "CollisionResolve.h"

#include "BaseExtent.h"
#include "CellProperty.h"
#include "CollisionProperty.h"
#include "CollisionSlide.h"
#include "CollisionUtils.h"
#include "CollisionUtilsWorld.h"
#include "CollisionWorldConfig.h"
#include "ComponentExtent.h"
#include "CompositeExtent.h"
#include "DetailExtent.h"
#include "Floor.h"
#include "FloorContactShape.h"
#include "FloorLocator.h"
#include "Footprint.h"
#include "Object.h"
#include "SimpleExtent.h"
#include "Transform.h"

#include <cfloat>
#include <cmath>

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    int s_colliderCount;
    int s_obstacleCount;
    int s_collisionCount;
    int s_bounceCount;

    CollisionResolve::ObstacleList s_obstacleList;
    std::vector<Contact> s_contactList;
    CollisionResolve::FloorContactList s_floorContactList;
    CollisionResolve::CellPositionList s_positions;

    // the floor and the surface the last bounce slid along, which the next search ignores
    const Floor *s_ignoreFloor = nullptr;
    int s_ignoreTriId = -1;
    int s_ignoreEdge = -1;
    float s_ignoreTime = FLT_MAX;
    Vector s_ignoreNormal(0.0f, 0.0f, 0.0f);

    void resetIgnore()
    {
        s_ignoreFloor = nullptr;
        s_ignoreTriId = -1;
        s_ignoreEdge = -1;
        s_ignoreTime = FLT_MAX;
        s_ignoreNormal = Vector(0.0f, 0.0f, 0.0f);
    }

    using namespace CollisionResolve;

    // the extent moves by `delta` (the transform is the identity with the translation added, applied with scale 1.0)
    void translateExtent(const CellProperty *, BaseExtent *extent, const Vector &delta)
    {
        Transform tform = Transform::identity;
        tform.matrix[0][3] = f(d(tform.matrix[0][3]) + delta.x);
        tform.matrix[1][3] = f(d(tform.matrix[1][3]) + delta.y);
        tform.matrix[2][3] = f(d(tform.matrix[2][3]) + delta.z);
        extent->transform(extent, tform, 1.0f);   // vtable +0x2c
    }

    void translateExtent(const CellProperty *cell, BaseExtent *extent, const MoveSegment &moveSeg, float moveParam)
    {
        Vector delta = moveSeg.getDelta(cell);
        delta = Vector(f(d(delta.x) * moveParam), f(d(delta.y) * moveParam), f(d(delta.z) * moveParam));
        translateExtent(cell, extent, delta);
    }

    // every floor contact moves by `moveParam` of the segment along its own floor (or is simply put at the end of the segment when it has no floor)
    void translateFloorContacts(FloorContactList &floorContacts, const MoveSegment &moveSeg, float moveParam, int ignoreTriId, int ignoreEdge)
    {
        const int count = static_cast<int>(floorContacts.size());
        for (int i = 0; i < count; ++i)
        {
            FloorContactShape *const shape = floorContacts[static_cast<size_t>(i)];
            FloorLocator &loc = shape->m_contact;
            const Floor *const floor = loc.getFloor();
            const CellProperty *const floorCell = loc.getCell();
            const Vector begin = loc.getPosition_p();
            const Vector end = moveSeg.getEnd(floorCell);
            const float dz = f((d(end.z) - begin.z) * moveParam);
            const float dy = f((d(end.y) - begin.y) * moveParam);
            const float dx = f((d(end.x) - begin.x) * moveParam);
            const Vector goal(f(d(dx) + begin.x), f(d(begin.y) + dy), f(d(dz) + begin.z));
            if (floor)
            {
                FloorLocator tempLoc;
                floor->moveLocator(loc, goal, ignoreTriId, ignoreEdge, tempLoc);
                loc = tempLoc;
            }
            else
                loc.setPosition_p(moveSeg.getEnd(loc.getCell()));
        }
    }

    void moveObjectAlong(Object *object, const CellPositionList &positions)
    {
        for (size_t i = 0; i < positions.size(); ++i)
        {
            CellProperty *const objectCell = object->getParentCell();
            const Vector local = CollisionUtils::transformToCell(positions[i].m_cell, positions[i].m_position, objectCell);
            object->setPosition_p(local);   // the three translation floats, then positionChanged(false, oldPosition)
        }
    }

    void translateEverything(const CellProperty *cell, SimpleExtent *extent, FloorContactList &floorContacts, const MoveSegment &moveSeg, float moveParam, int ignoreTriId,
                             int ignoreEdge)
    {
        translateExtent(cell, extent, moveSeg, moveParam);
        translateFloorContacts(floorContacts, moveSeg, moveParam, ignoreTriId, ignoreEdge);
    }

    // every floor contact of the footprint is an obstacle of its own cell (and is moved along)
    void explodeFootprint(Footprint *foot, ObstacleList &obstacles, FloorContactList &floorContacts)
    {
        if (!foot)
            return;
        for (MultiListDataIterator<FloorContactShape> it(foot->getFloorList()); it; ++it)
        {
            FloorContactShape *const contact = *it;
            if (!contact)
                continue;
            obstacles.push_back(ObstacleInfo(contact->m_contact.getCell(), contact));
            floorContacts.push_back(contact);
        }
    }

    // the extents of all colliders become simple extents in ms_obstacleList (the other lists are cleared)
    void explodeCollider(CollisionProperty *colliderA, const ColliderList &colliderList)
    {
        s_obstacleList.clear();
        s_contactList.clear();
        s_floorContactList.clear();
        for (ColliderList::const_iterator it = colliderList.begin(); it != colliderList.end(); ++it)
        {
            CollisionProperty *const colliderB = *it;
            if (!colliderB)
                continue;
            if (colliderB->getExtentsDirty())
                colliderB->updateExtents();
            const BaseExtent *const extentB = colliderB->getExtent_p();
            if (extentB)
                explodeExtent(colliderB->getOwner().getParentCell(), extentB, s_obstacleList);
        }
        const bool serverSide = colliderA->isServerSide();
        if ((!serverSide || !colliderA->isPlayerControlled()) && CollisionWorldConfig::getEnableFloorCollision())
            explodeFootprint(colliderA->getFootprint(), s_obstacleList, s_floorContactList);
        else if (Footprint *const foot = colliderA->getFootprint())
        {
            for (MultiListDataIterator<FloorContactShape> it(foot->getFloorList()); it; ++it)
                if (FloorContactShape *const contact = *it)
                    s_floorContactList.push_back(contact);
        }
        s_obstacleCount += static_cast<int>(s_obstacleList.size());
    }

    ResolutionResult resolveCollisions(CollisionProperty *colliderA, const MoveSegment &moveSeg, const ColliderList &colliderList)
    {
        Object *const objectA = &colliderA->getOwner();
        if (colliderA->getExtentsDirty())
            colliderA->updateExtents();
        const BaseExtent *const baseExtentA = colliderA->getExtent_p();
        if (!baseExtentA || baseExtentA->getType() != ET_Simple)
            return RR_NoCollision;
        const CellProperty *const objectCell = objectA->getParentCell();
        explodeCollider(colliderA, colliderList);

        SimpleExtent *const tempExtent = static_cast<SimpleExtent *>(baseExtentA->clone());   // vtable +0x24
        const Vector back = moveSeg.getDelta(objectCell);
        translateExtent(objectCell, tempExtent, Vector(-back.x, -back.y, -back.z));
        s_positions.clear();
        const ResolutionResult result = resolveSweep(objectCell, tempExtent, s_floorContactList, moveSeg, s_obstacleList, s_positions);
        delete tempExtent;

        if (result == RR_Resolved)
        {
            colliderA->hitBy(nullptr);          // vtable +0x28
            colliderA->setExtentsDirty(true);   // +0xac
            objectA->setPosition_p(moveSeg.getBegin(moveSeg.m_cellB));
            moveObjectAlong(objectA, s_positions);
        }
        return result;
    }
}

// ---- MoveSegment ------------------------------------------------------------------------------------------------------------------------

Vector CollisionResolve::MoveSegment::getBegin(const CellProperty *relativeCell) const { return CollisionUtils::transformToCell(m_cellA, m_pointA, relativeCell); }
Vector CollisionResolve::MoveSegment::getEnd(const CellProperty *relativeCell) const { return CollisionUtils::transformToCell(m_cellB, m_pointB, relativeCell); }

Vector CollisionResolve::MoveSegment::getDelta(const CellProperty *relativeCell) const
{
    const Vector begin = getBegin(relativeCell);
    const Vector end = getEnd(relativeCell);
    return Vector(f(d(end.x) - begin.x), f(d(end.y) - begin.y), f(d(end.z) - begin.z));
}

Vector CollisionResolve::MoveSegment::getDelta_b() const
{
    const Vector begin = getBegin(m_cellB);
    return Vector(f(d(m_pointB.x) - begin.x), f(d(m_pointB.y) - begin.y), f(d(m_pointB.z) - begin.z));
}

Vector CollisionResolve::MoveSegment::getDelta_a() const
{
    const Vector end = getEnd(m_cellA);
    return Vector(f(d(end.x) - m_pointA.x), f(d(end.y) - m_pointA.y), f(d(end.z) - m_pointA.z));
}

Vector CollisionResolve::MoveSegment::atParam(const CellProperty *relativeCell, float time) const
{
    const Vector begin = getBegin(relativeCell);
    const Vector end = getEnd(relativeCell);
    return Vector(f((d(end.x) - begin.x) * time + begin.x), f((d(end.y) - begin.y) * time + begin.y), f((d(end.z) - begin.z) * time + begin.z));
}

double CollisionResolve::MoveSegment::lengthSquared() const   // the sum stays in st0 (no float store before resolve's compare with 0)
{
    const Vector delta = getDelta_a();
    return (d(delta.x) * delta.x + d(delta.y) * delta.y) + d(delta.z) * delta.z;
}

// ---- statistics ---------------------------------------------------------------------------------------------------------------------------

void CollisionResolve::install() {}
void CollisionResolve::remove() {}

int CollisionResolve::getColliderCount() { return s_colliderCount; }
int CollisionResolve::getObstacleCount() { return s_obstacleCount; }
int CollisionResolve::getCollisionCount() { return s_collisionCount; }
int CollisionResolve::getBounceCount() { return s_bounceCount; }

void CollisionResolve::resetStatistics()
{
    s_colliderCount = 0;
    s_obstacleCount = 0;
    s_collisionCount = 0;
    s_bounceCount = 0;
}

// ---- resolve --------------------------------------------------------------------------------------------------------------------------------

ResolutionResult CollisionResolve::resolve(CollisionProperty *collider, const ColliderList &colliderList)
{
    if (colliderList.empty())
    {
        Footprint *const foot = collider->getFootprint();
        if (!foot || !foot->getFloorList().isConnected())
            return RR_NoCollision;
    }
    Object &object = collider->getOwner();
    MoveSegment moveSeg;
    moveSeg.m_cellA = collider->getLastCell();
    moveSeg.m_pointA = collider->getLastPos_p();
    moveSeg.m_cellB = object.getParentCell();
    moveSeg.m_pointB = object.getPosition_p();
    if (moveSeg.lengthSquared() == 0.0)
        return RR_NoCollision;
    return resolveCollisions(collider, moveSeg, colliderList);
}

// ---- the obstacles ------------------------------------------------------------------------------------------------------------------------

void CollisionResolve::explodeExtent(const CellProperty *cell, const BaseExtent *extent, ObstacleList &list)
{
    switch (extent->getType())
    {
    case ET_Simple:
        list.push_back(ObstacleInfo(cell, static_cast<const SimpleExtent *>(extent)));
        break;
    case ET_Component:   // every extent of the union
    {
        const CompositeExtent *const composite = static_cast<const CompositeExtent *>(extent);
        const int count = composite->getExtentCount();
        for (int i = 0; i < count; ++i)
            explodeExtent(cell, composite->getExtent(i), list);
        break;
    }
    case ET_Detail:      // the last extent of the list
    {
        const CompositeExtent *const composite = static_cast<const CompositeExtent *>(extent);
        explodeExtent(cell, composite->getExtent(composite->getExtentCount() - 1), list);
        break;
    }
    default:
        break;
    }
}

// A's shape (moved into B's cell) swept along the segment against B's shape
Contact CollisionResolve::findContactWithExtent(const CellProperty *cellA, const SimpleExtent *extentA, const MoveSegment &moveSeg, const CellProperty *cellB,
                                                const SimpleExtent *extentB)
{
    MultiShape shapeA = extentA->getShape();
    if (cellA != cellB)
        shapeA = CollisionUtils::transformToCell(cellA, shapeA, cellB);
    const Vector delta = moveSeg.getDelta(cellA);
    Contact contact = Contact3d::findContact(shapeA, delta, extentB->getShape());
    contact.m_cell = cellB;
    contact.m_extent = extentB;
    Vector normalized = delta;
    normalized.normalize();
    if (0.0 <= (d(normalized.z) * contact.m_normal.z + d(normalized.y) * contact.m_normal.y) + d(contact.m_normal.x) * normalized.x)   // z, y, then x
        return Contact::noContact;
    return contact;
}

// the footprint's contact with a floor against the floor's edges
Contact CollisionResolve::findContactWithFloor(FloorContactShape *floorContact, const MoveSegment &moveSeg)
{
    FloorLocator &loc = floorContact->m_contact;
    FloorLocator &result = floorContact->m_backupContact;   // +0x44: the locator the walk answers with
    const Floor *const floor = loc.getFloor();
    if (!floor)
        return Contact::noContact;
    const CellProperty *const floorCell = loc.getCell();
    const Vector begin = loc.getPosition_p();
    const Vector end = moveSeg.getEnd(floorCell);
    // the vertical part of the movement must not matter (a contact far above or below the avatar would give erroneous results)
    const Vector delta(f(d(end.x) - begin.x), 0.0f, f(d(end.z) - begin.z));
    if (d(delta.x) * delta.x + d(delta.z) * delta.z == 0.0)
        return Contact::noContact;

    // the surface the last bounce slid along is ignored on the same floor
    int ignoreTri = -1, ignoreEdge = -1;
    if (s_ignoreFloor && floor == s_ignoreFloor)
    {
        ignoreTri = s_ignoreTriId;
        ignoreEdge = s_ignoreEdge;
    }
    const PathWalkResult walkResult = floor->canMove(loc, delta, ignoreTri, ignoreEdge, result);
    Contact contact;
    if (walkResult != PWR_WalkOk &&
        (walkResult == PWR_HitEdge || walkResult == PWR_InContact || walkResult == PWR_HitBeforeEnter || walkResult == PWR_HitPast || walkResult == PWR_CenterHitEdge ||
         walkResult == PWR_CenterInContact))
    {
        Vector normalized = delta;
        normalized.normalize();
        const Vector &normal = result.getContactNormal();
        if ((d(normalized.y) * normal.y + d(normalized.z) * normal.z) + d(normalized.x) * normal.x < 0.0 &&   // y, z, then x
            (normal.x != s_ignoreNormal.x || normal.y != s_ignoreNormal.y || normal.z != s_ignoreNormal.z || result.getTime() != s_ignoreTime))
        {
            contact.m_exists = true;
            contact.m_resolvable = true;
            contact.m_time = result.getTime();
            contact.m_point = Vector(0.0f, 0.0f, 0.0f);
            contact.m_normal = normal;
            contact.m_surfaceId1 = result.getHitTriId();
            contact.m_surfaceId2 = result.getHitEdgeId();
            contact.m_cell = floorCell;
            contact.m_extent = nullptr;
            contact.m_surface = result.getFloor();
        }
    }
    return contact;
}

Contact CollisionResolve::findContactWithObstacle(const CellProperty *cellA, const SimpleExtent *extentA, const MoveSegment &moveSeg, const ObstacleInfo &obstacle)
{
    if (obstacle.m_extent)
        return findContactWithExtent(cellA, extentA, moveSeg, obstacle.m_cell, obstacle.m_extent);
    if (obstacle.m_floorContact)
        return findContactWithFloor(obstacle.m_floorContact, moveSeg);
    return Contact::noContact;
}

// the earliest contact of all obstacles
bool CollisionResolve::findFirstContact(const CellProperty *cellA, const SimpleExtent *extentA, const MoveSegment &moveSeg, ObstacleList &obstacles, int &outMinIndex,
                                        Contact &outContact)
{
    outContact = Contact::noContact;
    outMinIndex = -1;
    const int count = static_cast<int>(obstacles.size());
    for (int i = 0; i < count; ++i)
    {
        const Contact contact = findContactWithObstacle(cellA, extentA, moveSeg, obstacles[static_cast<size_t>(i)]);
        if (contact.m_resolvable && contact.m_exists && contact.m_time < outContact.m_time)
        {
            if (contact.m_time < 0.0f)
            {
                // a contact in the past is only worth it when it is within 5 cm of the start ((y * y + z * z) + x * x, compared with the float 0.05f)
                const Vector delta = moveSeg.getDelta(contact.m_cell);
                const double stepDistance = std::sqrt((d(delta.y) * delta.y + d(delta.z) * delta.z) + d(delta.x) * delta.x);
                if (d(0.05f) < -(stepDistance * contact.m_time))
                    continue;
            }
            outContact = contact;
            outMinIndex = i;
        }
    }
    return outContact.m_exists;
}

void CollisionResolve::clearSweepContacts()
{
    s_contactList.clear();
}

ResolutionResult CollisionResolve::resolveSweep(const CellProperty *cellA, SimpleExtent *extentA, FloorContactList &floorContacts, const MoveSegment &startMoveSeg,
                                                ObstacleList &obstacles, CellPositionList &outPositions)
{
    const CellProperty *const startCell = startMoveSeg.m_cellA;
    const Vector startDelta = startMoveSeg.getDelta(startCell);
    MoveSegment moveSeg = startMoveSeg;
    resetIgnore();

    for (int iteration = 0; iteration < 8; ++iteration)
    {
        int minIndex = -1;
        Contact contact;
        const bool foundContact = findFirstContact(cellA, extentA, moveSeg, obstacles, minIndex, contact);
        if (!foundContact)
        {
            outPositions.push_back(CellPosition(moveSeg.m_cellB, moveSeg.m_pointB));
            translateEverything(cellA, extentA, floorContacts, moveSeg, 1.0f, s_ignoreTriId, s_ignoreEdge);
            return iteration != 0 ? RR_Resolved : RR_NoCollision;
        }
        if (!contact.m_resolvable)
            return RR_DontKnowHow;
        if (!contact.m_exists)
            return RR_Resolved;

        ++s_bounceCount;
        const CellProperty *const contactCell = contact.m_cell;
        const Vector contactPoint = moveSeg.atParam(contactCell, contact.m_time);
        outPositions.push_back(CellPosition(contactCell, contactPoint));

        MoveSegment secondSeg;
        secondSeg.m_cellA = contactCell;
        secondSeg.m_pointA = contactPoint;
        secondSeg.m_cellB = moveSeg.m_cellB;
        secondSeg.m_pointB = moveSeg.m_pointB;
        if (contact.m_time != 0.0f)
            translateEverything(cellA, extentA, floorContacts, moveSeg, contact.m_time, s_ignoreTriId, s_ignoreEdge);

        Vector slidDelta(0.0f, 0.0f, 0.0f);
        const size_t contactCount = s_contactList.size();
        if (contactCount == 0)
        {
            const Vector delta = secondSeg.getDelta(contactCell);
            slidDelta = CollisionSlide::singleSlide(delta, contact.m_normal);
            // the resolution stops when the velocity starts to move backwards
            const Vector localStartDelta = CollisionUtils::rotateToCell(startCell, startDelta, contactCell);
            if (d(localStartDelta.x) * slidDelta.x + d(localStartDelta.y) * slidDelta.y + d(localStartDelta.z) * slidDelta.z <= 0.0)
                return RR_Resolved;
            s_contactList.push_back(contact);
        }
        else if (contactCount == 1)
        {
            const Vector delta = secondSeg.getDelta(contactCell);
            const Contact contactA = contact;
            const Contact contactB = s_contactList.front();
            const Vector normalA = contactA.m_normal;
            const Vector normalB = CollisionUtils::rotateToCell(contactB.m_cell, contactB.m_normal, contactA.m_cell);
            slidDelta = CollisionSlide::doubleSlide(delta, normalA, normalB);
            const Vector localStartDelta = CollisionUtils::rotateToCell(startCell, startDelta, contactCell);
            if (d(localStartDelta.x) * slidDelta.x + d(localStartDelta.y) * slidDelta.y + d(localStartDelta.z) * slidDelta.z <= 0.0)
                return RR_Resolved;
            // only the contacts the new velocity is not moving away from stay (z, y, then x, compared with the float 0.0001f)
            s_contactList.clear();
            if ((d(slidDelta.z) * normalA.z + d(slidDelta.y) * normalA.y) + d(normalA.x) * slidDelta.x < d(0.0001f))
                s_contactList.push_back(contactA);
            if ((d(slidDelta.z) * normalB.z + d(slidDelta.y) * normalB.y) + d(normalB.x) * slidDelta.x < d(0.0001f))
                s_contactList.push_back(contactB);
        }
        else
            return RR_Resolved;   // a third contact: the movement stops

        // the rest of the movement slides along the contact
        moveSeg.m_cellA = contactCell;
        moveSeg.m_pointA = contactPoint;
        moveSeg.m_cellB = contactCell;
        moveSeg.m_pointB = Vector(f(d(contactPoint.x) + slidDelta.x), f(d(contactPoint.y) + slidDelta.y), f(d(contactPoint.z) + slidDelta.z));

        // the hit extent leaves the list; a floor edge stays and is remembered so that the next search does not hit it again
        ObstacleInfo &hit = obstacles[static_cast<size_t>(minIndex)];
        if (hit.m_extent)
        {
            hit = obstacles.back();
            obstacles.pop_back();
            resetIgnore();
        }
        else
        {
            s_ignoreFloor = hit.m_floorContact->m_contact.getFloor();
            s_ignoreTriId = contact.m_surfaceId1;
            s_ignoreEdge = contact.m_surfaceId2;
            s_ignoreTime = contact.m_time;
            s_ignoreNormal = contact.m_normal;
        }
    }

    // eight iterations without an end: the collider stops where the last slide began
    outPositions.push_back(CellPosition(moveSeg.m_cellA, moveSeg.m_pointA));
    return RR_Resolved;
}
