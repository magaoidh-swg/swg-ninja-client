// W1801Support.h -- TEST-ONLY fixtures of the chat window tests: the synthetic chat window page (the CodeData names of ui_ground_hud_chat_window.inc), a CuiChatHost whose
// leaves the chat window needs are deterministic (localize = the in-memory string tables, the profanity filter off, settings in a map, the player "Tester" on "Bria"), and
// string helpers.
#ifndef SWG_TESTS_W18_01_SUPPORT_H
#define SWG_TESTS_W18_01_SUPPORT_H

#include "CuiChatHost.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "StringId.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIButton.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cctype>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace W1801
{
    inline Unicode::String W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }
    inline bool has(const Unicode::String &haystack, const std::string &needle) { return N(haystack).find(needle) != std::string::npos; }
    inline int count(const Unicode::String &haystack, const std::string &needle)
    {
        const std::string h = N(haystack);
        int n = 0;
        for (size_t p = h.find(needle); p != std::string::npos; p = h.find(needle, p + 1))
            ++n;
        return n;
    }

    class ChatLoader : public UILoader
    {
    public:
        ChatLoader()
        {
            AddToken("Data", &m_data);
            AddToken("Text", &m_text);
            AddToken("Textbox", &m_textbox);
            AddToken("Button", &m_button);
            AddToken("TabbedPane", &m_tabs);
            AddToken("DataSource", &m_source);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIDataSource> m_source;
    };

    // a workspace page "top" (800 x 600) holding the chat window page "chat"; the chat window keeps the names of the real page's CodeData
    inline const char *chatDocument()
    {
        return "<Page Name='top' Size='800,600'><Page Name='chat' Size='400,200' Location='10,380'>"
               "<Data Name='CodeData' Input='persistent.Input' Output='collapsing.Output' Tabs='collapsing.tabs' buttonCollapse='persistent.buttonCollapse' "
               "buttonExpand='persistent.buttonExpand' textChannel='persistent.textChannel' collapsingPage='collapsing' persistentPage='persistent'/>"
               "<Page Name='collapsing' Size='400,170'>"
               "<Text Name='Output' Size='400,150' Location='0,20'/><TabbedPane Name='tabs' Size='400,20' DataSource='tabData'/><DataSource Name='tabData'/></Page>"
               "<Page Name='persistent' Size='400,30' Location='0,170'>"
               "<Textbox Name='Input' Size='300,20'/><Button Name='buttonCollapse'/><Button Name='buttonExpand'/><Text Name='textChannel'/></Page>"
               "</Page></Page>";
    }

    inline UIPage *loadChatTop()
    {
        ChatLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(chatDocument(), tops) || tops.empty())
            return nullptr;
        tops.front()->Link();
        return dynamic_cast<UIPage *>(tops.front());
    }

    // the chat host of the tests: the leaves the window reaches (localize, prose, the player, the scene, the settings) answer deterministically; the rest forwards to the
    // host that was installed before (the library default)
    class TestChatHost : public CuiChatHost
    {
    public:
        explicit TestChatHost(CuiChatHost &base) : m_base(base), space(false), filtered(false) {}

        CuiChat::ObjectHandle getObjectById(int64_t id) override { return m_base.getObjectById(id); }
        Unicode::String getLocalizedName(CuiChat::ObjectHandle object) override { return m_base.getLocalizedName(object); }
        int64_t getNetworkId(CuiChat::ObjectHandle object) override { return m_base.getNetworkId(object); }
        CuiChat::ObjectHandle asCreature(CuiChat::ObjectHandle object) override { return m_base.asCreature(object); }
        bool creatureHasPlayerObject(CuiChat::ObjectHandle creature) override { return m_base.creatureHasPlayerObject(creature); }
        bool creatureIsAwayFromKeyBoard(CuiChat::ObjectHandle creature) override { return m_base.creatureIsAwayFromKeyBoard(creature); }
        uint32_t getCreatureMood(CuiChat::ObjectHandle creature) override { return m_base.getCreatureMood(creature); }
        void clientSetMoodTemporary(CuiChat::ObjectHandle creature, uint32_t mood, float seconds) override { m_base.clientSetMoodTemporary(creature, mood, seconds); }
        CuiChat::ObjectHandle getLookAtTarget(CuiChat::ObjectHandle creature) override { return m_base.getLookAtTarget(creature); }
        CuiChat::ObjectHandle getPlayer() override { return m_base.getPlayer(); }
        CuiChat::ObjectHandle getPlayerCreature() override { return m_base.getPlayerCreature(); }
        CuiChat::ObjectHandle getPlayerPilotedShip() override { return m_base.getPlayerPilotedShip(); }
        CuiChat::ObjectHandle getClientPlayer() override { return m_base.getClientPlayer(); }
        bool isNetworkScene() override { return true; }
        bool getSinglePlayer() override { return false; }
        bool isSpaceScene() override { return space; }
        bool isProfanityFiltered() override { return filtered; }
        Unicode::String filterText(const Unicode::String &text) override { return text; }
        bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, int64_t &id) override
        {
            loginId = "login";
            clusterName = "Bria";
            playerName = W("Tester");
            id = 500;
            return true;
        }
        std::string getGameChatCode() override { return "SWG"; }
        bool hasPlayerObject() override { return true; }
        bool playerComprehendsLanguage(uint32_t) override { return true; }
        bool playerSpeaksLanguage(uint32_t) override { return true; }
        uint32_t getPlayerSpokenLanguage() override { return 1; }
        bool getShowAFKSpeech() override { return true; }
        bool getShowNPCSpeech() override { return true; }
        bool getChatAutoEmote() override { return false; }
        uint32_t getChatBubbleFlags() override { return 0; }
        std::string getUiLocale() override { return "en"; }
        Unicode::String processRaw(const Unicode::String &text, CuiChat::ObjectHandle source, CuiChat::ObjectHandle target, CuiChat::ObjectHandle other) override
        {
            return m_base.processRaw(text, source, target, other);
        }
        // CuiStringVariablesManager::process with the three names (%TU / %TT / %TO)
        Unicode::String processStringId(const StringId &id, const Unicode::String &sourceName, const Unicode::String &targetName, const Unicode::String &otherName) override
        {
            CuiStringVariablesData vars;
            vars.sourceName = sourceName;
            vars.targetName = targetName;
            vars.otherName = otherName;
            Unicode::String result;
            CuiStringVariablesManager::process(localize(id), vars, result);
            return result;
        }
        void enqueueSpatialChatCommand(uint32_t commandHash, int64_t targetId, const Unicode::String &params) override { m_base.enqueueSpatialChatCommand(commandHash, targetId, params); }
        void sendFakeSystemMessage(const Unicode::String &message) override { systemMessages.push_back(N(message)); }
        void sendSocial(int64_t targetId, uint32_t socialType, bool animationOk, bool textOk) override { m_base.sendSocial(targetId, socialType, animationOk, textOk); }
        void processWhisperMessage(int64_t sourceId, int64_t targetId, bool otherPlayersWhisper) override { m_base.processWhisperMessage(sourceId, targetId, otherPlayersWhisper); }
        void sendToRoom(uint32_t roomId, const Unicode::String &text, const Unicode::String &outOfBand) override { m_base.sendToRoom(roomId, text, outOfBand); }
        CuiChat::ObjectHandle findObjectByLocalizedAbbrev(CuiChat::ObjectHandle around, const Unicode::String &abbrev) override { return m_base.findObjectByLocalizedAbbrev(around, abbrev); }
        void enqueueChatBubble(CuiChat::ObjectHandle speaker, const Unicode::String &text, uint32_t chatType, uint32_t mood, uint32_t volume) override
        {
            m_base.enqueueChatBubble(speaker, text, chatType, mood, volume);
        }
        bool findChatRoomShortPath(const std::string &roomName, std::string &shortPath) override { return m_base.findChatRoomShortPath(roomName, shortPath); }
        void enterChatRoom(const std::string &roomName, const Unicode::String &password) override { m_base.enterChatRoom(roomName, password); }
        void getLocalTime(int &hour, int &minute, int &second) override { hour = 12; minute = 0; second = 0; }
        void settingsSaveInteger(const std::string &owner, const std::string &name, int value) override { integers[owner + "/" + name] = value; }
        void settingsSaveData(const std::string &owner, const std::string &name, const std::string &value) override { data[owner + "/" + name] = value; }
        void settingsSaveBoolean(const std::string &owner, const std::string &name, bool value) override { integers[owner + "/" + name] = value ? 1 : 0; }
        void settingsSaveString(const std::string &owner, const std::string &name, const Unicode::String &value) override { strings[owner + "/" + name] = value; }
        bool settingsLoadInteger(const std::string &owner, const std::string &name, int &value) override
        {
            const std::map<std::string, int>::const_iterator it = integers.find(owner + "/" + name);
            if (it == integers.end())
                return false;
            value = it->second;
            return true;
        }
        bool settingsLoadData(const std::string &owner, const std::string &name, std::string &value) override
        {
            const std::map<std::string, std::string>::const_iterator it = data.find(owner + "/" + name);
            if (it == data.end())
                return false;
            value = it->second;
            return true;
        }
        bool settingsLoadBoolean(const std::string &owner, const std::string &name, bool &value) override
        {
            const std::map<std::string, int>::const_iterator it = integers.find(owner + "/" + name);
            if (it == integers.end())
                return false;
            value = it->second != 0;
            return true;
        }
        bool settingsLoadString(const std::string &owner, const std::string &name, Unicode::String &value) override
        {
            const std::map<std::string, Unicode::String>::const_iterator it = strings.find(owner + "/" + name);
            if (it == strings.end())
                return false;
            value = it->second;
            return true;
        }
        Unicode::String localize(const StringId &id) override { return id.localize(); }

        bool space;
        bool filtered;
        std::vector<std::string> systemMessages;
        std::map<std::string, int> integers;
        std::map<std::string, std::string> data;
        std::map<std::string, Unicode::String> strings;

    private:
        CuiChatHost &m_base;
    };

    // ---- the Core3 byte layouts of the chat traffic, written INDEPENDENTLY of the client's message classes: each writer follows the insertXxx calls of the Core3
    class Core3Writer
    {
    public:
        void insertByte(uint8_t v) { m_bytes.push_back(v); }
        void insertShort(uint16_t v) { raw(&v, 2); }
        void insertInt(uint32_t v) { raw(&v, 4); }
        void insertAscii(const std::string &s)
        {
            insertShort(static_cast<uint16_t>(s.size()));
            m_bytes.insert(m_bytes.end(), s.begin(), s.end());
        }
        void insertUnicode(const std::string &s)
        {
            insertInt(static_cast<uint32_t>(s.size()));
            for (size_t i = 0; i < s.size(); ++i)
                insertShort(static_cast<uint16_t>(static_cast<unsigned char>(s[i])));
        }
        const std::vector<uint8_t> &bytes() const { return m_bytes; }

    private:
        void raw(const void *p, size_t n)
        {
            const uint8_t *b = static_cast<const uint8_t *>(p);
            m_bytes.insert(m_bytes.end(), b, b + n);
        }
        std::vector<uint8_t> m_bytes;
    };

    namespace Core3
    {
        // ChatInstantMessageToClient(game, galaxy, name, message)
        inline std::vector<uint8_t> instantMessageToClient(const std::string &galaxy, const std::string &name, const std::string &message)
        {
            Core3Writer w;
            w.insertShort(0x05);
            w.insertInt(0x3C565CED);
            w.insertAscii("SWG");
            w.insertAscii(galaxy);
            w.insertAscii(name);
            w.insertUnicode(message);
            w.insertInt(0x00);
            return w.bytes();
        }

        struct Room
        {
            uint32_t id;
            bool isPublic;
            bool moderated;
            std::string path;
            std::string owner;
            std::string creator;
            std::string title;
        };

        // ChatRoomList: the header, the count, then addChannel per room (the moderator and player lists empty)
        inline std::vector<uint8_t> roomList(const std::string &galaxy, const std::vector<Room> &rooms)
        {
            Core3Writer w;
            w.insertShort(0x02);
            w.insertInt(0x70DEB197);
            w.insertInt(static_cast<uint32_t>(rooms.size()));                 // insertChannelListCount
            for (size_t i = 0; i < rooms.size(); ++i)
            {
                const Room &r = rooms[i];
                w.insertInt(r.id);
                w.insertInt(r.isPublic ? 0 : 1);
                w.insertByte(r.moderated ? 1 : 0);
                w.insertAscii(r.path);
                w.insertAscii("SWG");
                w.insertAscii(galaxy);
                w.insertAscii(r.owner);
                w.insertAscii("SWG");
                w.insertAscii(galaxy);
                w.insertAscii(r.creator);
                w.insertUnicode(r.title);
                w.insertInt(0);
                w.insertInt(0);
            }
            return w.bytes();
        }

        // ChatOnEnteredRoom(galaxy, playername, roomID, error, requestID)
        inline std::vector<uint8_t> onEnteredRoom(const std::string &galaxy, const std::string &player, uint32_t roomId, uint32_t error, uint32_t requestId)
        {
            Core3Writer w;
            w.insertShort(0x05);
            w.insertInt(0xE69BDC0A);
            w.insertAscii("SWG");
            w.insertAscii(galaxy);
            w.insertAscii(player);
            w.insertInt(error);
            w.insertInt(roomId);
            w.insertInt(requestId);
            return w.bytes();
        }

        // ChatOnLeaveRoom(room, player)
        inline std::vector<uint8_t> onLeaveRoom(const std::string &galaxy, const std::string &player, uint32_t roomId)
        {
            Core3Writer w;
            w.insertShort(0x03);
            w.insertInt(0x60B5098B);
            w.insertAscii("SWG");
            w.insertAscii(galaxy);
            w.insertAscii(player);
            w.insertInt(0);
            w.insertInt(roomId);
            w.insertInt(0);
            return w.bytes();
        }

        // ChatRoomMessage(sender, galaxyName, message, channelid): the sender is lower cased
        inline std::vector<uint8_t> roomMessage(const std::string &sender, const std::string &galaxy, const std::string &message, uint32_t roomId)
        {
            std::string lower = sender;
            for (size_t i = 0; i < lower.size(); ++i)
                lower[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(lower[i])));
            Core3Writer w;
            w.insertShort(0x05);
            w.insertInt(0xCD4CE444);
            w.insertAscii("SWG");
            w.insertAscii(galaxy);
            w.insertAscii(lower);
            w.insertInt(roomId);
            w.insertUnicode(message);
            w.insertInt(0);
            return w.bytes();
        }

        // ChatOnCreateRoom(room, requestID, error) (no moderators, no players)
        inline std::vector<uint8_t> onCreateRoom(const std::string &galaxy, const Room &r, uint32_t requestId, uint32_t error)
        {
            Core3Writer w;
            w.insertShort(4);
            w.insertInt(0x35D7CC9F);
            w.insertInt(error);
            w.insertInt(r.id);
            w.insertInt(r.isPublic ? 0 : 1);
            w.insertByte(r.moderated ? 1 : 0);
            w.insertAscii(r.path);
            w.insertAscii("SWG");
            w.insertAscii(galaxy);
            w.insertAscii(r.owner);
            w.insertAscii("SWG");
            w.insertAscii(galaxy);
            w.insertAscii(r.creator);
            w.insertUnicode(r.title);
            w.insertInt(0);
            w.insertInt(0);
            w.insertInt(requestId);
            return w.bytes();
        }

        // ChatOnDestroyRoom(game, server, owner, roomID, errorCode, requestID)
        inline std::vector<uint8_t> onDestroyRoom(const std::string &galaxy, const std::string &owner, uint32_t roomId, uint32_t error, uint32_t requestId)
        {
            Core3Writer w;
            w.insertShort(0x05);
            w.insertInt(0xE8EC5877);
            w.insertAscii("SWG");
            w.insertAscii(galaxy);
            w.insertAscii(owner);
            w.insertInt(error);
            w.insertInt(roomId);
            w.insertInt(requestId);
            return w.bytes();
        }

        // ChatPersistentMessageToClient(sender, mailid, type, subject, body, timestamp, status): a header (type 1: no body)
        inline std::vector<uint8_t> mailHeader(const std::string &sender, uint32_t mailId, const std::string &subject, char status, uint32_t timestamp)
        {
            Core3Writer w;
            w.insertShort(0x02);
            w.insertInt(0x08485E17);
            w.insertAscii(sender);
            w.insertAscii("SWG");
            w.insertAscii("");
            w.insertInt(mailId);
            w.insertByte(1);
            w.insertInt(0);
            w.insertUnicode(subject);
            w.insertInt(0);
            w.insertByte(static_cast<uint8_t>(status));
            w.insertInt(timestamp);
            w.insertInt(0x00);
            return w.bytes();
        }
    }
}

#endif
