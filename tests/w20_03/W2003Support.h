// W2003Support.h -- TEST-ONLY helpers shared by the player profile tests: the in-memory IFF files (the "ghost" slot, the game language table), the environment of a
// player object test, a creature whose "ghost" slot holds a PlayerObject, the command recorder behind ClientObjectExternals::hooks().enqueueCommand and the writers of the delta streams
// (u16 variable count, u16 variable index, the variable's delta) the server sends.  The variable indexes are the registration order of the constructors.
#ifndef SWG_TESTS_W20_03_SUPPORT_H
#define SWG_TESTS_W20_03_SUPPORT_H

#include "TestHarness.h"
#include "CellProperty.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientPlayerObjectTemplate.h"
#include "ContainedByProperty.h"
#include "ContainerInterface.h"
#include "Crc.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "GameLanguageManager.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerObject.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "Transform.h"
#include "Transceiver.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <map>
#include <string>
#include <vector>

namespace W2003
{
    // ---- an in-memory IFF provider: the slot definitions and the game language table ------------------------------------------------------------------------------------
    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    inline std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    inline std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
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
    inline MemoryProvider s_provider;

    inline void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    // datatables/game_language/game_language.iff: stringId, audible, the two skill mod names and the alphabet columns (the layout GameLanguageManager::install reads).
    // The ids are the row numbers from 1: basic 1, shyriiwook 2, huttese 3
    inline std::string languageTable()
    {
        std::vector<std::string> cols, types;
        cols.push_back("stringId"); types.push_back("s");
        cols.push_back("audible"); types.push_back("i");
        cols.push_back("speakSkillModName"); types.push_back("s");
        cols.push_back("comprehendSkillModName"); types.push_back("s");
        const char *alpha[] = { "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z" };
        for (int i = 0; i < 26; ++i) { cols.push_back(alpha[i]); types.push_back("s"); }
        const char *ids[] = { "basic", "shyriiwook", "huttese" };
        std::string colsP, typeP, rowsP;
        le32(colsP, static_cast<uint32_t>(cols.size()));
        for (size_t i = 0; i < cols.size(); ++i) { colsP += cols[i]; colsP += '\0'; }
        for (size_t i = 0; i < types.size(); ++i) { typeP += types[i]; typeP += '\0'; }
        le32(rowsP, 3);
        for (int r = 0; r < 3; ++r)
        {
            rowsP += ids[r]; rowsP += '\0';
            le32(rowsP, 1);
            rowsP += std::string("speak_") + ids[r]; rowsP += '\0';
            rowsP += std::string("comp_") + ids[r]; rowsP += '\0';
            for (int i = 0; i < 26; ++i) rowsP += '\0';
        }
        return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
    }

    // the files of the provider: the slot definitions ("ghost") and the game language table
    inline void installFiles()
    {
        std::string slots;
        addSlot(slots, "ghost", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        s_provider.files["datatables/game_language/game_language.iff"] = languageTable();
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    }

    inline void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        installFiles();
        ClientObjectExternals::resetHooks();
        CreatureBuildingInstall::installCreatureBuilding();
        DataTableManager::install(false);
        GameLanguageManager::install();
    }

    // ---- what the player object sends ------------------------------------------------------------------------------------------------------------------------------------
    struct Sent
    {
        uint32_t crc;
        int64_t target;
        std::string params;
    };
    inline std::vector<Sent> g_sent;
    inline const PlayerObject *g_local = nullptr;     // Game::getPlayerObject
    inline Object *g_playerCreature = nullptr;        // Game::getPlayer
    inline int g_installArgument = 0;

    inline void recordCommand(uint32_t crc, const NetworkId &target, const Unicode::String &params)
    {
        Sent sent;
        sent.crc = crc;
        sent.target = target.getValue();
        for (size_t i = 0; i < params.size(); ++i)
            sent.params.push_back(static_cast<char>(params[i]));
        g_sent.push_back(sent);
    }

    inline void bindHooks()
    {
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().enqueueCommand = &recordCommand;
        ClientObjectExternals::hooks().getPlayer = []() -> Object * { return g_playerCreature; };
        PlayerObject::resetHooks();
        PlayerObject::hooks().isLocalPlayerObject = [](const PlayerObject &p) { return &p == g_local; };
        PlayerObject::hooks().getGameInstallArgument = []() { return g_installArgument; };
        g_sent.clear();
    }

    // ---- objects ----------------------------------------------------------------------------------------------------------------------------------------------------------
    struct Ghost
    {
        ClientCreatureObjectTemplate *creatureTemplate;
        CreatureObject *creature;
        ClientPlayerObjectTemplate *playerTemplate;
        PlayerObject *player;
        Ghost() : creatureTemplate(0), creature(0), playerTemplate(0), player(0) {}
    };

    // a creature whose "ghost" slot holds a PlayerObject (the arrangement and the container are added by hand, the way tests/w9_02 equips items); `attach` false leaves the
    // PlayerObject outside every container
    inline Ghost makeGhost(int64_t creatureId, int64_t playerId, bool attach)
    {
        Ghost g;
        g.creatureTemplate = new ClientCreatureObjectTemplate("object/creature/test/shared_w20_03.iff");
        g.creature = dynamic_cast<CreatureObject *>(g.creatureTemplate->createObject());
        g.creature->setNetworkId(NetworkId(creatureId));
        g.playerTemplate = new ClientPlayerObjectTemplate("object/player/shared_player.iff");
        g.player = dynamic_cast<PlayerObject *>(g.playerTemplate->createObject());
        g.player->setNetworkId(NetworkId(playerId));
        if (!g.creature->getContainedByProperty())
            g.creature->addProperty(*new ContainedByProperty(*g.creature, nullptr));
        if (!g.player->getContainedByProperty())
            g.player->addProperty(*new ContainedByProperty(*g.player, nullptr));
        if (attach)
        {
            std::vector<SlotId> slots;
            slots.push_back(SlotIdManager::findSlotId("ghost"));
            g.creature->addProperty(*new SlottedContainer(*g.creature, slots));
            SlottedContainmentProperty *const containment = new SlottedContainmentProperty(*g.player);
            g.player->addProperty(*containment);
            SlottedContainmentProperty::SlotArrangement arrangement;
            arrangement.push_back(SlotIdManager::findSlotId("ghost"));
            containment->addArrangement(arrangement);
            Container::ContainerErrorCode error = Container::CEC_Success;
            SlottedContainer *const container = static_cast<SlottedContainer *>(g.creature->getSlottedContainerProperty());
            CHECK(container != 0 && container->add(*g.player, 0, error));
        }
        return g;
    }
    inline void destroy(Ghost &g)
    {
        delete g.player;
        delete g.creature;
        delete g.playerTemplate;
        delete g.creatureTemplate;
        g = Ghost();
    }

    // ---- delta writers: u16 variable count, u16 variable index, then the variable's own delta ---------------------------------------------------------------------------
    inline Archive::ByteStream header(unsigned short index)
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(1));
        Archive::put(s, static_cast<uint16_t>(index));
        return s;
    }
    inline void setMatchBits(PlayerObject &p, uint32_t w0, uint32_t w1 = 0, uint32_t w2 = 0, uint32_t w3 = 0)    // shared package 3 variable 5 (+0x44c)
    {
        Archive::ByteStream s = header(5);
        Archive::put(s, static_cast<uint32_t>(4));
        Archive::put(s, w0);
        Archive::put(s, w1);
        Archive::put(s, w2);
        Archive::put(s, w3);
        p.applyDeltas(ClientObject::PI_shared, s);
    }
    inline void setInt(PlayerObject &p, uint8_t package, unsigned short index, int value)
    {
        Archive::ByteStream s = header(index);
        Archive::put(s, static_cast<int32_t>(value));
        p.applyDeltas(package, s);
    }
    inline void setPrivilege(PlayerObject &p, uint8_t value)    // shared_np package 6 variable 1 (+0x5e8; the IntangibleObject count is variable 0)
    {
        Archive::ByteStream s = header(1);
        Archive::put(s, value);
        p.applyDeltas(ClientObject::PI_sharedNp, s);
    }
    inline void setTitle(PlayerObject &p, const std::string &title)    // shared package 3 variable 7 (+0x4f0)
    {
        Archive::ByteStream s = header(7);
        Archive::put(s, title);
        p.applyDeltas(ClientObject::PI_shared, s);
    }
    // client_server_np package 4 variable 3 (m_skillMods): one ADD command.  The second number of a delta is the baseline command count the sender has reached; a command is
    // skipped as "already applied" when the receiver's own count is not below it, so every call of one creature passes the next number
    inline void setSkillMod(CreatureObject &c, const std::string &name, int base, int bonus, uint32_t sequence)
    {
        Archive::ByteStream s = header(3);
        Archive::put(s, static_cast<uint32_t>(1));
        Archive::put(s, sequence);
        Archive::put(s, static_cast<uint8_t>(0));
        Archive::put(s, name);
        Archive::put(s, static_cast<int32_t>(base));
        Archive::put(s, static_cast<int32_t>(bonus));
        c.applyDeltas(ClientObject::PI_clientServerNp, s);
    }
    inline void setBitArray(PlayerObject &p, unsigned short index, const std::vector<uint8_t> &bytes)    // first parent client_server package 8 variables 4 (completed) / 5 (active)
    {
        Archive::ByteStream s = header(index);
        Archive::put(s, static_cast<uint32_t>(bytes.size()));
        Archive::put(s, static_cast<uint32_t>(bytes.size()));
        for (size_t i = 0; i < bytes.size(); ++i)
            Archive::put(s, bytes[i]);
        p.applyDeltas(ClientObject::PI_firstParentClientServer, s);
    }
    struct QuestEntry
    {
        uint32_t crc;
        uint8_t flags;
        uint16_t stepsA, stepsB;
    };
    inline void setQuests(PlayerObject &p, const std::vector<QuestEntry> &entries)    // variable 6 (+0x66c): the packed map's delta is the whole map
    {
        Archive::ByteStream s = header(6);
        Archive::put(s, static_cast<uint32_t>(entries.size()));
        Archive::put(s, static_cast<uint32_t>(entries.size()));
        for (size_t i = 0; i < entries.size(); ++i)
        {
            Archive::put(s, static_cast<uint8_t>(0));            // ADD
            Archive::put(s, entries[i].crc);
            put(s, NetworkId(0));                                  // the quest giver
            Archive::put(s, entries[i].stepsA);
            Archive::put(s, entries[i].stepsB);
            Archive::put(s, entries[i].flags);
            Archive::put(s, static_cast<uint32_t>(i));
        }
        p.applyDeltas(ClientObject::PI_firstParentClientServer, s);
    }

    inline uint32_t crcOf(const char *name) { return Crc::normalizeAndCalculate(name); }
}

#endif
