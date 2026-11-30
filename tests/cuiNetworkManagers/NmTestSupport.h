// NmTestSupport.h -- shared fixtures of the cuinetworkmanagers tests: an in-memory string table file system behind the LocalizationManager, the recording
// CuiManagersHost, the warning sink and a few message helpers.
#pragma once

#include "TestSupport.h"          // tests/datatable: iffw, LayeredProvider (its CHECK macro is replaced below)
#include "AbstractFile.h"
#include "ClientObject.h"
#include "CuiManagersHost.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "GameNetworkMessage.h"
#include "LocalizationManager.h"
#include "NetworkId.h"
#include "ProsePackageManagerClient.h"
#include "SkillObject.h"
#include "TreeFileFactory.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#undef CHECK
namespace nm
{
    inline int &checks() { static int c = 0; return c; }
    inline int &failures() { static int f = 0; return f; }
}
#define CHECK(cond, ...)                                                      \
    do {                                                                      \
        ++nm::checks();                                                       \
        if (!(cond)) {                                                        \
            ++nm::failures();                                                 \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                  \
            std::printf(__VA_ARGS__);                                         \
            std::printf("\n");                                                \
        }                                                                     \
    } while (0)

namespace nm
{
    typedef Unicode::String UStr;
    inline UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }

    inline void removeDataTables()
    {
        if (DataTableManager::isInstalled())
            DataTableManager::remove();
    }
    inline void resetDataTables()
    {
        removeDataTables();
        DataTableManager::install(true);
    }

    // ---- warnings -----------------------------------------------------------------------------------------------------------------------------------------
    inline std::vector<std::string> &warnings()
    {
        static std::vector<std::string> w;
        return w;
    }
    inline void warnSink(int, const char *text)
    {
        std::string t = text;
        const size_t p = t.find(": ");
        const size_t q = p == std::string::npos ? std::string::npos : t.find(": ", p + 2);   // "unknown location : WARNING <crc>: msg"
        std::string msg = q == std::string::npos ? t : t.substr(q + 2);
        while (!msg.empty() && (msg.back() == 10 || msg.back() == 13))
            msg.pop_back();
        warnings().push_back(msg);
    }
    inline bool warned(const std::string &needle)
    {
        for (size_t i = 0; i < warnings().size(); ++i)
            if (warnings()[i].find(needle) != std::string::npos)
                return true;
        return false;
    }

    // ---- string tables (.stf) -----------------------------------------------------------------------------------------------------------------------------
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

    // installs the LocalizationManager over the given tables ("ui_skl" -> {name -> text}); a missing table / entry localizes to "[table]:name"
    inline void installLocalization(const std::map<std::string, std::map<std::string, std::string> > &tables)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        for (std::map<std::string, std::map<std::string, std::string> >::const_iterator t = tables.begin(); t != tables.end(); ++t)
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

    // ---- the recording host ------------------------------------------------------------------------------------------------------------------------------
    struct SentCommand
    {
        bool byName;
        uint32_t hash;
        std::string name;
        int64_t target;
        UStr params;
    };

    struct SentMessage
    {
        uint32_t type;
        Archive::ByteStream packed;
        bool reliable;
    };

    struct TestHost : CuiManagersHost
    {
        std::vector<std::string> log;
        std::vector<SentMessage> sent;
        bool profanity = false;
        float timeMs = 0.0f;
        int datapadState = 2;
        std::vector<std::string> groupMembers;
        // objects (inventory tests): fake ClientObject handles with ids, names and containers
        std::map<const void *, NetworkId> objectIds;
        std::map<const void *, std::string> objectNames;
        std::map<int64_t, ClientObject *> objectsById;
        std::map<const void *, const Object *> containedBy;
        std::set<int64_t> splittable;
        const Object *playerCreatureObject = nullptr;
        const Object *inventoryObject = nullptr;
        const Object *datapadObject = nullptr;
        const Object *appearanceObject = nullptr;
        bool confirmDelete = false;
        int64_t playerObjectId = -1;
        std::vector<SentCommand> commands;
        // the player
        bool player = false;
        NetworkId playerId = NetworkId(500);
        bool controller = true;
        bool playerCreature = false;
        int seatType = 0;
        bool offline = false;
        bool isPlayerFlag = true;
        bool isPlayerObjectFlag = true;
        std::set<const SkillObject *> skills;
        std::vector<const SkillObject *> skillOrder;
        std::map<std::string, int> experience;
        int jediState = 0;
        std::map<std::string, bool> settings;

        bool hasPlayer() override { return player; }
        NetworkId getPlayerNetworkId() override { return playerId; }
        bool playerHasController() override { return controller; }
        bool isPlayer(const Object *) override { return isPlayerFlag; }
        bool hasPlayerCreature() override { return playerCreature; }
        int getPlayerSeatType() override { return seatType; }
        bool playerHasSkill(const SkillObject *skill) override { return skills.count(skill) != 0; }
        void getPlayerSkills(std::vector<const SkillObject *> &out) override { out = skillOrder; }
        bool getPlayerExperience(const std::string &name, int &value) override
        {
            std::map<std::string, int>::const_iterator f = experience.find(name);
            if (f == experience.end())
                return false;
            value = f->second;
            return true;
        }
        int getPlayerJediState() override { return jediState; }
        bool isPlayerObject(const PlayerObject *) override { return isPlayerObjectFlag; }
        bool isOfflineMode() override { return offline; }

        uint32_t enqueueCommand(uint32_t hash, const NetworkId &target, const UStr &params) override
        {
            commands.push_back({ false, hash, std::string(), target.getValue(), params });
            return 1;
        }
        uint32_t enqueueCommand(const std::string &name, const NetworkId &target, const UStr &params) override
        {
            commands.push_back({ true, 0, name, target.getValue(), params });
            return 1;
        }

        bool loadBoolSetting(const std::string &section, const std::string &name, bool &value) override
        {
            std::map<std::string, bool>::const_iterator f = settings.find(section + "/" + name);
            if (f == settings.end())
                return false;
            value = f->second;
            return true;
        }
        void saveBoolSetting(const std::string &section, const std::string &name, bool value) override { settings[section + "/" + name] = value; }

        void playQualifiedForSkillEffect() override { log.push_back("effect:qualify"); }
        void showDeleteSkillConfirmation(const std::string &skill) override { log.push_back("confirm:" + skill); }
        void surrenderSkillOffline(const SkillObject &skill) override { log.push_back("offlineSurrender:" + skill.getSkillName()); }
        void createInfoBox(const UStr &text) override { log.push_back("infobox:" + N(text)); }
        void testCommandIcon(const std::string &name) override { log.push_back("icon:" + name); }
        void processSpatialChat(const MessageQueueSpatialChat &, bool chatBoxOk, bool chatBubbleOk) override
        {
            log.push_back(std::string("chat:") + (chatBoxOk ? "box" : "nobox") + "," + (chatBubbleOk ? "bubble" : "nobubble"));
        }
        void clearChatBubblesFor(const NetworkId &id) override { log.push_back("clearBubbles:" + std::to_string(id.getValue())); }
        void performAction(const std::string &action, const UStr &) override { log.push_back("action:" + action); }
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override { sent.push_back({ static_cast<uint32_t>(message.getType()), message.pack(), reliable }); }
        float getCurrentTimeMs() override { return timeMs; }
        bool isProfanityFiltered() override { return profanity; }
        UStr filterText(const UStr &text) override
        {
            UStr out = text;
            const UStr bad = W("bad");
            for (size_t p = out.find(bad); p != UStr::npos; p = out.find(bad, p + 3))
                out.replace(p, 3, W("***"));
            return out;
        }
        void playNewMailSound() override { log.push_back("sound"); }
        void showEmptyMailConfirmation(const UStr &text) override { log.push_back("confirm:" + N(text)); }
        void closeEmptyMailConfirmation() override { log.push_back("closeConfirm"); }
        void printConsole(const std::string &text) override { log.push_back("console:" + text); }
        int checkPlayerDatapadForWaypoint(const WaypointDataBase &) override { return datapadState; }
        void getPlayerGroupMemberNames(std::vector<std::string> &names) override { names = groupMembers; }
        void finishWritingEmailsToDisk() override { log.push_back("finishWriting"); }
        NetworkId getObjectId(const ClientObject &o) override { return objectIds[&o]; }
        UStr getObjectName(const ClientObject &o) override { return W(objectNames[&o]); }
        ClientObject *findClientObject(const NetworkId &id) override
        {
            std::map<int64_t, ClientObject *>::const_iterator f = objectsById.find(id.getValue());
            return f == objectsById.end() ? nullptr : f->second;
        }
        bool alterOpenContainer(const NetworkId &id) override
        {
            log.push_back("alter:" + std::to_string(id.getValue()));
            return objectsById.count(id.getValue()) != 0;
        }
        const Object *getContainedBy(const Object *o) override
        {
            std::map<const void *, const Object *>::const_iterator f = containedBy.find(o);
            return f == containedBy.end() ? nullptr : f->second;
        }
        const Object *getPlayerCreatureObject() override { return playerCreatureObject; }
        const Object *getCreatureInventory(const Object *c) override { return c == playerCreatureObject ? inventoryObject : nullptr; }
        const Object *getCreatureDatapad(const Object *c) override { return c == playerCreatureObject ? datapadObject : nullptr; }
        const Object *getCreatureAppearanceInventory(const Object *c) override { return c == playerCreatureObject ? appearanceObject : nullptr; }
        bool askConfirmDelete() override { return confirmDelete; }
        void showConfirmDelete(const UStr &text) override { log.push_back("confirmDelete:" + N(text)); }
        void destroyObjectLocally(const NetworkId &id) override { log.push_back("destroyLocal:" + std::to_string(id.getValue())); }
        bool isPlayerObjectId(const NetworkId &id) override { return id.getValue() == playerObjectId; }
        bool getSplittableContainer(const NetworkId &id, NetworkId &containerId) override
        {
            if (!splittable.count(id.getValue()))
                return false;
            containerId = NetworkId(id.getValue() + 1000);
            return true;
        }
        void activatePage(const std::string &page) override { log.push_back("page:" + page); }
        void addConversationActions() override { log.push_back("addActions"); }
        void removeConversationActions() override { log.push_back("removeActions"); }
    };

    // prose: the Host makes every StringId render as its localized text and leaves the variables alone
    struct ProseHost : ProsePackageManagerClient::Host
    {
        void *getObjectById(const NetworkId &) override { return nullptr; }
        bool getRawMessage(const StringId &, void *, void *, UStr &) override { return false; }
        UStr process(const UStr &raw, const CuiStringVariablesData &) override { return raw; }
    };
}
