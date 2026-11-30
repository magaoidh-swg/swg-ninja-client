// TestSupport.h -- TEST-ONLY helpers shared by the customer service tests: the IFF writer for synthetic data tables, the data table provider, the localization stub, the recording
// CustomerServiceManager host and the helpers that deliver messages to the listener.
#ifndef SWG_TESTS_CUSTOMERSERVICE_SUPPORT_H
#define SWG_TESTS_CUSTOMERSERVICE_SUPPORT_H

#include "AbstractFile.h"
#include "CommerceTypes.h"
#include "CuiCSManagerListener.h"
#include "CuiStringVariablesData.h"
#include "CustomerServiceManager.h"
#include "CustomerServiceMessages.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "GameNetworkMessage.h"
#include "IffSource.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "Message.h"
#include "PerThreadData.h"
#include "Receiver.h"
#include "SetupSharedUtility.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#define CS_CHECK(cond, msg)                                                                                           \
    do {                                                                                                              \
        ++CsTest::checks();                                                                                           \
        if (!(cond)) {                                                                                                \
            ++CsTest::failures();                                                                                     \
            std::printf("FAIL %s:%d  %s  [%s]\n", __FILE__, __LINE__, #cond, msg);                                    \
        }                                                                                                             \
    } while (0)

namespace CsTest
{
    inline int &checks() { static int c = 0; return c; }
    inline int &failures() { static int f = 0; return f; }

    inline Unicode::String W(const char *s) { return Unicode::narrowToWide(std::string(s)); }
    inline std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    // the localization manager every test installs: every table is missing, so StringId::localize gives "[table]:text"
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
    inline void installLocalization()
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }

    // the foundation services the data table loader needs (the per thread data, the block manager the cells come from, the data table manager)
    inline void installFoundation()
    {
        static bool done = false;
        if (done)
            return;
        done = true;
        PerThreadData::install();
        MemoryBlockManager::install(false);
        SetupSharedUtility::install();
    }

    // ---- synthetic data tables (DTII / 0001: COLS, TYPE, ROWS) --------------------------------------------------------------------------------------------
    namespace iffw
    {
        inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        inline void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
        inline std::string chunk(const char *tag, const std::string &payload)
        {
            std::string s(tag, 4);
            be32(s, static_cast<uint32_t>(payload.size()));
            s += payload;
            return s;
        }
        inline std::string form(const char *type, const std::string &children)
        {
            std::string s("FORM", 4);
            be32(s, static_cast<uint32_t>(children.size() + 4));
            s += std::string(type, 4);
            s += children;
            return s;
        }
    }

    // a table of string columns
    inline std::string stringTable(const std::vector<std::string> &columns, const std::vector<std::vector<std::string> > &rows)
    {
        std::string cols, types, body;
        iffw::le32(cols, static_cast<uint32_t>(columns.size()));
        for (size_t c = 0; c < columns.size(); ++c)
        {
            iffw::cstr(cols, columns[c]);
            iffw::cstr(types, "s");
        }
        iffw::le32(body, static_cast<uint32_t>(rows.size()));
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < columns.size(); ++c)
                iffw::cstr(body, c < rows[r].size() ? rows[r][c] : std::string());
        return iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", cols) + iffw::chunk("TYPE", types) + iffw::chunk("ROWS", body)));
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    inline const std::vector<std::string> &kbColumns()
    {
        static const std::vector<std::string> columns = { "parent", "name", "type", "data", "data2" };
        return columns;
    }
    typedef std::vector<std::string> Row;

    // ---- the recording CustomerServiceManager host ----------------------------------------------------------------------------------------------------------
    struct SentMessage
    {
        std::string name;
        bool reliable;
    };

    struct RecordingHost : public CustomerServiceManager::Host
    {
        RecordingHost() : player(true), singlePlayer(false), maxTickets(1) {}
        bool player;
        bool singlePlayer;
        int maxTickets;
        std::vector<SentMessage> sent;
        std::vector<Unicode::String> chat;
        std::vector<std::string> commands;

        int getConfigKeyInt(const char *, const char *, int) override { return maxTickets; }
        bool hasPlayer() override { return player; }
        bool getSinglePlayer() override { return singlePlayer; }
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override
        {
            SentMessage m;
            m.name = message.getCmdName();
            m.reliable = reliable;
            sent.push_back(m);
        }
        void enqueueCommand(uint32_t, const NetworkId &, const Unicode::String &params) override { commands.push_back(N(params)); }
        std::string getLocaleString() override { return "en"; }
        Unicode::String process(const StringId &stringId, const CuiStringVariablesData &variables) override
        {
            return W(("<" + stringId.getText() + " " + std::to_string(variables.digit_i) + ">").c_str());
        }
        void sendPrelocalizedChat(const Unicode::String &text) override { chat.push_back(text); }
        void sendPersistentMessage(const std::string &, const Unicode::String &, const Unicode::String &, const Unicode::String &) override {}
        bool getClientPlayerName(Unicode::String &name) override { name = W("Test Player"); return true; }
        bool getPlayerInformation(CustomerServiceManager::PlayerInformation &) override { return false; }
    };

    // ---- delivering a message to the listener ----------------------------------------------------------------------------------------------------------------
    inline void deliver(MessageDispatch::Receiver *receiver, const GameNetworkMessage &message)
    {
        const GameMessageEnvelope envelope(message);
        MessageDispatch::Emitter emitter;
        receiver->receiveMessage(emitter, envelope);
    }
    inline void deliverBytes(MessageDispatch::Receiver *receiver, uint32_t type, const std::vector<uint8_t> &bytes)
    {
        Archive::ByteStream bs(bytes.data(), bytes.size());
        const GameMessageEnvelope envelope(type, bs);
        MessageDispatch::Emitter emitter;
        receiver->receiveMessage(emitter, envelope);
    }
}

#endif
