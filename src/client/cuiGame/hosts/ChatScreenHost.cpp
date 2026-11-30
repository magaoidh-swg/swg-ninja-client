// ChatScreenHost.cpp -- the production CuiChatHost: the chat window, the spatial chat manager, the chat parser and the formatter over Game, the player's objects, the preferences
// and settings stores, the bubble / socials / system message managers and the command queue.
#include "CuiChatHost.h"

#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "ConfigFile.h"
#include "CreatureObject.h"
#include "CuiChatBubbleManager.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiSocialsManager.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "Game.h"
#include "GameLanguageManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "PlayerArchive.h"
#include "PlayerObject.h"
#include "ScreenHostsInternal.h"
#include "ShipObject.h"
#include "TextManager.h"
#include "UIManager.h"

#include <ctime>

namespace
{
    const Object *asObject(CuiChat::ObjectHandle handle) { return static_cast<const Object *>(handle); }
    const ClientObject *asClient(CuiChat::ObjectHandle handle) { const Object *const o = asObject(handle); return o ? o->asClientObject() : nullptr; }
    const CreatureObject *asCreatureOf(CuiChat::ObjectHandle handle) { const ClientObject *const c = asClient(handle); return c ? c->asCreatureObject() : nullptr; }


    class ProductionChatHost : public CuiChatHost
    {
    public:
        explicit ProductionChatHost(CuiChatHost &base) : m_base(base) {}

        // ---- objects -----------------------------------------------------------------------------------------------------------------------------
        CuiChat::ObjectHandle getObjectById(int64_t id) override { return NetworkIdManager::getObjectById(NetworkId(id)); }
        Unicode::String getLocalizedName(CuiChat::ObjectHandle object) override
        {
            const ClientObject *const c = asClient(object);
            return c ? c->getLocalizedName() : Unicode::String();
        }
        int64_t getNetworkId(CuiChat::ObjectHandle object) override { const Object *const o = asObject(object); return o ? o->getNetworkId().getValue() : 0; }
        CuiChat::ObjectHandle asCreature(CuiChat::ObjectHandle object) override { return asCreatureOf(object); }
        bool creatureHasPlayerObject(CuiChat::ObjectHandle creature) override
        {
            const CreatureObject *const c = asCreatureOf(creature);
            return c && c->getPlayerObject();
        }
        bool creatureIsAwayFromKeyBoard(CuiChat::ObjectHandle creature) override                                           // bit 7 of the bits at +0x458
        {
            const CreatureObject *const c = asCreatureOf(creature);
            const PlayerObject *const p = c ? c->getPlayerObject() : nullptr;
            return p && p->isAwayFromKeyBoard();
        }
        uint32_t getCreatureMood(CuiChat::ObjectHandle creature) override
        {
            const CreatureObject *const c = asCreatureOf(creature);
            return c ? c->getMood() : 0;
        }
        void clientSetMoodTemporary(CuiChat::ObjectHandle creature, uint32_t mood, float seconds) override
        {
            if (CreatureObject *const c = const_cast<CreatureObject *>(asCreatureOf(creature)))
                c->setMoodOverride(static_cast<uint8_t>(mood), seconds);
        }
        CuiChat::ObjectHandle getLookAtTarget(CuiChat::ObjectHandle creature) override
        {
            const CreatureObject *const c = asCreatureOf(creature);
            return c ? c->getLookAtTarget().getObject() : nullptr;
        }

        // ---- the Game singleton ------------------------------------------------------------------------------------------------------------------
        CuiChat::ObjectHandle getPlayer() override { return Game::getPlayer(); }
        CuiChat::ObjectHandle getPlayerCreature() override { return Game::getPlayerCreature(); }
        CuiChat::ObjectHandle getPlayerPilotedShip() override { return ShipObject::getPlayerPilotedShip(); }
        CuiChat::ObjectHandle getClientPlayer() override { return Game::getPlayer(); }                                      // the NetworkScene's player (+0x1c)
        bool isNetworkScene() override { return dynamic_cast<NetworkScene *>(Game::getScene()) != nullptr; }
        bool getSinglePlayer() override { return Game::getSinglePlayer(); }
        bool isSpaceScene() override { return Game::isSpaceInterface(); }
        bool isProfanityFiltered() override { return ScreenHostsInternal::isProfanityFiltered(); }
        Unicode::String filterText(const Unicode::String &text) override { return TextManager::filterText(text); }
        bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, int64_t &id) override
        {
            NetworkId networkId;
            if (!Game::getPlayerPath(loginId, clusterName, playerName, networkId))
                return false;
            id = networkId.getValue();
            return true;
        }
        std::string getGameChatCode() override { return m_base.getGameChatCode(); }                                         // ConfigClientGame::getGameChatCode: not reconstructed

        // ---- the player's PlayerObject -----------------------------------------------------------------------------------------------------------
        bool hasPlayerObject() override { return Game::getPlayerObject() != nullptr; }
        bool playerComprehendsLanguage(uint32_t language) override
        {
            const PlayerObject *const p = Game::getPlayerObject();
            return p && p->comprehendsLanguage(static_cast<int>(language));
        }
        bool playerSpeaksLanguage(uint32_t language) override
        {
            const PlayerObject *const p = Game::getPlayerObject();
            return p && p->speaksLanguage(static_cast<int>(language));
        }
        uint32_t getPlayerSpokenLanguage() override
        {
            const PlayerObject *const p = Game::getPlayerObject();
            return p ? static_cast<uint32_t>(p->getSpokenLanguage()) : 0;
        }

        // ---- preferences -------------------------------------------------------------------------------------------------------------------------
        bool getShowAFKSpeech() override { return CuiPreferences::getShowAFKSpeech(); }
        bool getShowNPCSpeech() override { return CuiPreferences::getShowNPCSpeech(); }
        bool getChatAutoEmote() override { return CuiPreferences::getChatAutoEmote(); }
        uint32_t getChatBubbleFlags() override { return static_cast<uint32_t>(CuiChatBubbleManager::getFlags()); }
        std::string getUiLocale() override { return UIManager::gUIManager().GetLocale(); }                                  // +0xf0

        // ---- text services -----------------------------------------------------------------------------------------------------------------------
        Unicode::String processRaw(const Unicode::String &text, CuiChat::ObjectHandle source, CuiChat::ObjectHandle target, CuiChat::ObjectHandle other) override
        {
            CuiStringVariablesData data;
            data.source = const_cast<void *>(source);
            data.target = const_cast<void *>(target);
            data.other = const_cast<void *>(other);
            Unicode::String result;
            CuiStringVariablesManager::process(text, data, result);
            return result;
        }
        Unicode::String processStringId(const StringId &id, const Unicode::String &sourceName, const Unicode::String &targetName, const Unicode::String &otherName) override
        {
            CuiStringVariablesData data;
            data.sourceName = sourceName;
            data.targetName = targetName;
            data.otherName = otherName;
            Unicode::String result;
            CuiStringVariablesManager::process(id, data, result);
            return result;
        }
        Unicode::String localize(const StringId &id) override { return id.localize(); }

        // ---- chat output and the command / social sinks ------------------------------------------------------------------------------------------
        void enqueueSpatialChatCommand(uint32_t commandHash, int64_t targetId, const Unicode::String &params) override
        {
            ClientCommandQueue::enqueueCommand(commandHash, NetworkId(targetId), params);
        }
        void sendFakeSystemMessage(const Unicode::String &message) override { CuiSystemMessageManager::sendFakeSystemMessage(message); }
        void sendSocial(int64_t targetId, uint32_t socialType, bool animationOk, bool textOk) override
        {
            CuiSocialsManager::sendMessage(targetId, socialType, animationOk, textOk);
        }
        void processWhisperMessage(int64_t sourceId, int64_t targetId, bool otherPlayersWhisper) override
        {
            CuiSocialsManager::processWhisperMessage(sourceId, targetId, otherPlayersWhisper);
        }
        void sendToRoom(uint32_t roomId, const Unicode::String &text, const Unicode::String &outOfBand) override { m_base.sendToRoom(roomId, text, outOfBand); }   // bound by CuiChatRoomBindings
        CuiChat::ObjectHandle findObjectByLocalizedAbbrev(CuiChat::ObjectHandle around, const Unicode::String &abbrev) override
        {
            const Object *const o = asObject(around);
            return o ? ClientWorld::findObjectByLocalizedAbbrev(o->getPosition_w(), abbrev, -1.0f, false) : nullptr;
        }
        void enqueueChatBubble(CuiChat::ObjectHandle speaker, const Unicode::String &text, uint32_t chatType, uint32_t mood, uint32_t volume) override
        {
            if (const Object *const o = asObject(speaker))
                CuiChatBubbleManager::enqueueChat(o->getNetworkId().getValue(), text, chatType, mood, static_cast<uint16_t>(volume));
        }

        // ---- chat rooms, time and the saved window settings --------------------------------------------------------------------------------------
        bool findChatRoomShortPath(const std::string &roomName, std::string &shortPath) override { return m_base.findChatRoomShortPath(roomName, shortPath); }   // CuiChatRoomBindings
        void enterChatRoom(const std::string &roomName, const Unicode::String &password) override { m_base.enterChatRoom(roomName, password); }               // CuiChatRoomBindings
        void getLocalTime(int &hour, int &minute, int &second) override                                                    // time + localtime
        {
            const std::time_t now = std::time(nullptr);
            std::tm local = std::tm();
            localtime_s(&local, &now);
            hour = local.tm_hour;
            minute = local.tm_min;
            second = local.tm_sec;
        }
        void settingsSaveInteger(const std::string &owner, const std::string &name, int value) override { CuiSettings::saveInteger(owner, name, value); }
        void settingsSaveData(const std::string &owner, const std::string &name, const std::string &value) override { CuiSettings::saveData(owner, name, value); }
        void settingsSaveBoolean(const std::string &owner, const std::string &name, bool value) override { CuiSettings::saveBoolean(owner, name, value); }
        void settingsSaveString(const std::string &owner, const std::string &name, const Unicode::String &value) override { CuiSettings::saveString(owner, name, value); }
        bool settingsLoadInteger(const std::string &owner, const std::string &name, int &value) override { return CuiSettings::loadInteger(owner, name, value); }
        bool settingsLoadData(const std::string &owner, const std::string &name, std::string &value) override { return CuiSettings::loadData(owner, name, value); }
        bool settingsLoadBoolean(const std::string &owner, const std::string &name, bool &value) override { return CuiSettings::loadBoolean(owner, name, value); }
        bool settingsLoadString(const std::string &owner, const std::string &name, Unicode::String &value) override { return CuiSettings::loadString(owner, name, value); }

    private:
        CuiChatHost &m_base;
    };

    ProductionChatHost *s_chatHost = nullptr;
}

void ScreenHostsInternal::installChatHost()
{
    if (s_chatHost)
        return;
    s_chatHost = new ProductionChatHost(CuiChatHost::get());
    CuiChatHost::set(s_chatHost);
}

void ScreenHostsInternal::removeChatHost()
{
    if (!s_chatHost)
        return;
    CuiChatHost::set(nullptr);
    delete s_chatHost;
    s_chatHost = nullptr;
}

bool ScreenHostsInternal::isChatHostInstalled() { return s_chatHost != nullptr; }
