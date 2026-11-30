// SetupSharedObject.h -- the slot / arrangement / customization-id part of SetupSharedObject::install() and its Data block.
//
#ifndef SWG_SHARED_CONTAINER_SETUPSHAREDOBJECT_H
#define SWG_SHARED_CONTAINER_SETUPSHAREDOBJECT_H

#include <string>

class SetupSharedObject
{
public:
    struct SlotData
    {
        SlotData() : useSlotIdManager(false), slotLoadHardpointNames(false), useCustomizationIdManager(false) {}

        void setUseSlotIdManager(bool loadHardpointNames);
        void setUseCustomizationIdManager();

        bool useSlotIdManager;                    // +0x04
        std::string slotDefinitionFile;           // *(+0x08)
        bool slotLoadHardpointNames;              // +0x0c
        bool useCustomizationIdManager;           // (+0x18 != NULL)
        std::string customizationIdManagerFile;   // *(+0x18)
    };

    // The slot / customization portion of (installSlots, then installCustomizationIdManager; hosts that need nothing in between).
    static void installSlotsAndCustomization(const SlotData &data);
    // The two parts at their own places: runs the movement table step and AlterScheduler::install between them.
    static void installSlots(const SlotData &data);
    static void installCustomizationIdManager(const SlotData &data);
    static void removeSlotsAndCustomization();
};

#endif
