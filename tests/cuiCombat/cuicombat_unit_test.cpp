// cuicombat_unit_test -- behaviour of the combat feedback code with hand-derived expectations:
// the target finder, the intended target, the peace / duel commands, isCombatCommand,
// the consider colour and its text, the combat spam lines and their text types, the fly text renderer and SwgCuiReticle.
#include "TestHarness.h"
#include "CombatHudTestSupport.h"
#include "TestHostBase.h"

#include "ClientCommandQueue.h"
#include "Command.h"
#include "Crc.h"
#include "CuiCombatManager.h"
#include "CuiStringGrammarManager.h"
#include "CuiStringVariablesManager.h"
#include "FadingTextAppearance.h"
#include "Fatal.h"
#include "FlyTextRenderer.h"
#include "LocalizationManager.h"
#include "MessageQueueCombatSpam.h"
#include "CrcStrings.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Transform.h"
#include "AbstractFile.h"
#include "TreeFileFactory.h"
#include "SwgCuiReticle.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace CombatHudTest;

namespace
{
    typedef Unicode::String UStr;
    UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }

    // ------------------------------------------------------------------------------------------------------------------------ in-memory string tables
    void installLocalization(const std::map<std::string, std::map<std::string, std::string> > &tables)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        for (std::map<std::string, std::map<std::string, std::string> >::const_iterator t = tables.begin(); t != tables.end(); ++t)
        {
            std::vector<uint8_t> v;
            auto put32 = [&v](uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
            put32(0xabcd);
            v.push_back(1);
            put32(100);
            put32(static_cast<uint32_t>(t->second.size()));
            uint32_t id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(0);
                put32(static_cast<uint32_t>(i->second.size()));
                for (size_t k = 0; k < i->second.size(); ++k)
                {
                    v.push_back(static_cast<uint8_t>(i->second[k]));
                    v.push_back(0);
                }
            }
            id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(static_cast<uint32_t>(i->first.size()));
                for (size_t k = 0; k < i->first.size(); ++k)
                    v.push_back(static_cast<uint8_t>(i->first[k]));
            }
            f->add("string/en/" + t->first + ".stf", v);
        }
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // ------------------------------------------------------------------------------------------------------------------------ a scripted world
    struct FakeObject
    {
        std::string name;
        int level;
        int id;
    };

    struct World
    {
        World() : player(nullptr), playerCreature(nullptr) {}
        FakeObject *player;
        FakeObject *playerCreature;
        std::map<int64_t, FakeObject *> objects;
        std::vector<std::pair<uint32_t, int64_t> > commands;       // (hash, target)
        std::map<const void *, int64_t> defenders;
        std::set<const void *> inCombat;
    };
    World *g_world = nullptr;

    void installManagerServices(World &w)
    {
        g_world = &w;
        CuiCombatManager::resetServices();
        CuiCombatManager::Services &s = CuiCombatManager::services();
        s.getPlayerCreature = []() -> CuiCombatManager::ObjectHandle { return g_world->playerCreature; };
        s.getClientPlayer = []() -> CuiCombatManager::ObjectHandle { return g_world->player; };
        s.getPlayer = []() -> CuiCombatManager::ObjectHandle { return g_world->player; };
        s.findObject = [](const NetworkId &id) -> CuiCombatManager::ObjectHandle
        {
            std::map<int64_t, FakeObject *>::iterator i = g_world->objects.find(id.getValue());
            return i == g_world->objects.end() ? nullptr : i->second;
        };
        s.getCreatureLevel = [](CuiCombatManager::ObjectHandle o) -> int { return o ? static_cast<const FakeObject *>(o)->level : 0; };
        s.getLocalizedName = [](CuiCombatManager::ObjectHandle o) -> UStr { return o ? W(static_cast<const FakeObject *>(o)->name) : UStr(); };
        s.getPrimaryDefender = [](CuiCombatManager::ObjectHandle c, NetworkId &out) -> bool
        {
            std::map<const void *, int64_t>::iterator i = g_world->defenders.find(c);
            if (i == g_world->defenders.end())
                return false;
            out = NetworkId(i->second);
            return true;
        };
        s.hasCreatureState = [](CuiCombatManager::ObjectHandle c, int state) -> bool { return state == 1 && g_world->inCombat.count(c) != 0; };
        s.enqueueCommand = [](uint32_t hash, const NetworkId &target, const UStr &params)
        {
            CHECK(params.empty());
            g_world->commands.push_back(std::make_pair(hash, target.getValue()));
        };
    }

    // the text hosts of the prose expansion (names only)
    class TextHost : public CuiStringVariablesManager::Host, public CuiStringGrammarManager::Host
    {
    public:
        virtual const void *asCreature(const void *o) { return o; }
        virtual UStr getLocalizedName(const void *o) { return o ? W(static_cast<const FakeObject *>(o)->name) : UStr(); }
        virtual int getCreatureGender(const void *) { return 0; }
        virtual UStr getSpeciesString(const void *) { return UStr(); }
        virtual UStr getGameObjectTypeName(const void *) { return UStr(); }
        virtual bool getPlayerTitle(const void *, UStr &) { return false; }
        virtual const void *getClientPlayer() { return g_world ? g_world->player : nullptr; }
    };

    // ------------------------------------------------------------------------------------------------------------------------ TargetFinder
    void testTargetFinder()
    {
        std::printf("-- TargetFinder\n");
        int p = 0, a = 1, b = 2, c = 3, d = 4, r = 5;
        const float pp[3] = { 0, 0, 0 };
        const float ra[3] = { 100, 0, 0 };

        // the constructor: FLT_MAX / 0 / null
        CuiCombatManager::TargetFinder f(&p, &r);
        CHECK(f.player == &p && f.reference == &r);
        CHECK(f.nearestDistance == FLT_MAX && f.nearest == nullptr);
        CHECK(f.farthestDistance == 0.0f && f.farthest == nullptr);
        CHECK(f.nearestBehindDistance == FLT_MAX && f.nearestBehind == nullptr);
        CHECK(f.nearestAheadDistance == FLT_MAX && f.nearestAhead == nullptr);

        const float pa[3] = { 10, 0, 0 }, pb[3] = { 3, 4, 0 }, pc[3] = { 0, 0, 20 }, pd[3] = { 200, 0, 0 };
        f.consider(&a, pa, pp, ra);      // from the player 100; from the reference 8100; the player is 10000 from the reference, not <= 100: behind
        f.consider(&b, pb, pp, ra);      // 25; 9425 (> 8100): the nearest changes, the behind one stays
        f.consider(&c, pc, pp, ra);      // 400; 10400
        f.consider(&d, pd, pp, ra);      // 40000; 10000 from the reference; 10000 <= 40000: ahead
        CHECK(f.nearest == &b && f.nearestDistance == 25.0f);
        CHECK(f.farthest == &d && f.farthestDistance == 40000.0f);
        CHECK(f.nearestBehind == &a && f.nearestBehindDistance == 8100.0f);
        CHECK(f.nearestAhead == &d && f.nearestAheadDistance == 10000.0f);

        // a candidate exactly as far from the player as the player is from the reference counts as ahead (<=)
        CuiCombatManager::TargetFinder g(&p, &r);
        const float pe[3] = { 0, 100, 0 };           // 10000 from the player; 100^2 + 100^2 = 20000 from the reference
        g.consider(&a, pe, pp, ra);
        CHECK(g.nearestAhead == &a && g.nearestAheadDistance == 20000.0f && g.nearestBehind == nullptr);

        // no reference: the second centre is the player and only the nearest / farthest are kept
        CuiCombatManager::TargetFinder h(&p, nullptr);
        h.consider(&a, pa, pp, ra);
        h.consider(&b, pb, pp, ra);
        CHECK(h.nearest == &b && h.farthest == &a && h.nearestAhead == nullptr && h.nearestBehind == nullptr);

        // a null candidate and a finder without a player ignore everything
        CuiCombatManager::TargetFinder n(nullptr, &r);
        n.consider(&a, pa, pp, ra);
        CHECK(n.nearest == nullptr);
        CuiCombatManager::TargetFinder m(&p, &r);
        m.consider(nullptr, pa, pp, ra);
        CHECK(m.nearest == nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------ intended target, commands
    void testIntendedTargetAndCommands()
    {
        std::printf("-- intended target, peace / duel\n");
        World w;
        FakeObject self = { "me", 10, 1 };
        FakeObject other = { "other", 5, 2 };
        w.player = &self;
        w.playerCreature = &self;
        installManagerServices(w);

        NetworkId out(77);
        CHECK(!CuiCombatManager::getIntendedTargetAndCombat(&other, out));      // no defender, not in combat
        CHECK(!out.isValid());
        w.inCombat.insert(&other);
        CHECK(CuiCombatManager::getIntendedTargetAndCombat(&other, out));       // in combat without a defender: true, the id stays invalid
        CHECK(!out.isValid());
        w.defenders[&other] = 1234;
        CHECK(CuiCombatManager::getIntendedTargetAndCombat(&other, out));
        CHECK(out.getValue() == 1234);
        w.inCombat.clear();
        CHECK(CuiCombatManager::getIntendedTargetAndCombat(&other, out));       // a defender alone is enough
        // a null creature means the player's creature
        w.defenders.clear();
        CHECK(!CuiCombatManager::getIntendedTargetAndCombat(nullptr, out) && !out.isValid());
        w.defenders[&self] = 99;
        CHECK(CuiCombatManager::getIntendedTargetAndCombat(nullptr, out) && out.getValue() == 99);
        w.playerCreature = nullptr;                                             // no player creature at all
        out = NetworkId(5);
        CHECK(!CuiCombatManager::getIntendedTargetAndCombat(nullptr, out) && !out.isValid());

        CuiCombatManager::enqueuePeaceCommand();
        CuiCombatManager::enqueueDuelCommand(NetworkId(42));
        CuiCombatManager::enqueuePeaceCommand(NetworkId(43));
        CHECK(w.commands.size() == 3);
        CHECK(w.commands[0].first == Crc::normalizeAndCalculate("peace") && w.commands[0].second == 0);
        CHECK(w.commands[1].first == Crc::normalizeAndCalculate("duel") && w.commands[1].second == 42);
        CHECK(w.commands[2].first == Crc::normalizeAndCalculate("peace") && w.commands[2].second == 43);
        CHECK(Crc::normalizeAndCalculate("peace") != Crc::normalizeAndCalculate("duel"));
    }

    void testIsCombatCommand()
    {
        std::printf("-- isCombatCommand\n");
        World w;
        installManagerServices(w);
        Command cmd;
        CHECK(cmd.isNull());
        cmd.m_commandGroup = Crc::normalizeAndCalculate("combat_melee");
        CHECK(!CuiCombatManager::isCombatCommand(cmd));          // a null command (hash 0) is never a combat command
        cmd.m_commandHash = 5;
        const char *const groups[] = { "combat_ranged", "combat_melee", "combat_general", "combat_non_loop" };
        for (size_t i = 0; i < 4; ++i)
        {
            cmd.m_commandGroup = Crc::normalizeAndCalculate(groups[i]);
            CHECK(CuiCombatManager::isCombatCommand(cmd));
        }
        cmd.m_commandGroup = Crc::normalizeAndCalculate("combat_special");
        CHECK(!CuiCombatManager::isCombatCommand(cmd));
        cmd.m_commandGroup = 0;
        CHECK(!CuiCombatManager::isCombatCommand(cmd));
        CHECK(!cmd.m_addToCombatQueue && !CuiCombatManager::addToCombatQueue(cmd));
        cmd.m_addToCombatQueue = true;
        CHECK(CuiCombatManager::addToCombatQueue(cmd));

        static Command lookup;
        lookup.m_commandHash = Crc::normalizeAndCalculate("meleeHit");
        lookup.m_commandGroup = Crc::normalizeAndCalculate("combat_melee");
        CuiCombatManager::services().getCommand = [](uint32_t hash) -> const Command * { return hash == lookup.m_commandHash ? &lookup : nullptr; };
        CHECK(CuiCombatManager::isCombatCommand(std::string("meleeHit")));
        CHECK(CuiCombatManager::isCombatCommand(std::string("MELEEHIT")));        // the crc normalises the case
        CHECK(CuiCombatManager::isCombatCommand(std::string("\\meleeHit")));      // CrcString::normalize: a leading separator is dropped
        CHECK(CuiCombatManager::isCombatCommand(std::string(".meleeHit")));       // ... and so is a leading '.'
        CHECK(!CuiCombatManager::isCombatCommand(std::string("unknown")));
    }

    // ------------------------------------------------------------------------------------------------------------------------ consider colour
    void testConColor()
    {
        std::printf("-- consider colour\n");
        std::map<std::string, std::map<std::string, std::string> > tables;
        std::map<std::string, std::string> client;
        client["con_1"] = "%TT is trivial";
        client["con_2"] = "%TT is easy";
        client["con_3"] = "%TT is fair";
        client["con_4"] = "%TT is even";
        client["con_5"] = "%TT is hard";
        client["con_6"] = "%TT is deadly";
        client["con_self"] = "%TT is you";
        tables["client"] = client;
        installLocalization(tables);
        TextHost textHost;
        CuiStringVariablesManager::setHost(&textHost);

        World w;
        FakeObject self = { "Me", 10, 1 };
        w.player = &self;
        w.playerCreature = &self;
        installManagerServices(w);

        // the table
        const std::vector<CuiCombatManager::ConEntry> &table = CuiCombatManager::getConTable();
        CHECK(table.size() == 6);
        const float thresholds[6] = { 0.0f, 0.2f, 0.5f, 0.8f, 1.2f, 1.5f };
        const uint8_t colors[6][3] = { { 0, 255, 0 }, { 0, 136, 255 }, { 0, 0, 255 }, { 255, 255, 255 }, { 255, 255, 0 }, { 255, 0, 0 } };
        for (size_t i = 0; i < table.size(); ++i)
        {
            CHECK(table[i].threshold == thresholds[i]);
            CHECK(table[i].r == colors[i][0] && table[i].g == colors[i][1] && table[i].b == colors[i][2] && table[i].a == 255);
            CHECK(table[i].stringId == StringId("client", std::string("con_") + char('1' + i)));
        }
        CHECK(CuiCombatManager::getConSelfStringId() == StringId("client", "con_self"));

        // (target level, expected row): ratio = level / 10, the first row from the top whose threshold lies strictly below, row 0 otherwise
        const int cases[][2] = { { 1, 0 }, { 2, 0 }, { 3, 1 }, { 5, 1 }, { 6, 2 }, { 8, 2 }, { 9, 3 }, { 12, 3 }, { 13, 4 }, { 15, 4 }, { 16, 5 }, { 40, 5 }, { 0, 0 }, { -3, 0 } };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            FakeObject target = { "Rat", cases[i][0], 2 };
            UIColor color(1, 2, 3, 4);
            UStr text;
            CHECK(CuiCombatManager::getConColor(&target, &color, &text));
            const size_t row = static_cast<size_t>(cases[i][1]);
            CHECK(color.r == colors[row][0] && color.g == colors[row][1] && color.b == colors[row][2] && color.a == 255);
            char expected[16];
            std::snprintf(expected, sizeof(expected), "\\#%02X%02X%02X", colors[row][0], colors[row][1], colors[row][2]);
            const char *const words[6] = { "trivial", "easy", "fair", "even", "hard", "deadly" };
            const std::string want = std::string(expected) + "Rat is " + words[row] + "\\#.";
            CHECK_EQ(N(text), want);
            if (N(text) != want)
                std::printf("   level %d: got '%s'\n", cases[i][0], N(text).c_str());
        }

        // the text is capitalised before the colour code goes around it
        FakeObject lower = { "krayt dragon", 10, 3 };
        UStr text;
        CuiCombatManager::getConText(&lower, text);
        CHECK_EQ(N(text), std::string("\\#FFFFFFKrayt dragon is even\\#."));       // ratio 1.0: row 3 (white)

        // the player's own creature: white and the con_self string
        UIColor color;
        CHECK(CuiCombatManager::getConColor(&self, &color, &text));
        CHECK(color.r == 255 && color.g == 255 && color.b == 255 && color.a == 255);
        CHECK_EQ(N(text), std::string("\\#FFFFFFMe is you\\#."));

        // the colour alone does not need a text
        FakeObject big = { "Big", 30, 4 };
        CHECK(CuiCombatManager::getConColor(&big, &color, nullptr));
        CHECK(color.r == 255 && color.g == 0 && color.b == 0);

        // a player of level 0 (or less): the ratio is 0
        self.level = 0;
        CHECK(CuiCombatManager::getConColor(&big, &color, nullptr));
        CHECK(color.r == 0 && color.g == 255 && color.b == 0);
        self.level = 10;

        // the difficulty debug text: " (%.1f) %d/%d" = ratio, player level, target level
        CuiCombatManager::setDifficultyDebug(true);
        FakeObject mid = { "Mid", 13, 5 };
        CuiCombatManager::getConText(&mid, text);
        CHECK_EQ(N(text), std::string("\\#FFFF00Mid is hard\\#. (1.3) 10/13"));
        CuiCombatManager::setDifficultyDebug(false);

        // no player creature: nothing
        w.playerCreature = nullptr;
        CHECK(!CuiCombatManager::getConColor(&big, &color, &text));
        CuiStringVariablesManager::setHost(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------ combat spam
    class SpamListener : public MessageDispatch::Transceiver<const CuiCombatManager::Messages::CombatSpam::Payload &, CuiCombatManager::Messages::CombatSpam>
    {
    public:
        SpamListener() { listenForAny(); }
        std::vector<std::pair<std::string, int> > lines;

    protected:
        virtual void receiveMessage(const CuiCombatManager::Messages::CombatSpam::Payload &payload) { lines.push_back(std::make_pair(N(payload.first), payload.second)); }
    };

    void testCombatSpam()
    {
        std::printf("-- combat spam\n");
        std::map<std::string, std::map<std::string, std::string> > tables;
        installLocalization(tables);
        TextHost textHost;
        CuiStringVariablesManager::setHost(&textHost);
        CuiStringGrammarManager::setHost(&textHost);

        World w;
        FakeObject me = { "Ann", 10, 1 };
        FakeObject foe = { "Bob", 10, 2 };
        FakeObject ally = { "Cyd", 10, 3 };
        FakeObject sword = { "Sword", 1, 4 };
        w.player = &me;
        w.playerCreature = &me;
        w.objects[1] = &me;
        w.objects[2] = &foe;
        w.objects[3] = &ally;
        w.objects[4] = &sword;
        installManagerServices(w);

        // the text types: flags 0 = miss 4 / 6 / 8, flags 1 = hit 3 / 5 / 7, 10 -> 1, 11 -> 2, anything else 0
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(1, true, false), 3);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(1, true, true), 3);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(1, false, true), 5);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(1, false, false), 7);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(0, true, false), 4);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(0, false, true), 6);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(0, false, false), 8);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(10, true, true), 1);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(11, false, false), 2);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(2, true, true), 0);
        CHECK_EQ(CuiCombatManager::getCombatSpamTextType(255, true, true), 0);

        SpamListener listener;
        const UStr text = W("%TU hits %TT with %TO for %DI");
        // you hit another
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(1), NetworkId(2), NetworkId(4), 25, StringId(), text, 1));
        // another hits you
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(2), NetworkId(1), NetworkId(4), 7, StringId(), text, 1));
        // another hits another
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(2), NetworkId(3), NetworkId(4), 8, StringId(), text, 1));
        // misses
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(1), NetworkId(2), NetworkId(4), 0, StringId(), W("%TU misses %TT"), 0));
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(2), NetworkId(1), NetworkId(4), 0, StringId(), W("%TU misses %TT"), 0));
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(2), NetworkId(3), NetworkId(4), 0, StringId(), W("%TU misses %TT"), 0));
        // out of range / posture change / an unknown kind
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(1), NetworkId(2), NetworkId(0), 0, StringId(), W("Too far"), 10));
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(1), NetworkId(0), NetworkId(0), 0, StringId(), W("You stand up"), 11));
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(1), NetworkId(0), NetworkId(0), 0, StringId(), W("whatever"), 5));
        CHECK(listener.lines.size() == 9);
        if (listener.lines.size() == 9)
        {
            const char *const expectedText[9] = { "Ann hits Bob with Sword for 25", "Bob hits Ann with Sword for 7", "Bob hits Cyd with Sword for 8", "Ann misses Bob", "Bob misses Ann",
                                                  "Bob misses Cyd", "Too far", "You stand up", "whatever" };
            const int expectedType[9] = { 3, 5, 7, 4, 6, 8, 1, 2, 0 };
            for (size_t i = 0; i < 9; ++i)
            {
                CHECK_EQ(listener.lines[i].first, std::string(expectedText[i]));
                CHECK_EQ(listener.lines[i].second, expectedType[i]);
            }
        }

        // a StringId without a string table: the warning line (type 0) comes first, then the (empty) line with the type of the kind
        listener.lines.clear();
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(1), NetworkId(2), NetworkId(4), 3, StringId("cbt_spam", "no_such_entry"), UStr(), 1));
        CHECK(listener.lines.size() == 2);
        if (listener.lines.size() == 2)
        {
            CHECK_EQ(listener.lines[0].first, std::string("NO GRAMMAR DATA FOR: [cbt_spam:no_such_entry] result [1]"));
            CHECK_EQ(listener.lines[0].second, 0);
            CHECK_EQ(listener.lines[1].first, std::string(""));
            CHECK_EQ(listener.lines[1].second, 3);
        }

        // the two original constructors: from a StringId (the text stays empty) and from a text (the StringId stays default)
        {
            const MessageQueueCombatSpam byId(NetworkId(1), NetworkId(2), NetworkId(4), 9, StringId("cbt_spam", "hit"), static_cast<uint8_t>(1));
            CHECK(byId.getStringId() == StringId("cbt_spam", "hit") && byId.getText().empty() && byId.getDamage() == 9 && byId.getFlags() == 1 && byId.getExtra() == 0);
            const MessageQueueCombatSpam byText(NetworkId(1), NetworkId(2), NetworkId(4), 9, W("Too far"), static_cast<uint8_t>(10));
            CHECK(byText.getStringId().isInvalid() && N(byText.getText()) == "Too far" && byText.getFlags() == 10);
        }

        // unknown objects: the variables stay empty and nobody is the player (null == null of the client player is not true here: the player exists)
        listener.lines.clear();
        CuiCombatManager::receiveCombatSpam(MessageQueueCombatSpam(NetworkId(90), NetworkId(91), NetworkId(0), 1, StringId(), W("[%TU][%TT]"), 1));
        CHECK(listener.lines.size() == 1);
        if (listener.lines.size() == 1)
            CHECK_EQ(listener.lines[0].second, 7);

        CuiStringVariablesManager::setHost(nullptr);
        CuiStringGrammarManager::setHost(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------ fly text
    struct FlyHost : CuiOverlay::TestHostBase
    {
        FlyHost() : marker(0), ownerVisible(true), headVisible(true), ownerX(300.4f), ownerY(200.6f), ownerZ(12.5f), headY(150.9f), projectCalls(0) {}
        int marker;
        bool ownerVisible, headVisible;
        float ownerX, ownerY, ownerZ, headY;
        int projectCalls;
        Vector lastInCamera;
        std::vector<std::pair<UStr, CuiOverlay::TextEnqueueInfo> > texts;

        CuiOverlay::ObjectHandle getCamera() override { return &marker; }
        bool describe(CuiOverlay::ObjectHandle object, CuiOverlay::ObjectInfo &info) override
        {
            info = CuiOverlay::ObjectInfo();
            if (object == &marker)
                info.o2w.setPosition_p(Vector(0.0f, 0.0f, 0.0f));
            else if (object)
            {
                const Object *const o = static_cast<const Object *>(object);
                info.o2w = o->getTransform_o2w();
                info.id = o->getNetworkId().getValue();
            }
            return true;
        }
        bool projectInCameraSpace(CuiOverlay::ObjectHandle, const Vector &point, float *x, float *y, float *z, bool clip) override
        {
            ++projectCalls;
            if (z)
            {
                lastInCamera = point;
                CHECK(!clip);
                *x = ownerX;
                *y = ownerY;
                *z = ownerZ;
                return ownerVisible;
            }
            *x = 100.0f;
            *y = headY;
            return headVisible;
        }
        void enqueueText(const UStr &text, const CuiOverlay::TextEnqueueInfo &info) override { texts.push_back(std::make_pair(text, info)); }
    };

    void testFlyText()
    {
        std::printf("-- fly text (FadingTextAppearance::render)\n");
        // the objects: the process level singletons, and the world side hooks of the object library neutral (nothing is scheduled, no cells)
        PerThreadData::install();
        PersistentCrcString::install();
        CrcLowerString::install();
        Transform::install();
        ObjectExternals::resetHooks();
        ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
        Object::install(false);
        FlyHost host;
        CuiOverlay::CuiOverlayHost::set(&host);
        FlyTextRenderer::reset();
        FlyTextRenderer::install();
        FadingTextAppearance::setEnabled(true);

        Object creature;
        creature.setTransform_o2p(Transform());
        Object *const child = new Object;
        FadingTextAppearance *const appearance = new FadingTextAppearance(W("42"), VectorArgb(1.0f, 1.0f, 0.5f, 0.0f), 0.75f, 2.0f, 0x3f800000u, true);
        child->setAppearance(appearance);

        // a text appearance of an object that is not a child object draws nothing
        appearance->render();
        CHECK(host.texts.empty());
        CHECK(FlyTextRenderer::getSkippedCount() == 1);

        creature.addChildObject_o(child);
        CHECK(child->isChildObject());
        Transform childTransform;
        childTransform.setPosition_p(Vector(0.0f, 10.0f, 20.0f));
        child->setTransform_o2p(childTransform);

        // not enabled: nothing
        FadingTextAppearance::setEnabled(false);
        appearance->render();
        CHECK(host.texts.empty());
        FadingTextAppearance::setEnabled(true);

        appearance->render();
        CHECK(host.texts.size() == 1);
        if (!host.texts.empty())
        {
            const CuiOverlay::TextEnqueueInfo &info = host.texts[0].second;
            CHECK_EQ(N(host.texts[0].first), std::string("42"));
            CHECK(host.lastInCamera.x == 0.0f && host.lastInCamera.y == 10.0f && host.lastInCamera.z == 20.0f);   // the owner's world position through the camera (identity)
            CHECK(info.screenVect.x == 300.4f);
            CHECK(info.screenVect.y == 150.0f);        // min(owner y 200.6, the head point 150.9 truncated to the integer 150 by __ftol, plus the offset 0)
            CHECK(info.screenVect.z == 12.5f);
            CHECK(info.worldDistance == std::sqrt(500.0f));      // the text fades: sqrt((dz*dz + dy*dy) + dx*dx)
            CHECK(info.opacity == 0.75f);
            CHECK(info.backgroundOpacity == 0.0f);
            CHECK(info.textColor.r == 255 && info.textColor.g == 127 && info.textColor.b == 0 && info.textColor.a == 255);
            CHECK(info.textWeight == CuiOverlay::TextEnqueueInfo::TW_heavy);      // the flag byte +0x85
            CHECK(info.textSize == 1.0f);
            CHECK(!info.updateOffset);
            CHECK(info.imageStyle == nullptr && info.imageStyle2 == nullptr);
            CHECK(info.id == creature.getNetworkId().getValue());
        }

        // not fading: the world distance is 1; the head below the text keeps the text where it is
        appearance->setFading(false);
        host.headY = 400.0f;
        host.texts.clear();
        appearance->render();
        CHECK(host.texts.size() == 1);
        if (!host.texts.empty())
        {
            CHECK(host.texts[0].second.worldDistance == 1.0f);
            CHECK(host.texts[0].second.screenVect.y == 200.6f);
        }

        // the head point off screen: the text y is not touched
        host.headVisible = false;
        host.headY = 10.0f;
        host.texts.clear();
        appearance->render();
        CHECK(host.texts.size() == 1 && host.texts[0].second.screenVect.y == 200.6f);
        host.headVisible = true;

        // off screen: nothing
        host.ownerVisible = false;
        host.texts.clear();
        appearance->render();
        CHECK(host.texts.empty());
        host.ownerVisible = true;

        // the hide list only matters while the text is not distance scaled
        appearance->setDistanceScaled(false);
        FlyTextRenderer::services().isHidden = [&creature](const NetworkId &id) -> bool { return id == creature.getNetworkId(); };
        appearance->render();
        CHECK(host.texts.empty());
        appearance->setDistanceScaled(true);
        appearance->render();
        CHECK(host.texts.size() == 1);
        FlyTextRenderer::services().isHidden = [](const NetworkId &) -> bool { return false; };
        appearance->setDistanceScaled(false);
        appearance->render();
        CHECK(host.texts.size() == 2);

        // a text without a camera
        FadingTextAppearance::setEnabled(false);
        CuiOverlay::CuiOverlayHost::set(nullptr);
        FlyTextRenderer::reset();
        FadingTextAppearance::setRenderHook(nullptr);
        // the object owns the appearance
        delete child;
    }

    // ------------------------------------------------------------------------------------------------------------------------ SwgCuiReticle
    const char *const kReticleDoc =
        "<Page Name='top' Size='800,600'><Page Name='reticle' Size='60,40'>"
        "<Data Name='CodeData' out='out' in='in' text='text'/><Page Name='out' Size='60,40'/><Page Name='in' Size='30,20'/><Text Name='text'/></Page></Page>";

    struct ReticleWorld
    {
        ReticleWorld() : contained(false), onScreen(true), x(300.7f), y(200.2f), z(5.5f), projected(0) {}
        bool contained, onScreen;
        float x, y, z;
        int projected;
        float lastWorld[3];
    };

    void testReticle()
    {
        std::printf("-- SwgCuiReticle\n");
        UIPage *page = loadPage(kReticleDoc, "reticle");
        CHECK(page != nullptr);
        if (!page)
            return;
        page->SetMinimumSize(UISize(10, 10));
        page->SetMaximumSize(UISize(64, 48));
        UIPage *in = dynamic_cast<UIPage *>(page->GetChild("in"));
        UIPage *out = dynamic_cast<UIPage *>(page->GetChild("out"));
        CHECK(in && out);
        in->SetMinimumSize(UISize(4, 6));
        in->SetMaximumSize(UISize(34, 26));

        SwgCuiReticle *reticle = new SwgCuiReticle(*page);
        reticle->fetch();
        CHECK(reticle->getOutPage() == out && reticle->getInPage() == in && reticle->getText() != nullptr);
        CHECK_EQ(reticle->getInSpanWidth(), 30);
        CHECK_EQ(reticle->getInSpanHeight(), 20);
        CHECK_EQ(reticle->getPageSpanWidth(), 54);
        CHECK_EQ(reticle->getPageSpanHeight(), 38);
        CHECK(!reticle->isActive());

        // no services: the reticle stays hidden
        SwgCuiReticle::resetServices();
        int camera = 0, target = 0, player = 0;
        CHECK_EQ(reticle->updateReticle(&player, &camera, &target), 0.0f);
        CHECK(!reticle->isActive());

        ReticleWorld rw;
        static ReticleWorld *s_rw;
        s_rw = &rw;
        SwgCuiReticle::Services &s = SwgCuiReticle::services();
        s.isTargetContained = [](SwgCuiReticle::ObjectHandle) -> bool { return s_rw->contained; };
        s.getAimPoint = [](SwgCuiReticle::ObjectHandle, float out[3]) { out[0] = 1.0f; out[1] = 2.0f; out[2] = 3.0f; };
        s.project = [](SwgCuiReticle::ObjectHandle, const float world[3], float &x, float &y, float &z) -> bool
        {
            ++s_rw->projected;
            std::memcpy(s_rw->lastWorld, world, sizeof(s_rw->lastWorld));
            x = s_rw->x;
            y = s_rw->y;
            z = s_rw->z;
            return s_rw->onScreen;
        };

        // on screen: activated, sized to the maximum, "0%", centred on the truncated point
        const float depth = reticle->updateReticle(&player, &camera, &target);
        CHECK_EQ(depth, 5.5f);
        CHECK(reticle->isActive());
        CHECK_EQ(N(reticle->getText()->GetLocalText()), std::string("0%"));
        CHECK_EQ(page->GetSize().x, 64);
        CHECK_EQ(page->GetSize().y, 48);
        CHECK_EQ(page->GetLocation().x, 300 - 32);
        CHECK_EQ(page->GetLocation().y, 200 - 24);
        CHECK(rw.lastWorld[0] == 1.0f && rw.lastWorld[1] == 2.0f && rw.lastWorld[2] == 3.0f);

        // negative coordinates truncate toward zero
        rw.x = -10.9f;
        rw.y = 5.9f;
        reticle->updateReticle(&player, &camera, &target);
        CHECK_EQ(page->GetLocation().x, -10 - 32);
        CHECK_EQ(page->GetLocation().y, 5 - 24);

        // no target: hidden and deactivated
        CHECK_EQ(reticle->updateReticle(&player, &camera, nullptr), 0.0f);
        CHECK(!reticle->isActive());
        // a contained target
        rw.contained = true;
        const int projectedBefore = rw.projected;
        CHECK_EQ(reticle->updateReticle(&player, &camera, &target), 0.0f);
        CHECK(!reticle->isActive() && rw.projected == projectedBefore);
        rw.contained = false;
        reticle->updateReticle(&player, &camera, &target);
        CHECK(reticle->isActive());
        // off screen
        rw.onScreen = false;
        CHECK_EQ(reticle->updateReticle(&player, &camera, &target), 0.0f);
        CHECK(!reticle->isActive());
        rw.onScreen = true;

        // deactivate disables both pages
        reticle->updateReticle(&player, &camera, &target);
        out->SetEnabled(true);
        in->SetEnabled(true);
        reticle->deactivate();
        CHECK(!out->IsEnabled() && !in->IsEnabled());

        // setRotation: the out page while it is visible, else the in page
        out->SetVisible(true);
        reticle->setRotation(1.25f);
        CHECK(out->GetRotation() == 1.25f && in->GetRotation() == 0.0f);
        out->SetVisible(false);
        reticle->setRotation(2.5f);
        CHECK(out->GetRotation() == 1.25f && in->GetRotation() == 2.5f);

        SwgCuiReticle::resetServices();
        reticle->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *text) { std::printf("[report] %s", text); });
    try
    {
        testTargetFinder();
        testIntendedTargetAndCommands();
        testIsCombatCommand();
        testConColor();
        testCombatSpam();
        testFlyText();
        testReticle();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
    std::printf("cuicombat_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
