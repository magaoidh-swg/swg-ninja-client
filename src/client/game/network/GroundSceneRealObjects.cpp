// GroundSceneRealObjects.cpp -- the real object half of GroundSceneMessages: SceneCreateObject* / SceneEndBaselines / SceneDestroyObject / UpdateContainment
// handlers acting on ClientObjects in the sharedObject World (GroundScene::receiveMessage, see GroundSceneMessages.h).
#include "GroundSceneMessages.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ContainedByProperty.h"
#include "Fatal.h"
#include "FrameStutter.h"
#include "NetworkController.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "Quaternion.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "Vector.h"

#include <cmath>
#include <cstdio>
#include <typeinfo>

namespace GroundSceneExternals
{
    namespace
    {
        std::set<std::string> &logged()
        {
            static std::set<std::string> s;
            return s;
        }
        const char *defaultLookUpTemplateName(uint32_t crc)
        {
            static std::string name;   // the lookup result owns its text: keep it alive for the caller
            const ObjectTemplateList::ConstCharCrcString s = ObjectTemplateList::lookUp(crc);
            if (s.isEmpty())
                return nullptr;
            name = s.text;
            return name.c_str();
        }
        Object *defaultCreateObject(const char *templateName) { return ObjectTemplate::createObject(templateName); }
        bool defaultIsRealWorldAvailable() { return ObjectTemplateList::getCrcStringTable().getNumberOfEntries() > 0; }
        bool defaultHasTerrain() { return false; }
        bool defaultIsWithinTerrainBoundaries(const Vector &) { return true; }
        void defaultWorldSnapshotRemoveObject(int64_t) { unimplemented("WorldSnapshot::removeObject (client cached objects)"); }
        void defaultCollisionWorldObjectWarped(Object &object)
        {
            if (object.getCollisionProperty())
                unimplemented("CollisionWorld::objectWarped (CollisionProperty is not reconstructed)");
        }
        bool defaultIsPlayerPilotedShip(const Object &) { return false; }
        void defaultShipCreated(Object &, bool) { unimplemented("ShipObject::onEnterByHyperspace / Game::getPlayerContainingShip in SceneCreateObject* (SpaceLiveBindings is not installed)"); }
        void defaultShipLeaveByHyperspace(Object &) { unimplemented("ShipObject::onLeaveByHyperspace (SpaceLiveBindings is not installed)"); }
        void defaultShipSetKillableByDestructionSequence(Object &, bool) { unimplemented("ShipObject::setShipKillableByDestructionSequence (SpaceLiveBindings is not installed)"); }
        void defaultCreatureContainmentUpdate(Object &, const NetworkId &)
        {
            unimplemented("CreatureObject mount / ship station handling of UpdateContainmentMessage (CreatureObject is not reconstructed)");
        }
        bool defaultIsMountForThisClientPlayer(const Object &) { return false; }
        void defaultCellSetAccessAllowed(Object &, bool) { unimplemented("CellObject::setAccessAllowed (the CellObject binding is installed by SetupClientGame)"); }
        bool defaultIsCellObject(const Object &) { return false; }
        void defaultAttributeListReceived(const AttributeListMessage &) {}

        Hooks makeDefaults()
        {
            Hooks h;
            h.lookUpTemplateName = &defaultLookUpTemplateName;
            h.createObject = &defaultCreateObject;
            h.isRealWorldAvailable = &defaultIsRealWorldAvailable;
            h.hasTerrain = &defaultHasTerrain;
            h.isWithinTerrainBoundaries = &defaultIsWithinTerrainBoundaries;
            h.worldSnapshotRemoveObject = &defaultWorldSnapshotRemoveObject;
            h.collisionWorldObjectWarped = &defaultCollisionWorldObjectWarped;
            h.isPlayerPilotedShip = &defaultIsPlayerPilotedShip;
            h.shipCreated = &defaultShipCreated;
            h.shipLeaveByHyperspace = &defaultShipLeaveByHyperspace;
            h.shipSetKillableByDestructionSequence = &defaultShipSetKillableByDestructionSequence;
            h.creatureContainmentUpdate = &defaultCreatureContainmentUpdate;
            h.isMountForThisClientPlayer = &defaultIsMountForThisClientPlayer;
            h.cellSetAccessAllowed = &defaultCellSetAccessAllowed;
            h.isCellObject = &defaultIsCellObject;
            h.attributeListReceived = &defaultAttributeListReceived;
            return h;
        }
        Hooks &storage()
        {
            static Hooks h = makeDefaults();
            return h;
        }
    }
    Hooks &hooks() { return storage(); }
    void resetHooks() { storage() = makeDefaults(); }
    void unimplemented(const char *what)
    {
        if (logged().insert(what).second)
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }
}

namespace
{
    // Archive::get(ReadIterator, Transform): the quaternion of the wire becomes the rotation, the position is written afterwards
    Transform toTransform(const NetTransform &t)
    {
        Transform transform;
        const Quaternion q(t.rotation.w, t.rotation.x, t.rotation.y, t.rotation.z);
        q.getTransform(&transform);
        transform.setPosition_p(Vector(t.position.x, t.position.y, t.position.z));
        return transform;
    }
}

GroundSceneMessages::~GroundSceneMessages()
{
    // the dispatcher owns the objects it created: whatever the stream did not destroy goes with it
    for (std::map<int64_t, Watcher<Object> >::iterator i = m_realObjects.begin(); i != m_realObjects.end(); ++i)
    {
        Object *const object = i->second.getPointer();
        if (!object)
            continue;                                                       // already deleted by its scene
        if (object->isInWorld())
            object->removeFromWorld();
        delete object;
    }
    m_realObjects.clear();
}

Object *GroundSceneMessages::realObject(int64_t id) const
{
    std::map<int64_t, Watcher<Object> >::const_iterator i = m_realObjects.find(id);
    return i == m_realObjects.end() ? nullptr : i->second.getPointer();
}

void GroundSceneMessages::forgetRealObject(Object *object)
{
    for (std::map<int64_t, Watcher<Object> >::iterator i = m_realObjects.begin(); i != m_realObjects.end(); ++i)
        if (i->second.getPointer() == object)
        {
            m_realObjects.erase(i);
            break;
        }
    for (std::unordered_map<int64_t, WorldObjectRecord>::iterator i = m_objects.begin(); i != m_objects.end(); ++i)
        if (i->second.object == object)
            i->second.object = nullptr;
}

// the SceneCreateObject* handler
void GroundSceneMessages::createRealObject(WorldObjectRecord &record, const char *templateName, const NetTransform &netTransform, bool hyperspace)
{
    using namespace GroundSceneExternals;
    Transform transform = toTransform(netTransform);
    const NetworkId networkId(record.id);

    // validate the position against the terrain
    if (hooks().hasTerrain())
    {
        const Vector position = transform.getPosition_p();
        if (!hooks().isWithinTerrainBoundaries(position))
        {
            Warning("SceneCreateObject* handler: object id=[%s] received invalid objectToParent position x=[%0.2f], y=[%0.2f], z=[%0.2f], setting to 1,1,1.",
                    networkId.getValueString().c_str(), position.x, position.y, position.z);
            transform.setPosition_p(Vector::xyz111);
        }
    }

    // is there an object with this id already?
    Object *existing = NetworkIdManager::getObjectById(networkId);
    if (existing)
    {
        ClientObject *const clientObject = existing->asClientObject();
        if (clientObject && clientObject->isClientCached())
        {
            // a client cached (world snapshot) object is replaced by the server's object
            forgetRealObject(existing);
            delete existing;
            existing = nullptr;
            hooks().worldSnapshotRemoveObject(record.id);
        }
        else if (record.id == m_playerId)
        {
            // received create message for the player: just place it again
        }
        else if (existing->getKill())
        {
            // an object already marked for deletion is replaced
            forgetRealObject(existing);
            delete existing;
            existing = nullptr;
        }
        else
        {
            std::set<int64_t>::iterator queued = m_destroyObjectSet.find(record.id);
            if (queued != m_destroyObjectSet.end())
            {
                // a create for an object queued for destruction: destroy it now
                m_destroyObjectSet.erase(queued);
                forgetRealObject(existing);
                delete existing;
                existing = nullptr;
            }
            // else: "received create message for existing object": falls to the placement below
        }

        if (existing)
        {
            // place the existing object again without portal transitions
            CellProperty::setPortalTransitionsEnabled(false);
            existing->setTransform_o2p(transform);
            CellProperty::setPortalTransitionsEnabled(true);
            hooks().collisionWorldObjectWarped(*existing);
            if (clientObject && !clientObject->isInitialized())
                clientObject->beginBaselines();
            record.object = existing;
            ++m_realReplaced;
            return;
        }
    }

    // ObjectTemplate::createObject(name)
    FrameStutter::Scope stutterScope("objectCreate");               // diagnostics: the server's objects created in a long frame
    Object *const object = hooks().createObject(templateName);
    if (!object)
    {
        ++m_realNotCreated;
        return;
    }
    if (ClientObjectExternals::hooks().renderWorldAddObjectNotifications)
        ClientObjectExternals::hooks().renderWorldAddObjectNotifications(*object);   // RenderWorld::addObjectNotifications
    CellProperty::addPortalCrossingNotification(*object);
    object->setTransform_o2p(transform);
    ClientObject *const clientObject = object->asClientObject();
    if (clientObject)
        clientObject->createDefaultController();
    object->setNetworkId(networkId);
    Controller *const controller = object->getController();
    if (controller)
        static_cast<NetworkController *>(controller)->setAuthoritative(false);
    if (clientObject && !clientObject->isInitialized())
        clientObject->beginBaselines();
    // a ship that is not the player's enters by hyperspace when its template is player controlled or the create says so
    if (clientObject && clientObject->asShipObject())
        hooks().shipCreated(*object, hyperspace);

    record.object = object;
    m_realObjects[record.id] = object;
    ++m_realCreated;
    ++m_createdPerClass[typeid(*object).name()];
}

// GroundScene::handleEndBaselines
void GroundSceneMessages::handleEndBaselines(ClientObject &object)
{
    using namespace GroundSceneExternals;
    FrameStutter::Scope stutterScope("endBaselines");               // diagnostics: the end of baselines (appearances, wearables) in a long frame
    if (!object.isInitialized())
    {
        object.endBaselines();
        // removes the object from the list of objects that wait for their baselines (owned by the UI library): nothing to do here
    }

    ClientObject *const containedBy = object.getContainedBy();
    ContainedByProperty *const containedByProperty = object.getContainedByProperty();
    if (!containedBy)
    {
        // contained by an object that is not known yet: wait for it
        if (containedByProperty && containedByProperty->getContainedByNetworkId() != NetworkId::cms_invalid)
            return;
    }
    if (object.isInWorld())
        return;
    if (containedBy)
    {
        if (!containedBy->isInWorld())
            return;
        Property *const container = containedBy->getContainerProperty();
        if (!container || !ClientObjectExternals::hooks().containerExposesItem(container, object))
            return;
    }
    object.addToWorld();
    ++m_realAddedToWorld;
}

// the SceneDestroyObject handler
void GroundSceneMessages::destroyRealObject(int64_t id, bool hyperspace)
{
    using namespace GroundSceneExternals;
    Object *const existing = NetworkIdManager::getObjectById(NetworkId(id));
    if (!existing)
        return;
    ClientObject *const clientObject = existing->asClientObject();
    if (hyperspace)
    {
        if (clientObject && clientObject->asShipObject())
            hooks().shipLeaveByHyperspace(*existing);
        return;
    }
    if (clientObject && clientObject->isClientCached())
        return;   // the server may destroy client cached objects it cannot resolve: ignored
    if (hooks().isCellObject(*existing))
        return;   // a cell is never destroyed by the stream
    if (id == m_playerId)
    {
        existing->removeFromWorld();   // the player stays alive, only leaves the world
        return;
    }
    if (clientObject && clientObject->asCreatureObject() && hooks().isMountForThisClientPlayer(*existing))
        return;
    if (hooks().isPlayerPilotedShip(*existing))
        return;

    // a tangible that is already being destroyed (condition bit 17) is not killed - a ship is told that the destruction sequence
    // may kill it (ShipObject::setShipKillableByDestructionSequence); everything else is told to die at the next alter.  Both paths end in
    // scheduleForAlter.
    const TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;
    if (tangible && tangible->hasCondition(0x20000u))
    {
        if (clientObject->asShipObject())
            hooks().shipSetKillableByDestructionSequence(*existing, true);
        existing->scheduleForAlter();
        return;
    }
    m_realObjects.erase(id);      // the world owns the object from here on: it deletes itself when the alter pass finds it killed
    existing->kill();
    existing->scheduleForAlter();
}

// the UpdateContainmentMessage handler
void GroundSceneMessages::updateRealContainment(int64_t id, int64_t containerId, int32_t slotArrangement)
{
    using namespace GroundSceneExternals;
    Object *const found = NetworkIdManager::getObjectById(NetworkId(id));
    ClientObject *const target = found ? found->asClientObject() : nullptr;
    if (!target)
        return;

    if (target->asCreatureObject())
        hooks().creatureContainmentUpdate(*target, NetworkId(containerId));   // mount / ship station handling

    target->updateContainment(NetworkId(containerId), slotArrangement);

    // sanity check of a position local to a container
    if (target->getAttachedTo())
    {
        const Vector position = target->getTransform_o2p().getPosition_p();
        const float maxValid = CellProperty::getMaximumValidCellSpaceCoordinate();
        if (std::fabs(position.x) > maxValid || std::fabs(position.y) > maxValid || std::fabs(position.z) > maxValid)
        {
            Warning("UpdateContainmentMessage: object id=[%s] received containment update with bad o2p position info x=[%0.2f], y=[%0.2f], z=[%0.2f], setting to origin of parent.",
                    target->getNetworkId().getValueString().c_str(), position.x, position.y, position.z);
            // the inlined Object::setPosition_p - only the position of m_objectToParent is replaced and positionChanged
            // is notified, not positionAndRotationChanged
            CellProperty::setPortalTransitionsEnabled(false);
            target->setPosition_p(Vector::zero);
            CellProperty::setPortalTransitionsEnabled(true);
            hooks().collisionWorldObjectWarped(*target);
        }
    }

    // the player that is not initialized yet and sits in a cell: its position was set in world space
    if (id == m_playerId && !target->isInitialized() && target->getParentCell() != CellProperty::getWorldCellProperty())
    {
        CellProperty::setPortalTransitionsEnabled(false);
        target->setPosition_w(target->getPosition_w());
        CellProperty::setPortalTransitionsEnabled(true);
        hooks().collisionWorldObjectWarped(*target);
    }
}
