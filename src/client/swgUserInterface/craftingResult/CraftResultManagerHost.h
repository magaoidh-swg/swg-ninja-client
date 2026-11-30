// CraftResultManagerHost.h -- the CraftResultHost::Host (the seams of the crafting pages) bound to the reconstructed CuiCraftManager (package).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTRESULTMANAGERHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTRESULTMANAGERHOST_H

#include "CraftResultHost.h"

namespace CraftResultManagerHost
{
    class Host : public CraftResultHost::Host
    {
    public:
        virtual int findCurrentStage();
        virtual int getFinalState();
        virtual void setFinalState(int state);
        virtual int findCraftingLevel();
        virtual int findPlayerCurrentExperimentPoints(bool randomizeSinglePlayer);
        virtual ManufactureSchematicObject *getManufactureSchematic();
        virtual ClientObject *getSchematicPrototype();
        virtual bool canManufacture();
        virtual const std::pair<uint32_t, uint32_t> &getCurrentDraftSchematicCrc();
        virtual const Unicode::String &getLocalizedAssemblyResult();
        virtual void customize();
        virtual void experiment(const std::vector<std::pair<int, int> > &attribExp);
        virtual void complete(bool confirmed, bool practice);
        virtual void stopCrafting(bool confirmed, bool emitEndedMessage);
        virtual bool getSinglePlayer();
        virtual ClientObject *getPlayerDatapad();
        virtual int randomDraw();
    };

    Host &get();
    void install();      // CraftResultHost::setHost(&get())
}

#endif
