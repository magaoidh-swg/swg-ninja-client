#include "CuiInventoryManager.h"

#include "CachedNetworkId.h"
#include "BuildingObject.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "InstallationObject.h"
#include "SharedVehicleObjectTemplate.h"
#include "SlotIdManager.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "ContainedByProperty.h"
#include "ClientLoginMessages.h"
#include "Crc.h"
#include "CuiManagersHost.h"
#include "CuiStringIdsUi.h"
#include "CuiStringVariablesManager.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "Message.h"
#include "NetworkIdArchive.h"
#include "Object.h"
#include "SlotId.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <map>
#include <set>
#include <vector>

namespace
{
    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CuiInventoryManager::Messages::ItemOpenRequest::Payload &, CuiInventoryManager::Messages::ItemOpenRequest> itemOpenRequest;
        MessageDispatch::Transceiver<const CuiInventoryManager::Messages::ItemOpenRequestNewWindow::Payload &, CuiInventoryManager::Messages::ItemOpenRequestNewWindow> itemOpenRequestNewWindow;
        MessageDispatch::Transceiver<const CuiInventoryManager::Messages::ItemCloseAllInstances::Payload &, CuiInventoryManager::Messages::ItemCloseAllInstances> itemCloseAllInstances;
        MessageDispatch::Transceiver<const CuiInventoryManager::Messages::SplitContainer::Payload &, CuiInventoryManager::Messages::SplitContainer> splitContainer;
    }

    const char *const cs_openedContainerMessage = "OpenedContainerMessage";
    const char *const cs_closedContainerMessage = "ClosedContainerMessage";

    bool s_installed = false;
    int s_sequence = 0;
    std::set<int> s_sequenceIgnoreSet;
    std::map<NetworkId, int> s_containerRefMap;     // the NetworkId ordering is the two halves, signed high first
    NetworkId s_idConfirmDelete;

    const Object *asObject(const ClientObject &obj) { return static_cast<const Object *>(&obj); }

    // on object pointers
    bool nestedIn(const Object *obj, const Object *container, const Object **immediate)
    {
        if (obj == container)
            return false;                           // the original returns whatever EAX holds
        CuiManagersHost &host = CuiManagersHost::get();
        if (immediate)
            *immediate = nullptr;
        const Object *current = obj;
        while (current)
        {
            const Object *const next = host.getContainedBy(current);
            if (!next)
                break;
            if (next == obj)
                return false;                       // a containment cycle
            if (next == container)
                return true;
            current = next;
            if (immediate)
                *immediate = next;
        }
        if (immediate)
            *immediate = nullptr;
        return false;
    }

    const Object *ownerOrPlayer(const Object *owner)
    {
        return owner ? owner : CuiManagersHost::get().getPlayerCreatureObject();
    }

    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            connectToMessage(cs_openedContainerMessage);
            connectToMessage(cs_closedContainerMessage);
        }
        virtual ~Listener() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            if (message.isType(cs_openedContainerMessage))
            {
                const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
                if (!envelope)
                    return;
                typedef std::pair<NetworkId, std::string> ContainerIdentifier;
                typedef std::pair<int, ContainerIdentifier> Payload;
                Archive::ReadIterator ri = envelope->getReadIterator();
                const GenericValueTypeMessage<Payload> gvt(cs_openedContainerMessage, ri);
                const Payload &payload = gvt.getValue();
                ClientObject *const obj = CuiManagersHost::get().findClientObject(payload.second.first);
                if (!obj)
                    Warning("Received ContainerOpenedMessage for item %s which does not exist.", std::to_string(payload.second.first.getValue()).c_str());
                else
                    CuiInventoryManager::handleItemOpen(*obj, payload.second.second, 0, 0, true, payload.first);
            }
            // ClosedContainerMessage: the client does not care
        }
    };

    Listener *s_listener = nullptr;
}

void CuiInventoryManager::install()
{
    s_listener = new Listener;
    s_sequenceIgnoreSet.clear();
    s_containerRefMap.clear();
    s_installed = true;
}

void CuiInventoryManager::remove()
{
    delete s_listener;
    s_listener = nullptr;
    s_sequenceIgnoreSet.clear();
    s_containerRefMap.clear();
    s_installed = false;
}

bool CuiInventoryManager::isInstalled() { return s_installed; }
MessageDispatch::Receiver *CuiInventoryManager::getReceiver() { return s_listener; }

void CuiInventoryManager::reset() { s_containerRefMap.clear(); }

void CuiInventoryManager::update(float)
{
    CuiManagersHost &host = CuiManagersHost::get();
    for (std::map<NetworkId, int>::iterator it = s_containerRefMap.begin(); it != s_containerRefMap.end();)
    {
        if (host.alterOpenContainer(it->first))             // the object's virtual slot 15
            ++it;
        else
            s_containerRefMap.erase(it++);
    }
}

int CuiInventoryManager::getContainerReferenceCount(const NetworkId &id)
{
    std::map<NetworkId, int>::const_iterator f = s_containerRefMap.find(id);
    return f == s_containerRefMap.end() ? 0 : f->second;
}
size_t CuiInventoryManager::getContainerReferenceEntryCount() { return s_containerRefMap.size(); }
size_t CuiInventoryManager::getIgnoredSequenceCount() { return s_sequenceIgnoreSet.size(); }
int CuiInventoryManager::getLastSequenceForTest() { return s_sequence; }
void CuiInventoryManager::resetForTest()
{
    s_sequence = 0;
    s_sequenceIgnoreSet.clear();
    s_containerRefMap.clear();
    s_idConfirmDelete = NetworkId::cms_invalid;
}

void CuiInventoryManager::requestItemOpen(ClientObject &obj, const std::string &slotname, int x, int y, bool newWindow, bool ignoreResult)
{
    static const uint32_t hash_open = Crc::normalizeAndCalculate("openContainer");     // string
    CuiManagersHost &host = CuiManagersHost::get();
    ++s_sequence;
    if (s_sequence == 0)
        s_sequence = 1;
    if (ignoreResult)
        s_sequenceIgnoreSet.insert(s_sequence);

    if (!host.isOfflineMode() && !isOnCreature(obj))
    {
        const NetworkId id = host.getObjectId(obj);
        const std::map<NetworkId, int>::const_iterator it = s_containerRefMap.find(id);
        if (it == s_containerRefMap.end() || it->second < 1)
        {
            // the client does not observe the container yet: ask the server to open it
            char buffer[128];
            std::snprintf(buffer, sizeof(buffer), "%d %s", s_sequence, slotname.c_str());
            host.enqueueCommand(hash_open, id, Unicode::narrowToWide(buffer));
            return;
        }
    }
    handleItemOpen(obj, slotname, x, y, newWindow, s_sequence);
}

void CuiInventoryManager::handleItemOpen(ClientObject &obj, const std::string &slotname, int, int, bool newWindow, int sequence)
{
    const std::set<int>::iterator ignored = s_sequenceIgnoreSet.find(sequence);
    if (ignored != s_sequenceIgnoreSet.end())
    {
        s_sequenceIgnoreSet.erase(ignored);                                            // the result is ignored and not counted
        return;
    }

    const NetworkId id = CuiManagersHost::get().getObjectId(obj);
    std::map<NetworkId, int>::iterator it = s_containerRefMap.find(id);
    if (it == s_containerRefMap.end())
        s_containerRefMap.insert(std::make_pair(id, 1));
    else
        ++it->second;

    const CuiInventoryManager::Messages::ItemOpenRequest::Payload payload(&obj, slotname);
    if (!newWindow)
        Transceivers::itemOpenRequest.emitMessage(payload);
    else
        Transceivers::itemOpenRequestNewWindow.emitMessage(payload);
}

void CuiInventoryManager::notifyItemClosed(ClientObject &obj, const std::string &slotname)
{
    CuiManagersHost &host = CuiManagersHost::get();
    if (isOnCreature(obj))
        return;

    const NetworkId id = host.getObjectId(obj);
    std::map<NetworkId, int>::iterator it = s_containerRefMap.find(id);
    if (it == s_containerRefMap.end())
    {
        Warning("notifyItemClosed for item [%d] [%s] with no entry in s_containerRefMap", static_cast<int>(id.getValue()), Unicode::wideToNarrow(host.getObjectName(obj)).c_str());
        return;
    }
    if (--it->second > 0)
        return;

    // the last reference is gone: close the container on the server
    s_containerRefMap.erase(it);
    static const uint32_t hash_close = Crc::normalizeAndCalculate("closeContainer");   // string
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%s", slotname.c_str());
    host.enqueueCommand(hash_close, id, Unicode::narrowToWide(buffer));
}

void CuiInventoryManager::closeAllInstancesOfItem(ClientObject &obj, const std::string &slotname)
{
    const CuiInventoryManager::Messages::ItemCloseAllInstances::Payload payload(&obj, slotname);
    Transceivers::itemCloseAllInstances.emitMessage(payload);
}

bool CuiInventoryManager::isNestedInContainer(const ClientObject &obj, const ClientObject &container, const Object **immediateSubContainer)
{
    return nestedIn(asObject(obj), asObject(container), immediateSubContainer);
}

bool CuiInventoryManager::isNestedDatapad(const ClientObject &obj, const Object *owner)
{
    owner = ownerOrPlayer(owner);
    if (!owner)
        return false;
    const Object *const datapad = CuiManagersHost::get().getCreatureDatapad(owner);
    if (!datapad)
        return false;
    return nestedIn(asObject(obj), datapad, nullptr);
}

bool CuiInventoryManager::isNestedInventory(const ClientObject &obj, const Object *owner)
{
    owner = ownerOrPlayer(owner);
    if (!owner)
        return false;
    const Object *const inventory = CuiManagersHost::get().getCreatureInventory(owner);
    if (!inventory)
        return false;
    return nestedIn(asObject(obj), inventory, nullptr);
}

bool CuiInventoryManager::isNestedEquipped(const ClientObject &obj, const Object *owner, bool specialsReturn)
{
    if (!owner)
    {
        owner = CuiManagersHost::get().getPlayerCreatureObject();
        if (!owner)
            return false;
    }
    CuiManagersHost &host = CuiManagersHost::get();
    const Object *const inventory = host.getCreatureInventory(owner);
    const Object *const datapad = host.getCreatureDatapad(owner);
    const Object *const bank = host.getCreatureBank(owner);
    const Object *const self = asObject(obj);
    if (inventory == self || datapad == self || bank == self)
        return specialsReturn;

    const Object *immediate = nullptr;
    if (!nestedIn(self, owner, &immediate))
        return false;
    if (!immediate)
        return true;
    return !(inventory == immediate || datapad == immediate || bank == immediate);
}

bool CuiInventoryManager::isOnCreature(const ClientObject &obj, const Object *owner)
{
    owner = ownerOrPlayer(owner);
    if (!owner)
        return false;
    return isNestedInventory(obj, owner) || isNestedDatapad(obj, owner) || isNestedEquipped(obj, owner, true);
}

bool CuiInventoryManager::isPlayerInventory(const Object &obj)
{
    CuiManagersHost &host = CuiManagersHost::get();
    const Object *const player = host.getPlayerCreatureObject();
    return player && host.getCreatureInventory(player) == &obj;
}

// the creature's slotted container (ContainerInterface::getSlottedContainer -> Object::getSlottedContainerProperty)
static const SlottedContainer *getSlottedContainer(const Object &creature)
{
    return static_cast<const SlottedContainer *>(creature.getSlottedContainerProperty());
}

// the item's slotted containment (ContainerInterface::getSlottedContainmentProperty -> Object::getProperty(SlottedContainmentProperty::getClassPropertyId))
static const SlottedContainmentProperty *getSlottedContainment(const Object &item)
{
    return static_cast<const SlottedContainmentProperty *>(item.getProperty(SlottedContainmentProperty::getClassPropertyId()));
}

bool CuiInventoryManager::itemIsEquipped(const Object &item, const Object &creature)
{
    const ContainedByProperty *const containedBy = item.getContainedByProperty();   // ContainerInterface::getContainedByProperty
    if (!containedBy)
        return false;
    return &creature == containedBy->getContainedBy();
}

bool CuiInventoryManager::canPotentiallyEquip(const Object &item, const Object &creature)
{
    const SlottedContainer *const container = getSlottedContainer(creature);
    if (!container)
        return false;
    std::vector<int> arrangements;                                                  // the static list, emptied first
    Container::ContainerErrorCode error = Container::CEC_Success;
    container->getValidArrangements(item, arrangements, error, true, false);
    return !arrangements.empty();
}

bool CuiInventoryManager::findLeastOccupiedArrangementForEquipping(const Object &item, const Object &creature, int &arrangementIndex, int &occupancy)
{
    const SlottedContainer *const container = getSlottedContainer(creature);
    if (!container)
        return false;
    const SlottedContainmentProperty *const containment = getSlottedContainment(item);
    if (!containment)
        return false;
    std::vector<int> arrangements;
    Container::ContainerErrorCode error = Container::CEC_Success;
    container->getValidArrangements(item, arrangements, error, false, false);
    int bestIndex = 0;
    int bestOccupancy = 16384;
    unsigned bestSlotCount = 16384;
    bool found = false;
    for (std::vector<int>::const_iterator it = arrangements.begin(); it != arrangements.end(); ++it)
    {
        const int index = *it;
        std::set<const Object *> counted;                                           // every object once
        int occupied = 0;
        const SlottedContainmentProperty::SlotArrangement &slots = containment->getSlotArrangement(index);
        for (SlottedContainmentProperty::SlotArrangement::const_iterator slot = slots.begin(); slot != slots.end(); ++slot)
        {
            Container::ContainerErrorCode slotError = Container::CEC_Success;
            const CachedNetworkId contained = container->getObjectInSlot(*slot, slotError);
            Object *const object = contained.getObject();                           // RTTI Object -> ClientObject
            ClientObject *const clientObject = object ? object->asClientObject() : 0;
            if (clientObject && counted.insert(object).second)
            {
                const int volume = clientObject->getVolume();
                occupied += volume < 2 ? 1 : volume;
            }
        }
        const unsigned slotCount = static_cast<unsigned>(slots.size());
        if (occupied < bestOccupancy || (occupied == bestOccupancy && slotCount < bestSlotCount))
        {
            bestIndex = index;
            bestSlotCount = slotCount;
            bestOccupancy = occupied;
            found = true;
            if (occupied == 0 && slotCount == 1)
                break;                                                              // nothing can be better
        }
    }
    if (!found)
        return false;
    arrangementIndex = bestIndex;
    occupancy = bestOccupancy;
    return true;
}

void CuiInventoryManager::destroyObject(const NetworkId &id, bool confirmed)
{
    CuiManagersHost &host = CuiManagersHost::get();
    ClientObject *const obj = host.findClientObject(id);
    if (!obj)
        return;
    if (host.isPlayerObjectId(id))
        return;

    if (!confirmed && host.askConfirmDelete())
    {
        s_idConfirmDelete = id;
        Unicode::String text;
        CuiStringVariablesManager::process(CuiStringIdsUi::confirm_obj_destroy_prose(), host.getObjectName(*obj), Unicode::String(), Unicode::String(), text);
        host.showConfirmDelete(text);
        return;
    }

    if (host.isOfflineMode())
    {
        host.destroyObjectLocally(id);                                                   // the object's virtual slot 6
        return;
    }
    static const uint32_t hash_destroy = Crc::normalizeAndCalculate("serverDestroyObject");   // string
    host.enqueueCommand(hash_destroy, id, Unicode::narrowToWide("1"));
}

void CuiInventoryManager::onConfirmDeleteAnswered(bool affirmative)
{
    if (affirmative)
        destroyObject(s_idConfirmDelete, true);
}

void CuiInventoryManager::splitContainer(const NetworkId &id)
{
    CuiManagersHost &host = CuiManagersHost::get();
    NetworkId containerId;
    if (host.getSplittableContainer(id, containerId))
    {
        host.activatePage("ResourceSplitter");                                           // string
        const CuiInventoryManager::Messages::SplitContainer::Payload payload(containerId, id);
        Transceivers::splitContainer.emitMessage(payload);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------- the transfers

namespace
{
    // the object a creature holds in its "inventory" slot (SlotIdManager::findSlotId of the CrcLowerString, SlottedContainer::getObjectInSlot
    // CachedNetworkId::getObject)
    Object *inventoryOf(const SlottedContainer &slotted)
    {
        const SlotId inventorySlot = SlotIdManager::findSlotId(std::string("inventory"));
        Container::ContainerErrorCode error = Container::CEC_Success;
        const CachedNetworkId contained = slotted.getObjectInSlot(inventorySlot, error);
        return contained.getObject();
    }

    ClientObject *asClient(Object *object) { return object ? object->asClientObject() : nullptr; }

    // the player creature (Game::getPlayerCreature) and the objects by id (NetworkIdManager::getObjectById + the RTTI casts)
    ClientObject *playerCreature() { return asClient(CuiManagersHost::get().getPlayerCreatureMutable()); }
    TangibleObject *findTangible(const NetworkId &id)
    {
        ClientObject *const object = CuiManagersHost::get().findClientObject(id);
        return object ? object->asTangibleObject() : nullptr;
    }
}

bool CuiInventoryManager::unequipItem(ClientObject &obj, ClientObject &target)
{
    const SlottedContainer *const slotted = ContainerInterface::getSlottedContainer(static_cast<const Object &>(target));
    if (!slotted)
        return false;                                                       // the original would dereference NULL
    ClientObject *const inventory = asClient(inventoryOf(*slotted));
    if (inventory)
    {
        if (ContainerInterface::transferItemToVolumeContainer(*inventory, obj))
            return true;
        Warning("could not remove item.");
    }
    return false;
}

bool CuiInventoryManager::equipItem(ClientObject &obj, ClientObject &target)
{
    int arrangement = 0;
    int occupancy = 0;
    if (!findLeastOccupiedArrangementForEquipping(obj, target, arrangement, occupancy))
        return false;
    if (equipItem(obj, target, arrangement))
        return true;
    Warning("somehow could not add the item in the specified arrangement.");
    return false;
}

bool CuiInventoryManager::equipItem(ClientObject &obj, ClientObject &target, int arrangement)
{
    SlottedContainer *const slotted = ContainerInterface::getSlottedContainer(static_cast<Object &>(target));
    if (!slotted)
        return false;
    ClientObject *const inventory = asClient(inventoryOf(*slotted));
    const SlottedContainmentProperty *const containment = ContainerInterface::getSlottedContainmentProperty(static_cast<const Object &>(obj));
    if (!containment)
        return false;

    // every object that sits in a slot of the arrangement (each once)
    std::set<Object *> blocking;
    const SlottedContainmentProperty::SlotArrangement &slots = containment->getSlotArrangement(arrangement);
    for (SlottedContainmentProperty::SlotArrangement::const_iterator slot = slots.begin(); slot != slots.end(); ++slot)
    {
        Container::ContainerErrorCode error = Container::CEC_Success;
        const CachedNetworkId contained = slotted->getObjectInSlot(*slot, error);
        Object *const object = contained.getObject();
        ClientObject *const clientObject = asClient(object);
        if (clientObject && blocking.insert(object).second)
            (void)clientObject->getVolume();                                                                      // the original calls it and drops the result
    }
    const bool displaced = !blocking.empty();

    for (std::set<Object *>::const_iterator it = blocking.begin(); it != blocking.end(); ++it)
    {
        ClientObject *const blocker = asClient(*it);
        if (!blocker)
            continue;
        if (!inventory)
        {
            if (!ContainerInterface::transferItemToWorld(*blocker, static_cast<Object &>(target).getTransform_o2w()))
                Warning("could not transfer item from equipment to world.");
        }
        else if (!ContainerInterface::transferItemToVolumeContainer(*inventory, *blocker))
        {
            Warning("could not transfer item from equipment to inventory.");
        }
    }

    const bool equipped = ContainerInterface::transferItemToSlottedContainer(target, obj, arrangement);
    if (!equipped)
        Warning("somehow could not add the item in the specified arrangement.");
    return equipped || displaced;
}

void CuiInventoryManager::pickupObject(const NetworkId &id)
{
    ClientObject *const player = playerCreature();
    CreatureObject *const creature = player ? player->asCreatureObject() : nullptr;
    ClientObject *const inventory = creature ? creature->getInventory() : nullptr;
    if (!inventory)
        return;
    ClientObject *const object = CuiManagersHost::get().findClientObject(id);
    if (!object)
        return;

    const Object *const containedBy = ContainerInterface::getContainedByObject(static_cast<const Object &>(*object));
    if (containedBy && containedBy == static_cast<const Object *>(inventory))
        return;
    if (containedBy == static_cast<const Object *>(player))
        return;

    const bool installation = dynamic_cast<InstallationObject *>(object) != nullptr;
    const bool building = dynamic_cast<BuildingObject *>(object) != nullptr;
    const bool vehicle = static_cast<const Object *>(object)->getObjectType() == SharedVehicleObjectTemplate::tag;   // VehicleObject is created by the vehicle template
    if (!installation && !building && !vehicle)
        ContainerInterface::transferItemToVolumeContainer(*inventory, *object);
}

void CuiInventoryManager::equipObject(const NetworkId &id)
{
    ClientObject *const player = playerCreature();
    if (!player)
        return;
    if (TangibleObject *const tangible = findTangible(id))
        equipItem(*tangible, *player);
}

void CuiInventoryManager::unequipObject(const NetworkId &id)
{
    ClientObject *const player = playerCreature();
    if (!player)
        return;
    if (TangibleObject *const tangible = findTangible(id))
        unequipItem(*tangible, *player);
}

void CuiInventoryManager::dropObject(const NetworkId &id)
{
    ClientObject *const player = playerCreature();
    if (!player)
        return;
    TangibleObject *const tangible = findTangible(id);
    if (!tangible)
        return;

    const bool nestedInventory = isNestedInventory(*tangible, player);
    const bool nestedEquipped = isNestedEquipped(*tangible, player, false);
    if (!nestedInventory && !nestedEquipped)
        return;

    CellProperty *const parentCell = player->getParentCell();
    if (parentCell && parentCell != CellProperty::getWorldCellProperty())
    {
        const Transform inCell = player->getTransform_o2c();
        if (ClientObject *const cellObject = asClient(&parentCell->getOwner()))
            ContainerInterface::transferItemToCell(*cellObject, *tangible, inCell);
        return;
    }

    // in front of the player (one meter along the object frame K), on the terrain when there is one
    Transform destination = player->getTransform_o2w();
    const Vector forward = player->getObjectFrameK_p();
    Vector position = destination.getPosition_p();
    position.x += forward.x;
    position.y += forward.y;
    position.z += forward.z;
    destination.setPosition_p(position);

    float terrainHeight = 0.0f;
    if (CuiManagersHost::get().getTerrainHeight(position, terrainHeight))
    {
        position.y += terrainHeight - position.y;
        destination.setPosition_p(position);
    }
    ContainerInterface::transferItemToWorld(*tangible, destination);
}
