// CuiCraftManagerHost.cpp -- the default host of CuiCraftManager (see CuiCraftManagerHost.h).
#include "CuiCraftManagerHost.h"

#include "ClientObject.h"
#include "Controller.h"
#include "Fatal.h"
#include "CreatureObject.h"
#include "CuiCraftManager.h"
#include "CuiManagersHost.h"
#include "CuiMessageBox.h"
#include "PlayerObject.h"
#include "TangibleObject.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"

#include <cstdio>
#include <set>

namespace
{
    CuiCraftManagerHost *s_host = nullptr;

    std::set<std::string> &reports()
    {
        static std::set<std::string> *const logged = new std::set<std::string>;
        return *logged;
    }

    const PlayerObject *playerGhost()
    {
        const Object *const creature = CuiManagersHost::get().getPlayerCreatureObject();      // Game::getPlayerCreature
        const CreatureObject *const c = dynamic_cast<const CreatureObject *>(creature);
        return c ? c->getPlayerObject() : nullptr;
    }

    CuiMessageBox *asBox(CuiCraftManagerHost::BoxHandle h) { return static_cast<CuiMessageBox *>(h); }
}

void CuiCraftManagerHost::unimplemented(const char *what)
{
    const std::string text(what ? what : "");
    if (reports().insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

void CuiCraftManagerHost::setHost(CuiCraftManagerHost *host) { s_host = host; }

CuiCraftManagerHost &CuiCraftManagerHost::get()
{
    static CuiCraftManagerHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

bool CuiCraftManagerHost::isSinglePlayer() { return CuiManagersHost::get().isOfflineMode(); }

bool CuiCraftManagerHost::hasController() { return CuiManagersHost::get().playerHasController(); }

void CuiCraftManagerHost::appendControllerMessage(int message, MessageQueue::Data *data)
{
    Object *const player = const_cast<Object *>(CuiManagersHost::get().getPlayerCreatureObject());
    Controller *const controller = player ? player->getController() : nullptr;
    if (!controller)
    {
        delete data;
        unimplemented("CuiCraftManagerHost::appendControllerMessage: no player controller (Game::getPlayer)");
        return;
    }
    controller->appendMessage(message, 0.0f, data, 0x83);         // SEND | RELIABLE | DEST_SERVER
}

int CuiCraftManagerHost::getPlayerCraftingStage()
{
    const PlayerObject *const ghost = playerGhost();
    return ghost ? ghost->getCraftingStage() : 0;                 // PlayerObject +0x3BC (the value of the variable at +0x3B0)
}

int CuiCraftManagerHost::getPlayerCraftingLevel()
{
    const PlayerObject *const ghost = playerGhost();
    return ghost ? ghost->getExperimentFlag() : 0;                // PlayerObject +0x394 (the value of the variable at +0x388)
}

int CuiCraftManagerHost::getPlayerExperimentPoints()
{
    const PlayerObject *const ghost = playerGhost();
    return ghost ? ghost->getExperimentationPoints() : 0;         // PlayerObject +0x3A8 (the value of the variable at +0x39C)
}

ClientObject *CuiCraftManagerHost::getCraftingStation()
{
    // The original reads the CachedNetworkId at PlayerObject +0x3D8: the value of the AutoDeltaVariable<CachedNetworkId> at +0x3C8 (the constructor builds the two
    // CachedNetworkIds at +0x3D8 / +0x3E8).  The reconstructed PlayerObject types that variable as AutoDeltaVariable<NetworkId> (getNearestCraftingStation): the same variable.
    const PlayerObject *const ghost = playerGhost();
    if (!ghost)
        return nullptr;
    const CachedNetworkId station(ghost->getNearestCraftingStation());
    Object *const o = station.getObject();
    return o ? o->asClientObject() : nullptr;
}

bool CuiCraftManagerHost::getConfirmCrafting()
{
    unimplemented("CuiCraftManagerHost::getConfirmCrafting (CuiPreferences::getConfirmCrafting): answers false (no confirmation boxes)");
    return false;
}

void CuiCraftManagerHost::examineLookAtTarget()
{
    unimplemented("CuiCraftManagerHost::examineLookAtTarget (look-at target + CuiMenuInfoTypes::executeCommandForMenu)");
}

void CuiCraftManagerHost::toolStartCrafting(TangibleObject &tool)
{
    tool.startCrafting();       // the crafting synchronized ui + the "synchronizedUiListen" command
}

void CuiCraftManagerHost::toolStopCrafting(TangibleObject &tool)
{
    tool.stopCrafting();        // the "synchronizedUiStopListening" command
}

ClientObject *CuiCraftManagerHost::findHopperOutputContent(ClientObject &tool)
{
    const std::string &slotName = CuiCraftManager::getHopperOutputSlotName();                  // "anythingCanMod1"
    const SlotId slot = SlotIdManager::findSlotId(slotName);
    if (slot == SlotId::invalid)
    {
        Warning("invalid slot %s", slotName.c_str());
        return nullptr;
    }
    const SlottedContainer *const container = dynamic_cast<const SlottedContainer *>(static_cast<const Object &>(tool).getSlottedContainerProperty());
    if (!container)
        return nullptr;
    Container::ContainerErrorCode error = Container::CEC_Success;
    const CachedNetworkId item(container->getObjectInSlot(slot, error));
    Object *const found = item.getObject();
    return found ? found->asClientObject() : nullptr;
}

ClientObject *CuiCraftManagerHost::getStationHopperInput(ClientObject &station)
{
    static const SlotId s_inputHopperId = SlotIdManager::findSlotId(std::string("ingredient_hopper"));   // the function static of the original (flag, string)
    const SlottedContainer *const container = dynamic_cast<const SlottedContainer *>(static_cast<const Object &>(station).getSlottedContainerProperty());
    if (!container)
        return nullptr;
    Container::ContainerErrorCode error = Container::CEC_Success;
    const CachedNetworkId item(container->getObjectInSlot(s_inputHopperId, error));
    Object *const found = item.getObject();
    return found ? found->asClientObject() : nullptr;
}

void CuiCraftManagerHost::createInfoBox(const Unicode::String &text) { CuiMessageBox::createInfoBox(text); }

CuiCraftManagerHost::BoxHandle CuiCraftManagerHost::createMessageBox(const Unicode::String &text) { return CuiMessageBox::createMessageBox(text); }

CuiCraftManagerHost::BoxHandle CuiCraftManagerHost::createYesNoBox(const Unicode::String &text) { return CuiMessageBox::createYesNoBox(text); }

void CuiCraftManagerHost::setBoxRunner(BoxHandle box)
{
    if (box)
        asBox(box)->setRunner(true, true);
}

void CuiCraftManagerHost::connectBox(BoxHandle box)
{
    if (box)
        asBox(box)->connectToMessages(CuiCraftManager::getReceiver());
}

void CuiCraftManagerHost::closeBox(BoxHandle box)
{
    if (box)
        asBox(box)->closeMessageBox();
}

void CuiCraftManagerHost::simulatorStartCrafting() { unimplemented("CuiCraftManagerSimulator::startCrafting (single player)"); }
void CuiCraftManagerHost::simulatorRequestDraftSlots() { unimplemented("CuiCraftManagerSimulator::requestDraftSlots (single player)"); }
void CuiCraftManagerHost::simulatorStopCrafting() { unimplemented("CuiCraftManagerSimulator::stopCrafting (single player)"); }
void CuiCraftManagerHost::simulatorUpdateManufactureSchematic(CachedNetworkId &) { unimplemented("CuiCraftManagerSimulator::onGetManufacturingSchematic (single player)"); }
void CuiCraftManagerHost::simulatorUpdatePrototype(CachedNetworkId &) { unimplemented("CuiCraftManagerSimulator::onGetSchematicPrototype (single player)"); }

int CuiCraftManagerHost::simulatorExperimentPoints(bool)
{
    unimplemented("CuiCraftManagerSimulator::onFindPlayerCurrentExperimentPoints (single player)");
    return 0;
}
