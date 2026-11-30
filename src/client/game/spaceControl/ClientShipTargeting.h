// ClientShipTargeting.h -- the client side ship targeting: the shared ShipTargeting algorithms (src/shared/game/space) with the client's relationship
// predicates (enemy / friend / player), the variable reticle size of the on screen target pick and the group member cycling.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_CLIENTSHIPTARGETING_H
#define SWG_CLIENT_GAME_SPACECONTROL_CLIENTSHIPTARGETING_H

#include "ShipTargeting.h"

class CreatureObject;
class GroupObject;
class NetworkId;

class ClientShipTargeting : public ShipTargeting
{
public:
    static void install();
    static void remove();
    static void activateVariableReticle(bool active);

    static Object *closestShip(const Object *targetingObject);
    static Object *closestCapShip(const Object *targetingObject);
    static Object *closestUnderReticle(const Object *targetingObject);
    static Object *closestPlayer(const Object *targetingObject);
    static Object *closestNPC(const Object *targetingObject);
    static Object *closestEnemy(const Object *targetingObject);
    static Object *closestEnemyPlayer(const Object *targetingObject);
    static Object *closestFriend(const Object *targetingObject);
    static Object *closestFriendPlayer(const Object *targetingObject);

    static Object *getNextAnything(const Object *targetingObject, const Object *currentTarget);
    static Object *getPreviousAnything(const Object *targetingObject, const Object *currentTarget);
    static Object *getNextFriendly(const Object *targetingObject, const Object *currentTarget);
    static Object *getPreviousFriendly(const Object *targetingObject, const Object *currentTarget);
    static Object *getNextEnemy(const Object *targetingObject, const Object *currentTarget);
    static Object *getPreviousEnemy(const Object *targetingObject, const Object *currentTarget);
    static Object *getNextFriendlyPlayer(const Object *targetingObject, const Object *currentTarget);
    static Object *getPreviousFriendlyPlayer(const Object *targetingObject, const Object *currentTarget);
    static Object *getNextEnemyPlayer(const Object *targetingObject, const Object *currentTarget);
    static Object *getPreviousEnemyPlayer(const Object *targetingObject, const Object *currentTarget);

    static int getOnScreenVariableReticleRadius();
    static Object *getNextTargetOnScreenUnderVariableReticle(const Object *targetingObject, const Object *currentTarget);
    static Object *getPreviousTargetOnScreenUnderVariableReticle(const Object *targetingObject, const Object *currentTarget);

    static Object *getGroupLeader(const Object *targetingObject);
    static Object *getNextGroupMember(const Object *targetingObject, const Object *currentTarget);
    static Object *getPreviousGroupMember(const Object *targetingObject, const Object *currentTarget);

    static void onPlayerShipHit(const Object *attacker);
    static const Object *getLastAttacker();

    // a space targeting input message of the seated player (0x409 .. 0x431) picks a target and makes it the player's look-at target
    static void handleSpaceTargetMessage(int message, Object *targetingObject, CreatureObject *player);

    // the pieces the tests reach
    static bool actorAndTargetAreEnemies(const Object *actor, const Object *target);
    static bool actorAndTargetAreFriends(const Object *actor, const Object *target);
    static bool actorAndTargetAreEnemiesAndTargetIsPlayer(const Object *actor, const Object *target);
    static bool actorAndTargetAreFriendsAndTargetIsPlayer(const Object *actor, const Object *target);
    static GroupObject *getPlayerGroupObject();
    static float getOnScreenTargetFov();
    static void gatherUniqueShipsFromGroup(const GroupObject *group, std::vector<NetworkId> &ships, const NetworkId &toIgnore);
    static float getVariableReticlePercentageOfScreen();    // the receiver's value

private:
    ClientShipTargeting();
};

#endif
