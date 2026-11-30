// SlottedContainer.cpp -- see SlottedContainer.h.
#include "SlottedContainer.h"

#include "ContainedByProperty.h"
#include "FastAlters.h"
#include "Fatal.h"
#include "Object.h"
#include "SlotIdManager.h"
#include "SlottedContainmentProperty.h"

#include <cstdio>

namespace
{
    std::vector<int> s_tempIntContainer;   // scratch list of mayAdd(item, error)

    SlottedContainmentProperty *slottedPropertyOf(Object &item)
    {
        return static_cast<SlottedContainmentProperty *>(item.getProperty(SlottedContainmentProperty::getClassPropertyId()));
    }
    const SlottedContainmentProperty *slottedPropertyOf(const Object &item)
    {
        return static_cast<const SlottedContainmentProperty *>(item.getProperty(SlottedContainmentProperty::getClassPropertyId()));
    }
}

PropertyId SlottedContainer::getClassPropertyId() { return PropertyIds::slottedContainer; }

SlottedContainer::SlottedContainer(Object &owner, const std::vector<SlotId> &validSlots)
    : Container(getClassPropertyId(), owner), m_slotMap(new SlotMap)
{
    for (std::vector<SlotId>::const_iterator i = validSlots.begin(); i != validSlots.end(); ++i)
        m_slotMap->insert(SlotMap::value_type(*i, -1));
    forgetSlotLookups();   // the cache starts empty
}

SlottedContainer::~SlottedContainer()
{
    delete m_slotMap;
    m_slotMap = nullptr;
}

bool SlottedContainer::isContentItemObservedWith(const Object &item) const
{
    if (Container::isContentItemObservedWith(item))
        return true;

    const ContainedByProperty *const containedBy = item.getContainedByProperty();
    if (!containedBy)
        return false;
    const SlottedContainmentProperty *const slotted = slottedPropertyOf(item);
    if (!slotted)
        return false;

    const int arrangementIndex = slotted->getCurrentArrangement();
    // an item whose arrangement is not set yet (mid transfer) is not in the container in its entirety
    if (containedBy->getContainedBy() == &getOwner() && arrangementIndex >= 0)
    {
        const SlottedContainmentProperty::SlotArrangement &slots = slotted->getSlotArrangement(arrangementIndex);
        for (SlottedContainmentProperty::SlotArrangement::const_iterator it = slots.begin(); it != slots.end(); ++it)
            if (SlotIdManager::getSlotObserveWithParent(*it))
                return true;
        return false;
    }

    // not in this container: judge by the arrangement the item would use
    ContainerErrorCode errorCode = CEC_Success;
    int firstArrangement = -1;
    const bool result = getFirstUnoccupiedArrangement(item, firstArrangement, errorCode);
    if (!result || errorCode != CEC_Success)
        return false;
    const SlottedContainmentProperty::SlotArrangement &slots = slotted->getSlotArrangement(firstArrangement);
    for (SlottedContainmentProperty::SlotArrangement::const_iterator it = slots.begin(); it != slots.end(); ++it)
        if (SlotIdManager::getSlotObserveWithParent(*it))
            return true;
    return false;
}

bool SlottedContainer::isContentItemExposedWith(const Object &item) const
{
    // [ClientImprovements] fastAlters (new code): Container::alter asks this for every content item of every creature every frame (the flag
    // table is built on the main thread only)
    if (FastAlters::isOnHere())
    {
        const bool fast = isContentItemExposedWithFast(item);
        if (FastAlters::isVerifying())
            FastAlters::noteVerify(fast == isContentItemExposedWithOriginal(item), "SlottedContainer::isContentItemExposedWith");
        return fast;
    }
    return isContentItemExposedWithOriginal(item);
}

bool SlottedContainer::isContentItemExposedWithOriginal(const Object &item) const
{
    if (Container::isContentItemExposedWith(item))
        return true;

    const ContainedByProperty *const containedBy = item.getContainedByProperty();
    if (!containedBy)
        return false;
    const SlottedContainmentProperty *const slotted = slottedPropertyOf(item);
    if (!slotted)
        return false;

    const int arrangementIndex = slotted->getCurrentArrangement();
    if (containedBy->getContainedBy() == &getOwner() && arrangementIndex >= 0)
    {
        const SlottedContainmentProperty::SlotArrangement &slots = slotted->getSlotArrangement(arrangementIndex);
        for (SlottedContainmentProperty::SlotArrangement::const_iterator it = slots.begin(); it != slots.end(); ++it)
            if (SlotIdManager::getSlotExposeWithParent(*it))
                return true;
        return false;
    }

    ContainerErrorCode errorCode = CEC_Success;
    int firstArrangement = -1;
    const bool result = getFirstUnoccupiedArrangement(item, firstArrangement, errorCode);
    if (!result || errorCode != CEC_Success)
        return false;
    const SlottedContainmentProperty::SlotArrangement &slots = slotted->getSlotArrangement(firstArrangement);
    for (SlottedContainmentProperty::SlotArrangement::const_iterator it = slots.begin(); it != slots.end(); ++it)
        if (SlotIdManager::getSlotExposeWithParent(*it))
            return true;
    return false;
}

// fastAlters (new code): with the slots' expose flags read from SlotIdManager's flat table (getSlotExposeWithParentFast: the same flags without a pointer
// chase per slot); the same calls otherwise, in the same order
bool SlottedContainer::isContentItemExposedWithFast(const Object &item) const
{
    if (Container::isContentItemExposedWith(item))
        return true;

    const ContainedByProperty *const containedBy = item.getContainedByProperty();
    if (!containedBy)
        return false;
    const SlottedContainmentProperty *const slotted = slottedPropertyOf(item);
    if (!slotted)
        return false;

    const int arrangementIndex = slotted->getCurrentArrangement();
    if (containedBy->getContainedBy() == &getOwner() && arrangementIndex >= 0)
    {
        const SlottedContainmentProperty::SlotArrangement &slots = slotted->getSlotArrangement(arrangementIndex);
        for (SlottedContainmentProperty::SlotArrangement::const_iterator it = slots.begin(); it != slots.end(); ++it)
            if (SlotIdManager::getSlotExposeWithParentFast(*it))
                return true;
        return false;
    }

    ContainerErrorCode errorCode = CEC_Success;
    int firstArrangement = -1;
    const bool result = getFirstUnoccupiedArrangement(item, firstArrangement, errorCode);
    if (!result || errorCode != CEC_Success)
        return false;
    const SlottedContainmentProperty::SlotArrangement &slots = slotted->getSlotArrangement(firstArrangement);
    for (SlottedContainmentProperty::SlotArrangement::const_iterator it = slots.begin(); it != slots.end(); ++it)
        if (SlotIdManager::getSlotExposeWithParentFast(*it))
            return true;
    return false;
}

bool SlottedContainer::canContentsBeObservedWith() const
{
    for (SlotMap::const_iterator i = m_slotMap->begin(); i != m_slotMap->end(); ++i)
        if (SlotIdManager::getSlotObserveWithParent(i->first))
            return true;
    return false;
}

bool SlottedContainer::add(Object &item, int arrangementIndex, ContainerErrorCode &error)
{
    error = CEC_Success;
    if (arrangementIndex < 0)
    {
        error = CEC_InvalidArrangement;
        return false;
    }

    SlottedContainmentProperty *const slottedProperty = slottedPropertyOf(item);
    if (!slottedProperty)
    {
        WarningStrictFatal("Tried to add an item %s to a slot container with no slotted property. Make sure its shared object template has a valid arrangement",
                           item.getNetworkId().getValueString().c_str());
        error = CEC_Unknown;
        return false;
    }

    if (!internalCheckSlottedAdd(item, arrangementIndex, error))
        return false;

    const int position = addToContents(item, error);
    if (position < 0)
        return false;

    if (!internalDoSlottedAdd(item, position, arrangementIndex))
    {
        WarningStrictFatal("internal Check add worked, but trying to do it failed.");
        error = CEC_Unknown;
        return false;
    }
    slottedProperty->setCurrentArrangement(arrangementIndex, true);
    return true;
}

bool SlottedContainer::add(Object &item, const SlotId &slotId, ContainerErrorCode &error)
{
    error = CEC_Success;
    SlottedContainmentProperty *const slottedProperty = slottedPropertyOf(item);
    if (!slottedProperty)
    {
        WarningStrictFatal("Tried to add an item %s to a slot container with no slotted property Make sure its shared object template has a valid arrangement ",
                           item.getNetworkId().getValueString().c_str());
        error = CEC_Unknown;
        return false;
    }
    return add(item, slottedProperty->getBestArrangementForSlot(slotId), error);
}

bool SlottedContainer::internalCheckSlottedAdd(Object &item, int arrangementIndex, ContainerErrorCode &error) const
{
    error = CEC_Success;
    if (arrangementIndex < 0)
    {
        error = CEC_InvalidArrangement;
        return false;
    }
    if (!slottedPropertyOf(item))
    {
        WarningStrictFatal("Tried to add an item %s to a slot container with no slotted property Make sure its shared object template has a valid arrangement",
                           item.getNetworkId().getValueString().c_str());
        error = CEC_Unknown;
        return false;
    }
    return mayAdd(item, arrangementIndex, error);
}

// claim every slot of the arrangement for the contents position (a missing or occupied slot is reported, the call still succeeds)
bool SlottedContainer::internalDoSlottedAdd(Object &item, int position, int arrangementIndex)
{
    if (arrangementIndex < 0)
        return false;

    SlottedContainmentProperty *const slottedProperty = slottedPropertyOf(item);
    const int numSlots = slottedProperty->getNumberOfSlots(arrangementIndex);
    for (int i = 0; i < numSlots; ++i)
    {
        SlotMap::iterator j = m_slotMap->find(slottedProperty->getSlotId(arrangementIndex, i));
        if (j == m_slotMap->end() || j->second != -1)
            WarningStrictFatal("We're trying to add an item to a slotted container that does not have a slot that this item %s with this arrangment %d can go into "
                               "or has something in it already.",
                               item.getNetworkId().getValueString().c_str(), arrangementIndex);
        else
            j->second = position;
    }
    forgetSlotLookups();   // the map changed
    return true;
}

int SlottedContainer::find(const SlotId &slot) const
{
    const SlotMap::const_iterator i = m_slotMap->find(slot);
    return i == m_slotMap->end() ? -1 : i->second;
}

Container::ContainedItem SlottedContainer::getObjectInSlot(const SlotId &slot, ContainerErrorCode &error)
{
    return static_cast<const SlottedContainer *>(this)->getObjectInSlot(slot, error);
}

const Container::ContainedItem SlottedContainer::getObjectInSlot(const SlotId &slot, ContainerErrorCode &error) const
{
    // [ClientImprovements] fastAlters (new code): one lookup of the slot map instead of hasSlot's and find's, through the container's cache of its last
    // two lookups (CreatureObject::alter asks every creature for its "ghost" slot every frame); the same answer and error code
    if (FastAlters::isOn())
    {
        error = CEC_Success;
        const int position = lookUpSlot(slot);
        if (FastAlters::isVerifying())
        {
            ContainerErrorCode originalError = CEC_Success;
            const ContainedItem originalItem = getObjectInSlotOriginal(slot, originalError);
            const ContainedItem fastItem = position >= 0 ? getContents(position) : CachedNetworkId();
            const ContainerErrorCode fastError = position == -2 ? CEC_NoSlot : (position < 0 ? CEC_NotFound : CEC_Success);
            FastAlters::noteVerify(originalError == fastError && originalItem.getNetworkId() == fastItem.getNetworkId(), "SlottedContainer::getObjectInSlot");
        }
        if (position == -2)
        {
            error = CEC_NoSlot;
            return CachedNetworkId();
        }
        if (position < 0)
        {
            error = CEC_NotFound;
            return CachedNetworkId();
        }
        return getContents(position);
    }
    return getObjectInSlotOriginal(slot, error);
}

// fastAlters (new code): the slot map's position of `slot`, -2 when the map has no such slot.  On the main thread through the cache of the last two lookups, which
// every write of the map forgets (forgetSlotLookups: internalDoSlottedAdd, internalRemove); the positions it holds are the map's own values, so getContents reads
// the same element as the original code
int SlottedContainer::lookUpSlot(const SlotId &slot) const
{
    const int id = slot.getSlotId();
    const bool cached = FastAlters::isOnMainThread();
    if (cached)
    {
        if (m_slotLookups.slot[0] == id)
            return m_slotLookups.position[0];
        if (m_slotLookups.slot[1] == id)
            return m_slotLookups.position[1];
    }
    const SlotMap::const_iterator i = m_slotMap->find(slot);
    const int position = i == m_slotMap->end() ? -2 : i->second;
    if (cached)
    {
        const unsigned entry = m_slotLookups.next;
        m_slotLookups.slot[entry] = id;
        m_slotLookups.position[entry] = position;
        m_slotLookups.next = entry ^ 1u;
    }
    return position;
}

void SlottedContainer::forgetSlotLookups() const
{
    m_slotLookups.slot[0] = m_slotLookups.slot[1] = SlotLookups::cms_none;
    m_slotLookups.next = 0;
}

const Container::ContainedItem SlottedContainer::getObjectInSlotOriginal(const SlotId &slot, ContainerErrorCode &error) const
{
    error = CEC_Success;
    if (!hasSlot(slot))
    {
        error = CEC_NoSlot;
        return CachedNetworkId();
    }
    const int position = find(slot);
    if (position < 0)
    {
        error = CEC_NotFound;
        return CachedNetworkId();
    }
    return getContents(position);
}

void SlottedContainer::getObjectsForCombatBone(uint32_t bone, std::vector<ContainedItem> &objects) const
{
    std::vector<SlotId> slots;
    SlotIdManager::findSlotIdsForCombatBone(bone, slots);
    ContainerErrorCode tmp = CEC_Success;
    for (std::vector<SlotId>::const_iterator iter = slots.begin(); iter != slots.end(); ++iter)
    {
        const ContainedItem item = getObjectInSlot(*iter, tmp);
        if (item.getNetworkId().isValid())
            objects.push_back(item);
    }
}

bool SlottedContainer::getFirstUnoccupiedArrangement(const Object &item, int &arrangementIndex, ContainerErrorCode &error) const
{
    error = CEC_Success;
    arrangementIndex = -1;
    std::vector<int> tmp;
    getValidArrangements(item, tmp, error, true, true);
    if (tmp.empty())
        return false;
    arrangementIndex = tmp.front();
    return true;
}

void SlottedContainer::getValidArrangements(const Object &item, std::vector<int> &returnList, ContainerErrorCode &error, bool returnOnFirst,
                                            bool unoccupiedArrangementsOnly) const
{
    error = CEC_Success;
    returnList.clear();

    const SlottedContainmentProperty *const slottedContainment = slottedPropertyOf(item);
    if (!slottedContainment)
    {
        error = CEC_WrongType;
        return;
    }

    const int numArrangements = slottedContainment->getNumberOfArrangements();
    for (int i = 0; i < numArrangements; ++i)
    {
        const int numSlots = slottedContainment->getNumberOfSlots(i);
        int availableSlots = 0;
        bool slotPresent = true;
        for (int j = 0; j < numSlots; ++j)
        {
            const SlotId slot = slottedContainment->getSlotId(i, j);
            if (!hasSlot(slot))
            {
                slotPresent = false;
                break;
            }
            if (unoccupiedArrangementsOnly && isSlotEmpty(slot, error))
                ++availableSlots;
        }
        if (slotPresent && (!unoccupiedArrangementsOnly || availableSlots == numSlots))
        {
            returnList.push_back(i);
            if (returnOnFirst)
                return;
        }
    }
    error = CEC_SlotOccupied;
}

void SlottedContainer::debugPrint(std::string &buffer) const
{
    char tempBuffer[1024];
    buffer += "====[BEGIN: slotted container]====\n";
    std::snprintf(tempBuffer, sizeof(tempBuffer), "container id [%s]: contains [%d] slots.\n", getOwner().getNetworkId().getValueString().c_str(),
                  static_cast<int>(m_slotMap->size()));
    buffer += tempBuffer;
    for (SlotMap::const_iterator it = m_slotMap->begin(); it != m_slotMap->end(); ++it)
    {
        std::snprintf(tempBuffer, sizeof(tempBuffer), "\tslot [%20s]: index [%3d]\n", SlotIdManager::getSlotName(it->first).getString(), it->second);
        buffer += tempBuffer;
    }
    buffer += "embedding container contents now:\n";
    Container::debugPrint(buffer);
    buffer += "====[END:   slotted container]====\n";
}

bool SlottedContainer::hasSlot(const SlotId &slot) const { return m_slotMap->find(slot) != m_slotMap->end(); }

// the valid slot ids of the container
void SlottedContainer::getSlotIdList(std::vector<SlotId> &slots) const
{
    for (SlotMap::const_iterator iter = m_slotMap->begin(); iter != m_slotMap->end(); ++iter)
        if (iter->first != SlotId::invalid)
            slots.push_back(iter->first);
}

bool SlottedContainer::isSlotEmpty(const SlotId &slot, ContainerErrorCode &error) const
{
    error = CEC_Success;
    if (!hasSlot(slot))
    {
        error = CEC_NoSlot;
        return false;
    }
    const bool empty = find(slot) == -1;
    if (!empty)
        error = CEC_SlotOccupied;
    return empty;
}

bool SlottedContainer::mayAdd(const Object &item, ContainerErrorCode &error) const
{
    error = CEC_Success;
    s_tempIntContainer.clear();
    getValidArrangements(item, s_tempIntContainer, error, false, false);
    for (std::vector<int>::const_iterator i = s_tempIntContainer.begin(); i != s_tempIntContainer.end(); ++i)
        if (mayAdd(item, *i, error))
            return true;
    return false;
}

bool SlottedContainer::mayAdd(const Object &item, int arrangementIndex, ContainerErrorCode &error) const
{
    error = CEC_Success;
    if (arrangementIndex < 0)
    {
        error = CEC_InvalidArrangement;
        return false;
    }
    if (item.getNetworkId() == getOwner().getNetworkId())
    {
        error = CEC_AddSelf;
        return false;
    }
    const SlottedContainmentProperty *const slottedContainment = slottedPropertyOf(item);
    if (!slottedContainment)
    {
        WarningStrictFatal("Tried to check slots with an item with no slotted containement property.");
        error = CEC_Unknown;
        return false;
    }

    const int numSlots = slottedContainment->getNumberOfSlots(arrangementIndex);
    for (int j = 0; j < numSlots; ++j)
    {
        const SlotId slot = slottedContainment->getSlotId(arrangementIndex, j);
        if (!isSlotEmpty(slot, error))
            return false;   // a slot does not exist or is occupied
    }
    return Container::mayAdd(item, error);
}

bool SlottedContainer::mayAdd(const Object &item, const SlotId &slotId, ContainerErrorCode &error) const
{
    error = CEC_Success;
    if (!isSlotEmpty(slotId, error))
        return false;
    const SlottedContainmentProperty *const slottedContainment = slottedPropertyOf(item);
    if (!slottedContainment)
    {
        WarningStrictFatal("Tried to check slots with an item with no slotted containement property.");
        error = CEC_Unknown;
        return false;
    }
    return mayAdd(item, slottedContainment->getBestArrangementForSlot(slotId), error);
}

// free every slot that points at the item's contents position
bool SlottedContainer::internalRemove(const Object &item)
{
    ContainerErrorCode tmp = CEC_Success;
    const int position = Container::find(item.getNetworkId(), tmp);
    if (position == -1)
    {
        WarningStrictFatal("SlottedContainer::internalRemove() called with an invalid item: container owner id=[%s], template=[%s]; item id=[%s], template=[%s]",
                           getOwner().getNetworkId().getValueString().c_str(), getOwner().getObjectTemplateName(),
                           item.getNetworkId().getValueString().c_str(), item.getObjectTemplateName());
        return false;
    }
    for (SlotMap::iterator i = m_slotMap->begin(); i != m_slotMap->end(); ++i)
        if (i->second == position)
            i->second = -1;
    forgetSlotLookups();   // the map changed
    return true;
}

bool SlottedContainer::remove(Object &item, ContainerErrorCode &error)
{
    error = CEC_Success;
    SlottedContainmentProperty *const slottedProperty = slottedPropertyOf(item);
    if (!slottedProperty)
    {
        WarningStrictFatal("Tried to remove an item %s to a slot container with no slotted property", item.getNetworkId().getValueString().c_str());
        error = CEC_Unknown;
        return false;
    }

    if (Container::find(item.getNetworkId(), error) == -1)
    {
        error = CEC_NotFound;
        return false;
    }
    if (!internalRemove(item))
    {
        error = CEC_Unknown;
        return false;
    }
    if (!Container::remove(item, error))
        return false;

    slottedProperty->setCurrentArrangement(-1, true);
    return true;
}

bool SlottedContainer::remove(ContainerIterator &pos, ContainerErrorCode &error)
{
    error = CEC_Success;
    Object *const obj = (*pos).getObject();
    if (obj)
        return remove(*obj, error);
    error = CEC_Unknown;
    return false;
}

// the plain interface is refused; callers use depersistSlotContents with the arrangement
int SlottedContainer::depersistContents(const Object &)
{
    WarningStrictFatal("Do not use this interface.  Use interface with arrangement instead.");
    return -1;
}

void SlottedContainer::depersistSlotContents(Object &item, int arrangementIndex)
{
    SlottedContainmentProperty *const slottedProperty = slottedPropertyOf(item);
    if (!slottedProperty)
    {
        WarningStrictFatal("Tried to add an item %s to a slot container with no slotted property\n", item.getNetworkId().getValueString().c_str());
        return;
    }

    // baselines depersist with arrangement -1
    if (arrangementIndex < 0)
    {
        (void)Container::depersistContents(item);
        return;
    }

    ContainerErrorCode error = CEC_Success;
    if (internalCheckSlottedAdd(item, arrangementIndex, error))
    {
        const int position = Container::depersistContents(item);
        if (!internalDoSlottedAdd(item, position, arrangementIndex))
            WarningStrictFatal("Could not depersist item [%s] into container [%s] because add item failed.  For some reason the base container prevented the "
                               "transfer.",
                               item.getNetworkId().getValueString().c_str(), getOwner().getNetworkId().getValueString().c_str());
        return;
    }

    // the saved arrangement is no longer possible: take another one that fits
    int arrangement = -1;
    if (!getFirstUnoccupiedArrangement(item, arrangement, error))
    {
        WarningStrictFatal("Could not depersist item [%s] into container [%s] because there was no good arrangement.  See previous warning.  We then attempted "
                           "to find a different arrangement to put the item into, because the item really belongs in this container, but could not because it was "
                           "either already occupied or the arrangement of the item was changed so that it cannot be placed in this container anymore.   This is "
                           "typically bad, and may result in the item being in an invalid state or even moved to 0 0 0 in the world.  This might happen because "
                           "the arrangement file was changed for this object and existing objects could no longer be persisted into their containers.",
                           item.getNetworkId().getValueString().c_str(), getOwner().getNetworkId().getValueString().c_str());
        return;
    }
    const int position = Container::depersistContents(item);
    if (position >= 0 && internalDoSlottedAdd(item, position, arrangement))
    {
        slottedProperty->setCurrentArrangement(arrangement, true);
        return;
    }
    WarningStrictFatal("Could not depersist item [%s] into container [%s] because add item failed.  We found a good different arrangement to add the item to, "
                       "but the base container prevented the transfer.",
                       item.getNetworkId().getValueString().c_str(), getOwner().getNetworkId().getValueString().c_str());
}

// internalRemove, Container::find, internalDoSlottedAdd with the new arrangement when both the position and the arrangement are valid
void SlottedContainer::updateArrangement(Object &item, int, int newArrangement)
{
    (void)internalRemove(item);
    ContainerErrorCode error = CEC_Success;
    const int position = Container::find(item.getNetworkId(), error);
    if (position >= 0 && newArrangement >= 0)
        (void)internalDoSlottedAdd(item, position, newArrangement);
}

bool SlottedContainer::internalItemRemoved(const Object &item)
{
    if (internalRemove(item))
        return Container::internalItemRemoved(item);
    return false;
}
