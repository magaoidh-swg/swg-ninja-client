// CuiChatExternals.cpp -- see CuiChatExternals.h and CuiChatHost.h.
#include "CuiChatExternals.h"

#include "CuiChatHost.h"
#include "Fatal.h"

#include <cstdio>
#include <ctime>
#include <set>
#include <string>

#define SWG_CHAT_STRING_ID(name, table)                                                                                        \
    const StringId &CuiStringIdsChat::name()                                                                                   \
    {                                                                                                                          \
        static const StringId id(table, #name);                                                                                \
        return id;                                                                                                             \
    }
SWG_CHAT_STRING_ID(token_in, "ui")
SWG_CHAT_STRING_ID(spatial_station_pilot, "ui")
SWG_CHAT_STRING_ID(spatial_station_operations, "ui")
SWG_CHAT_STRING_ID(spatial_station_gunner, "ui")
SWG_CHAT_STRING_ID(msg_truncated_spatial, "ui")
SWG_CHAT_STRING_ID(channel_unavailable, "ui_chatroom")
SWG_CHAT_STRING_ID(lekku_no_comprehend, "game_language")
#undef SWG_CHAT_STRING_ID

namespace
{
    std::set<std::string> &logged()
    {
        static std::set<std::string> s;
        return s;
    }
    unsigned int s_count = 0;
}

void CuiChatExternals::unimplemented(const char *what)
{
    if (logged().insert(what).second)
    {
        ++s_count;
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }
}

void CuiChatExternals::resetUnimplementedLog()
{
    logged().clear();
    s_count = 0;
}

unsigned int CuiChatExternals::getUnimplementedCount() { return s_count; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the default host: a client with no game world
namespace
{
    class DefaultHost : public CuiChatHost
    {
    public:
        CuiChat::ObjectHandle getObjectById(int64_t) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getObjectById (CachedNetworkId::getObject): no object is ever found");
            return nullptr;
        }
        Unicode::String getLocalizedName(CuiChat::ObjectHandle) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getLocalizedName (ClientObject::getLocalizedName): empty name");
            return Unicode::String();
        }
        int64_t getNetworkId(CuiChat::ObjectHandle) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getNetworkId (Object::getNetworkId): 0");
            return 0;
        }
        CuiChat::ObjectHandle asCreature(CuiChat::ObjectHandle) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::asCreature (ClientObject::asCreatureObject): no object is a creature");
            return nullptr;
        }
        bool creatureHasPlayerObject(CuiChat::ObjectHandle) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::creatureHasPlayerObject (CreatureObject::getPlayerObject): false");
            return false;
        }
        bool creatureIsAwayFromKeyBoard(CuiChat::ObjectHandle) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::creatureIsAwayFromKeyBoard (PlayerObject::isAwayFromKeyBoard): false");
            return false;
        }
        uint32_t getCreatureMood(CuiChat::ObjectHandle) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getCreatureMood (CreatureObject::getMood): 0");
            return 0;
        }
        void clientSetMoodTemporary(CuiChat::ObjectHandle, uint32_t, float) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::clientSetMoodTemporary (CreatureObject): the mood is not shown");
        }
        CuiChat::ObjectHandle getLookAtTarget(CuiChat::ObjectHandle) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getLookAtTarget (CreatureObject +0x598): no look-at target");
            return nullptr;
        }
        CuiChat::ObjectHandle getPlayer() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getPlayer (Game::getPlayer): no player");
            return nullptr;
        }
        CuiChat::ObjectHandle getPlayerCreature() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getPlayerCreature (Game::getPlayerCreature): no player creature");
            return nullptr;
        }
        CuiChat::ObjectHandle getPlayerPilotedShip() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getPlayerPilotedShip: no ship");
            return nullptr;
        }
        CuiChat::ObjectHandle getClientPlayer() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getClientPlayer: no player");
            return nullptr;
        }
        bool isNetworkScene() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::isNetworkScene (dynamic_cast<NetworkScene *>(Game::getScene())): not in a scene");
            return false;
        }
        bool getSinglePlayer() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getSinglePlayer: false");
            return false;
        }
        bool isSpaceScene() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::isSpaceScene (Game::isSpace): ground");
            return false;
        }
        bool isProfanityFiltered() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::isProfanityFiltered (Game::isProfanityFiltered): false");
            return false;
        }
        Unicode::String filterText(const Unicode::String &text) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::filterText (TextManager::filterText): the text is not filtered");
            return text;
        }
        bool getPlayerPath(std::string &, std::string &, Unicode::String &, int64_t &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getPlayerPath (Game::getPlayerPath): no player path");
            return false;
        }
        std::string getGameChatCode() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getGameChatCode (ConfigClientGame::getGameChatCode): SWG");
            return "SWG";
        }
        bool hasPlayerObject() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::hasPlayerObject (Game::getPlayerObject): no PlayerObject");
            return false;
        }
        bool playerComprehendsLanguage(uint32_t) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::playerComprehendsLanguage (PlayerObject): false");
            return false;
        }
        bool playerSpeaksLanguage(uint32_t) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::playerSpeaksLanguage (PlayerObject::speaksLanguage): false");
            return false;
        }
        uint32_t getPlayerSpokenLanguage() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getPlayerSpokenLanguage (PlayerObject::getSpokenLanguage): 0");
            return 0;
        }
        bool getShowAFKSpeech() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getShowAFKSpeech (CuiPreferences): true");
            return true;
        }
        bool getShowNPCSpeech() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getShowNPCSpeech (CuiPreferences): true");
            return true;
        }
        bool getChatAutoEmote() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getChatAutoEmote (CuiPreferences): false");
            return false;
        }
        uint32_t getChatBubbleFlags() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getChatBubbleFlags (CuiChatBubbleManager): 0");
            return 0;
        }
        std::string getUiLocale() override
        {
            CuiChatExternals::unimplemented("CuiChatHost::getUiLocale (UIManager locale): en");
            return "en";
        }
        Unicode::String processRaw(const Unicode::String &text, CuiChat::ObjectHandle, CuiChat::ObjectHandle, CuiChat::ObjectHandle) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::processRaw (CuiStringVariablesManager::process): the text is returned unprocessed");
            return text;
        }
        Unicode::String processStringId(const StringId &id, const Unicode::String &, const Unicode::String &, const Unicode::String &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::processStringId (CuiStringVariablesManager::process): the plain localized text is returned");
            return id.localize();
        }
        Unicode::String localize(const StringId &id) override { return id.localize(); }
        void enqueueSpatialChatCommand(uint32_t, int64_t, const Unicode::String &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::enqueueSpatialChatCommand (ClientCommandQueue::enqueueCommand): nothing is sent");
        }
        void sendFakeSystemMessage(const Unicode::String &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::sendFakeSystemMessage (CuiSystemMessageManager): the message is dropped");
        }
        void sendSocial(int64_t, uint32_t, bool, bool) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::sendSocial (CuiSocialsManager::sendMessage): the social is dropped");
        }
        void processWhisperMessage(int64_t, int64_t, bool) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::processWhisperMessage (CuiSocialsManager): ignored");
        }
        void sendToRoom(uint32_t, const Unicode::String &, const Unicode::String &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::sendToRoom (CuiChatRoomManager): chat rooms are not part of this package, nothing is sent");
        }
        CuiChat::ObjectHandle findObjectByLocalizedAbbrev(CuiChat::ObjectHandle, const Unicode::String &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::findObjectByLocalizedAbbrev (ClientWorld): no object is found");
            return nullptr;
        }
        void enqueueChatBubble(CuiChat::ObjectHandle, const Unicode::String &, uint32_t, uint32_t, uint32_t) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::enqueueChatBubble (CuiChatBubbleManager): no bubble");
        }
        bool findChatRoomShortPath(const std::string &, std::string &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::findChatRoomShortPath (CuiChatRoomManager): no chat room is known");
            return false;
        }
        void enterChatRoom(const std::string &, const Unicode::String &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::enterChatRoom (CuiChatRoomManager::enterRoom): the room is not entered");
        }
        void getLocalTime(int &hour, int &minute, int &second) override
        {
            const std::time_t t = std::time(nullptr);
            const std::tm *local = std::localtime(&t);
            hour = local ? local->tm_hour : 0;
            minute = local ? local->tm_min : 0;
            second = local ? local->tm_sec : 0;
        }
        void settingsSaveInteger(const std::string &, const std::string &, int) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::settingsSave* (CuiSettings): nothing is saved");
        }
        void settingsSaveData(const std::string &, const std::string &, const std::string &) override { settingsSaveInteger("", "", 0); }
        void settingsSaveBoolean(const std::string &, const std::string &, bool) override { settingsSaveInteger("", "", 0); }
        void settingsSaveString(const std::string &, const std::string &, const Unicode::String &) override { settingsSaveInteger("", "", 0); }
        bool settingsLoadInteger(const std::string &, const std::string &, int &) override
        {
            CuiChatExternals::unimplemented("CuiChatHost::settingsLoad* (CuiSettings): no saved value is found");
            return false;
        }
        bool settingsLoadData(const std::string &, const std::string &, std::string &) override { int dummy = 0; return settingsLoadInteger("", "", dummy); }
        bool settingsLoadBoolean(const std::string &, const std::string &, bool &) override { int dummy = 0; return settingsLoadInteger("", "", dummy); }
        bool settingsLoadString(const std::string &, const std::string &, Unicode::String &) override { int dummy = 0; return settingsLoadInteger("", "", dummy); }
    };

    CuiChatHost *s_host = nullptr;
}

CuiChatHost &CuiChatHost::get()
{
    static DefaultHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

void CuiChatHost::set(CuiChatHost *host) { s_host = host; }
