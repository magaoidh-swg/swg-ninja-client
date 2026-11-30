// SwgCuiContainerProviderTrade.cpp -- see SwgCuiContainerProviderTrade.h.
#include "SwgCuiContainerProviderTrade.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "CuiDragInfo.h"
#include "CuiInventoryManager.h"
#include "Fatal.h"
#include "SwgCuiContainerProviderFilter.h"

#include <algorithm>

// the base constructor, the object vector (0xc bytes, empty), the callback with an OwnedTransceiver for AddItem and one for RemoveItem
SwgCuiContainerProviderTrade::SwgCuiContainerProviderTrade()
: SwgCuiContainerProvider(), m_objects(new ObjectWatcherVector), m_callback(new MessageDispatch::Callback), m_isSelf(false)
{
    m_callback->connect(*this, &SwgCuiContainerProviderTrade::onAddItem, static_cast<ClientSecureTradeManager::Messages::AddItem *>(nullptr));
    m_callback->connect(*this, &SwgCuiContainerProviderTrade::onRemoveItem, static_cast<ClientSecureTradeManager::Messages::RemoveItem *>(nullptr));
}

// the callback is deleted first (it disconnects its receivers), then the vector (each watcher unwatches its object), then the base
SwgCuiContainerProviderTrade::~SwgCuiContainerProviderTrade()
{
    delete m_callback;
    m_callback = nullptr;
    delete m_objects;
    m_objects = nullptr;
}

void SwgCuiContainerProviderTrade::getObjectVector(ObjectWatcherVector &objects)
{
    if (isContentDirty())
        updateObjectVector();

    objects = *m_objects;
}

// adds the items of the trade (the player's own or the partner's) that pass the filter and have an appearance; true when an object was added to the list
bool SwgCuiContainerProviderTrade::populateFromTrade(const ObjectSet &currentObjSet, ObjectSet &actualObjSet)
{
    bool changed = false;
    const Filter *const filter = getFilter();

    ClientSecureTradeManager::CachedNetworkIdVector selfItems;
    ClientSecureTradeManager::CachedNetworkIdVector otherItems;
    ClientSecureTradeManager::getItems(selfItems, otherItems);

    const ClientSecureTradeManager::CachedNetworkIdVector &theItems = m_isSelf ? selfItems : otherItems;
    for (ClientSecureTradeManager::CachedNetworkIdVector::const_iterator it = theItems.begin(); it != theItems.end(); ++it)
    {
        ClientObject *const obj = dynamic_cast<ClientObject *>(it->getObject());
        if (obj && (!filter || filter->showObject(*obj)) && obj->getAppearance())
        {
            actualObjSet.insert(obj);
            if (currentObjSet.find(obj) == currentObjSet.end())
            {
                m_objects->push_back(ObjectWatcher(obj));
                changed = true;
            }
        }
    }
    return changed;
}

void SwgCuiContainerProviderTrade::updateObjectVector()
{
    ObjectSet currentObjSet;

    // drop the objects that are gone or that the filter hides now
    {
        const Filter *const filter = getFilter();
        for (ObjectWatcherVector::iterator it = m_objects->begin(); it != m_objects->end();)
        {
            const ClientObject *const obj = it->getPointer();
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
    populateFromTrade(currentObjSet, actualObjSet);

    // remove the objects that are no longer part of the trade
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

void SwgCuiContainerProviderTrade::setObjectSorting(const IntVector &sortedIndices)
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
            return;
        newObjects.push_back(ObjectWatcher((*m_objects)[static_cast<size_t>(index)].getPointer()));
    }

    *m_objects = newObjects;
    setContentDirty(true);
}

void SwgCuiContainerProviderTrade::onAddItem(const ClientSecureTradeManager::Messages::AddItem::Payload &payload)
{
    if (!payload.first)
    {
        if (!m_isSelf)
            setContentDirty(true);
    }
    else if (m_isSelf)
        setContentDirty(true);
}

void SwgCuiContainerProviderTrade::onRemoveItem(const ClientSecureTradeManager::Messages::RemoveItem::Payload &payload)
{
    if (!payload.first)
    {
        if (!m_isSelf)
            setContentDirty(true);
    }
    else if (m_isSelf)
        setContentDirty(true);
}

// only the player's own side takes drops, and only objects that are on the player (CuiInventoryManager::isOnCreature)
bool SwgCuiContainerProviderTrade::handleDragOver(const CuiDragInfo &cdinfo, bool &ok)
{
    ok = false;
    if (m_isSelf && cdinfo.type == CuiDragInfoTypes::CDIT_object)
    {
        const ClientObject *const obj = cdinfo.getClientObject();
        if (obj)
            ok = CuiInventoryManager::isOnCreature(*obj);
    }
    return true;
}

// offering an item = ClientSecureTradeManager::addItem
bool SwgCuiContainerProviderTrade::handleDrop(const CuiDragInfo &cdinfo)
{
    if (m_isSelf && cdinfo.type == CuiDragInfoTypes::CDIT_object)
    {
        const ClientObject *const obj = cdinfo.getClientObject();
        if (obj && CuiInventoryManager::isOnCreature(*obj))
            ClientSecureTradeManager::addItem(obj->getNetworkId());
    }
    return true;
}

// never starts a drag (it only looks up the object)
bool SwgCuiContainerProviderTrade::handleDragStart(const CuiDragInfo &)
{
    return false;
}
