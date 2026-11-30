// SlottedContainmentProperty.cpp -- see SlottedContainmentProperty.h.
#include "SlottedContainmentProperty.h"

#include "Fatal.h"
#include "Object.h"
#include "SlotIdManager.h"

PropertyId SlottedContainmentProperty::getClassPropertyId() { return 0xed3067a9u; }

SlottedContainmentProperty::SlottedContainmentProperty(Object &owner)
    : Property(getClassPropertyId(), owner), m_arrangementList(), m_currentArrangement(-1)
{
    // every slot that can hold anything gets an arrangement of its own
    const SlotIdManager::AnythingSlotVector anythingSlots = SlotIdManager::getSlotsThatHoldAnything();
    for (SlotIdManager::AnythingSlotVector::const_iterator i = anythingSlots.begin(); i != anythingSlots.end(); ++i)
    {
        SlotArrangement arrangement;
        arrangement.push_back(SlotIdManager::findSlotId(*i));
        addArrangement(arrangement);
    }
}

SlottedContainmentProperty::~SlottedContainmentProperty() {}

void SlottedContainmentProperty::addArrangement(const SlotArrangement &arrangement)
{
    if (arrangement.size() > 0xffe)
    {
        WarningStrictFatal("Cannot add this arrangement.  It is too big.");
        return;
    }
    m_arrangementList.push_back(arrangement);
}

bool SlottedContainmentProperty::canManipulateArrangement(int arrangementIndex) const
{
    if (arrangementIndex < 0)
    {
        WarningStrictFatal("Passed -1 to canManipulateArrangement");
        return true;
    }
    const int numArrangements = getNumberOfArrangements();
    if (numArrangements == 0)
        return false;
    if (numArrangements <= arrangementIndex)
    {
        WarningStrictFatal("Tried to pass an invalid arrangement index %d for object %s", arrangementIndex,
                           getOwner().getNetworkId().getValueString().c_str());
        return false;
    }
    const SlotArrangement &slots = m_arrangementList[static_cast<size_t>(arrangementIndex)];
    for (SlotArrangement::const_iterator i = slots.begin(); i != slots.end(); ++i)
        if (!SlotIdManager::isSlotPlayerModifiable(*i))
            return false;
    return true;
}

// the arrangement that lists the slot nearest to the front of its slot list (the first such arrangement wins a tie)
int SlottedContainmentProperty::getBestArrangementForSlot(const SlotId &slotId) const
{
    int bestValue = SCP_MaxArrangementSize;
    int bestArrangement = -1;
    int arrangementIndex = 0;
    for (ArrangementList::const_iterator i = m_arrangementList.begin(); i != m_arrangementList.end(); ++i, ++arrangementIndex)
    {
        int slotIndex = 0;
        for (SlotArrangement::const_iterator j = i->begin(); j != i->end(); ++j, ++slotIndex)
        {
            if (slotId == *j && slotIndex < bestValue)
            {
                bestValue = slotIndex;
                bestArrangement = arrangementIndex;
                break;
            }
        }
        if (bestValue == 0)
            break;
    }
    return bestArrangement;
}

int SlottedContainmentProperty::getNumberOfArrangements() const { return static_cast<int>(m_arrangementList.size()); }

int SlottedContainmentProperty::getNumberOfSlots(int arrangementIndex) const
{
    const int numArrangements = getNumberOfArrangements();
    if (numArrangements == 0)
        return 0;
    if (arrangementIndex < 0 || numArrangements <= arrangementIndex)
    {
        WarningStrictFatal("Tried to pass an invalid arrangement index to this slotted container");
        return 0;
    }
    return static_cast<int>(m_arrangementList[static_cast<size_t>(arrangementIndex)].size());
}

// an invalid index is reported and the first arrangement is returned, as in the original
const SlottedContainmentProperty::SlotArrangement &SlottedContainmentProperty::getSlotArrangement(int arrangementIndex) const
{
    if (arrangementIndex >= 0 && arrangementIndex < getNumberOfArrangements())
        return m_arrangementList[static_cast<size_t>(arrangementIndex)];
    WarningStrictFatal("Tried to pass an invalid arrangement index to getSlotArrangement");
    return m_arrangementList[0];
}

SlotId SlottedContainmentProperty::getSlotId(int arrangementIndex, int slotIndex) const
{
    if (arrangementIndex < 0)
    {
        WarningStrictFatal("Tried to pass a negative arrangement index [%d] to this slotted container", arrangementIndex);
        return SlotId::invalid;
    }
    if (slotIndex < 0)
    {
        WarningStrictFatal("Tried to pass a negative slotIndex [%d] to this slotted container", slotIndex);
        return SlotId::invalid;
    }
    int num = getNumberOfArrangements();
    if (num == 0)
        return SlotId::invalid;
    if (num < arrangementIndex)
    {
        WarningStrictFatal("Tried to pass an invalid arrangement index to this slotted container");
        return SlotId::invalid;
    }
    num = getNumberOfSlots(arrangementIndex);
    if (num == 0)
        return SlotId::invalid;
    if (num < slotIndex)
    {
        WarningStrictFatal("Tried to pass an invalid slot index to this slotted container");
        return SlotId::invalid;
    }
    return m_arrangementList[static_cast<size_t>(arrangementIndex)][static_cast<size_t>(slotIndex)];
}

bool SlottedContainmentProperty::isInAppearanceSlot() const
{
    const int arrangement = getCurrentArrangement();
    const int numSlots = getNumberOfSlots(arrangement);
    for (int i = 0; i < numSlots; ++i)
        if (SlotIdManager::isSlotAppearanceRelated(getSlotId(arrangement, i)))
            return true;
    return false;
}

void SlottedContainmentProperty::setCurrentArrangement(int arrangement, bool local)
{
    if (m_currentArrangement != arrangement)
    {
        const int oldValue = m_currentArrangement;
        m_currentArrangement = arrangement;
        getOwner().arrangementModified(oldValue, arrangement, local);
    }
}
