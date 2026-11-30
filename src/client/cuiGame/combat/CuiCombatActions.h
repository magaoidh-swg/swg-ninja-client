// CuiCombatActions.h -- CuiCombatManager::install / remove and the twelve CuiActions of the combat manager (target cycling), over the real game classes.
//
//
//   install remove the CuiAction dispatcher (CuiCombatManager::CuiCombatManagerAction, vtable: 0 deleting destructor
//   1 performAction) the Game::SCENE_CHANGED Listener
//   the callback class the three callbacks (IncapacityChanged, LookAtTargetChanged, LookAtTargetLost)
//   the target predicates selectTargets the two choosers
//   acquireNearestTarget cycleGroupTarget the look-at history (previous / next / push)
//   the ship component target cycling setCombatTarget getCombatTarget the single player attack
//   the eight action stubs
//
// The twelve action ids and what they do (in the dispatcher's order)
//   cycleTargetInward  acquire(attackable, backward)  cycleTargetOutward  acquire(attackable, forward)
//   cycleTargetNext  look-at history, forward  cycleTargetPrev  look-at history, backward (rotates the list)
//   cycleTargetGroupPrev  cycleGroupTarget(-1)  cycleTargetGroupNext  cycleGroupTarget(+1)
//   cycleComponentTargetForward ship component, next slot  cycleComponentTargetBackward ship component, previous slot
//   cycleTargetsOutwardFriendly acquire(friendly creature, forward)  cycleTargetsInwardFriendly acquire(friendly creature, backward)
//   cycleTargetsOutwardAll  acquire(any creature, forward)  cycleTargetsInwardAll  acquire(any creature, backward)
// All of them move the LOOK-AT target of the player's creature (CreatureObject::setLookAtTarget, whose change callback sends the TargetUpdate controller message)
// the intended target (the "combattarget" / "combatuntarget" commands) only follows through CuiCombatManager::setLookAtTargetOfPlayer.
#ifndef SWG_CLIENT_CUIGAME_COMBAT_CUICOMBATACTIONS_H
#define SWG_CLIENT_CUIGAME_COMBAT_CUICOMBATACTIONS_H

#include "CachedNetworkId.h"
#include "CuiCombatManager.h"
#include "NetworkId.h"
#include "Vector.h"

#include <functional>
#include <string>
#include <vector>

class ClientObject;
class CreatureObject;
class Object;
class Sphere;
class TangibleObject;

class CuiCombatActions
{
public:
    // the twelve action ids
    enum { NumberOfActions = 12 };
    static const char *getActionId(int index);                           // 0 .. 11, in the order of CuiCombatManager::install

    // ---- the world seams (defaults: ClientWorld / Game / Camera) ------------------------------------------------------------------------------------
    struct World
    {
        // ClientWorld::findObjectsInRange
        std::function<void(const Vector &center, float radius, std::vector<Object *> &out)> findObjectsInRange;
        // the world frustum test of the current camera (Game::getCamera, Camera +0x1d8 volume); false without a camera
        std::function<bool(const Sphere &sphere)> isSphereVisible;
        // Game::getTargetingRange
        std::function<float()> getTargetingRange;
        // Game::isSpaceInterface
        std::function<bool()> isSpaceInterface;
    };
    static World &world();
    static void resetWorld();                                            // back to the defaults

    // ---- install / remove ---------------------------------------------------------------------------------------------------------------------------
    static void install();                                               // CuiManagerManager install step
    static void remove();                                                // CuiManagerManager remove step
    static bool isInstalled();
    // false when `id` is none of the twelve ids; true after the action ran
    static bool dispatch(const std::string &id);

    // ---- target predicates (the actor is the player, the target a candidate) -------------------------------------------------------------------------
    typedef bool (*Predicate)(const Object *actor, const Object *target);
    typedef const Object *(*Chooser)(const CuiCombatManager::TargetFinder &finder);

    static bool isTangibleFlagged(const ClientObject *object);                       // no caller in the image: tangible and pvp flag bit 0
    static bool isVisibleAttackTarget(const TangibleObject *object);
    static bool isTargetCreature(const Object *actor, const Object *target);         // any creature the player may target on screen
    static bool isTargetFriendlyCreature(const Object *actor, const Object *target); // such a creature that is neither attackable nor flagged as enemy
    static bool isTargetAttackable(const Object *actor, const Object *target);       // any targetable object that is attackable
    static const Object *chooseForward(const CuiCombatManager::TargetFinder &finder);   // nearest ahead of the look-at target, else the nearest
    static const Object *chooseBackward(const CuiCombatManager::TargetFinder &finder);  // nearest behind the look-at target, else the farthest

    // every object that is not the player's root parent and passes `predicate` goes to `finder`
    static void selectTargets(const Object *player, Predicate predicate, const std::vector<Object *> &objects, CuiCombatManager::TargetFinder &finder);
    // scan the targeting range around the player, choose, and make the choice the look-at target; the (new) look-at target
    static const CachedNetworkId &acquireNearestTarget(Predicate predicate, Chooser chooser);
    // the index arithmetic, without the world: the index of the member to select, or -1; `members` are the ids of the group in order, `exists` answers whether
    // the member's object is in the world.  The leader (index 0) is never chosen.
    static int chooseGroupMember(const std::vector<NetworkId> &members, const NetworkId &lookAt, const NetworkId &self, int step,
                                 const std::function<bool(const NetworkId &)> &exists);
    // the next (+1) / previous (-1) member of the player's group that exists; the look-at target
    static const CachedNetworkId &cycleGroupTarget(int step);

    // the look-at history (a list of 10 ids)
    static const CachedNetworkId &cycleTargetsPrevious();
    static const CachedNetworkId &cycleTargetsNext();
    static void pushTargetHistory();
    static std::vector<NetworkId> getTargetHistory();                                // the list, front to back (test access)
    static void clearTargetHistory();                                                // test access (the original never clears the list)
    static void setTargetHistory(const std::vector<NetworkId> &ids);                // test access
    enum { MaxTargetHistory = 10 };

    // ---- ship component targeting ---------------------------------------------------------------------------------------------------------------------
    static void cycleComponentTargetForward();
    static void cycleComponentTargetBackward();

    // ---- small accessors ------------------------------------------------------------------------------------------------------------------------------
    static void setCombatTarget(const NetworkId &id);                                // CreatureObject::setLookAtTarget of the player creature
    static const CachedNetworkId &getCombatTarget();                                 // the look-at target of the player creature, the invalid id without one
    static bool singlePlayerAttack(const NetworkId &target);                         // the body of the client side "attack" command

    // state the install resets (nothing in the original reads them)
    static unsigned int getCombatQueueSequenceId();
    static const CachedNetworkId &getLastTargetedIdInQueue();

    // the callbacks (test access: they run when the creature transceivers emit)
    static void onIncapacityChanged(const CreatureObject &creature);
    static void onLookAtTargetChanged(const CreatureObject &creature);
    static void onLookAtTargetLost(const CreatureObject &creature);
};

#endif
