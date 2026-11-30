// SetupSharedObject.cpp -- see SetupSharedObject.h.
#include "SetupSharedObject.h"
#include "ArrangementDescriptorList.h"
#include "CustomizationIdManager.h"
#include "SlotDescriptorList.h"
#include "SlotIdManager.h"

void SetupSharedObject::SlotData::setUseSlotIdManager(bool loadHardpointNames)
{
    useSlotIdManager = true;
    slotDefinitionFile = "abstract/slot/slot_definition/slot_definitions.iff";
    slotLoadHardpointNames = loadHardpointNames;
}

void SetupSharedObject::SlotData::setUseCustomizationIdManager()
{
    useCustomizationIdManager = true;
    customizationIdManagerFile = "customization/customization_id_manager.iff";
}

void SetupSharedObject::installSlotsAndCustomization(const SlotData &data)
{
    // the blanket UNIMPLEMENTED line is gone.  The other steps of belong to SetupSharedObjectCore (reconstructed there, in order); only the
    // three MemoryBlockManager pools of the containment properties are left out because pooled allocation has no observable behaviour.
    installSlots(data);
    installCustomizationIdManager(data);
}

void SetupSharedObject::installSlots(const SlotData &data)
{
    if (data.useSlotIdManager)
    {
        SlotIdManager::install(data.slotDefinitionFile, data.slotLoadHardpointNames);
        SlotDescriptorList::install();
        ArrangementDescriptorList::install();
    }
}

void SetupSharedObject::installCustomizationIdManager(const SlotData &data)
{
    if (data.useCustomizationIdManager)
        CustomizationIdManager::install(data.customizationIdManagerFile.c_str());
}

void SetupSharedObject::removeSlotsAndCustomization()
{
    // exit chain runs in reverse installation order
    if (CustomizationIdManager::isInstalled()) CustomizationIdManager::remove();
    if (ArrangementDescriptorList::isInstalled()) ArrangementDescriptorList::remove();
    if (SlotDescriptorList::isInstalled()) SlotDescriptorList::remove();
    if (SlotIdManager::isInstalled()) SlotIdManager::remove();
}
