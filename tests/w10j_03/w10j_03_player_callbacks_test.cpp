// w10j_03_player_callbacks_test.cpp -- PlayerObject::setPlayerSpecificCallbacks and the callbacks it installs.  The expectations are those of the original
// (the registration list, which variables get a callback for every player and which only for
// the local player, the emit order) and are not taken from the code under test.  No client assets are needed.
#include "TestHarness.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientPlayerObjectTemplate.h"
#include "CreatureBuildingInstall.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerControlExternals.h"
#include "PlayerObject.h"
#include "SlotIdManager.h"
#include "Transform.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace
{
    // ---- an in-memory IFF provider with the slot definitions the object install looks up (the same scaffold as tests/clientObject/creature_building_unit_test)
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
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
    MemoryProvider s_provider;

    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    std::vector<std::string> s_events;
    bool s_local = true;

    void bindRecorder()
    {
        PlayerObject::resetHooks();
        s_events.clear();
        PlayerObject::Hooks &h = PlayerObject::hooks();
        h.isLocalPlayerObject = [](const PlayerObject &) { return s_local; };
        h.experienceChanged = [](const PlayerObject &) { s_events.push_back("experience"); };
        h.commandsChanged = [](const PlayerObject &) { s_events.push_back("commandsChanged"); };
        h.commandAdded = [](const PlayerObject &, const std::string &n) { s_events.push_back("added:" + n); };
        h.commandRemoved = [](const PlayerObject &, const std::string &n) { s_events.push_back("removed:" + n); };
        h.friendsChanged = [](const PlayerObject &) { s_events.push_back("friends"); };
        h.ignoredChanged = [](const PlayerObject &) { s_events.push_back("ignored"); };
        h.whoStatusChanged = [](const PlayerObject &) { s_events.push_back("who"); };
        h.spokenLanguageChanged = [](const PlayerObject &p) { s_events.push_back("language:" + std::to_string(p.getLanguage())); };
        h.jediStateChanged = [](const PlayerObject &p) { s_events.push_back("jedi:" + std::to_string(p.getJediState())); };
    }

    std::string joined()
    {
        std::string r;
        for (size_t i = 0; i < s_events.size(); ++i)
            r += (i ? "," : "") + s_events[i];
        return r;
    }

    // a delta stream of one int variable of a package: u16 count, u16 variable index, then the variable's delta
    Archive::ByteStream deltaInt(unsigned short index, int value)
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(1));
        Archive::put(s, static_cast<uint16_t>(index));
        Archive::put(s, static_cast<int32_t>(value));
        return s;
    }

    PlayerObject *makePlayer(ClientPlayerObjectTemplate *&t)
    {
        t = new ClientPlayerObjectTemplate("object/player/shared_player.iff");
        return dynamic_cast<PlayerObject *>(t->createObject());
    }

    void testCommands()
    {
        std::printf("-- command list callbacks, admin flag\n");
        ClientPlayerObjectTemplate *t = 0;
        PlayerObject *p = makePlayer(t);
        CHECK(p != 0);
        if (!p)
            return;
        bindRecorder();
        p->addCommand("jump");   // no callbacks installed yet
        CHECK(s_events.empty());
        CHECK(!PlayerObject::getHasAdminCommand());

        s_local = true;
        p->setPlayerSpecificCallbacks();
        CHECK(s_events.empty());
        CHECK(!PlayerObject::getHasAdminCommand());   // the list holds only "jump"

        p->addCommand("sit");                        // onInsert (CommandAdded) then onChanged (CommandsChanged)
        CHECK_EQ(joined(), std::string("added:sit,commandsChanged"));
        s_events.clear();
        p->removeCommand("jump");                    // onErase (CommandRemoved) then onChanged
        CHECK_EQ(joined(), std::string("removed:jump,commandsChanged"));
        s_events.clear();

        p->addCommand("admin");
        CHECK(PlayerObject::getHasAdminCommand());                              // rescans the list
        CHECK(PlayerControlExternals::hooks().inventoryOverloadFlag());         // the movement block of reads it
        s_events.clear();
        p->removeCommand("admin");
        CHECK(!PlayerObject::getHasAdminCommand());
        CHECK(!PlayerControlExternals::hooks().inventoryOverloadFlag());

        // a list that already holds "admin" when the callbacks are installed sets the flag at once
        p->addCommand("admin");
        bindRecorder();
        p->setPlayerSpecificCallbacks();
        CHECK(PlayerObject::getHasAdminCommand());
        delete p;
        delete t;
    }

    void testNotLocal()
    {
        std::printf("-- a player that is not the local one only gets the experience callbacks (the early return)\n");
        ClientPlayerObjectTemplate *t = 0;
        PlayerObject *p = makePlayer(t);
        CHECK(p != 0);
        if (!p)
            return;
        bindRecorder();
        s_local = false;
        p->setPlayerSpecificCallbacks();
        p->addCommand("sit");
        CHECK(s_events.empty());

        // experience map delta: ADD "combat_marksman" = 100 (firstParentClientServer package, variable 0)
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(1));
        Archive::put(s, static_cast<uint16_t>(0));
        Archive::put(s, static_cast<uint32_t>(1));          // command count
        Archive::put(s, static_cast<uint32_t>(1));          // target baseline command count
        Archive::put(s, static_cast<uint8_t>(0));           // ADD
        Archive::put(s, std::string("combat_marksman"));
        Archive::put(s, static_cast<int32_t>(100));
        p->applyDeltas(ClientObject::PI_firstParentClientServer, s);
        CHECK_EQ(joined(), std::string("experience"));
        CHECK_EQ(p->getExperience().size(), static_cast<size_t>(1));

        // the experience grant counter +0x344 (np variable 6): sets its owner +0x35c BEFORE the local player test, its callback (RTTI
        // DefaultCallback<Messages::ExperienceChanged, int>) emits ExperienceChanged
        s_events.clear();
        p->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(6, 3));
        CHECK_EQ(p->getAccomplishmentCounter(), 3);
        CHECK_EQ(joined(), std::string("experience"));
        s_events.clear();
        p->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(6, 3));    // unchanged: no message
        CHECK(s_events.empty());

        // the language variable has no owner for a non local player: no message
        s_events.clear();
        p->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(9, 6));
        CHECK_EQ(p->getLanguage(), 6);
        CHECK(s_events.empty());
        delete p;
        delete t;
        s_local = true;
    }

    void testVariables()
    {
        std::printf("-- the variable callbacks of the local player: language (+0x51c), jedi state (+0x6a4), match making bits (+0x44c)\n");
        ClientPlayerObjectTemplate *t = 0;
        PlayerObject *p = makePlayer(t);
        CHECK(p != 0);
        if (!p)
            return;
        bindRecorder();
        s_local = true;
        p->setPlayerSpecificCallbacks();

        p->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(9, 6));    // language
        CHECK_EQ(joined(), std::string("language:6"));
        s_events.clear();
        p->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(9, 6));    // unchanged: no message
        CHECK(s_events.empty());
        p->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(17, 2));   // jedi state
        CHECK_EQ(joined(), std::string("jedi:2"));
        s_events.clear();

        Archive::ByteStream who;                                                       // shared package variable 5: the bit set (u32 count 4, four words)
        Archive::put(who, static_cast<uint16_t>(1));
        Archive::put(who, static_cast<uint16_t>(5));
        Archive::put(who, static_cast<uint32_t>(4));
        Archive::put(who, static_cast<uint32_t>(0x81));
        Archive::put(who, static_cast<uint32_t>(0));
        Archive::put(who, static_cast<uint32_t>(0));
        Archive::put(who, static_cast<uint32_t>(0));
        p->applyDeltas(ClientObject::PI_shared, who);
        CHECK_EQ(joined(), std::string("who"));
        CHECK(p->getMatchmakingBits().test(0) && p->getMatchmakingBits().test(7));

        // the callbacks test Game::getPlayerObject themselves: once the object is no longer the local player nothing is emitted although the owner is still set
        s_events.clear();
        s_local = false;
        Archive::ByteStream who2;
        Archive::put(who2, static_cast<uint16_t>(1));
        Archive::put(who2, static_cast<uint16_t>(5));
        Archive::put(who2, static_cast<uint32_t>(4));
        Archive::put(who2, static_cast<uint32_t>(0x1));
        Archive::put(who2, static_cast<uint32_t>(0));
        Archive::put(who2, static_cast<uint32_t>(0));
        Archive::put(who2, static_cast<uint32_t>(0));
        p->applyDeltas(ClientObject::PI_shared, who2);
        p->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(9, 7));
        CHECK(!p->getMatchmakingBits().test(7));
        CHECK_EQ(p->getLanguage(), 7);
        CHECK(s_events.empty());
        s_local = true;
        delete p;
        delete t;
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    CellProperty::install();
    ObjectExternals::installContainerHooks();
    MemoryBlockManager::install(false);
    FoundationDebug::setThrowOnFatal(true);
    std::string slots;
    addSlot(slots, "hold_r", "hold_r");
    addSlot(slots, "hp_hold_l", "hold_l");
    addSlot(slots, "rider", "");
    s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
    IffSource::setProvider(&s_provider);
    SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    ClientObjectExternals::resetHooks();
    CreatureBuildingInstall::installCreatureBuilding();   // registers the object factories (shared_player.iff -> PlayerObject)
    testCommands();
    testNotLocal();
    testVariables();
    std::printf("w10j_03_player_callbacks_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
