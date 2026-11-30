// ShipTargeting.h -- picks ship targets for a targeting object: the closest ship, the ship closest to the reticle centre, the closest player / NPC /
// capital ship, ships in a field of view, and target cycling through a pointer sorted list.
//
#ifndef SWG_SHARED_GAME_SPACE_SHIPTARGETING_H
#define SWG_SHARED_GAME_SPACE_SHIPTARGETING_H

#include "Capsule.h"
#include "ShipComponentAttachmentManager.h"

#include <vector>

class Object;
class SharedObjectTemplateInterface;

class ShipTargeting
{
public:
    typedef std::vector<Object *> ObjectVector;
    typedef bool (*ActorAndTargetHaveReletionship)(const Object *actor, const Object *target);

    // the owners of all the physical colliders that touch the capsule (CollisionWorld database query)
    typedef void (*CapsuleQueryFunction)(const Capsule &capsule_w, ObjectVector &owners);
    static void setCapsuleQuery(CapsuleQueryFunction function);

    static bool isPlayerShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *object);
    static bool isNPCShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *object);
    static bool isCapShipOrSpaceStation(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *object);

protected:
    // must return true if the object passes the test
    typedef bool (*TestObjectCriteriaFunction)(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *object);

    static Object *closestObjectFromListMeetingCriteria(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject,
                                                        ObjectVector &toTestAgainst, TestObjectCriteriaFunction testFunction = 0);
    static Object *sweepForClosestShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *sweepForClosestCapShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *sweepForClosestUnderReticle(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *sweepForClosestPlayer(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *sweepForClosestNPC(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *sweepForClosestShipWithRelationShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject,
                                                       ActorAndTargetHaveReletionship function);
    static Object *closestShipInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *closestCapShipInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *closestUnderReticleInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *closestPlayerInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *closestNPCInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject);
    static Object *closestShipInWorldWithRelationShip(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject,
                                                      ActorAndTargetHaveReletionship function);
    static void sweepForShipsWithRelationship(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject,
                                              ActorAndTargetHaveReletionship function, ObjectVector &resultObjects);
    static void sweepForShipsUnderDefinedReticle(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject,
                                                 float targetingFov, ObjectVector &resultObjects);
    static void allShipsWithRelationshipInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject,
                                                ActorAndTargetHaveReletionship function, ObjectVector &resultObjects);
    static void allShipsInWorldUnderDefinedReticle(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject,
                                                   float targetingFov, ObjectVector &resultObjects);
    static Object *getNextTarget(const ObjectVector &objectList, const Object *currentTarget);
    static Object *getPreviousTarget(const ObjectVector &objectList, const Object *currentTarget);

    // the helpers of the original's anonymous namespace, exposed for the tests
    static void sweepForCloseShips(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject, ObjectVector &closeObjects);
    static void allShipsInWorld(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *targetingObject, ObjectVector &resultObjects);
    static void getAllAttachmentHardpoints(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *object,
                                           ShipComponentAttachmentManager::HardpointVector &hardpoints);
    static float smallestDistanceToObject(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *object, const Vector &targetingObject_w);
    static float smallestDotToObject(const SharedObjectTemplateInterface &sharedObjectTemplateInterface, const Object *object, const Vector &targetingObject_w,
                                     const Vector &targetingObjectFramek_w);

private:
    ShipTargeting();
    ShipTargeting(const ShipTargeting &);
    ShipTargeting &operator=(const ShipTargeting &);
};

#endif
