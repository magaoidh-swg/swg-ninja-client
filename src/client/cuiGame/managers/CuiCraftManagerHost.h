// CuiCraftManagerHost.h -- what CuiCraftManager needs from the parts of the client that no reconstructed package provides (yet).
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUICRAFTMANAGERHOST_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUICRAFTMANAGERHOST_H

#include "CachedNetworkId.h"
#include "CuiCraftMessages.h"
#include "MessageQueue.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <vector>

class ClientObject;
class TangibleObject;

class CuiCraftManagerHost
{
public:
    typedef void *BoxHandle;      // a CuiMessageBox * (the original keeps the raw pointers in file statics and compares them)

    virtual ~CuiCraftManagerHost() {}

    // ---- Game / the player ---------------------------------------------------------------------------------------------------------------------------------------
    virtual bool isSinglePlayer();                                                  // Game::getSinglePlayer; default CuiManagersHost::isOfflineMode
    virtual bool hasController();                                                   // Game::getPlayer->getController != 0
    virtual void appendControllerMessage(int message, MessageQueue::Data *data);    // appended to the player's controller with (message, 0.0f, data, 0x83 = SEND | RELIABLE | DEST_SERVER); owns `data`
    virtual int getPlayerCraftingStage();                                           // the player's PlayerObject crafting stage (+0x3BC); 0 without a player
    virtual int getPlayerCraftingLevel();                                           // the PlayerObject's variable at +0x394; 0 without a player
    virtual int getPlayerExperimentPoints();                                        // the PlayerObject's experimentation points (+0x3A8)
    virtual ClientObject *getCraftingStation();                                     // the object of the CachedNetworkId at PlayerObject +0x3D8
    virtual bool getConfirmCrafting();                                              // CuiPreferences::getConfirmCrafting
    virtual void examineLookAtTarget();                                             // case 0x10F: the player creature's look-at target (+0x598) goes to CuiMenuInfoTypes::executeCommandForMenu(EXAMINE = 7, id, 0)

    // ---- objects (the container lookups, the object ids and the manufacture schematic are the reconstructed classes, used directly) ------------------------------------
    virtual void toolStartCrafting(TangibleObject &tool);                           // the tool opens its crafting synchronized ui
    virtual void toolStopCrafting(TangibleObject &tool);
    virtual ClientObject *findHopperOutputContent(ClientObject &tool);              // ContainerInterface::getObjectInSlot(tool, "anythingCanMod1") (SlotIdManager + SlottedContainer); the default does exactly that
    virtual ClientObject *getStationHopperInput(ClientObject &station);             // the object in the "ingredient_hopper" slot of the station's slotted container

    // ---- message boxes (CuiMessageBox; the default uses it) ---------------------------------------------------------------------------------------
    virtual void createInfoBox(const Unicode::String &text);
    virtual BoxHandle createMessageBox(const Unicode::String &text);                // text, 0, true, false
    virtual BoxHandle createYesNoBox(const Unicode::String &text);
    virtual void setBoxRunner(BoxHandle box);                                       // box, true, true
    virtual void connectBox(BoxHandle box);                                         // the box reports Completed / Closed to CuiCraftManager::getReceiver
    virtual void closeBox(BoxHandle box);

    // the single player crafting simulator (CuiCraftManagerSimulator; not implemented: a server-less client never runs)
    virtual void simulatorStartCrafting();
    virtual void simulatorRequestDraftSlots();
    virtual void simulatorStopCrafting();
    virtual void simulatorUpdateManufactureSchematic(CachedNetworkId &id);
    virtual void simulatorUpdatePrototype(CachedNetworkId &id);
    virtual int simulatorExperimentPoints(bool randomize);

    // ---- reporting -------------------------------------------------------------------------------------------------------------------------------------------------
    static void unimplemented(const char *what);     // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(CuiCraftManagerHost *host);  // nullptr restores the default
    static CuiCraftManagerHost &get();
};

#endif
