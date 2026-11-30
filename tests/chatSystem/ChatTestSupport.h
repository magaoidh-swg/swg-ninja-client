// ChatTestSupport.h -- shared fixtures of the chat tests: an in-memory string table file system behind the LocalizationManager, a recording CuiChatSystemHost whose chat
// library leaves (avatar id parsing, prose) are deterministic, and doubles for the community manager and the away from keyboard manager.
#pragma once

#include "AbstractFile.h"
#include "AwayFromKeyBoardManager.h"
#include "CommunityManager.h"
#include "CuiChatManager.h"
#include "CuiChatSystemHost.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameMessageTypes.h"
#include "GameNetworkMessage.h"
#include "LocalizationManager.h"
#include "NetworkId.h"
#include "StringId.h"
#include "TreeFileFactory.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace ct
{
    inline int &checks() { static int c = 0; return c; }
    inline int &failures() { static int f = 0; return f; }
}
#define CT_CHECK(cond, ...)                                                   \
    do {                                                                      \
        ++ct::checks();                                                       \
        if (!(cond)) {                                                        \
            ++ct::failures();                                                 \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                  \
            std::printf(__VA_ARGS__);                                         \
            std::printf("\n");                                                \
        }                                                                     \
    } while (0)

namespace ct
{
    typedef Unicode::String UStr;
    inline UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }

    // ---- string tables (.stf) ----------------------------------------------------------------------------------------------------------------------------
    inline void put32(std::vector<uint8_t> &v, uint32_t x)
    {
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<uint8_t>(x >> (8 * i)));
    }
    struct Entry { uint32_t id; std::string text; std::string name; };
    inline std::vector<uint8_t> makeStf(const std::vector<Entry> &entries)
    {
        std::vector<uint8_t> v;
        put32(v, 0xabcd);
        v.push_back(1);
        put32(v, 100);
        put32(v, static_cast<uint32_t>(entries.size()));
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, 0);
            put32(v, static_cast<uint32_t>(entries[i].text.size()));
            for (size_t k = 0; k < entries[i].text.size(); ++k)
            {
                v.push_back(static_cast<uint8_t>(entries[i].text[k]));
                v.push_back(0);
            }
        }
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, static_cast<uint32_t>(entries[i].name.size()));
            for (size_t k = 0; k < entries[i].name.size(); ++k)
                v.push_back(static_cast<uint8_t>(entries[i].name[k]));
        }
        return v;
    }

    typedef std::map<std::string, std::map<std::string, std::string> > Tables;
    inline void installLocalization(const Tables &tables)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        for (Tables::const_iterator t = tables.begin(); t != tables.end(); ++t)
        {
            std::vector<Entry> e;
            uint32_t id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i)
                e.push_back({ id++, i->second, i->first });
            f->add("string/en/" + t->first + ".stf", makeStf(e));
        }
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // every instant message / afk id of the package localizes to "T:<name>"
    inline Tables instantMessageTables()
    {
        static const char *const ui[] = { "im_bad_target_format", "im_failed_insufficient_privs_prose", "im_failed_unknown_prose", "im_message_dupe_discarded_prose", "im_messages_sent",
                                          "im_no_message", "im_no_reply_target", "im_no_retell_target", "im_no_targets", "im_recipient_ignored_prose", "im_recipient_invalid_prose",
                                          "im_recipient_offline_prose", "im_tell_usage", "im_received_brief_prose", "im_received_prose", "im_success_prose", "im_success_reply_prose",
                                          "im_ttell_no_target" };
        static const char *const afk[] = { "away_from_keyboard_automatic_response_prefix", "away_from_keyboard_automatic_on", "away_from_keyboard_automatic_off",
                                           "away_from_keyboard_default_message", "away_from_keyboard_automatic_disabled", "away_from_keyboard_automatic_time_many",
                                           "away_from_keyboard_automatic_time_one", "away_from_keyboard_automatic_time_invalid", "away_from_keyboard_off", "away_from_keyboard_on" };
        Tables t;
        for (size_t i = 0; i < sizeof(ui) / sizeof(ui[0]); ++i)
            t["ui"][ui[i]] = std::string("T:") + ui[i];
        for (size_t i = 0; i < sizeof(afk) / sizeof(afk[0]); ++i)
            t["ui_afk"][afk[i]] = std::string("T:") + afk[i];
        return t;
    }

    // ---- the recording host ------------------------------------------------------------------------------------------------------------------------------
    struct SentMessage
    {
        uint32_t type;
        Archive::ByteStream packed;
        bool reliable;
    };

    inline std::string lower(std::string s)
    {
        for (size_t i = 0; i < s.size(); ++i)
            s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
        return s;
    }

    struct TestHost : CuiChatSystemHost
    {
        bool singlePlayer = false;
        float elapsed = 1000.0f;
        bool player = true;
        NetworkId playerId = NetworkId(500);
        std::vector<SentMessage> sent;
        std::vector<std::string> sounds;
        std::vector<UStr> chat;
        TargetedTellTarget ttellTarget = TTT_noPlayerCreature;
        UStr ttellName;

        bool getSinglePlayer() override { return singlePlayer; }
        float getElapsedTime() override { return elapsed; }
        bool hasPlayer() override { return player; }
        NetworkId getPlayerNetworkId() override { return playerId; }
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override { sent.push_back({ static_cast<uint32_t>(message.getType()), message.pack(), reliable }); }

        // a name is valid unless it is empty or contains '!'; the id is the lower cased name on the galaxy "gal"
        bool constructChatAvatarId(const std::string &name, ChatAvatarId &id) override
        {
            id.game = "SWG";
            id.galaxy = "gal";
            id.name = lower(name);
            return !name.empty() && name.find('!') == std::string::npos;
        }
        UStr prosify(const ChatAvatarId &actor, const StringId &id) override { return W("{" + id.getText() + "|" + actor.name + "}"); }
        UStr prosify(const ChatAvatarId &actor, const UStr &other, const StringId &id) override { return W("{" + id.getText() + "|" + actor.name + "|" + N(other) + "}"); }
        void playSound(const std::string &name) override { sounds.push_back(name); }
        void printToChat(const UStr &text) override { chat.push_back(text); }
        TargetedTellTarget getTargetedTellTarget(UStr &name) override
        {
            name = ttellName;
            return ttellTarget;
        }
    };

    struct AfkHost : AwayFromKeyBoardManager::Host
    {
        bool away = false;
        uint32_t seconds = 100;
        uint32_t getSystemSeconds() override { return seconds; }
        bool hasPlayerObject() override { return true; }
        bool isPlayerAwayFromKeyBoard() override { return away; }
        void togglePlayerAwayFromKeyBoard() override { away = !away; }
        UStr localize(const StringId &id) override { return id.localize(); }
        void sendSystemMessage(const UStr &) override {}
    };

    struct CommunityHost : CommunityManager::Host
    {
        bool getPlayerPath(std::string &login, std::string &cluster, UStr &name, NetworkId &id) override
        {
            login = "login";
            cluster = "cluster";
            name = W("Player");
            id = NetworkId(500);
            return true;
        }
        bool playerIsLastPlayer() override { return true; }
        void enqueueCommand(uint32_t, const NetworkId &, const UStr &) override {}
        bool getPlayerId(NetworkId &id) override
        {
            id = NetworkId(500);
            return true;
        }
        void sendNetworkMessage(const GameNetworkMessage &, bool) override {}
    };

    template <class Msg>
    Msg parse(const SentMessage &m)
    {
        Archive::ReadIterator it(m.packed);
        return Msg(it);
    }
}
