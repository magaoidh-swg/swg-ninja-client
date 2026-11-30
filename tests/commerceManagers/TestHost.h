// TestHost.h -- TEST-ONLY recording Host for AuctionManagerClient, used by commercemanagers_unit_test.
//
// Every service the manager reaches through the Host is a plain, deterministic function of its arguments, so the expected output of a scenario can be
// written down by hand:
//   process(sid, oob, actor, target, di, df)  -> "P(<table>:<text>|<oob>|<actor>|<target>|<di>|<df bits>)"
//   filterText(text)                          -> ASCII upper case
//   StringId::localize (library, no host)     -> "[<table>]:<text>"  (a LocalizationManager whose file factory finds no table)
#ifndef SWG_TESTS_COMMERCEMANAGERS_TESTHOST_H
#define SWG_TESTS_COMMERCEMANAGERS_TESTHOST_H

#include "AuctionManagerClient.h"
#include "AbstractFile.h"
#include "GameNetworkMessage.h"
#include "LocalizationManager.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace CommerceTest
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
    inline std::string dump(const Unicode::String &s) { return hexOf(toU16String(s)); }

    inline std::string processText(const std::string &table, const std::string &text, const Unicode::String &oob, const Unicode::String &actor,
                                   const Unicode::String &target, int di, uint32_t dfBits)
    {
        return "P(" + table + ":" + text + "|" + dump(oob) + "|" + dump(actor) + "|" + dump(target) + "|" + std::to_string(di) + "|" +
               std::to_string(dfBits) + ")";
    }
    inline Unicode::String widen(const std::string &s) { return Unicode::narrowToWide(s); }

    inline Unicode::String upperCase(const Unicode::String &s)
    {
        Unicode::String r = s;
        for (size_t i = 0; i < r.size(); ++i)
            if (r[i] >= 'a' && r[i] <= 'z')
                r[i] = static_cast<Unicode::unicode_char_t>(r[i] - 32);
        return r;
    }

    struct SentMessage
    {
        std::vector<uint8_t> bytes;
        bool reliable;
        bool operator==(const SentMessage &o) const { return reliable == o.reliable && bytes == o.bytes; }
    };

    class TestHost : public AuctionManagerClient::Host
    {
    public:
        TestHost() : singlePlayer(false), playerPresent(false), playerId(0), profanity(false), createReturnsNull(true), nextObject(0x1000) {}

        bool singlePlayer;
        bool playerPresent;
        int64_t playerId;
        bool profanity;
        bool createReturnsNull;
        std::string sceneId;
        std::string marketName;     // empty -> no market object
        std::vector<SentMessage> sent;
        std::vector<std::string> log;      // createObject / setObjectName / ... / handleItemRetrieve
        uintptr_t nextObject;
        std::vector<ClientObject *> live;

        bool getSinglePlayer() override { return singlePlayer; }
        bool getPlayerId(NetworkId &id) override
        {
            if (!playerPresent)
                return false;
            id = NetworkId(playerId);
            return true;
        }
        std::string getSceneId() override { return sceneId; }
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override
        {
            SentMessage m;
            const Archive::ByteStream b = message.pack();
            m.bytes.assign(b.getBuffer(), b.getBuffer() + b.getSize());
            m.reliable = reliable;
            sent.push_back(m);
        }
        bool isProfanityFiltered() override { return profanity; }
        Unicode::String filterText(const Unicode::String &text) override { return upperCase(text); }
        bool getMarketObjectName(const NetworkId &, std::string &name) override
        {
            if (marketName.empty())
                return false;
            name = marketName;
            return true;
        }
        ClientObject *createObject(const std::string &templateName) override
        {
            log.push_back("create:" + templateName);
            if (createReturnsNull)
                return 0;
            ClientObject *o = reinterpret_cast<ClientObject *>(nextObject);
            nextObject += 0x10;
            live.push_back(o);
            return o;
        }
        void setObjectName(ClientObject *o, const Unicode::String &name) override { log.push_back("name:" + objectTag(o) + ":" + dump(name)); }
        void loadCustomization(ClientObject *o, const std::string &appearance) override { log.push_back("customize:" + objectTag(o) + ":" + appearance); }
        void endBaselines(ClientObject *o) override { log.push_back("baselines:" + objectTag(o)); }
        void destroyObject(ClientObject *o) override { log.push_back("destroy:" + objectTag(o)); }
        Unicode::String process(const StringId &id, const Unicode::String &oob, const Unicode::String &actor, const Unicode::String &target, int di,
                                float df) override
        {
            uint32_t bits;
            std::memcpy(&bits, &df, 4);
            return widen(processText(id.getTable(), id.getText(), oob, actor, target, di, bits));
        }
        void handleItemRetrieve(const NetworkId &id) override { log.push_back("retrieve:" + std::to_string(id.getValue())); }

        static std::string objectTag(ClientObject *o) { return std::to_string(reinterpret_cast<uintptr_t>(o)); }
    };
}

#endif
