// SwgCuiContainerProviderDefault.cpp -- see SwgCuiContainerProviderDefault.h.
#include "SwgCuiContainerProviderDefault.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "SwgCuiContainerInterface.h"
#include "SwgCuiContainerProviderFilter.h"
#include "SwgCuiProviderHost.h"
#include "Transceiver.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "VolumeContainer.h"
#include "Container.h"

#include <algorithm>

SwgCuiContainerProviderDefault::SwgCuiContainerProviderDefault()
: SwgCuiContainerProvider(), m_containerId(new CachedNetworkId), m_containerSecondaryId(new CachedNetworkId), m_slotName(), m_objects(new ObjectWatcherVector),
  m_callback(new MessageDispatch::Callback), m_soundType(ST_none)
{
    m_callback->connect(*this, &SwgCuiContainerProviderDefault::onAddedToContainer, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
    m_callback->connect(*this, &SwgCuiContainerProviderDefault::onRemovedFromContainer, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
}

SwgCuiContainerProviderDefault::~SwgCuiContainerProviderDefault()
{
    delete m_callback;
    m_callback = nullptr;

    setContainerObject(nullptr, std::string());

    delete m_containerId;
    delete m_containerSecondaryId;
    delete m_objects;

    m_containerId = nullptr;
    m_containerSecondaryId = nullptr;
    m_objects = nullptr;
}

void SwgCuiContainerProviderDefault::onAddedToContainer(const ContainerMsg &msg)
{
    const ClientObject *const obj = msg.first;
    if (obj)
    {
        const NetworkId &id = obj->getNetworkId();
        if (id == m_containerId->getNetworkId() || id == m_containerSecondaryId->getNetworkId())
            setContentDirty(true);
    }
}

void SwgCuiContainerProviderDefault::onRemovedFromContainer(const ContainerMsg &msg)
{
    const ClientObject *const obj = msg.first;
    if (obj)
    {
        const NetworkId &id = obj->getNetworkId();
        if (id == m_containerId->getNetworkId() || id == m_containerSecondaryId->getNetworkId())
            setContentDirty(true);
    }
}

ClientObject *SwgCuiContainerProviderDefault::getContainerObject()
{
    return dynamic_cast<ClientObject *>(m_containerId->getObject());
}

const ClientObject *SwgCuiContainerProviderDefault::getContainerObject() const
{
    return dynamic_cast<const ClientObject *>(m_containerId->getObject());
}

ClientObject *SwgCuiContainerProviderDefault::getContainerSecondaryObject()
{
    return dynamic_cast<ClientObject *>(m_containerSecondaryId->getObject());
}

const ClientObject *SwgCuiContainerProviderDefault::getContainerSecondaryObject() const
{
    return dynamic_cast<const ClientObject *>(m_containerSecondaryId->getObject());
}

const std::string &SwgCuiContainerProviderDefault::getSlotName() const
{
    return m_slotName;
}

void SwgCuiContainerProviderDefault::getObjectVectorFromSlot(ObjectWatcherVector &objects)
{
    objects.clear();

    const ClientObject *const containerObj = getContainerObject();
    if (!containerObj)
        return;

    ClientObject *const content = SwgCuiContainerInterface::getObjectInSlot(*containerObj, m_slotName.c_str());
    if (content)
        objects.push_back(ObjectWatcher(content));
}

void SwgCuiContainerProviderDefault::getObjectVector(ObjectWatcherVector &objects)
{
    if (isContentDirty())
        updateObjectVector();
    objects = *m_objects;
}

bool SwgCuiContainerProviderDefault::populateFromContainer(const ClientObject &containerObject, const ObjectSet &currentObjSet, ObjectSet &actualObjSet)
{
    const Container *const container = SwgCuiContainerInterface::getContainer(containerObject);
    if (!container)
        return false;

    const ClientObject *hair = nullptr;
    const ClientObject *inventory = nullptr;
    const ClientObject *datapad = nullptr;
    const ClientObject *playerObject = nullptr;
    const ClientObject *bankObject = nullptr;
    const ClientObject *defaultWeapon = nullptr;
    const ClientObject *missionBag = nullptr;

    const CreatureObject *const creature = dynamic_cast<const CreatureObject *>(&containerObject);
    if (creature)
    {
        hair = creature->getObjectInSlot("hair");
        inventory = creature->getInventory();
        datapad = creature->getDatapad();
        playerObject = creature->getObjectInSlot("ghost");   // the ghost slot, cast to PlayerObject
        bankObject = creature->getObjectInSlot("bank");
        defaultWeapon = creature->getObjectInSlot("default_weapon");
        missionBag = creature->getObjectInSlot("mission_bag");
    }

    bool changed = false;
    const Filter *const filter = getFilter();

    for (ContainerConstIterator it = container->begin(); it != container->end(); ++it)
    {
        const CachedNetworkId &id = *it;
        ClientObject *const obj = dynamic_cast<ClientObject *>(id.getObject());
        if (!obj)
            continue;

        if (filter && !filter->showObject(*obj))
            continue;

        if (obj == hair || obj == inventory || obj == datapad || obj == playerObject || obj == bankObject || obj == defaultWeapon || obj == missionBag)
            continue;

        if (!obj->getAppearance() && obj->getGameObjectType() != GameObjectTypes::GOT_data_token)   // the one object type that may have no appearance
        {
            Warning("SwgCuiContainerProviderDefault object [%s] (%s) has no appearance", Unicode::wideToNarrow(obj->getLocalizedName()).c_str(), obj->getObjectTemplateName());
            continue;
        }

        actualObjSet.insert(obj);
        if (currentObjSet.find(obj) == currentObjSet.end())
        {
            m_objects->push_back(ObjectWatcher(obj));
            changed = true;
        }
    }

    return changed;
}

void SwgCuiContainerProviderDefault::updateObjectVector()
{
    if (!m_slotName.empty())
    {
        getObjectVectorFromSlot(*m_objects);
        return;
    }

    ClientObject *const containerObject = getContainerObject();
    if (!containerObject)
        return;

    const ClientObject *const secondary = getContainerSecondaryObject();

    ObjectSet currentObjSet;
    {
        const Filter *const filter = getFilter();
        for (ObjectWatcherVector::iterator it = m_objects->begin(); it != m_objects->end();)
        {
            const ClientObject *const obj = it->getPointer();
            // re-filter the object in case the filter or the object has changed
            if (obj && (!filter || filter->showObject(*obj)))
            {
                currentObjSet.insert(obj);
                ++it;
            }
            else
                it = m_objects->erase(it);
        }
    }

    ObjectSet actualObjSet;
    if (secondary)
        populateFromContainer(*secondary, currentObjSet, actualObjSet);
    populateFromContainer(*containerObject, currentObjSet, actualObjSet);

    // objects that are no longer in the container(s)
    for (ObjectSet::iterator it = currentObjSet.begin(); it != currentObjSet.end(); ++it)
    {
        const ClientObject *const obj = *it;
        const ObjectSet::iterator found = actualObjSet.find(obj);
        if (found == actualObjSet.end())
        {
            for (ObjectWatcherVector::iterator w = m_objects->begin(); w != m_objects->end();)
            {
                if (w->getPointer() == obj)
                    w = m_objects->erase(w);
                else
                    ++w;
            }
        }
        else
            actualObjSet.erase(found);
    }

    setContentDirty(false);
}

void SwgCuiContainerProviderDefault::setContainerObject(ClientObject *container, const std::string &slotName)
{
    if (container == getContainerObject() && slotName == m_slotName)
        return;

    ClientObject *const player = SwgCuiProviderHost::get().getClientPlayer();

    applyInventoryStates();                 // a direct call, not through the vtable
    checkReleaseContainerOpenReference();

    m_slotName = slotName;

    if (!container)
    {
        playAppropriateSound(false);
        m_soundType = ST_none;
        *m_containerId = NetworkId::cms_invalid;
        *m_containerSecondaryId = NetworkId::cms_invalid;
    }
    else
    {
        const bool isInventory = CuiInventoryManager::isPlayerInventory(*container);
        *m_containerId = *container;
        if (!isInventory || !player)
            *m_containerSecondaryId = NetworkId::cms_invalid;
        else
        {
            *m_containerSecondaryId = *player;
            SwgCuiProviderHost::get().getInventoryState(*m_objects);
        }

        bool isDatapad = false;
        if (!isInventory)
        {
            CuiManagersHost &managers = CuiManagersHost::get();
            const Object *const playerCreature = managers.getPlayerCreatureObject();
            isDatapad = playerCreature && managers.getCreatureDatapad(playerCreature) == container;   // the player's datapad
        }

        // the original also evaluates isNestedInventory and isNestedEquipped here and drops the results: both are pure queries
        m_soundType = isDatapad ? ST_data : ST_default;
        playAppropriateSound(true);
    }

    setContentDirty(true);
    setProviderDirty(true);
}

// only the default type has sounds
void SwgCuiContainerProviderDefault::playAppropriateSound(bool opening)
{
    if (m_soundType == ST_default)
        SwgCuiProviderHost::get().playUiSound(opening ? "backpack_open" : "backpack_close");
}

void SwgCuiContainerProviderDefault::checkReleaseContainerOpenReference()
{
    ClientObject *const oldContainer = getContainerObject();
    if (oldContainer)
        CuiInventoryManager::notifyItemClosed(*oldContainer, m_slotName);
}

void SwgCuiContainerProviderDefault::setObjectSorting(const IntVector &sortedIndices)
{
    if (sortedIndices.size() != m_objects->size())
    {
        Warning("bad vector sizes");
        return;
    }

    ObjectWatcherVector newObjects;
    const int size = static_cast<int>(m_objects->size());
    newObjects.reserve(static_cast<size_t>(size));

    for (IntVector::const_iterator it = sortedIndices.begin(); it != sortedIndices.end(); ++it)
    {
        const int index = *it;
        if (index < 0 || index >= size)
            return;   // the original stops without changing the list
        newObjects.push_back(ObjectWatcher((*m_objects)[static_cast<size_t>(index)].getPointer()));
    }

    *m_objects = newObjects;
    setContentDirty(true);
}

void SwgCuiContainerProviderDefault::onOpeningAndClosing(bool opening)
{
    playAppropriateSound(opening);
}

int SwgCuiContainerProviderDefault::getTotalVolume() const
{
    if (m_slotName.empty())
    {
        const ClientObject *const obj = getContainerObject();
        const VolumeContainer *const container = obj ? SwgCuiContainerInterface::getVolumeContainer(*obj) : nullptr;
        if (container)
            return container->getTotalVolume();
    }
    return 0;
}

int SwgCuiContainerProviderDefault::getCurrentVolume() const
{
    if (m_slotName.empty())
    {
        const ClientObject *const obj = getContainerObject();
        const VolumeContainer *const container = obj ? SwgCuiContainerInterface::getVolumeContainer(*obj) : nullptr;
        if (container)
            return container->getCurrentVolume();
    }
    return 0;
}

int SwgCuiContainerProviderDefault::getTotalVolumeLimitedByParents() const
{
    if (m_slotName.empty())
    {
        const ClientObject *const obj = getContainerObject();
        const VolumeContainer *const container = obj ? SwgCuiContainerInterface::getVolumeContainer(*obj) : nullptr;
        if (container)
            return container->getTotalVolumeLimitedByParents();
    }
    return 0;
}

void SwgCuiContainerProviderDefault::applyInventoryStates()
{
    const ClientObject *const containerObj = getContainerObject();
    if (containerObj && CuiInventoryManager::isPlayerInventory(*containerObj))
        SwgCuiProviderHost::get().setInventoryState(*m_objects);
}
