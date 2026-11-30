// SlotId.h -- opaque index of a slot in the SlotIdManager's name-sorted slot table.
//
#ifndef SWG_SHARED_CONTAINER_SLOTID_H
#define SWG_SHARED_CONTAINER_SLOTID_H
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class SlotId
{
public:
    static const SlotId invalid;

    SlotId() : m_slot(-1) {}
    explicit SlotId(int slot) : m_slot(slot) {}

    int getSlotId() const { return m_slot; }
    bool operator==(const SlotId &rhs) const { return m_slot == rhs.m_slot; }
    bool operator!=(const SlotId &rhs) const { return m_slot != rhs.m_slot; }
    bool operator<(const SlotId &rhs) const { return m_slot < rhs.m_slot; }
    bool render() const { return true; }

private:
    int m_slot;
};

SWG_ORIGINAL_LAYOUT(sizeof(SlotId) == 4, "original SlotId is a bare int");

#endif
