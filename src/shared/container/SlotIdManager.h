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

    // ---- [ClientImprovements] fastAlters (ORIGINAL DESIGN, no original counterpart: only the fast alter paths call these) ----
    // changes whenever the slot table does (install, remove): a cached slot id or flag is valid for one generation
    static unsigned getGeneration();
    // findSlotId(std::string(slotName)) through a small cache of the names asked for last: the cache keeps what findSlotId answered for exactly these bytes in this
    // generation, so the answer is the same (CreatureObject::getObjectInSlot asks for "ghost" for every creature every frame)
    static SlotId findSlotIdCached(const char *slotName);
    // getSlotExposeWithParent from a flat table of the flags (built on the first call of a generation): the same answer; an id out of range goes to
    // getSlotExposeWithParent (its fatal)
    static bool getSlotExposeWithParentFast(const SlotId &slotId);

private:
    static void load_0006(Iff &iff, bool loadHardpointNameData);
};

#endif
