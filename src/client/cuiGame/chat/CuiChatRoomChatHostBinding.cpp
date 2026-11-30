// CuiChatRoomChatHostBinding.cpp -- binds the room members of CuiChatHost (seams of the chat screens) to the reconstructed CuiChatRoomManager:
//   sendToRoom, findChatRoomShortPath = findRoomNode + getRoomShortPath, enterChatRoom = enterRoom.
// Every other member forwards to the CuiChatHost that was current when the binding was installed (generated from CuiChatHost.h; 50 members).
#include "CuiChatRoomBindings.h"

#include "CuiChatHost.h"
#include "CuiChatRoomManager.h"

namespace
{
    class RoomBindingHost : public CuiChatHost
    {
    public:
        explicit RoomBindingHost(CuiChatHost &base) : m_base(base) {}

    CuiChat::ObjectHandle getObjectById(int64_t id) override
    {
        return m_base.getObjectById(id);
    }

    Unicode::String getLocalizedName(CuiChat::ObjectHandle object) override
    {
        return m_base.getLocalizedName(object);
    }

    int64_t getNetworkId(CuiChat::ObjectHandle object) override
    {
        return m_base.getNetworkId(object);
    }

    CuiChat::ObjectHandle asCreature(CuiChat::ObjectHandle object) override
    {
        return m_base.asCreature(object);
    }

    bool creatureHasPlayerObject(CuiChat::ObjectHandle creature) override
    {
        return m_base.creatureHasPlayerObject(creature);
    }

    bool creatureIsAwayFromKeyBoard(CuiChat::ObjectHandle creature) override
    {
        return m_base.creatureIsAwayFromKeyBoard(creature);
    }

    uint32_t getCreatureMood(CuiChat::ObjectHandle creature) override
    {
        return m_base.getCreatureMood(creature);
    }

    void clientSetMoodTemporary(CuiChat::ObjectHandle creature, uint32_t mood, float seconds) override
    {
        m_base.clientSetMoodTemporary(creature, mood, seconds);
    }

    CuiChat::ObjectHandle getLookAtTarget(CuiChat::ObjectHandle creature) override
    {
        return m_base.getLookAtTarget(creature);
    }

    CuiChat::ObjectHandle getPlayer() override
    {
        return m_base.getPlayer();
    }

    CuiChat::ObjectHandle getPlayerCreature() override
    {
        return m_base.getPlayerCreature();
    }

    CuiChat::ObjectHandle getPlayerPilotedShip() override
    {
        return m_base.getPlayerPilotedShip();
    }

    CuiChat::ObjectHandle getClientPlayer() override
    {
        return m_base.getClientPlayer();
    }

    bool isNetworkScene() override
    {
        return m_base.isNetworkScene();
    }

    bool getSinglePlayer() override
    {
        return m_base.getSinglePlayer();
    }

    bool isSpaceScene() override
    {
        return m_base.isSpaceScene();
    }

    bool isProfanityFiltered() override
    {
        return m_base.isProfanityFiltered();
    }

    Unicode::String filterText(const Unicode::String &text) override
    {
        return m_base.filterText(text);
    }

    bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, int64_t &id) override
    {
        return m_base.getPlayerPath(loginId, clusterName, playerName, id);
    }

    std::string getGameChatCode() override
    {
        return m_base.getGameChatCode();
    }

    bool hasPlayerObject() override
    {
        return m_base.hasPlayerObject();
    }

    bool playerComprehendsLanguage(uint32_t language) override
    {
        return m_base.playerComprehendsLanguage(language);
    }

    bool playerSpeaksLanguage(uint32_t language) override
    {
        return m_base.playerSpeaksLanguage(language);
    }

    uint32_t getPlayerSpokenLanguage() override
    {
        return m_base.getPlayerSpokenLanguage();
    }

    bool getShowAFKSpeech() override
    {
        return m_base.getShowAFKSpeech();
    }

    bool getShowNPCSpeech() override
    {
        return m_base.getShowNPCSpeech();
    }

    bool getChatAutoEmote() override
    {
        return m_base.getChatAutoEmote();
    }

    uint32_t getChatBubbleFlags() override
    {
        return m_base.getChatBubbleFlags();
    }

    std::string getUiLocale() override
    {
        return m_base.getUiLocale();
    }

    Unicode::String processRaw(const Unicode::String &text, CuiChat::ObjectHandle source, CuiChat::ObjectHandle target, CuiChat::ObjectHandle other) override
    {
        return m_base.processRaw(text, source, target, other);
    }

    Unicode::String processStringId(const StringId &id, const Unicode::String &sourceName, const Unicode::String &targetName, const Unicode::String &otherName) override
    {
        return m_base.processStringId(id, sourceName, targetName, otherName);
    }

    Unicode::String localize(const StringId &id) override
    {
        return m_base.localize(id);
    }

    void enqueueSpatialChatCommand(uint32_t commandHash, int64_t targetId, const Unicode::String &params) override
    {
        m_base.enqueueSpatialChatCommand(commandHash, targetId, params);
    }

    void sendFakeSystemMessage(const Unicode::String &message) override
    {
        m_base.sendFakeSystemMessage(message);
    }

    void sendSocial(int64_t targetId, uint32_t socialType, bool animationOk, bool textOk) override
    {
        m_base.sendSocial(targetId, socialType, animationOk, textOk);
    }

    void processWhisperMessage(int64_t sourceId, int64_t targetId, bool otherPlayersWhisper) override
    {
        m_base.processWhisperMessage(sourceId, targetId, otherPlayersWhisper);
    }

    void sendToRoom(uint32_t roomId, const Unicode::String &text, const Unicode::String &outOfBand) override
    {
        CuiChatRoomManager::sendToRoom(roomId, text, outOfBand);
    }

    CuiChat::ObjectHandle findObjectByLocalizedAbbrev(CuiChat::ObjectHandle around, const Unicode::String &abbrev) override
    {
        return m_base.findObjectByLocalizedAbbrev(around, abbrev);
    }

    void enqueueChatBubble(CuiChat::ObjectHandle speaker, const Unicode::String &text, uint32_t chatType, uint32_t mood, uint32_t volume) override
    {
        m_base.enqueueChatBubble(speaker, text, chatType, mood, volume);
    }

    bool findChatRoomShortPath(const std::string &roomName, std::string &shortPath) override
    {
        const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(roomName);
        if (!node)
            return false;
        CuiChatRoomManager::getRoomShortPath(*node, shortPath);
        return true;
    }

    void enterChatRoom(const std::string &roomName, const Unicode::String &password) override
    {
        Unicode::String result;                                    // the second argument of the host call is not used: only returns an error text
        CuiChatRoomManager::enterRoom(roomName, result);
        (void)password;
    }

    void getLocalTime(int &hour, int &minute, int &second) override
    {
        m_base.getLocalTime(hour, minute, second);
    }

    void settingsSaveInteger(const std::string &owner, const std::string &name, int value) override
    {
        m_base.settingsSaveInteger(owner, name, value);
    }

    void settingsSaveData(const std::string &owner, const std::string &name, const std::string &value) override
    {
        m_base.settingsSaveData(owner, name, value);
    }

    void settingsSaveBoolean(const std::string &owner, const std::string &name, bool value) override
    {
        m_base.settingsSaveBoolean(owner, name, value);
    }

    void settingsSaveString(const std::string &owner, const std::string &name, const Unicode::String &value) override
    {
        m_base.settingsSaveString(owner, name, value);
    }

    bool settingsLoadInteger(const std::string &owner, const std::string &name, int &value) override
    {
        return m_base.settingsLoadInteger(owner, name, value);
    }

    bool settingsLoadData(const std::string &owner, const std::string &name, std::string &value) override
    {
        return m_base.settingsLoadData(owner, name, value);
    }

    bool settingsLoadBoolean(const std::string &owner, const std::string &name, bool &value) override
    {
        return m_base.settingsLoadBoolean(owner, name, value);
    }

    bool settingsLoadString(const std::string &owner, const std::string &name, Unicode::String &value) override
    {
        return m_base.settingsLoadString(owner, name, value);
    }

    private:
        CuiChatHost &m_base;
    };

    RoomBindingHost *s_bindingHost = nullptr;
    CuiChatHost *s_previousHost = nullptr;
}

namespace CuiChatRoomBindings
{
    void installChatHostBinding()
    {
        if (s_bindingHost)
            return;
        s_previousHost = &CuiChatHost::get();        // the installed host, else the logging default
        s_bindingHost = new RoomBindingHost(*s_previousHost);
        CuiChatHost::set(s_bindingHost);
    }

    void removeChatHostBinding()
    {
        if (!s_bindingHost)
            return;
        CuiChatHost::set(s_previousHost);          // the previous host (the default host object works as an installed host too)
        delete s_bindingHost;
        s_bindingHost = nullptr;
        s_previousHost = nullptr;
    }

    bool isChatHostBindingInstalled() { return s_bindingHost != nullptr; }
}
