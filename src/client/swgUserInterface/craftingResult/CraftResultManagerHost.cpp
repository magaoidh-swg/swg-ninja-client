// CraftResultManagerHost.cpp -- see CraftResultManagerHost.h.
#include "CraftResultManagerHost.h"

#include "CuiCraftManager.h"
#include "CreatureObject.h"
#include "CuiManagersHost.h"
#include "Random.h"

namespace CraftResultManagerHost
{
    Host &get()
    {
        static Host s_host;
        return s_host;
    }

    void install() { CraftResultHost::setHost(&get()); }

    int Host::findCurrentStage() { return CuiCraftManager::findCurrentStage(); }
    int Host::getFinalState() { return static_cast<int>(CuiCraftManager::getFinalState()); }
    void Host::setFinalState(int state) { CuiCraftManager::setFinalState(static_cast<CuiCraftManager::FinalState>(state)); }
    int Host::findCraftingLevel() { return CuiCraftManager::findCraftingLevel(); }
    int Host::findPlayerCurrentExperimentPoints(bool randomizeSinglePlayer) { return CuiCraftManager::findPlayerCurrentExperimentPoints(randomizeSinglePlayer); }
    ManufactureSchematicObject *Host::getManufactureSchematic() { return CuiCraftManager::getManufactureSchematic(); }
    ClientObject *Host::getSchematicPrototype() { return CuiCraftManager::getSchematicPrototype(); }
    bool Host::canManufacture() { return CuiCraftManager::canManufacture(); }
    const std::pair<uint32_t, uint32_t> &Host::getCurrentDraftSchematicCrc() { return CuiCraftManager::getCurrentDraftSchematicCrc(); }
    const Unicode::String &Host::getLocalizedAssemblyResult() { return CuiCraftManager::getLocalizedAssemblyResult(); }
    void Host::customize() { CuiCraftManager::customize(); }
    void Host::experiment(const std::vector<std::pair<int, int> > &attribExp) { CuiCraftManager::experiment(attribExp); }
    void Host::complete(bool confirmed, bool practice) { CuiCraftManager::complete(confirmed, practice); }
    void Host::stopCrafting(bool confirmed, bool emitEndedMessage) { CuiCraftManager::stopCrafting(confirmed, emitEndedMessage); }
    bool Host::getSinglePlayer() { return CuiManagersHost::get().isOfflineMode(); }

    // CuiInventoryManager::getPlayerDatapad = the "datapad" slot object of the player creature (CreatureObject::getDatapad)
    ClientObject *Host::getPlayerDatapad()
    {
        const CreatureObject *const creature = dynamic_cast<const CreatureObject *>(CuiManagersHost::get().getPlayerCreatureObject());   // Game::getPlayerCreature
        return creature ? creature->getDatapad() : nullptr;
    }

    // RandomGenerator::random on the global generator (Random::random); the single player summary is its only user.  Without an
    // installed generator (a tool that never ran SetupSharedRandom::install) it answers 0 like the unbound default instead of dereferencing a null generator.
    int Host::randomDraw() { return Random::isInstalled() ? static_cast<int>(Random::random()) : 0; }
}
