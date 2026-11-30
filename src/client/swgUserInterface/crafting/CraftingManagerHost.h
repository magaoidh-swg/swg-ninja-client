// CraftingManagerHost.h -- the CraftingHost (the seams of the crafting pages) bound to the reconstructed CuiCraftManager and ResourceTypeManager (package).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTINGMANAGERHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTINGMANAGERHOST_H

#include "CraftingHost.h"

class CraftingManagerHost : public CraftingHost
{
public:
    static CraftingManagerHost &get();
    static void install();          // CraftingHost::setHost(&get())

    virtual bool isSinglePlayer();                                                      // Game::getSinglePlayer through CuiManagersHost::isOfflineMode
    virtual int findCurrentStage();
    virtual ClientObject *getCraftingTool();
    virtual ClientObject *getCraftingStationHopperInput();
    virtual ManufactureSchematicObject *getManufactureSchematic();
    virtual ClientObject *getSchematicPrototype();
    virtual const std::vector<DraftSlot> &getSlots();
    virtual const std::pair<uint32_t, uint32_t> &getCurrentDraftSchematicCrc();
    virtual const std::vector<CraftDraftEntry> &getSchematics();
    virtual int getSlotTransferStatus(int slot);
    virtual void startCrafting(const NetworkId &tool);
    virtual void stopCrafting(bool confirmed, bool emitEndedMessage);
    virtual void requestDraftSlots(int draftIndex);
    virtual void transferToSlot(const NetworkId &id, int slot, int option);
    virtual void removeFromSlot(int slot, const NetworkId &targetContainer);
    virtual void assemble(bool confirmed);
    virtual NetworkId findResourceTypeByName(const Unicode::String &name);              // ResourceTypeManager::findTypeByName
};

#endif
