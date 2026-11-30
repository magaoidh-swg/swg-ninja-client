// CuiChatHost.h -- the seams between the chat library and the parts of the client outside it (game objects, the Game singleton, the prose
// formatter, the command queue ...).  The chat code follows the original functions; every call that leaves the chat library is one virtual
// method here, usually annotated with the original function it stands for.
//
// A host implementation is installed with CuiChatHost::set().  The default host (used when none is installed) behaves like a client with no game
// world: nothing is found, nothing is sent, and each call logs "UNIMPLEMENTED: <what>" once (never a silent success).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATHOST_H

#include "CuiChatTypes.h"
#include "StringId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>

class CuiChatHost
{
public:
    virtual ~CuiChatHost() {}

    // ---- objects --------------------------------------------------------------------------------------------------------------------------------
    // CachedNetworkId::getObject (a NetworkIdManager lookup).  Null when the object is not known.
    virtual CuiChat::ObjectHandle getObjectById(int64_t id) = 0;
    // ClientObject::getLocalizedName
    virtual Unicode::String getLocalizedName(CuiChat::ObjectHandle object) = 0;
    // Object::getNetworkId
    virtual int64_t getNetworkId(CuiChat::ObjectHandle object) = 0;
    // the object as a CreatureObject (ClientObject virtual slot 24 / dynamic_cast<CreatureObject *>); null for anything else
    virtual CuiChat::ObjectHandle asCreature(CuiChat::ObjectHandle object) = 0;
    // CreatureObject::getPlayerObject != 0
    virtual bool creatureHasPlayerObject(CuiChat::ObjectHandle creature) = 0;
    // PlayerObject::isAwayFromKeyBoard of the creature's PlayerObject
    virtual bool creatureIsAwayFromKeyBoard(CuiChat::ObjectHandle creature) = 0;
    virtual uint32_t getCreatureMood(CuiChat::ObjectHandle creature) = 0;                                          // CreatureObject::getMood
    virtual void clientSetMoodTemporary(CuiChat::ObjectHandle creature, uint32_t mood, float seconds) = 0;        // CreatureObject::clientSetMoodTemporary
    // the object the creature has targeted by looking at it (the CachedNetworkId at CreatureObject +0x598), as a ClientObject; null if none
    virtual CuiChat::ObjectHandle getLookAtTarget(CuiChat::ObjectHandle creature) = 0;

    // ---- the Game singleton ---------------------------------------------------------------------------------------------------------------------
    virtual CuiChat::ObjectHandle getPlayer() = 0;                  // Game::getPlayer
    virtual CuiChat::ObjectHandle getPlayerCreature() = 0;          // Game::getPlayerCreature
    virtual CuiChat::ObjectHandle getPlayerPilotedShip() = 0;
    virtual CuiChat::ObjectHandle getClientPlayer() = 0;
    virtual bool isNetworkScene() = 0;                              // dynamic_cast<NetworkScene *>(Game::getScene()) != 0
    virtual bool getSinglePlayer() = 0;
    virtual bool isSpaceScene() = 0;                                // Game::isSpace: selects the ground / space list of chat windows
    virtual bool isProfanityFiltered() = 0;                         // Game::isProfanityFiltered
    virtual Unicode::String filterText(const Unicode::String &text) = 0;   // TextManager::filterText
    // Game::getPlayerPath
    virtual bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, int64_t &id) = 0;
    virtual std::string getGameChatCode() = 0;                      // ConfigClientGame::getGameChatCode

    // the player's PlayerObject (Game::getPlayerObject)
    virtual bool hasPlayerObject() = 0;
    virtual bool playerComprehendsLanguage(uint32_t language) = 0;  // PlayerObject::comprehendsLanguage
    virtual bool playerSpeaksLanguage(uint32_t language) = 0;       // PlayerObject::speaksLanguage
    virtual uint32_t getPlayerSpokenLanguage() = 0;                 // PlayerObject::getSpokenLanguage

    // ---- preferences -------------------------------------------------------------------------------------------------------------------------------
    virtual bool getShowAFKSpeech() = 0;                            // CuiPreferences
    virtual bool getShowNPCSpeech() = 0;                            // CuiPreferences
    virtual bool getChatAutoEmote() = 0;                            // CuiPreferences
    virtual uint32_t getChatBubbleFlags() = 0;                      // CuiChatBubbleManager's flag word: bit 0x2 emotes enabled, 0x10000 prose
    virtual std::string getUiLocale() = 0;                          // UIManager::gUIManager() locale string (+0xf0); "ja" selects the Japanese layout

    // ---- text services ---------------------------------------------------------------------------------------------------------------------------
    // CuiStringVariablesManager::process: raw text with %TU / %TT / %TO tokens; the participants (nullable) are the objects
    virtual Unicode::String processRaw(const Unicode::String &text, CuiChat::ObjectHandle source, CuiChat::ObjectHandle target, CuiChat::ObjectHandle other) = 0;
    // CuiStringVariablesManager::process of a StringId with the participant NAMES (source / target / other name members of the data record)
    virtual Unicode::String processStringId(const StringId &id, const Unicode::String &sourceName, const Unicode::String &targetName, const Unicode::String &otherName) = 0;
    // StringId::localize
    virtual Unicode::String localize(const StringId &id) = 0;

    // ---- chat output and the command / social sinks ----------------------------------------------------------------------------------------------
    // ClientCommandQueue::enqueueCommand of the "spatialChatInternal" command (hash, target id, parameters)
    virtual void enqueueSpatialChatCommand(uint32_t commandHash, int64_t targetId, const Unicode::String &params) = 0;
    virtual void sendFakeSystemMessage(const Unicode::String &message) = 0;                // CuiSystemMessageManager::sendFakeSystemMessage
    virtual void sendSocial(int64_t targetId, uint32_t socialType, bool animationOk, bool textOk) = 0;   // CuiSocialsManager::sendMessage
    virtual void processWhisperMessage(int64_t sourceId, int64_t targetId, bool otherPlayersWhisper) = 0; // CuiSocialsManager
    virtual void sendToRoom(uint32_t roomId, const Unicode::String &text, const Unicode::String &outOfBand) = 0;   // CuiChatRoomManager::sendToRoom
    // ClientWorld::findObjectByLocalizedAbbrev around the given object's world position; CuiChatParser::parse passes
    // the creature's getPosition_w, the abbreviation, the range -1.0f and false: a host must forward exactly those
    virtual CuiChat::ObjectHandle findObjectByLocalizedAbbrev(CuiChat::ObjectHandle around, const Unicode::String &abbrev) = 0;
    // CuiChatBubbleManager::enqueueChat
    virtual void enqueueChatBubble(CuiChat::ObjectHandle speaker, const Unicode::String &text, uint32_t chatType, uint32_t mood, uint32_t volume) = 0;

    // ---- chat rooms, time and the saved window settings (the chat window tabs) -------------------------------------------------------------------
    // CuiChatRoomManager::findRoomNode + getRoomShortPath: the short path of the named room, false when the room is not known
    virtual bool findChatRoomShortPath(const std::string &roomName, std::string &shortPath) = 0;
    virtual void enterChatRoom(const std::string &roomName, const Unicode::String &password) = 0;       // CuiChatRoomManager::enterRoom
    virtual void getLocalTime(int &hour, int &minute, int &second) = 0;                                 // time + localtime
    // CuiSettings: the values the window saves per mediator ("owner")
    virtual void settingsSaveInteger(const std::string &owner, const std::string &name, int value) = 0;
    virtual void settingsSaveData(const std::string &owner, const std::string &name, const std::string &value) = 0;
    virtual void settingsSaveBoolean(const std::string &owner, const std::string &name, bool value) = 0;
    virtual void settingsSaveString(const std::string &owner, const std::string &name, const Unicode::String &value) = 0;
    virtual bool settingsLoadInteger(const std::string &owner, const std::string &name, int &value) = 0;
    virtual bool settingsLoadData(const std::string &owner, const std::string &name, std::string &value) = 0;
    virtual bool settingsLoadBoolean(const std::string &owner, const std::string &name, bool &value) = 0;
    virtual bool settingsLoadString(const std::string &owner, const std::string &name, Unicode::String &value) = 0;

    static CuiChatHost &get();
    static void set(CuiChatHost *host);        // null restores the default host
};

#endif
