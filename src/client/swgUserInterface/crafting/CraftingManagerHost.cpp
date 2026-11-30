// CraftingManagerHost.cpp -- see CraftingManagerHost.h.
#include "CraftingManagerHost.h"

#include "CuiCraftManager.h"
#include "CuiManagersHost.h"
#include "ResourceTypeManager.h"

CraftingManagerHost &CraftingManagerHost::get()
{
    static CraftingManagerHost s_host;
    return s_host;
}

void CraftingManagerHost::install() { CraftingHost::setHost(&get()); }

bool CraftingManagerHost::isSinglePlayer() { return CuiManagersHost::get().isOfflineMode(); }
int CraftingManagerHost::findCurrentStage() { return CuiCraftManager::findCurrentStage(); }
ClientObject *CraftingManagerHost::getCraftingTool() { return CuiCraftManager::getCraftingTool(); }
ClientObject *CraftingManagerHost::getCraftingStationHopperInput() { return CuiCraftManager::getCraftingStationHopperInput(); }
ManufactureSchematicObject *CraftingManagerHost::getManufactureSchematic() { return CuiCraftManager::getManufactureSchematic(); }
ClientObject *CraftingManagerHost::getSchematicPrototype() { return CuiCraftManager::getSchematicPrototype(); }
const std::vector<DraftSlot> &CraftingManagerHost::getSlots() { return CuiCraftManager::getSlots(); }
const std::pair<uint32_t, uint32_t> &CraftingManagerHost::getCurrentDraftSchematicCrc() { return CuiCraftManager::getCurrentDraftSchematicCrc(); }
const std::vector<CraftDraftEntry> &CraftingManagerHost::getSchematics() { return CuiCraftManager::getSchematics(); }
int CraftingManagerHost::getSlotTransferStatus(int slot) { return CuiCraftManager::getSlotTransferStatus(slot); }
void CraftingManagerHost::startCrafting(const NetworkId &tool) { CuiCraftManager::startCrafting(tool); }
void CraftingManagerHost::stopCrafting(bool confirmed, bool emitEndedMessage) { CuiCraftManager::stopCrafting(confirmed, emitEndedMessage); }
void CraftingManagerHost::requestDraftSlots(int draftIndex) { CuiCraftManager::requestDraftSlots(draftIndex); }
void CraftingManagerHost::transferToSlot(const NetworkId &id, int slot, int option) { CuiCraftManager::transferToSlot(id, slot, option); }
void CraftingManagerHost::removeFromSlot(int slot, const NetworkId &targetContainer) { CuiCraftManager::removeFromSlot(slot, targetContainer); }
void CraftingManagerHost::assemble(bool confirmed) { CuiCraftManager::assemble(confirmed); }
NetworkId CraftingManagerHost::findResourceTypeByName(const Unicode::String &name) { return ResourceTypeManager::findTypeByName(name); }
