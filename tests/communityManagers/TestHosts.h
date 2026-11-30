// TestHosts.h -- TEST-ONLY recording Hosts for the community managers, used by communitymanagers_unit_test.
//
// Every service a manager reaches through its Host is a plain, deterministic function of its arguments, so the expected output of a scenario can be
// written down by hand:
//   process(stringId, variables)  -> "P(<table>:<text>|src=..|tgt=..|oth=..|di=..|df=<bits>|sn=..|tn=..|on=..)"
//   process(raw, variables)       -> "R(<raw>|<same variables>)"
//   StringId::localize (library)  -> "[<table>]:<text>"   (a LocalizationManager whose file factory finds no table)
// Every host call is appended to World::events as one text line (the formats are produced by the functions below).
#ifndef SWG_TESTS_COMMUNITYMANAGERS_TESTHOSTS_H
#define SWG_TESTS_COMMUNITYMANAGERS_TESTHOSTS_H

#include "AbstractFile.h"
#include "ClientTextManager.h"
#include "CommunityManager.h"
#include "CustomerServiceManager.h"
#include "GameNetworkMessage.h"
#include "LocalizationManager.h"
#include "MatchMakingManager.h"
#include "ProsePackageManagerClient.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace CommunityTest
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };

    // The localization manager every test installs: every table is missing, so StringId::localize gives "[table]:text".
    inline void installLocalization()
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }

    inline std::string hexOf(const std::u16string &s)
    {
        std::string out;
        char b[8];
        for (size_t i = 0; i < s.size(); ++i)
        {
            if (s[i] >= 0x20 && s[i] < 0x7f && s[i] != '\\')
                out.push_back(static_cast<char>(s[i]));
            else
            {
                std::snprintf(b, sizeof(b), "\\x%04x", static_cast<unsigned>(s[i]));
                out += b;
            }
        }
        return out;
    }
    inline Unicode::String wide(const std::string &s) { return Unicode::narrowToWide(s); }

    inline uint32_t floatBits(float f)
    {
        uint32_t b;
        std::memcpy(&b, &f, 4);
        return b;
    }

    // the canonical text of a CuiStringVariablesData (object handles are small integers)
    inline std::string varsText(uintptr_t source, uintptr_t target, uintptr_t other, int digitInteger, float digitFloat, const Unicode::String &sourceName,
                                const Unicode::String &targetName, const Unicode::String &otherName)
    {
        char b[160];
        std::snprintf(b, sizeof(b), "src=%u|tgt=%u|oth=%u|di=%d|df=%u", static_cast<unsigned>(source), static_cast<unsigned>(target), static_cast<unsigned>(other),
                      digitInteger, floatBits(digitFloat));
        return std::string(b) + "|sn=" + hexOf(sourceName) + "|tn=" + hexOf(targetName) + "|on=" + hexOf(otherName);
    }
    inline std::string varsText(const CuiStringVariablesData &d)
    {
        return varsText(reinterpret_cast<uintptr_t>(d.source), reinterpret_cast<uintptr_t>(d.target), reinterpret_cast<uintptr_t>(d.other), d.digit_i, d.digit_f,
                        d.sourceName, d.targetName, d.otherName);
    }
    inline std::string processIdText(const std::string &table, const std::string &text, const std::string &vars) { return "P(" + table + ":" + text + "|" + vars + ")"; }
    inline std::string processRawText(const Unicode::String &raw, const std::string &vars) { return "R(" + hexOf(raw) + "|" + vars + ")"; }

    inline std::string hexBytes(const std::vector<uint8_t> &b)
    {
        std::string s;
        char t[4];
        for (size_t i = 0; i < b.size(); ++i)
        {
            std::snprintf(t, sizeof(t), "%02x", b[i]);
            s += t;
        }
        return s;
    }

    inline std::string logCommand(uint32_t hash, int64_t target, const Unicode::String &params)
    {
        char b[64];
        std::snprintf(b, sizeof(b), "cmd:%08x:%lld:", hash, static_cast<long long>(target));
        return std::string(b) + hexOf(params);
    }
    inline std::string logSend(const std::vector<uint8_t> &bytes, bool reliable) { return std::string("send:") + (reliable ? "r:" : "u:") + hexBytes(bytes); }
    inline std::string logChat(const Unicode::String &text) { return "chat:" + hexOf(text); }
    inline std::string logPersistent(const std::string &recipient, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &oob)
    {
        return "mail:" + recipient + "|" + hexOf(subject) + "|" + hexOf(body) + "|" + hexOf(oob);
    }

    // the observable state a scenario shares between the host and the test
    struct World
    {
        World() { reset(); }
        void reset()
        {
            playerPresent = true;
            playerId = 0x1234;
            login = "player";
            cluster = "example.org";
            playerName = wide("Test Player");
            singlePlayer = false;
            lastPlayer = false;
            events.clear();
        }

        bool playerPresent;
        int64_t playerId;
        std::string login, cluster;
        Unicode::String playerName;
        bool singlePlayer;
        bool lastPlayer;
        std::vector<std::string> events;
    };

    inline std::vector<uint8_t> packBytes(const GameNetworkMessage &message)
    {
        const Archive::ByteStream b = message.pack();
        return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize());
    }

    // ---- CommunityManager ---------------------------------------------------------------------------------------------------------------------
    class CommunityHost : public CommunityManager::Host
    {
    public:
        explicit CommunityHost(World &w) : world(w) {}
        World &world;

        bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id) override
        {
            if (!world.playerPresent)
                return false;
            loginId = world.login;
            clusterName = world.cluster;
            playerName = world.playerName;
            id = NetworkId(world.playerId);
            return true;
        }
        bool playerIsLastPlayer() override { return world.lastPlayer; }
        void enqueueCommand(uint32_t commandHash, const NetworkId &target, const Unicode::String &params) override
        {
            world.events.push_back(logCommand(commandHash, target.getValue(), params));
        }
        bool getPlayerId(NetworkId &id) override
        {
            if (!world.playerPresent)
                return false;
            id = NetworkId(world.playerId);
            return true;
        }
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override { world.events.push_back(logSend(packBytes(message), reliable)); }
    };

    // ---- ClientTextManager -------------------------------------------------------------------------------------------------------------------
    class TextHost : public ClientTextManager::Host
    {
    public:
        explicit TextHost(World &w) : world(w) {}
        World &world;
        bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id) override
        {
            if (!world.playerPresent)
                return false;
            loginId = world.login;
            clusterName = world.cluster;
            playerName = world.playerName;
            id = NetworkId(world.playerId);
            return true;
        }
    };

    // ---- ProsePackageManagerClient ---------------------------------------------------------------------------------------------------------
    class ProseHost : public ProsePackageManagerClient::Host
    {
    public:
        explicit ProseHost(World &w) : world(w), grammarResult(true) {}
        World &world;
        bool grammarResult;
        // object handles of the ids: id value -> handle (0 = unknown)
        std::map<int64_t, uintptr_t> objects;

        void *getObjectById(const NetworkId &id) override
        {
            std::map<int64_t, uintptr_t>::const_iterator it = objects.find(id.getValue());
            return it == objects.end() ? 0 : reinterpret_cast<void *>(it->second);
        }
        bool getRawMessage(const StringId &stringId, void *source, void *target, Unicode::String &raw) override
        {
            world.events.push_back("grammar:" + stringId.getTable() + ":" + stringId.getText() + ":" + std::to_string(reinterpret_cast<uintptr_t>(source)) + ":" +
                                   std::to_string(reinterpret_cast<uintptr_t>(target)));
            raw = wide("G:" + stringId.getText());
            return grammarResult;
        }
        Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &variables) override
        {
            return wide(processRawText(raw, varsText(variables)));
        }
    };

    // ---- CustomerServiceManager ------------------------------------------------------------------------------------------------------------
    class ServiceHost : public CustomerServiceManager::Host
    {
    public:
        explicit ServiceHost(World &w) : world(w), maxTickets(1), clientPlayerPresent(true), locale("en") {}
        World &world;
        int maxTickets;
        bool clientPlayerPresent;
        std::string locale;
        CustomerServiceManager::PlayerInformation information;

        int getConfigKeyInt(const char *, const char *, int) override { return maxTickets; }
        bool hasPlayer() override { return world.playerPresent; }
        bool getSinglePlayer() override { return world.singlePlayer; }
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override { world.events.push_back(logSend(packBytes(message), reliable)); }
        void enqueueCommand(uint32_t commandHash, const NetworkId &target, const Unicode::String &params) override
        {
            world.events.push_back(logCommand(commandHash, target.getValue(), params));
        }
        std::string getLocaleString() override { return locale; }
        Unicode::String process(const StringId &stringId, const CuiStringVariablesData &variables) override
        {
            return wide(processIdText(stringId.getTable(), stringId.getText(), varsText(variables)));
        }
        void sendPrelocalizedChat(const Unicode::String &text) override { world.events.push_back(logChat(text)); }
        void sendPersistentMessage(const std::string &recipient, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &oob) override
        {
            world.events.push_back(logPersistent(recipient, subject, body, oob));
        }
        bool getClientPlayerName(Unicode::String &name) override
        {
            if (!clientPlayerPresent)
                return false;
            name = world.playerName;
            return true;
        }
        bool getPlayerInformation(CustomerServiceManager::PlayerInformation &out) override
        {
            out = information;
            return out.present;
        }
    };

    // ---- MatchMakingManager ----------------------------------------------------------------------------------------------------------------
    struct FakeCreature
    {
        FakeCreature() : id(0), hasPlayerObject(true), inWorld(true), isClientObject(true) {}
        int64_t id;
        Unicode::String name;
        bool hasPlayerObject;          // the creature carries a PlayerObject
        MatchMakingId personalId;
        bool inWorld;                  // NetworkIdManager::getObjectById(id) != 0
        bool isClientObject;           // dynamic_cast<ClientObject *> succeeds
    };

    class MatchMakingHost : public MatchMakingManager::Host
    {
    public:
        explicit MatchMakingHost(World &w) : world(w), playerHandle(0), localPlayerObject(true), seconds(1000) {}
        World &world;
        std::vector<FakeCreature> tangibles;     // the tangible list; handle = index + 1
        int playerHandle;                        // handle of the player's creature in `tangibles` (0 = none)
        bool localPlayerObject;                  // Game::getConstPlayerObject() != 0
        MatchMakingId localPersonalId;
        uint32_t seconds;

        void *getPlayer() override { return playerHandle ? reinterpret_cast<void *>(static_cast<uintptr_t>(playerHandle)) : 0; }
        bool getConstPlayerMatchMakingId(MatchMakingId &id) override
        {
            if (!localPlayerObject)
                return false;
            id = localPersonalId;
            return true;
        }
        int getNumberOfTangibleObjects() override { return static_cast<int>(tangibles.size()); }
        void *getTangibleObject(int index) override { return reinterpret_cast<void *>(static_cast<uintptr_t>(index + 1)); }
        bool getCreatureInfo(void *object, MatchMakingManager::CreatureInfo &info) override
        {
            const uintptr_t h = reinterpret_cast<uintptr_t>(object);
            if (h == 0 || h > tangibles.size())
                return false;
            const FakeCreature &c = tangibles[h - 1];
            if (!c.hasPlayerObject)
                return false;
            info.id = NetworkId(c.id);
            info.localizedName = c.name;
            info.personalId = c.personalId;
            return true;
        }
        bool objectExists(const NetworkId &id) override
        {
            for (size_t i = 0; i < tangibles.size(); ++i)
                if (tangibles[i].id == id.getValue())
                    return tangibles[i].inWorld;
            return false;
        }
        bool getClientObjectName(const NetworkId &id, Unicode::String &name) override
        {
            for (size_t i = 0; i < tangibles.size(); ++i)
                if (tangibles[i].id == id.getValue() && tangibles[i].inWorld && tangibles[i].isClientObject)
                {
                    name = tangibles[i].name;
                    return true;
                }
            return false;
        }
        Unicode::String process(const StringId &stringId, const CuiStringVariablesData &variables) override
        {
            return wide(processIdText(stringId.getTable(), stringId.getText(), varsText(variables)));
        }
        uint32_t getSystemSeconds() override { return seconds; }
    };
}

#endif
