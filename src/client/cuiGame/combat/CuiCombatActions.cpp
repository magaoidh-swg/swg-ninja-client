// CuiCombatActions.cpp -- see CuiCombatActions.h.
#include "CuiCombatActions.h"

#include "Camera.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "ConfigClientUserInterface.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiSystemMessageManager.h"
#include "DebugFlags.h"
#include "Game.h"
#include "GroupObject.h"
#include "LocalMachineOptionManager.h"
#include "Message.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "Receiver.h"
#include "ShipObject.h"
#include "Sphere.h"
#include "StringId.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "Volume.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <list>
#include <memory>
#include <set>

namespace
{
    // the twelve ids in the order CuiCombatManager::install registers them
    const char *const cs_actionIds[CuiCombatActions::NumberOfActions] = {
        "cycleTargetInward",
        "cycleTargetOutward",
        "cycleTargetNext",
        "cycleTargetPrev",
        "cycleTargetGroupNext",
        "cycleTargetGroupPrev",
        "cycleComponentTargetForward",
        "cycleComponentTargetBackward",
        "cycleTargetsOutwardFriendly",
        "cycleTargetsInwardFriendly",
        "cycleTargetsOutwardAll",
        "cycleTargetsInwardAll"
    };

    const char *const cs_sceneChanged = "Game::SCENE_CHANGED";   // s_EGame__SCENE_CHANGED_01868a53 + 1

    std::set<std::string> s_unimplemented;

    void unimplemented(const char *what)
    {
        if (s_unimplemented.insert(what).second)
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }

    CuiCombatActions::World s_world;
    bool s_worldInitialised = false;

    CuiCombatActions::World defaultWorld()
    {
        CuiCombatActions::World w;
        w.findObjectsInRange = [](const Vector &center, float radius, std::vector<Object *> &out) { ClientWorld::findObjectsInRange(center, radius, out); };
        w.isSphereVisible = [](const Sphere &sphere) -> bool
        {
            const Camera *const camera = dynamic_cast<const Camera *>(Game::getCamera());
            return camera && camera->getWorldFrustumVolume().intersects(sphere);
        };
        w.getTargetingRange = []() { return Game::getTargetingRange(); };
        w.isSpaceInterface = []() { return Game::isSpaceInterface(); };
        return w;
    }

    // the look-at history (a std::list of CachedNetworkId)
    std::list<CachedNetworkId> &history()
    {
        static std::list<CachedNetworkId> s_list;
        return s_list;
    }

    const CachedNetworkId &invalidId()
    {
        static const CachedNetworkId s_invalid;
        return s_invalid;
    }

    unsigned int s_combatQueueSequenceId = 0;
    CachedNetworkId s_lastTargetedIdInQueue;
    bool s_installed = false;
    bool s_flagRegistered = false;

    // CuiCombatManagerNamespace::Listener.  CuiCombatManager::reset is an empty function in the original.
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver() { connectToMessage(cs_sceneChanged); }
        virtual ~Listener() {}
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            if (message.isType(cs_sceneChanged))                                                              // *(message + 4)
                CuiCombatManager::reset();
        }
    };

    // CuiCombatManagerNamespace::MyCallback: the owner of the three message callbacks (the original keeps the three OwnedTransceivers in the vector
    // one allocation of 0x44 bytes each, and compares the callback of each at remove time; a Callback deletes its receivers the same way)
    class MyCallback : public MessageDispatch::Callback
    {
    public:
        void onIncapacityChanged(const CreatureObject &creature) { CuiCombatActions::onIncapacityChanged(creature); }
        void onLookAtTargetChanged(const CreatureObject &creature) { CuiCombatActions::onLookAtTargetChanged(creature); }
        void onLookAtTargetLost(const CreatureObject &creature) { CuiCombatActions::onLookAtTargetLost(creature); }
    };

    // CuiCombatManager::CuiCombatManagerAction
    class CuiCombatManagerAction : public CuiAction
    {
    public:
        virtual ~CuiCombatManagerAction() {}
        virtual bool performAction(const std::string &id, const Unicode::String &) const { return CuiCombatActions::dispatch(id); }
    };

    Listener *s_listener = nullptr;
    MyCallback *s_callback = nullptr;                                // the three receivers
    CuiCombatManagerAction *s_action = nullptr;

}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the seams

CuiCombatActions::World &CuiCombatActions::world()
{
    if (!s_worldInitialised)
    {
        s_world = defaultWorld();
        s_worldInitialised = true;
    }
    return s_world;
}

void CuiCombatActions::resetWorld()
{
    s_world = defaultWorld();
    s_worldInitialised = true;
}

const char *CuiCombatActions::getActionId(int index) { return (index >= 0 && index < NumberOfActions) ? cs_actionIds[index] : nullptr; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// predicates

// param->asTangibleObject (vtable +0x70) then its vtable +0xa0 (getPvpFlags) & 1
bool CuiCombatActions::isTangibleFlagged(const ClientObject *object)
{
    if (!object)
        return false;
    const TangibleObject *const tangible = object->asTangibleObject();
    if (!tangible)
        return false;
    return (tangible->getPvpFlags() & 1u) != 0;
}

bool CuiCombatActions::isVisibleAttackTarget(const TangibleObject *object)
{
    const CreatureObject *const player = Game::getPlayerCreature();
    if (!player || !object)
        return false;
    if (player->getLookAtTarget().getNetworkId() == object->getNetworkId())                                   // already the look-at target
        return false;
    if (static_cast<const Object *>(object) == static_cast<const Object *>(player))
        return false;
    if (!object->isTargettable())                                                                             // vtable +0x84
        return false;
    if (const ShipObject *const ship = object->asShipObject())                                                // vtable +0x74
        if (ship->getPilot() == player)
            return false;
    if (const CreatureObject *const creature = object->asCreatureObject())                                    // vtable +0x5c
        if (creature->isDead())                                                                               // posture 14
            return false;
    if (world().isSpaceInterface && world().isSpaceInterface())                                               // no frustum test in space
        return true;
    if (!world().isSphereVisible)
    {
        unimplemented("CuiCombatActions::isVisibleAttackTarget: the camera frustum test (Game::getCamera) is not bound");
        return false;
    }
    const Sphere sphere(object->getAppearanceSphereCenter_w(), object->getAppearanceSphereRadius());
    return world().isSphereVisible(sphere);
}

namespace
{
    const TangibleObject *tangibleOf(const Object *target)
    {
        if (!target)
            return nullptr;
        const ClientObject *const client = target->asClientObject();                                          // vtable +0x40
        return client ? client->asTangibleObject() : nullptr;                                                 // vtable +0x6c
    }
}

bool CuiCombatActions::isTargetCreature(const Object *, const Object *target)
{
    const TangibleObject *const tangible = tangibleOf(target);
    if (!tangible)
        return false;
    if (!isVisibleAttackTarget(tangible))
        return false;
    return tangible->asCreatureObject() != nullptr;
}

bool CuiCombatActions::isTargetFriendlyCreature(const Object *actor, const Object *target)
{
    if (!isTargetCreature(actor, target))
        return false;
    const TangibleObject *const tangible = tangibleOf(target);
    if (!tangible)
        return false;
    if (tangible->isAttackable())
        return false;
    return !tangible->isEnemyFlagSet();
}

bool CuiCombatActions::isTargetAttackable(const Object *, const Object *target)
{
    const TangibleObject *const tangible = tangibleOf(target);
    if (!tangible)
        return false;
    return isVisibleAttackTarget(tangible) && tangible->isAttackable();
}

const Object *CuiCombatActions::chooseForward(const CuiCombatManager::TargetFinder &finder)
{
    return static_cast<const Object *>(CuiCombatManager::chooseForward(finder));
}

const Object *CuiCombatActions::chooseBackward(const CuiCombatManager::TargetFinder &finder)
{
    return static_cast<const Object *>(CuiCombatManager::chooseBackward(finder));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// selection

void CuiCombatActions::selectTargets(const Object *player, Predicate predicate, const std::vector<Object *> &objects, CuiCombatManager::TargetFinder &finder)
{
    if (!player || !predicate)
        return;
    std::vector<CuiCombatManager::ObjectHandle> handles;
    handles.reserve(objects.size());
    for (std::vector<Object *>::const_iterator i = objects.begin(); i != objects.end(); ++i)
        handles.push_back(static_cast<const Object *>(*i));
    CuiCombatManager::SelectionAccess access;
    access.getRootParent = [](CuiCombatManager::ObjectHandle h) -> CuiCombatManager::ObjectHandle { return static_cast<const Object *>(h)->getRootParent(); };
    access.getWorldPosition = [](CuiCombatManager::ObjectHandle h, float out[3])
    {
        const Vector position = static_cast<const Object *>(h)->getTransform_o2w().getPosition_p();                                                       // +0xc / +0x1c / +0x2c
        out[0] = position.x;
        out[1] = position.y;
        out[2] = position.z;
    };
    CuiCombatManager::selectTargets(static_cast<const Object *>(player),
                                    [predicate](CuiCombatManager::ObjectHandle actor, CuiCombatManager::ObjectHandle target) { return predicate(static_cast<const Object *>(actor), static_cast<const Object *>(target)); },
                                    handles, finder, access);
}

const CachedNetworkId &CuiCombatActions::acquireNearestTarget(Predicate predicate, Chooser chooser)
{
    if (!predicate || !chooser)
        return invalidId();
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return invalidId();

    const Vector center = player->getTransform_o2w().getPosition_p();
    const float range = world().getTargetingRange ? world().getTargetingRange() : 0.0f;
    std::vector<Object *> objects;
    if (world().findObjectsInRange)
        world().findObjectsInRange(center, range, objects);
    else
        unimplemented("CuiCombatActions::acquireNearestTarget: ClientWorld::findObjectsInRange is not bound");

    const Object *const reference = player->getLookAtTarget().getObject();
    CuiCombatManager::TargetFinder finder(static_cast<const Object *>(player), reference);
    selectTargets(player, predicate, objects, finder);
    const Object *const chosen = chooser(finder);
    if (chosen)
        player->setLookAtTarget(CachedNetworkId(chosen->getNetworkId()));
    return player->getLookAtTarget();
}

// the index arithmetic: the member to select, or -1 when none.  Index 0 (the leader) is never selected: the original tests `0 < index` before it retargets.
int CuiCombatActions::chooseGroupMember(const std::vector<NetworkId> &members, const NetworkId &lookAt, const NetworkId &self, int step,
                                        const std::function<bool(const NetworkId &)> &exists)
{
    int lookAtIndex = -1;
    int selfIndex = -1;
    int index = 0;
    for (std::vector<NetworkId>::const_iterator i = members.begin(); i != members.end(); ++i, ++index)
    {
        if (*i == lookAt)
            lookAtIndex = index;
        if (*i == self)
            selfIndex = index;
    }

    int current = 0;
    if (!members.empty() && lookAtIndex > -1)
        current = lookAtIndex + step;

    const int count = static_cast<int>(members.size());
    if (count <= 0)
        return -1;                              // the original divides by zero here
    int result = current % count;
    if (result < 0)
        result += count;
    const int start = result;
    int tried = 0;
    while (tried < count)
    {
        if (result == selfIndex)
            result += step;
        result %= count;
        if (result < 0)
            result += count;
        if (exists(members[static_cast<size_t>(result)]))   // the member's object exists
            break;
        result = (result + step) % count;
        if (result < 0)
            result += count;
        if (result == start)
        {
            result = -1;
            break;
        }
        ++tried;
    }
    return (tried <= count && result > 0) ? result : -1;
}

const CachedNetworkId &CuiCombatActions::cycleGroupTarget(int step)
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return invalidId();
    const Object *const groupObject = player->getGroup().getObject();
    const GroupObject *const group = groupObject ? dynamic_cast<const GroupObject *>(groupObject) : nullptr;
    if (!group)
        return invalidId();

    std::vector<NetworkId> ids;                                                                               // +0x2b8 .. +0x2bc, 0x18 bytes each
    const GroupObject::GroupMemberVector &members = group->getGroupMembers();
    for (GroupObject::GroupMemberVector::const_iterator i = members.begin(); i != members.end(); ++i)
        ids.push_back(i->first);
    const int chosen = chooseGroupMember(ids, player->getLookAtTarget().getNetworkId(), player->getNetworkId(), step,
                                         [](const NetworkId &id) { return CachedNetworkId(id).getObject() != nullptr; });
    if (chosen > 0)
        player->setLookAtTarget(CachedNetworkId(ids[static_cast<size_t>(chosen)]));
    return player->getLookAtTarget();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the look-at history

// the last entry leaves the back, goes to the front (when its object exists) and the new back becomes the look-at target
const CachedNetworkId &CuiCombatActions::cycleTargetsPrevious()
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return invalidId();
    std::list<CachedNetworkId> &list = history();
    if (list.size() < 2)
        return player->getLookAtTarget();                                                                     // this + 0x598
    const CachedNetworkId last = list.back();
    list.pop_back();
    if (last.getObject() != nullptr)
        list.push_front(last);
    player->setLookAtTarget(list.back());
    return player->getLookAtTarget();
}

// the front entry becomes the look-at target when its object exists, else it is dropped and the next one is tried
const CachedNetworkId &CuiCombatActions::cycleTargetsNext()
{
    CreatureObject *player = Game::getPlayerCreature();
    std::list<CachedNetworkId> &list = history();
    while (player)
    {
        if (list.size() < 2)
            break;
        if (list.front().getObject() != nullptr)
        {
            player->setLookAtTarget(list.front());
            break;
        }
        list.pop_front();
        player = Game::getPlayerCreature();
    }
    return player ? player->getLookAtTarget() : invalidId();
}

void CuiCombatActions::pushTargetHistory()
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;
    std::list<CachedNetworkId> &list = history();
    const CachedNetworkId &lookAt = player->getLookAtTarget();
    if (lookAt.getObject() != nullptr)
    {
        // std::remove + erase of every entry equal to the look-at target, then a push_back
        const NetworkId id = lookAt.getNetworkId();
        for (std::list<CachedNetworkId>::iterator i = list.begin(); i != list.end();)
        {
            if (i->getNetworkId() == id)
                i = list.erase(i);
            else
                ++i;
        }
        list.push_back(lookAt);
    }
    if (list.size() > static_cast<size_t>(MaxTargetHistory))
    {
        std::list<CachedNetworkId>::iterator it = list.begin();
        std::advance(it, static_cast<std::ptrdiff_t>(MaxTargetHistory));
        list.erase(list.begin(), it);
    }
}

std::vector<NetworkId> CuiCombatActions::getTargetHistory()
{
    std::vector<NetworkId> result;
    for (std::list<CachedNetworkId>::const_iterator i = history().begin(); i != history().end(); ++i)
        result.push_back(i->getNetworkId());
    return result;
}

void CuiCombatActions::clearTargetHistory() { history().clear(); }

void CuiCombatActions::setTargetHistory(const std::vector<NetworkId> &ids)
{
    history().clear();
    for (std::vector<NetworkId>::const_iterator i = ids.begin(); i != ids.end(); ++i)
        history().push_back(CachedNetworkId(*i));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ship component targeting

// the look-at target is a ship: the component slot flags (CreatureObject +0x5c0) move to the next / previous targetable slot
void CuiCombatActions::cycleComponentTargetForward()
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;
    const Object *const target = player->getLookAtTarget().getObject();
    const ClientObject *const client = target ? target->asClientObject() : nullptr;                           // vtable +0x44
    const ShipObject *const ship = client ? client->asShipObject() : nullptr;                                 // vtable +0x78
    if (!ship)
        return;
    const ShipChassisSlotType::Type slot = static_cast<ShipChassisSlotType::Type>(player->getLookAtTargetFlags());
    player->setLookAtTargetFlags(static_cast<int>(ship->getNextValidTargetableSlot(slot)));
}

void CuiCombatActions::cycleComponentTargetBackward()
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;
    const Object *const target = player->getLookAtTarget().getObject();
    const ClientObject *const client = target ? target->asClientObject() : nullptr;
    const ShipObject *const ship = client ? client->asShipObject() : nullptr;
    if (!ship)
        return;
    const ShipChassisSlotType::Type slot = static_cast<ShipChassisSlotType::Type>(player->getLookAtTargetFlags());
    player->setLookAtTargetFlags(static_cast<int>(ship->getPreviousValidTargetableSlot(slot)));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// small accessors

void CuiCombatActions::setCombatTarget(const NetworkId &id)
{
    if (CreatureObject *const player = Game::getPlayerCreature())
        player->setLookAtTarget(CachedNetworkId(id));
}

const CachedNetworkId &CuiCombatActions::getCombatTarget()
{
    const CreatureObject *const player = Game::getPlayerCreature();
    return player ? player->getLookAtTarget() : invalidId();
}

// CuiCombatManager::setLookAtTargetOfPlayer, then (single player only) the local combat playback
bool CuiCombatActions::singlePlayerAttack(const NetworkId &target)
{
    CuiCombatManager::setLookAtTargetOfPlayer(target);
    if (Game::getSinglePlayer())
    {
        if (!Game::getPlayerCreature())                                                                       // the single player branch returns 0 without a player creature
            return false;
        unimplemented("CuiCombatActions::singlePlayerAttack: the single player combat playback (ClientCombatPlaybackManager) is not reconstructed");
    }
    return true;
}

unsigned int CuiCombatActions::getCombatQueueSequenceId() { return s_combatQueueSequenceId; }
const CachedNetworkId &CuiCombatActions::getLastTargetedIdInQueue() { return s_lastTargetedIdInQueue; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the callbacks

// the incapacity message of the player clears the look-at target (and the intended target)
void CuiCombatActions::onIncapacityChanged(const CreatureObject &creature)
{
    if (static_cast<const Object *>(&creature) == static_cast<const Object *>(Game::getPlayer()))
        CuiCombatManager::setLookAtTargetOfPlayer(NetworkId::cms_invalid);
}

void CuiCombatActions::onLookAtTargetChanged(const CreatureObject &creature)
{
    if (static_cast<const Object *>(&creature) == static_cast<const Object *>(Game::getPlayer()))
        pushTargetHistory();
}

// the look-at target of the player is gone while the player is in combat (or has a defender): the "lookat_target_lost" line
void CuiCombatActions::onLookAtTargetLost(const CreatureObject &creature)
{
    if (static_cast<const Object *>(&creature) != static_cast<const Object *>(Game::getPlayer()))
        return;
    NetworkId intended;
    if (!CuiCombatManager::getIntendedTargetAndCombat(static_cast<const Object *>(&creature), intended))
        return;
    static const StringId s_lookAtTargetLost("ui", "lookat_target_lost");
    CuiSystemMessageManager::sendFakeSystemMessage(s_lookAtTargetLost.localize(), false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the dispatcher

bool CuiCombatActions::dispatch(const std::string &id)
{
    if (id == cs_actionIds[0]) { acquireNearestTarget(&isTargetAttackable, &chooseBackward); return true; }
    if (id == cs_actionIds[1]) { acquireNearestTarget(&isTargetAttackable, &chooseForward); return true; }
    if (id == cs_actionIds[2]) { cycleTargetsNext(); return true; }
    if (id == cs_actionIds[3]) { cycleTargetsPrevious(); return true; }
    if (id == cs_actionIds[4]) { cycleGroupTarget(1); return true; }
    if (id == cs_actionIds[5]) { cycleGroupTarget(-1); return true; }
    if (id == cs_actionIds[6]) { cycleComponentTargetForward(); return true; }
    if (id == cs_actionIds[7]) { cycleComponentTargetBackward(); return true; }
    if (id == cs_actionIds[8]) { acquireNearestTarget(&isTargetFriendlyCreature, &chooseForward); return true; }
    if (id == cs_actionIds[9]) { acquireNearestTarget(&isTargetFriendlyCreature, &chooseBackward); return true; }
    if (id == cs_actionIds[10]) { acquireNearestTarget(&isTargetCreature, &chooseForward); return true; }
    if (id == cs_actionIds[11]) { acquireNearestTarget(&isTargetCreature, &chooseBackward); return true; }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// install / remove

void CuiCombatActions::install()
{
    if (s_installed)
        remove();                                                                                             // the original has no guard: a second install leaks the first set
    // the Game::SCENE_CHANGED listener
    delete s_listener;
    s_listener = new Listener;

    s_combatQueueSequenceId = 0;
    s_lastTargetedIdInQueue = CachedNetworkId(NetworkId::cms_invalid);

    // the twelve actions share one CuiCombatManagerAction; the manager does not own it (ownedByManager = false)
    delete s_action;
    s_action = new CuiCombatManagerAction;
    for (int i = 0; i < NumberOfActions; ++i)
        CuiActionManager::addAction(cs_actionIds[i], s_action, false);

    // the three callbacks (connect the OwnedTransceivers to the global receivers of their message type)
    delete s_callback;
    s_callback = new MyCallback;
    s_callback->connect(*s_callback, &MyCallback::onIncapacityChanged, static_cast<CreatureObject::Messages::IncapacityChanged *>(nullptr));
    s_callback->connect(*s_callback, &MyCallback::onLookAtTargetChanged, static_cast<CreatureObject::Messages::LookAtTargetChanged *>(nullptr));
    s_callback->connect(*s_callback, &MyCallback::onLookAtTargetLost, static_cast<CreatureObject::Messages::LookAtTargetLost *>(nullptr));

    // the damage over head preferences: the configured values, then the local machine options override them
    CuiCombatManager::setShowDamageOverHeadOthers(ConfigClientUserInterface::getShowDamageOverHeadOthers());
    CuiCombatManager::setShowDamageOverHeadSelf(ConfigClientUserInterface::getShowDamageOverHeadSelf());
    CuiCombatManager::setDamageOverHeadSizeModifier(ConfigClientUserInterface::getDamageOverHeadSizeModifier());
    if (LocalMachineOptionManager::isInstalled())
    {
        LocalMachineOptionManager::registerOption(CuiCombatManager::showDamageOverHeadOthersVariable(), "CuiCombatManager", "showDamageOverHeadOthers");
        LocalMachineOptionManager::registerOption(CuiCombatManager::showDamageOverHeadSelfVariable(), "CuiCombatManager", "showDamageOverHeadSelf");
        LocalMachineOptionManager::registerOption(CuiCombatManager::damageOverHeadSizeModifierVariable(), "CuiCombatManager", "damageOverHeadSizeModifer");
    }
    else
        unimplemented("CuiCombatActions::install: LocalMachineOptionManager is not installed; the damage over head options are not registered");
    if (!s_flagRegistered)
    {
        DebugFlags::registerFlag(CuiCombatManager::difficultyDebugVariable(), "ClientUserInterface", "difficulty");
        s_flagRegistered = true;
    }
    s_installed = true;
}

void CuiCombatActions::remove()
{
    delete s_callback;                                                                                        // the three receivers are removed from the global receivers
    s_callback = nullptr;
    delete s_listener;
    s_listener = nullptr;
    if (s_action)
    {
        CuiActionManager::removeAction(s_action);
        delete s_action;
        s_action = nullptr;
    }
    s_installed = false;
}

bool CuiCombatActions::isInstalled() { return s_installed; }
