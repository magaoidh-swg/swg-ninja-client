// SlottedContainer.h -- a container whose contents occupy named slots (the equipment of a creature, the parts of a ship ...).
//
#ifndef SWG_SHARED_OBJECT_SLOTTEDCONTAINER_H
#define SWG_SHARED_OBJECT_SLOTTEDCONTAINER_H

#include "Container.h"
#include "SlotId.h"

#include <map>
#include <vector>

class SlottedContainer : public Container
{
public:
    static PropertyId getClassPropertyId();

    SlottedContainer(Object &owner, const std::vector<SlotId> &validSlots);
    virtual ~SlottedContainer();

    virtual bool isContentItemObservedWith(const Object &item) const;
    virtual bool isContentItemExposedWith(const Object &item) const;
    virtual bool canContentsBeObservedWith() const;

    bool add(Object &item, int arrangementIndex, ContainerErrorCode &error);
    bool add(Object &item, const SlotId &slotId, ContainerErrorCode &error);
    ContainedItem getObjectInSlot(const SlotId &slot, ContainerErrorCode &error);
    const ContainedItem getObjectInSlot(const SlotId &slot, ContainerErrorCode &error) const;
    void getObjectsForCombatBone(uint32_t bone, std::vector<ContainedItem> &objects) const;

    bool getFirstUnoccupiedArrangement(const Object &item, int &arrangementIndex, ContainerErrorCode &error) const;
    void getValidArrangements(const Object &item, std::vector<int> &returnList, ContainerErrorCode &error, bool returnOnFirst = false,
                              bool unoccupiedArrangementsOnly = false) const;
    bool hasSlot(const SlotId &slot) const;
    bool isSlotEmpty(const SlotId &slot, ContainerErrorCode &error) const;

    virtual void debugPrint(std::string &buffer) const;

    virtual bool mayAdd(const Object &item, ContainerErrorCode &error) const;
    bool mayAdd(const Object &item, int arrangementIndex, ContainerErrorCode &error) const;
    bool mayAdd(const Object &item, const SlotId &slotId, ContainerErrorCode &error) const;
    virtual bool remove(Object &item, ContainerErrorCode &error);
    virtual bool remove(ContainerIterator &pos, ContainerErrorCode &error);

    void getSlotIdList(std::vector<SlotId> &slots) const;

    // persistence interface (do not call directly)
    virtual int depersistContents(const Object &item);
    void depersistSlotContents(Object &item, int arrangement);
    virtual bool internalItemRemoved(const Object &item);
    // the arrangement of an item that is already in the container changed (ClientObject::handleContainerChange): the item leaves its old
    // slots and takes the slots of the new arrangement (oldArrangement is not read by the original)
    void updateArrangement(Object &item, int oldArrangement, int newArrangement);

    // test support: the slot -> contents index map
    const std::map<SlotId, int> &getSlotMapForTesting() const { return *m_slotMap; }

private:
    typedef std::map<SlotId, int> SlotMap;

    int find(const SlotId &slot) const;
    // [ClientImprovements] fastAlters (new code): the original's bodies and the fast variant (SlottedContainer.cpp)
    bool isContentItemExposedWithOriginal(const Object &item) const;
    bool isContentItemExposedWithFast(const Object &item) const;
    const ContainedItem getObjectInSlotOriginal(const SlotId &slot, ContainerErrorCode &error) const;
    int lookUpSlot(const SlotId &slot) const;
    void forgetSlotLookups() const;
    bool internalCheckSlottedAdd(Object &item, int arrangementIndex, ContainerErrorCode &error) const;
    bool internalDoSlottedAdd(Object &item, int position, int arrangementIndex);
    bool internalRemove(const Object &item);

    SlottedContainer();
    SlottedContainer(const SlottedContainer &);
    SlottedContainer &operator=(const SlottedContainer &);

    SlotMap *m_slotMap;   // +0x20

    // [ClientImprovements] fastAlters (new code; not in the original's layout): the last two lookups of the slot map (lookUpSlot)
    struct SlotLookups
    {
        static constexpr int cms_none = -2147483647 - 1;   // no slot id
        int slot[2];
        int position[2];
        unsigned next;
    };
    mutable SlotLookups m_slotLookups;
};

#endif
