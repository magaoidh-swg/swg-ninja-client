// CuiManagersHost.h -- what the network facing CUI managers need from the rest of the client.
//
// The managers (CuiSkillManager, CuiPersistentMessageManager, CuiConversationManager, CuiInventoryManager, CuiCraftManager, CuiPoiManager) talk to Game, the command
// queue, GameNetwork, the settings store and the message boxes of the user interface.  Those neighbours live in other libraries, so the
// managers reach them through this single interface (as the other libraries do with their Host classes).  Every method has a default that logs UNIMPLEMENTED once
// and returns a neutral value; the executable (or a test) installs a host with CuiManagersHost::setHost.  The original function behind every method is named.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUIMANAGERSHOST_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUIMANAGERSHOST_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <vector>

class ClientObject;
class DraftSchematicInfo;
class CreatureObject;
class GameNetworkMessage;
struct MessageQueueSpatialChat;
class Object;
class PlayerObject;
class Vector;
class SkillObject;
class WaypointDataBase;

class CuiManagersHost
{
public:
    virtual ~CuiManagersHost() {}

    // ---- Game: the local player (the reconstructed Game / CreatureObject / PlayerObject are reached by the executable's host) ------------------------------------------
    virtual bool hasPlayer();                                       // Game::getPlayer != 0
    virtual NetworkId getPlayerNetworkId();                         // Game::getPlayer->getNetworkId
    virtual bool playerHasController();                             // Game::getPlayer()->getController() != 0 (Object +0x2C)
    virtual bool isPlayer(const Object *object);                    // object == Game::getPlayer()
    virtual bool hasPlayerCreature();                               // Game::getPlayerCreature != 0
    virtual int getPlayerSeatType();                                // CreatureObject::getSeatType of the player creature
    virtual bool playerHasSkill(const SkillObject *skill);          // CreatureObject::hasSkill of the player creature
    virtual void getPlayerSkills(std::vector<const SkillObject *> &out);   // the player creature's skill set in order (+0x5F8 / +0x604 tree)
    virtual bool getPlayerExperience(const std::string &name, int &value);   // the player's PlayerObject experience map; false when absent
    virtual int getPlayerJediState();                               // PlayerObject jedi state (+0x6B0), 0 without a PlayerObject
    virtual bool isPlayerObject(const PlayerObject *ghost);         // ghost == Game::getPlayerObject
    virtual bool isOfflineMode();                                   // the single player / no server flag
    virtual float getCurrentTimeMs();                               // the frame time in milliseconds, used by the mail send timeout

    // ---- command queue / network -----------------------------------------------------------------------------------------------------------------------------
    virtual uint32_t enqueueCommand(uint32_t commandHash, const NetworkId &target, const Unicode::String &params);          // ClientCommandQueue::enqueueCommand
    virtual uint32_t enqueueCommand(const std::string &commandName, const NetworkId &target, const Unicode::String &params);   // ClientCommandQueue::enqueueCommand
    virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable);                                       // GameNetwork::send

    // ---- settings --------------------------------------------------------------------------------------------------------------------------------------------
    virtual bool loadBoolSetting(const std::string &section, const std::string &name, bool &value);     // CuiSettings load boolean; false when absent
    virtual void saveBoolSetting(const std::string &section, const std::string &name, bool value);       // CuiSettings save boolean

    // ---- skills ----------------------------------------------------------------------------------------------------------------------------------------------
    virtual void playQualifiedForSkillEffect();          // ClientEffectManager::playClientEffect("clienteffect/qualify_for_skill.cef", player, identity)
    virtual void showDeleteSkillConfirmation(const std::string &skillName);    // CuiMessageBox / SwgCuiDeleteSkillConfirmation page
    virtual void surrenderSkillOffline(const SkillObject &skill);   // offline mode only
    virtual void createInfoBox(const Unicode::String &text);                  // CuiMessageBox::createInfoBox
    virtual void testCommandIcon(const std::string &commandName);             // CuiDragInfo(command, "/" + name) + CuiIconManager icon lookup
    virtual void formatDraftSchematicDescription(const DraftSchematicInfo &info);   // DraftSchematicInfo::formatDescription(header, desc, attribs, false, false)

    // ---- user interface seams ---------------------------------------------------------------------------------------------------------------------------------
    virtual void processSpatialChat(const MessageQueueSpatialChat &chat, bool chatBoxOk, bool chatBubbleOk);   // CuiSpatialChatManager::processMessage; the default calls the reconstruction
    virtual void clearChatBubblesFor(const NetworkId &id);                                                    // CuiChatBubbleManager::clearBubblesFor
    virtual void performAction(const std::string &actionId, const Unicode::String &params);                 // CuiActionManager::performAction
    virtual void addConversationActions();                                                                     // CuiActionManager::addAction x6: conversationResponse0 .. 5 -> CuiConversationManager::performAction
    virtual void removeConversationActions();                                                                  // CuiActionManager::removeAction

    // ---- mail ------------------------------------------------------------------------------------------------------------------------------------------------
    virtual bool isProfanityFiltered();                                      // Game::isProfanityFiltered; the default asks CuiChatHost
    virtual Unicode::String filterText(const Unicode::String &text);       // TextManager::filterText; the default asks CuiChatHost
    virtual void playNewMailSound();                                         // CuiSoundManager play (sound object, started)
    virtual void showEmptyMailConfirmation(const Unicode::String &text);    // CuiMessageBox yes / no box; the answer comes back through CuiPersistentMessageManager::onEmptyMailBoxClosed
    virtual void closeEmptyMailConfirmation();                               // closes the box that is still open
    virtual void printConsole(const std::string &text);                      // the chat window / console print
    virtual int checkPlayerDatapadForWaypoint(const WaypointDataBase &wd);   // 0 no player or no datapad, 1 the datapad holds a matching waypoint (ClientWaypointObject), 2 none matches
    virtual void getPlayerGroupMemberNames(std::vector<std::string> &names);   // the first word of the name (as it is spelled) of every player character in the player's group
    virtual void finishWritingEmailsToDisk();                                // the mail export files under profiles/<login>/<cluster>/mail

    // ---- inventory -------------------------------------------------------------------------------------------------------------------------------------------
    virtual NetworkId getObjectId(const ClientObject &obj);                 // Object::getNetworkId
    virtual Unicode::String getObjectName(const ClientObject &obj);         // ClientObject::getLocalizedName
    virtual ClientObject *findClientObject(const NetworkId &id);            // dynamic_cast<ClientObject *>(CachedNetworkId(id).getObject); NULL when absent
    virtual bool alterOpenContainer(const NetworkId &id);                   // NetworkIdManager::getObjectById and the virtual slot 15 call; false when the object is gone
    virtual const Object *getContainedBy(const Object *obj);                // ContainerInterface::getContainedByObject
    virtual const Object *getPlayerCreatureObject();                        // Game::getPlayerCreature
    virtual Object *getPlayerCreatureMutable();                             // the same, non const (for the item transfers); the default casts getPlayerCreatureObject()
    virtual bool getTerrainHeight(const Vector &position, float &height);   // TerrainObject::getConstInstance + getHeight; false without a terrain
    virtual const Object *getCreatureInventory(const Object *creature);     // CreatureObject::getInventory
    virtual const Object *getCreatureDatapad(const Object *creature);       // CreatureObject::getDatapad
    virtual const Object *getCreatureBank(const Object *creature);          // CreatureObject::getBank: the object in the creature's "bank" slot
    virtual bool askConfirmDelete();                                         // the "confirm object destroy" option
    virtual void showConfirmDelete(const Unicode::String &text);            // CuiMessageBox yes / no box whose answer calls CuiInventoryManager::destroyObject(id, true)
    virtual void destroyObjectLocally(const NetworkId &id);                 // the object's virtual slot 6 (offline mode)
    virtual bool isPlayerObjectId(const NetworkId &id);                     // the object is the local player (Game::getPlayer)
    // the object is a resource container or a factory crate that is contained by something; the default does those lookups with the reconstructed classes
    virtual bool getSplittableContainer(const NetworkId &id, NetworkId &containerId);
    virtual void activatePage(const std::string &pageName);                 // CuiManager page activation

    // ---- the production bindings of the neighbours of the mail, group and destroy flows -------------------------------------------------------------------------
    // The executable's host (ClientGameHosts.cpp) does not override these, so the defaults above answer them.  The screen hosts (ScreenHostsInternal::installManagersServices) set
    // these functions and the defaults call them when set; a default without one still logs UNIMPLEMENTED once.
    struct Services
    {
        Services();
        void (*showEmptyMailConfirmation)(const Unicode::String &text);          // the yes / no box, answered through CuiPersistentMessageManager::onEmptyMailBoxClosed
        void (*closeEmptyMailConfirmation)();                                   // on the box that is still open
        int (*checkPlayerDatapadForWaypoint)(const WaypointDataBase &wd);
        void (*getPlayerGroupMemberNames)(std::vector<std::string> &names);     // the group scan
        bool (*askConfirmDelete)();
        void (*showConfirmDelete)(const Unicode::String &text);                 // the yes / no box, answered through CuiInventoryManager::onConfirmDeleteAnswered
        void (*performAction)(const std::string &actionId, const Unicode::String &params);   // CuiActionManager::performAction (the friends window's mail button, the server's UI action message 0x1bd ...)
        void (*finishWritingEmailsToDisk)();                                    // the mail export (profiles/<login>/<cluster>/mail_<player>/<id>.mail)
    };
    static Services &services();

    // ---- reporting -------------------------------------------------------------------------------------------------------------------------------------------
    static void unimplemented(const char *what);   // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(CuiManagersHost *host);
    static CuiManagersHost &get();                 // the installed host, else the logging default
};

#endif
