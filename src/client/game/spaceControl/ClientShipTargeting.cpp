// ClientShipTargeting.cpp -- see ClientShipTargeting.h.
#include "ClientShipTargeting.h"

#include "ShipObject.h"   // first: ShipBitArray.h needs std::numeric_limits<>::max() before windows.h defines the max macro

#include "Callback.h"
#include "Camera.h"
#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "ExitChain.h"
#include "Game.h"
#include "GroupObject.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "SharedObjectTemplateInterface.h"
#include "SpaceControlExternals.h"
#include "TangibleObject.h"
#include "Watcher.h"

#include <algorithm>
#include <set>
#include <vector>

namespace
{
    // The ClientSharedObjectTemplateInterface belongs to the space managers package; the four
    // slots are one liners over the Object / ShipObject, reproduced here privately until that package binds its class.
    //   getSharedTemplate: the object's template (Object +0x10)
    //   isShipObject: object->asClientObject->asShipObject != 0
    //   getShipChassisType: the ship's chassis type, 0 for a non ship
    //   getShipComponentCrc: the ship's component crc of the slot, 0 for a non ship
    class TargetingTemplateInterface : public SharedObjectTemplateInterface
    {
    public:
        virtual SharedObjectTemplate const *getSharedTemplate(Object const *object) const
        {
            return reinterpret_cast<SharedObjectTemplate const *>(object->getObjectTemplate());
        }
        virtual bool isShipObject(Object const *object) const { return asShip(object) != 0; }
        virtual uint32_t getShipChassisType(Object const *object) const
        {
            const ShipObject *const ship = asShip(object);
            return ship ? ship->getChassisType() : 0;
        }
        virtual uint32_t getShipComponentCrc(Object const *object, int chassisSlot) const
        {
            const ShipObject *const ship = asShip(object);
            return ship ? ship->getComponentCrc(chassisSlot) : 0;
        }

    private:
        static const ShipObject *asShip(const Object *object)
        {
            if (!object)
                return 0;
            const ClientObject *const clientObject = object->asClientObject();
            return clientObject ? clientObject->asShipObject() : 0;
        }
    };

    const TargetingTemplateInterface &sharedObjectTemplateInterface()
    {
        static const TargetingTemplateInterface s_interface;
        return s_interface;
    }

    // the receiver keeps the preference value and re-reads it when the preference changes
    class OnScreenVariableReticlePercentageOfScreen : public CallbackReceiver
    {
    public:
        OnScreenVariableReticlePercentageOfScreen() : m_value(SpaceControlExternals::preferences().variableTargetingReticlePercentage) {}
        virtual ~OnScreenVariableReticlePercentageOfScreen() {}
        float getValue() const { return m_value; }
        virtual void performCallback() { m_value = SpaceControlExternals::preferences().variableTargetingReticlePercentage; }

    private:
        float m_value;   // +4
    };

    OnScreenVariableReticlePercentageOfScreen *s_onScreenVariableReticlePercentageOfScreen = 0;
    bool s_variableReticleActive = false;
    ConstWatcher<Object> s_lastAttacker;

    bool alwaysTrueRelationship(const Object *, const Object *) { return true; }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// the namespace install inlined
void ClientShipTargeting::install()
{
    s_onScreenVariableReticlePercentageOfScreen = new OnScreenVariableReticlePercentageOfScreen;   // operator new(8)
    ExitChain::add(&ClientShipTargeting::remove, "ClientShipTargetingNamespace::remove");
}

void ClientShipTargeting::remove()
{
    delete s_onScreenVariableReticlePercentageOfScreen;
    s_onScreenVariableReticlePercentageOfScreen = 0;
}

void ClientShipTargeting::activateVariableReticle(bool active)
{
    if (s_variableReticleActive != active)
    {
        if (s_onScreenVariableReticlePercentageOfScreen)
        {
            if (active)
                SpaceControlExternals::variableTargetingReticlePercentageCallback().attachReceiver(*s_onScreenVariableReticlePercentageOfScreen);
            else
                SpaceControlExternals::variableTargetingReticlePercentageCallback().detachReceiver(*s_onScreenVariableReticlePercentageOfScreen);
        }
        s_variableReticleActive = active;
    }
}

float ClientShipTargeting::getVariableReticlePercentageOfScreen()
{
    return s_onScreenVariableReticlePercentageOfScreen ? s_onScreenVariableReticlePercentageOfScreen->getValue() : SpaceControlExternals::preferences().variableTargetingReticlePercentage;
}

// the target is a tangible object that is flagged as an enemy
bool ClientShipTargeting::actorAndTargetAreEnemies(const Object *, const Object *target)
{
    if (target)
    {
        const ClientObject *const clientObject = target->asClientObject();             // vtable +0x40
        if (clientObject)
        {
            const TangibleObject *const tangibleObject = clientObject->asTangibleObject();   // vtable +0x6c
            if (tangibleObject)
                return tangibleObject->isEnemyFlagSet();
        }
    }
    return false;
}

bool ClientShipTargeting::actorAndTargetAreFriends(const Object *actor, const Object *target)
{
    return !actorAndTargetAreEnemies(actor, target);
}

bool ClientShipTargeting::actorAndTargetAreEnemiesAndTargetIsPlayer(const Object *actor, const Object *target)
{
    if (actorAndTargetAreEnemies(actor, target))
        return ShipTargeting::isPlayerShip(sharedObjectTemplateInterface(), target);
    return false;
}

bool ClientShipTargeting::actorAndTargetAreFriendsAndTargetIsPlayer(const Object *actor, const Object *target)
{
    if (actorAndTargetAreFriends(actor, target))
        return ShipTargeting::isPlayerShip(sharedObjectTemplateInterface(), target);
    return false;
}

GroupObject *ClientShipTargeting::getPlayerGroupObject()
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return 0;
    return static_cast<GroupObject *>(player->getGroup().getObject());
}

// the vertical field of view times the reticle percentage (0.5 without a camera)
float ClientShipTargeting::getOnScreenTargetFov()
{
    if (Object *const cameraObject = Game::getCamera())
    {
        const Camera *const camera = static_cast<const Camera *>(cameraObject);
        return static_cast<float>(static_cast<double>(getVariableReticlePercentageOfScreen()) * camera->getVerticalFieldOfView());   // +0x104
    }
    return 0.5f;
}

// the defect is the original's: only a ship that is ALREADY in the set is appended, so nothing ever is
void ClientShipTargeting::gatherUniqueShipsFromGroup(const GroupObject *group, std::vector<NetworkId> &ships, const NetworkId &toIgnore)
{
    std::set<NetworkId> uniqueSet;
    const GroupObject::GroupMemberVector &members = group->getGroupMembers();
    for (GroupObject::GroupMemberVector::const_iterator i = members.begin(); i != members.end(); ++i)
    {
        if (i->first != toIgnore)
        {
            const NetworkId &shipId = group->getShipFromMember(i->first);
            if (uniqueSet.find(shipId) != uniqueSet.end())
            {
                ships.push_back(shipId);
                uniqueSet.insert(shipId);
            }
        }
    }
}

Object *ClientShipTargeting::closestShip(const Object *targetingObject) { return ShipTargeting::closestShipInWorld(sharedObjectTemplateInterface(), targetingObject); }
Object *ClientShipTargeting::closestCapShip(const Object *targetingObject) { return ShipTargeting::closestCapShipInWorld(sharedObjectTemplateInterface(), targetingObject); }
Object *ClientShipTargeting::closestUnderReticle(const Object *targetingObject) { return ShipTargeting::closestUnderReticleInWorld(sharedObjectTemplateInterface(), targetingObject); }
Object *ClientShipTargeting::closestPlayer(const Object *targetingObject) { return ShipTargeting::closestPlayerInWorld(sharedObjectTemplateInterface(), targetingObject); }
Object *ClientShipTargeting::closestNPC(const Object *targetingObject) { return ShipTargeting::closestNPCInWorld(sharedObjectTemplateInterface(), targetingObject); }
Object *ClientShipTargeting::closestEnemy(const Object *targetingObject)
{
    return ShipTargeting::closestShipInWorldWithRelationShip(sharedObjectTemplateInterface(), targetingObject, &ClientShipTargeting::actorAndTargetAreEnemies);
}
Object *ClientShipTargeting::closestEnemyPlayer(const Object *targetingObject)
{
    return ShipTargeting::closestShipInWorldWithRelationShip(sharedObjectTemplateInterface(), targetingObject, &ClientShipTargeting::actorAndTargetAreEnemiesAndTargetIsPlayer);
}
Object *ClientShipTargeting::closestFriend(const Object *targetingObject)
{
    return ShipTargeting::closestShipInWorldWithRelationShip(sharedObjectTemplateInterface(), targetingObject, &ClientShipTargeting::actorAndTargetAreFriends);
}
Object *ClientShipTargeting::closestFriendPlayer(const Object *targetingObject)
{
    return ShipTargeting::closestShipInWorldWithRelationShip(sharedObjectTemplateInterface(), targetingObject, &ClientShipTargeting::actorAndTargetAreFriendsAndTargetIsPlayer);
}

namespace
{
    // the ten next / previous variants differ in the relationship predicate and the direction only
    typedef bool (*Relationship)(const Object *, const Object *);
}

#define SWG_TARGET_CYCLE(functionName, relationship, direction, address)                                                                                           \
    Object *ClientShipTargeting::functionName(const Object *targetingObject, const Object *currentTarget)                                                          \
    {                                                                                                                                                              \
        ShipTargeting::ObjectVector resultObjects;                                                                                                                 \
        ShipTargeting::allShipsWithRelationshipInWorld(sharedObjectTemplateInterface(), targetingObject, relationship, resultObjects);                            \
        return ShipTargeting::direction(resultObjects, currentTarget);                                                                                             \
    }   /* address */

SWG_TARGET_CYCLE(getNextAnything, &alwaysTrueRelationship, getNextTarget, 0x5845d0)
SWG_TARGET_CYCLE(getPreviousAnything, &alwaysTrueRelationship, getPreviousTarget, 0x584680)
SWG_TARGET_CYCLE(getNextFriendly, &ClientShipTargeting::actorAndTargetAreFriends, getNextTarget, 0x584730)
SWG_TARGET_CYCLE(getPreviousFriendly, &ClientShipTargeting::actorAndTargetAreFriends, getPreviousTarget, 0x5847e0)
SWG_TARGET_CYCLE(getNextEnemy, &ClientShipTargeting::actorAndTargetAreEnemies, getNextTarget, 0x584890)
SWG_TARGET_CYCLE(getPreviousEnemy, &ClientShipTargeting::actorAndTargetAreEnemies, getPreviousTarget, 0x584940)
SWG_TARGET_CYCLE(getNextFriendlyPlayer, &ClientShipTargeting::actorAndTargetAreFriendsAndTargetIsPlayer, getNextTarget, 0x5849f0)
SWG_TARGET_CYCLE(getPreviousFriendlyPlayer, &ClientShipTargeting::actorAndTargetAreFriendsAndTargetIsPlayer, getPreviousTarget, 0x584aa0)
SWG_TARGET_CYCLE(getNextEnemyPlayer, &ClientShipTargeting::actorAndTargetAreEnemiesAndTargetIsPlayer, getNextTarget, 0x584b50)
SWG_TARGET_CYCLE(getPreviousEnemyPlayer, &ClientShipTargeting::actorAndTargetAreEnemiesAndTargetIsPlayer, getPreviousTarget, 0x584c00)

#undef SWG_TARGET_CYCLE

// (int)((float)viewportHeight * reticlePercentage * 0.5), 1 without a camera
int ClientShipTargeting::getOnScreenVariableReticleRadius()
{
    if (Object *const cameraObject = Game::getCamera())
    {
        const Camera *const camera = static_cast<const Camera *>(cameraObject);
        const double diameter = static_cast<double>(camera->getViewportHeight()) * getVariableReticlePercentageOfScreen();   // +0xec
        return static_cast<int>(diameter * 0.5);   // __ftol
    }
    return 1;
}

Object *ClientShipTargeting::getNextTargetOnScreenUnderVariableReticle(const Object *targetingObject, const Object *currentTarget)
{
    ShipTargeting::ObjectVector objectsInFov;
    ShipTargeting::allShipsInWorldUnderDefinedReticle(sharedObjectTemplateInterface(), targetingObject, getOnScreenTargetFov(), objectsInFov);
    return ShipTargeting::getNextTarget(objectsInFov, currentTarget);
}

Object *ClientShipTargeting::getPreviousTargetOnScreenUnderVariableReticle(const Object *targetingObject, const Object *currentTarget)
{
    ShipTargeting::ObjectVector objectsInFov;
    ShipTargeting::allShipsInWorldUnderDefinedReticle(sharedObjectTemplateInterface(), targetingObject, getOnScreenTargetFov(), objectsInFov);
    return ShipTargeting::getPreviousTarget(objectsInFov, currentTarget);
}

Object *ClientShipTargeting::getGroupLeader(const Object *)
{
    GroupObject *const group = getPlayerGroupObject();
    if (!group)
        return 0;
    const NetworkId &leaderId = group->getLeader();
    if (CreatureObject *const player = Game::getPlayerCreature())
    {
        if (player->getNetworkId() == leaderId)
            return 0;
    }
    return NetworkIdManager::getObjectById(group->getShipFromMember(leaderId));
}

Object *ClientShipTargeting::getNextGroupMember(const Object *targetingObject, const Object *currentTarget)
{
    GroupObject *const group = getPlayerGroupObject();
    if (!group)
        return 0;
    const GroupObject::GroupMemberVector &members = group->getGroupMembers();

    if (currentTarget)
    {
        // the next ship of the group that is not the player's
        CreatureObject *const player = Game::getPlayerCreature();
        std::vector<NetworkId> otherShips;
        gatherUniqueShipsFromGroup(group, otherShips, player ? player->getNetworkId() : NetworkId::cms_invalid);
        std::vector<NetworkId>::const_iterator found = std::find(otherShips.begin(), otherShips.end(), currentTarget->getNetworkId());
        if (found != otherShips.end())
        {
            std::vector<NetworkId>::const_iterator next = found + 1;
            if (next == otherShips.end())
                next = otherShips.begin();
            return NetworkIdManager::getObjectById(*next);
        }
    }

    // nobody of the group was targeted: the leader, else the second member
    if (Object *const leader = getGroupLeader(targetingObject))
        return leader;
    GroupObject::GroupMemberVector::const_iterator second = members.begin();
    if (second != members.end())
        ++second;
    if (second != members.end())
        return NetworkIdManager::getObjectById(group->getShipFromMember(second->first));
    return 0;
}

Object *ClientShipTargeting::getPreviousGroupMember(const Object *targetingObject, const Object *currentTarget)
{
    GroupObject *const group = getPlayerGroupObject();
    if (!group)
        return 0;
    const GroupObject::GroupMemberVector &members = group->getGroupMembers();

    if (currentTarget)
    {
        CreatureObject *const player = Game::getPlayerCreature();
        std::vector<NetworkId> otherShips;
        gatherUniqueShipsFromGroup(group, otherShips, player ? player->getNetworkId() : NetworkId::cms_invalid);
        std::vector<NetworkId>::const_iterator found = std::find(otherShips.begin(), otherShips.end(), currentTarget->getNetworkId());
        if (found != otherShips.end())
        {
            if (found == otherShips.begin())
                found = otherShips.end();
            return NetworkIdManager::getObjectById(*(found - 1));
        }
    }

    // the leader, else the last member
    if (Object *const leader = getGroupLeader(targetingObject))
        return leader;
    if (!members.empty())
        return NetworkIdManager::getObjectById(group->getShipFromMember(members.back().first));
    return 0;
}

void ClientShipTargeting::onPlayerShipHit(const Object *attacker)
{
    s_lastAttacker = attacker;
    CreatureObject *const player = Game::getPlayerCreature();
    if (attacker && player)
    {
        // a pilot / gunner without a target targets whoever hit the ship
        if (player->getLookAtTarget() == NetworkId::cms_invalid && player->getSeatType() != 0)
            player->setLookAtTarget(CachedNetworkId(attacker->getNetworkId()));
    }
}

const Object *ClientShipTargeting::getLastAttacker()
{
    return s_lastAttacker.getPointer();
}

void ClientShipTargeting::handleSpaceTargetMessage(int message, Object *targetingObject, CreatureObject *player)
{
    if (!targetingObject || !player)
        return;

    Object *target = 0;
    const Object *const current = player->getLookAtTarget().getObject();
    switch (message)
    {
    case 0x409: target = closestShip(targetingObject); break;
    case 0x40a: target = closestCapShip(targetingObject); break;
    case 0x40b: target = closestUnderReticle(targetingObject); break;
    case 0x40c: target = getNextFriendly(targetingObject, current); break;
    case 0x40d: target = getPreviousFriendly(targetingObject, current); break;
    case 0x40e: target = getNextEnemy(targetingObject, current); break;
    case 0x40f: target = getPreviousEnemy(targetingObject, current); break;
    case 0x414: target = getNextTargetOnScreenUnderVariableReticle(targetingObject, current); break;
    case 0x415: target = getPreviousTargetOnScreenUnderVariableReticle(targetingObject, current); break;
    case 0x416: target = closestPlayer(targetingObject); break;
    case 0x417: target = closestNPC(targetingObject); break;
    case 0x41f: target = const_cast<Object *>(getLastAttacker()); break;
    case 0x420: target = closestEnemy(targetingObject); break;
    case 0x421: target = closestEnemyPlayer(targetingObject); break;
    case 0x422: target = closestFriend(targetingObject); break;
    case 0x423: target = closestFriendPlayer(targetingObject); break;
    case 0x424: target = getNextFriendlyPlayer(targetingObject, current); break;
    case 0x425: target = getPreviousFriendlyPlayer(targetingObject, current); break;
    case 0x426: target = getNextEnemyPlayer(targetingObject, current); break;
    case 0x427: target = getPreviousEnemyPlayer(targetingObject, current); break;
    case 0x428: target = getGroupLeader(targetingObject); break;
    case 0x429: target = getNextGroupMember(targetingObject, current); break;
    case 0x42a: target = getPreviousGroupMember(targetingObject, current); break;
    case 0x430: target = getNextAnything(targetingObject, current); break;
    case 0x431: target = getPreviousAnything(targetingObject, current); break;
    default: return;
    }
    if (target)
        player->setLookAtTarget(CachedNetworkId(target->getNetworkId()));
}
