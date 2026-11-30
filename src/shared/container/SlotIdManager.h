// SlotIdManager.h -- maps slot names to SlotIds and carries per-slot flags loaded from slot_definitions.iff.
//
#ifndef SWG_SHARED_CONTAINER_SLOTIDMANAGER_H
#define SWG_SHARED_CONTAINER_SLOTIDMANAGER_H

#include "CrcName.h"
#include "Iff.h"
#include "SlotId.h"
#include <string>
#include <vector>

class SlotIdManager
{
public:
    typedef std::vector<std::string> AnythingSlotVector;

    static void install(const std::string &filename, bool loadHardpointNameData);
    static void remove();
    static bool isInstalled();

    static SlotId findSlotId(const CrcName &slotName);
    static SlotId findSlotId(const std::string &slotName);                          // convenience (normalizing)
    static void findSlotIdsForCombatBone(uint32_t bone, std::vector<SlotId> &slots);
    static const CrcName &getSlotName(const SlotId &slotId);
    static bool isSlotPlayerModifiable(const SlotId &slotId);
    static bool isSlotAppearanceRelated(const SlotId &slotId);
    static const CrcName &getSlotHardpointName(const SlotId &slotId);
    static bool getSlotObserveWithParent(const SlotId &slotId);
    static bool getSlotExposeWithParent(const SlotId &slotId);
    static int getSlotCount();
    static SlotId getSlotIdByIndex(int index);
    static const AnythingSlotVector &getSlotsThatHoldAnything();
    static uint16_t getSlotCombatBone(const SlotId &slotId);                        // Slot +0x24

private:
    static void load_0006(Iff &iff, bool loadHardpointNameData);
};

#endif
