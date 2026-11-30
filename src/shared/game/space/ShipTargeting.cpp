// ShipTargeting.cpp -- see ShipTargeting.h.
#include "ShipTargeting.h"

#include "Appearance.h"
#include "CrcStrings.h"
#include "Object.h"
#include "SharedObjectTemplate.h"
#include "SharedObjectTemplateInterface.h"
#include "SharedShipObjectTemplate.h"
#include "ShipChassisSlotType.h"
#include "Transform.h"
#include "UtilityDiag.h"
#include "World.h"
#include "X87Precision.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace
{
    ShipTargeting::CapsuleQueryFunction s_capsuleQuery = nullptr;
    bool s_reportedMissingQuery = false;

    const float cs_maximumSweepTargetingDistance = 2000.0f;   // 0x447a0000 * ... (the frame k vector is scaled by 2000)
    const float cs_maximumTargetingWidth = 1000.0f;           // capsule radius

    const int kGameObjectTypeShipCapital = 0x20000002;
    const int kGameObjectTypeShipStation = 0x20000003;

    float f(double v) { return static_cast<float>(v); }

    // (dx*dx + dy*dy) + dz*dz of the difference vector, kept as a register value (the x87 order)
    double squaredDistance(const Vector &a, const Vector &b)
    {
        const X87::Rounder r;
        const double dx = r(static_cast<double>(a.x) - b.x);
        const double dy = r(static_cast<double>(a.y) - b.y);
        const double dz = r(static_cast<double>(a.z) - b.z);
        return r(r(r(dx * dx) + r(dy * dy)) + r(dz * dz));
    }

    // normalises (to - from) and takes the dot product with k: (z*kz + y*ky) + x*kx.  Returns false when the vector has no direction.
    bool dotToward(const Vector &to, const Vector &from, const Vector &k, double &dot)
    {
        const X87::Rounder r;
        Vector direction(f(r(static_cast<double>(to.x) - from.x)), f(r(static_cast<double>(to.y) - from.y)), f(r(static_cast<double>(to.z) - from.z)));
        if (!direction.normalize())
            return false;
        dot = r(r(r(static_cast<double>(direction.z) * k.z) + r(static_cast<double>(direction.y) * k.y)) + r(static_cast<double>(direction.x) * k.x));
        return true;
    }

    void sortObjects(ShipTargeting::ObjectVector &objects)
    {
        std::sort(objects.begin(), objects.end());
    }
}

void ShipTargeting::setCapsuleQuery(CapsuleQueryFunction function)
{
    s_capsuleQuery = function;
}

void ShipTargeting::sweepForCloseShips(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject, ObjectVector &closeObjects)
{
    if (!targetingObject)
        return;

    const X87::Rounder r;
    const Vector center_w(targetingObject->getPosition_w());
    const Vector k(targetingObject->getObjectFrameK_w());
    const Vector delta(f(r(static_cast<double>(k.x) * cs_maximumSweepTargetingDistance)), f(r(static_cast<double>(k.y) * cs_maximumSweepTargetingDistance)),
                       f(r(static_cast<double>(k.z) * cs_maximumSweepTargetingDistance)));
    const Capsule capsule_w(Sphere(center_w, cs_maximumTargetingWidth), delta);

    ObjectVector owners;
    if (s_capsuleQuery)
        s_capsuleQuery(capsule_w, owners);
    else if (!s_reportedMissingQuery)
    {
        s_reportedMissingQuery = true;
        UtilityDiag::unimplemented("ShipTargeting sweep: the collision world capsule query (CollisionWorld::getDatabase->queryFor) is not reconstructed");
    }

    for (ObjectVector::const_iterator i = owners.begin(); i != owners.end(); ++i)
    {
        Object *const object = *i;
        if (object && sharedObjectTemplateInterface.isShipObject(object) && object != targetingObject->getRootParent())
            closeObjects.push_back(object);
    }
    sortObjects(closeObjects);
}

void ShipTargeting::allShipsInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject, ObjectVector &resultObjects)
{
    const int tangibleListIndex = static_cast<int>(WOL_Tangible);
    const int numberOfTangibles = World::getNumberOfObjects(tangibleListIndex);
    for (int i = 0; i < numberOfTangibles; ++i)
    {
        Object *const object = const_cast<Object *>(World::getConstObject(tangibleListIndex, i));
        if (object && sharedObjectTemplateInterface.isShipObject(object) && object != targetingObject->getRootParent())
            resultObjects.push_back(object);
    }
    sortObjects(resultObjects);
}

void ShipTargeting::getAllAttachmentHardpoints(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const object,
                                               ShipComponentAttachmentManager::HardpointVector &hardpoints)
{
    if (!sharedObjectTemplateInterface.isShipObject(object))
        return;
    for (int i = 0; i < static_cast<int>(ShipChassisSlotType::SCST_num_types); ++i)
    {
        const uint32_t chassisType = sharedObjectTemplateInterface.getShipChassisType(object);
        const uint32_t componentCrc = sharedObjectTemplateInterface.getShipComponentCrc(object, i);
        const ShipComponentAttachmentManager::TemplateHardpointPairVector &hardPointPairs = ShipComponentAttachmentManager::getAttachmentsForShip(chassisType, componentCrc, i);
        const ShipComponentAttachmentManager::HardpointVector &extraHardpoints = ShipComponentAttachmentManager::getExtraHardpointsForComponent(chassisType, componentCrc, i);
        for (ShipComponentAttachmentManager::TemplateHardpointPairVector::const_iterator ii = hardPointPairs.begin(); ii != hardPointPairs.end(); ++ii)
            hardpoints.push_back(ii->second);
        hardpoints.insert(hardpoints.end(), extraHardpoints.begin(), extraHardpoints.end());
    }
}

float ShipTargeting::smallestDistanceToObject(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const object, const Vector &targetingObject_w)
{
    const Vector shipToTest_w(object->getPosition_w());
    float bestDistanceSqr = f(squaredDistance(shipToTest_w, targetingObject_w));

    if (isCapShipOrSpaceStation(sharedObjectTemplateInterface, object))
    {
        const Appearance *const appearance = object->getAppearance();
        if (appearance)
        {
            ShipComponentAttachmentManager::HardpointVector hardpoints;
            getAllAttachmentHardpoints(sharedObjectTemplateInterface, object, hardpoints);
            for (ShipComponentAttachmentManager::HardpointVector::const_iterator ii = hardpoints.begin(); ii != hardpoints.end(); ++ii)
            {
                Transform transform;
                if (appearance->findHardpoint(*ii, transform))
                {
                    const Vector attachment_w(object->rotateTranslate_o2w(transform.getPosition_p()));
                    const double testDistanceSqr = squaredDistance(targetingObject_w, attachment_w);
                    if (testDistanceSqr < bestDistanceSqr)
                        bestDistanceSqr = f(testDistanceSqr);
                }
            }
        }
    }
    return bestDistanceSqr;
}

float ShipTargeting::smallestDotToObject(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const object, const Vector &targetingObject_w,
                                         const Vector &targetingObjectFramek_w)
{
    float bestDot = -1.0f;
    {
        double dot = 0.0;
        if (dotToward(object->getPosition_w(), targetingObject_w, targetingObjectFramek_w, dot))
            bestDot = f(dot);
    }

    if (isCapShipOrSpaceStation(sharedObjectTemplateInterface, object))
    {
        const Appearance *const appearance = object->getAppearance();
        if (appearance)
        {
            ShipComponentAttachmentManager::HardpointVector hardpoints;
            getAllAttachmentHardpoints(sharedObjectTemplateInterface, object, hardpoints);
            for (ShipComponentAttachmentManager::HardpointVector::const_iterator ii = hardpoints.begin(); ii != hardpoints.end(); ++ii)
            {
                Transform transform;
                if (appearance->findHardpoint(*ii, transform))
                {
                    const Vector attachment_w(object->rotateTranslate_o2w(transform.getPosition_p()));
                    double testDot = 0.0;
                    if (dotToward(attachment_w, targetingObject_w, targetingObjectFramek_w, testDot) && testDot > bestDot)
                        bestDot = f(testDot);
                }
            }
        }
    }
    return bestDot;
}

bool ShipTargeting::isPlayerShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const object)
{
    const SharedObjectTemplate *const sharedObjectTemplate = sharedObjectTemplateInterface.getSharedTemplate(object);
    if (!sharedObjectTemplate)
        return false;
    const SharedShipObjectTemplate *const sharedShipObjectTemplate = dynamic_cast<const SharedShipObjectTemplate *>(sharedObjectTemplate);
    if (!sharedShipObjectTemplate)
        return false;
    return sharedShipObjectTemplate->getPlayerControlled();
}

bool ShipTargeting::isNPCShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const object)
{
    return !isPlayerShip(sharedObjectTemplateInterface, object);
}

bool ShipTargeting::isCapShipOrSpaceStation(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const object)
{
    const SharedObjectTemplate *const sharedObjectTemplate = sharedObjectTemplateInterface.getSharedTemplate(object);
    const int gameObjectType = sharedObjectTemplate->getGameObjectType();
    return gameObjectType == kGameObjectTypeShipCapital || gameObjectType == kGameObjectTypeShipStation;
}

Object *ShipTargeting::closestObjectFromListMeetingCriteria(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject,
                                                            ObjectVector &toTestAgainst, TestObjectCriteriaFunction testFunction)
{
    if (!targetingObject)
        return nullptr;

    const Vector targetingObject_w(targetingObject->getPosition_w());
    float bestDistanceSqr = FLT_MAX;
    Object *bestTarget = nullptr;
    for (ObjectVector::const_iterator ii = toTestAgainst.begin(); ii != toTestAgainst.end(); ++ii)
    {
        Object *const objectToTest = *ii;
        if (!objectToTest)
            continue;
        if (testFunction && !testFunction(sharedObjectTemplateInterface, objectToTest))
            continue;
        const float testDistanceSqr = smallestDistanceToObject(sharedObjectTemplateInterface, objectToTest, targetingObject_w);
        if (testDistanceSqr < bestDistanceSqr)
        {
            bestDistanceSqr = testDistanceSqr;
            bestTarget = objectToTest;
        }
    }
    return bestTarget;
}

Object *ShipTargeting::sweepForClosestShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    if (!targetingObject)
        return nullptr;
    ObjectVector closeObjects;
    sweepForCloseShips(sharedObjectTemplateInterface, targetingObject, closeObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, closeObjects);
}

Object *ShipTargeting::sweepForClosestCapShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    if (!targetingObject)
        return nullptr;
    ObjectVector closeObjects;
    sweepForCloseShips(sharedObjectTemplateInterface, targetingObject, closeObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, closeObjects, isCapShipOrSpaceStation);
}

Object *ShipTargeting::sweepForClosestUnderReticle(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    if (!targetingObject)
        return nullptr;
    ObjectVector closeObjects;
    sweepForCloseShips(sharedObjectTemplateInterface, targetingObject, closeObjects);

    const Vector targetingObject_w(targetingObject->getPosition_w());
    const Vector targetingObjectFramek_w(targetingObject->getObjectFrameK_w());
    float bestDot = -1.0f;
    Object *bestTarget = nullptr;
    for (ObjectVector::const_iterator ii = closeObjects.begin(); ii != closeObjects.end(); ++ii)
    {
        Object *const objectToTest = *ii;
        if (objectToTest && objectToTest != targetingObject->getRootParent())
        {
            const float testDot = smallestDotToObject(sharedObjectTemplateInterface, objectToTest, targetingObject_w, targetingObjectFramek_w);
            if (bestDot < testDot)
            {
                bestTarget = objectToTest;
                bestDot = testDot;
            }
        }
    }
    return bestTarget;
}

Object *ShipTargeting::sweepForClosestPlayer(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    ObjectVector closeObjects;
    sweepForCloseShips(sharedObjectTemplateInterface, targetingObject, closeObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, closeObjects, isPlayerShip);
}

Object *ShipTargeting::sweepForClosestNPC(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    ObjectVector closeObjects;
    sweepForCloseShips(sharedObjectTemplateInterface, targetingObject, closeObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, closeObjects, isNPCShip);
}

Object *ShipTargeting::sweepForClosestShipWithRelationShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject,
                                                           ActorAndTargetHaveReletionship function)
{
    ObjectVector resultObjects;
    sweepForShipsWithRelationship(sharedObjectTemplateInterface, targetingObject, function, resultObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, resultObjects);
}

Object *ShipTargeting::closestShipInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    if (!targetingObject)
        return nullptr;
    ObjectVector closeObjects;
    allShipsInWorld(sharedObjectTemplateInterface, targetingObject, closeObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, closeObjects);
}

Object *ShipTargeting::closestCapShipInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    if (!targetingObject)
        return nullptr;
    ObjectVector closeObjects;
    allShipsInWorld(sharedObjectTemplateInterface, targetingObject, closeObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, closeObjects, isCapShipOrSpaceStation);
}

Object *ShipTargeting::closestUnderReticleInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    if (!targetingObject)
        return nullptr;
    ObjectVector closeObjects;
    allShipsInWorld(sharedObjectTemplateInterface, targetingObject, closeObjects);

    const Vector targetingObject_w(targetingObject->getPosition_w());
    const Vector targetingObjectFramek_w(targetingObject->getObjectFrameK_w());
    float bestDot = -1.0f;
    Object *bestTarget = nullptr;
    for (ObjectVector::const_iterator ii = closeObjects.begin(); ii != closeObjects.end(); ++ii)
    {
        Object *const objectToTest = *ii;
        if (objectToTest && objectToTest != targetingObject->getRootParent())
        {
            const float testDot = smallestDotToObject(sharedObjectTemplateInterface, objectToTest, targetingObject_w, targetingObjectFramek_w);
            if (bestDot < testDot)
            {
                bestTarget = objectToTest;
                bestDot = testDot;
            }
        }
    }
    return bestTarget;
}

Object *ShipTargeting::closestPlayerInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    ObjectVector closeObjects;
    allShipsInWorld(sharedObjectTemplateInterface, targetingObject, closeObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, closeObjects, isPlayerShip);
}

Object *ShipTargeting::closestNPCInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject)
{
    ObjectVector closeObjects;
    allShipsInWorld(sharedObjectTemplateInterface, targetingObject, closeObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, closeObjects, isNPCShip);
}

Object *ShipTargeting::closestShipInWorldWithRelationShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject,
                                                          ActorAndTargetHaveReletionship function)
{
    ObjectVector resultObjects;
    allShipsWithRelationshipInWorld(sharedObjectTemplateInterface, targetingObject, function, resultObjects);
    return closestObjectFromListMeetingCriteria(sharedObjectTemplateInterface, targetingObject, resultObjects);
}

void ShipTargeting::sweepForShipsWithRelationship(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject,
                                                  ActorAndTargetHaveReletionship function, ObjectVector &resultObjects)
{
    ObjectVector closeObjects;
    sweepForCloseShips(sharedObjectTemplateInterface, targetingObject, closeObjects);
    for (ObjectVector::const_iterator ii = closeObjects.begin(); ii != closeObjects.end(); ++ii)
    {
        Object *const objectToTest = *ii;
        if (objectToTest && function(targetingObject, objectToTest))
            resultObjects.push_back(objectToTest);
    }
    sortObjects(resultObjects);
}

void ShipTargeting::sweepForShipsUnderDefinedReticle(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject,
                                                     float targetingFov, ObjectVector &resultObjects)
{
    ObjectVector closeObjects;
    sweepForCloseShips(sharedObjectTemplateInterface, targetingObject, closeObjects);

    const Vector targetingObject_w(targetingObject->getPosition_w());
    const Vector targetingObjectFramek_w(targetingObject->getObjectFrameK_w());
    const float halfOnScreenTargetFov = f(static_cast<double>(targetingFov) * 0.5);
    for (ObjectVector::const_iterator ii = closeObjects.begin(); ii != closeObjects.end(); ++ii)
    {
        Object *const objectToTest = *ii;
        if (objectToTest && objectToTest != targetingObject->getRootParent())
        {
            const float testDot = smallestDotToObject(sharedObjectTemplateInterface, objectToTest, targetingObject_w, targetingObjectFramek_w);
            if (std::acos(static_cast<double>(testDot)) < halfOnScreenTargetFov)   // the arccosine is compared unrounded
                resultObjects.push_back(objectToTest);
        }
    }
    sortObjects(resultObjects);
}

void ShipTargeting::allShipsWithRelationshipInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject,
                                                    ActorAndTargetHaveReletionship function, ObjectVector &resultObjects)
{
    const int tangibleListIndex = static_cast<int>(WOL_Tangible);
    const int numberOfTangibles = World::getNumberOfObjects(tangibleListIndex);
    for (int i = 0; i < numberOfTangibles; ++i)
    {
        Object *const objectToTest = const_cast<Object *>(World::getConstObject(tangibleListIndex, i));
        if (objectToTest && objectToTest != targetingObject->getRootParent() && sharedObjectTemplateInterface.isShipObject(objectToTest) &&
            function(targetingObject, objectToTest))
            resultObjects.push_back(objectToTest);
    }
    sortObjects(resultObjects);
}

void ShipTargeting::allShipsInWorldUnderDefinedReticle(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *const targetingObject,
                                                       float targetingFov, ObjectVector &resultObjects)
{
    const Vector targetingObject_w(targetingObject->getPosition_w());
    const Vector targetingObjectFramek_w(targetingObject->getObjectFrameK_w());
    const float halfOnScreenTargetFov = f(static_cast<double>(targetingFov) * 0.5);

    const int tangibleListIndex = static_cast<int>(WOL_Tangible);
    const int numberOfTangibles = World::getNumberOfObjects(tangibleListIndex);
    for (int i = 0; i < numberOfTangibles; ++i)
    {
        Object *const objectToTest = const_cast<Object *>(World::getConstObject(tangibleListIndex, i));
        if (objectToTest && objectToTest != targetingObject->getRootParent() && sharedObjectTemplateInterface.isShipObject(objectToTest))
        {
            const float testDot = smallestDotToObject(sharedObjectTemplateInterface, objectToTest, targetingObject_w, targetingObjectFramek_w);
            if (std::acos(static_cast<double>(testDot)) < halfOnScreenTargetFov)
                resultObjects.push_back(objectToTest);
        }
    }
    sortObjects(resultObjects);
}

Object *ShipTargeting::getNextTarget(const ObjectVector &objectList, const Object *const currentTarget)
{
    if (objectList.empty())
        return nullptr;

    if (!std::is_sorted(objectList.begin(), objectList.end()))
        UtilityDiag::warning("ShipTargeting::getNextTarget: objectList must be sorted");

    ObjectVector::const_iterator ii = std::lower_bound(objectList.begin(), objectList.end(), const_cast<Object *>(currentTarget));
    if (ii == objectList.end())
        return objectList.front();   // the current target is not in the list: the first object
    ++ii;
    if (ii == objectList.end())
        ii = objectList.begin();
    return *ii;
}

Object *ShipTargeting::getPreviousTarget(const ObjectVector &objectList, const Object *const currentTarget)
{
    if (objectList.empty())
        return nullptr;

    if (!std::is_sorted(objectList.begin(), objectList.end()))
        UtilityDiag::warning("ShipTargeting::getNextTarget: objectList must be sorted");   // sic, the original reuses the getNextTarget text

    ObjectVector::const_iterator ii = std::lower_bound(objectList.begin(), objectList.end(), const_cast<Object *>(currentTarget));
    if (ii == objectList.end())
        return objectList.front();
    if (ii == objectList.begin())
        ii = objectList.end();
    --ii;
    return *ii;
}
