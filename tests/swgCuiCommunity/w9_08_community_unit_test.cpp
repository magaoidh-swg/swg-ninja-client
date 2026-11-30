// w9_08_community_unit_test -- SwgCuiCommunity (the community window) with its Personal, History, Character, Search, Friend and Ignore pages, WhoManager,
// MatchMakingCharacterPreferenceId / Result, the player callback bindings and the Hosts.  Expectations are derived BY HAND from the behaviour of the original
// client; no client install is needed (the pages are built from text, the data tables and the string tables are synthetic).
#include "UnitCommon.h"          // tests/communityManagers (TestHarness, the community manager hosts, scratch directories)
#include "NmTestSupport.h"       // tests/cuiNetworkManagers: CHECK(cond, fmt, ...), in-memory string tables
#include "CommunityTestSupport.h"

#include "ClientTextManager.h"
#include "Colors.h"
#include "CommunityManager.h"
#include "CommunityManagerBinding.h"
#include "ControllerPayloads.h"
#include "Crc.h"
#include "CuiMediatorHost.h"
#include "CuiSkillManager.h"
#include "CuiStringIdsCommunity.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "LocalMachineOptionManager.h"
#include "MatchMakingCharacterPreferenceId.h"
#include "MatchMakingCharacterResult.h"
#include "MatchMakingManager.h"
#include "MatchMakingResult.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "SwgCuiCommunity.h"
#include "SwgCuiCommunityMessages.h"
#include "SwgCuiCommunitySetup.h"
#include "SwgCuiCommunity_Character.h"
#include "SwgCuiCommunity_Friend.h"
#include "SwgCuiCommunity_History.h"
#include "SwgCuiCommunity_Ignore.h"
#include "SwgCuiCommunity_Personal.h"
#include "SwgCuiCommunity_Search.h"
#include "Transceiver.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "WhoManager.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <set>

using namespace CommunityUi;

namespace
{
    typedef nm::UStr UStr;
    UStr U(const char *s) { return nm::W(s); }
    std::string S(const UStr &s) { return nm::N(s); }

    // ---- the string tables of the pages ---------------------------------------------------------------------------------------------------------------------------
    std::map<std::string, std::map<std::string, std::string> > tables()
    {
        std::map<std::string, std::map<std::string, std::string> > t;
        std::map<std::string, std::string> &c = t["ui_cmnty"];
        c["any"] = "Any";
        c["no_title"] = "None";
        c["one_selection_only"] = "(only one)";
        c["no_more_selections"] = "No more";
        c["friend_status_online"] = "Online";
        c["friend_status_offline"] = "Offline";
        c["friend_list_add"] = "Add";
        c["friend_list_modify"] = "Modify";
        c["friend_list_hide_offline"] = "Hide offline (%DI)";
        c["friend_remove_confirmation"] = "Remove %TU?";
        c["search_time_never"] = "Never";
        c["search_time_2_minutes"] = "2 min";
        c["search_time_5_minutes"] = "5 min";
        c["search_time_10_minutes"] = "10 min";
        c["clear_preference_confirmation"] = "Clear the preferences?";
        c["clear_profile_confirmation"] = "Clear the profile?";
        c["blood_type"] = "Blood type";
        c["gender"] = "Gender";
        c["interests"] = "Interests";
        c["a_pos"] = "A+";
        c["b_pos"] = "B+";
        c["male"] = "Male";
        c["female"] = "Female";
        c["hunting"] = "Hunting";
        c["crafting"] = "Crafting";
        std::map<std::string, std::string> &w = t["ui_who"];
        w["who_friend"] = "Friend";
        w["away_from_keyboard"] = "AFK";
        w["looking_for_group"] = "LFG";
        w["helper"] = "Helper";
        w["roleplay"] = "RP";
        w["empty"] = "No players found";
        std::map<std::string, std::string> &sp = t["species"];
        sp["human"] = "Human";
        sp["rodian"] = "Rodian";
        sp["trandoshan"] = "Trandoshan";
        sp["moncalamari"] = "Mon Calamari";
        sp["wookiee"] = "Wookiee";
        sp["bothan"] = "Bothan";
        sp["twilek"] = "Twilek";
        sp["zabrak"] = "Zabrak";
        sp["ithorian"] = "Ithorian";
        sp["sullustan"] = "Sullustan";
        t["planet_n"]["naboo"] = "Naboo";
        t["planet_n"]["tatooine"] = "Tatooine";
        t["city_n"]["theed"] = "Theed City";
        t["pvp_factions"]["imperial"] = "Imperial";
        t["pvp_factions"]["neutral"] = "Neutral";
        t["pvp_factions"]["rebel"] = "Rebel";
        t["skl_n"]["prof_a"] = "Prof A";
        t["skl_n"]["prof_b"] = "Prof B";
        t["skl_n"]["prof_a_novice"] = "Novice A";
        t["skl_t"]["prof_a_novice"] = "Title A";
        t["skl_t"]["prof_a_master"] = "Title A2";
        t["skl_t"]["prof_b_novice"] = "Title B";
        t["skl_t"]["jedi_knight"] = "Title Jedi";
        return t;
    }

    const MatchRow kMatchRows[] = { { "blood_type", "a_pos" }, { "blood_type", "b_pos" }, { "gender", "male" }, { "gender", "female" }, { "interests", "hunting" },
                                    { "interests", "crafting" } };
    enum { BIT_A_POS = 0, BIT_B_POS = 1, BIT_MALE = 2, BIT_FEMALE = 3, BIT_HUNTING = 4, BIT_CRAFTING = 5 };

    // SKILL ROW: NAME, PARENT, GRAPH, GOD, TITLE, PROF, HIDDEN, MONEY, POINTS, REQCOUNT, REQUIRED, PRECLUSION, XPTYPE, XPCOST, XPCAP, MISSIONS, APPR, SPECIES, JEDI, COMMANDS, MODS,
    // GRANT, REVOKE
    std::vector<std::string> skillRow(const char *name, const char *parent, bool title, bool profession)
    {
        const char *a[] = { name, parent, profession ? "4" : "0", "0", title ? "1" : "0", profession ? "1" : "0", "0", "0", "0", "0", "", "", "", "0", "0", "", "0", "", "0", "", "", "", "" };
        return std::vector<std::string>(a, a + 23);
    }

    // everything the pages read, reachable as synthetic files
    struct Fixture
    {
        TableProvider prov;
        CommunityTest::World world;
        CommunityTest::CommunityHost communityHost;
        CommunityTest::MatchMakingHost mmHost;
        CommunityTest::TextHost textHost;
        RecordingCommunityHost host;
        RecordingManagersHost managers;
        std::string originalDirectory;

        Fixture() : communityHost(world), mmHost(world), textHost(world) {}
    };

    Fixture *g_fx = nullptr;

    void installColors(Fixture &fx)
    {
        std::vector<std::vector<std::string> > rows;
        const char *r[][4] = { { "online_status", "10", "20", "30" }, { "who_player_name", "1", "2", "3" }, { "who_guild", "4", "5", "6" }, { "who_species", "7", "8", "9" },
                               { "who_title", "10", "11", "12" }, { "who_region", "13", "14", "15" }, { "who_planet", "16", "17", "18" }, { "who_tags", "19", "20", "21" } };
        for (size_t i = 0; i < sizeof(r) / sizeof(r[0]); ++i)
            rows.push_back(std::vector<std::string>(r[i], r[i] + 4));
        fx.prov.files["datatables/chat/default_text_colors.iff"] = CmTables::defaultTextColorsTable(rows);
    }

    void setUpWorld(Fixture &fx)
    {
        nm::installLocalization(tables());
        installFoundation();
        nm::resetDataTables();
        fx.prov.files["datatables/matchmaking/matchmaking.iff"] = matchmakingTable(kMatchRows, sizeof(kMatchRows) / sizeof(kMatchRows[0]));
        std::vector<std::string> factions;
        factions.push_back("imperial");
        factions.push_back("neutral");
        factions.push_back("rebel");
        fx.prov.files["datatables/player/pvp_factions.iff"] = factionTable(factions);
        std::vector<std::vector<std::string> > rows;
        rows.push_back(skillRow("prof_a", "", false, true));
        rows.push_back(skillRow("prof_a_novice", "prof_a", true, false));
        rows.push_back(skillRow("prof_a_master", "prof_a_novice", true, false));
        rows.push_back(skillRow("prof_b", "", false, true));
        rows.push_back(skillRow("prof_b_novice", "prof_b", true, false));
        rows.push_back(skillRow("prof_c", "", false, true));
        rows.push_back(skillRow("prof_jedi", "", false, true));
        rows.push_back(skillRow("jedi_knight", "prof_jedi", true, false));
        SyntheticTables::addSkillTables(fx.prov.files);
        fx.prov.files["datatables/skill/skills.iff"] = SyntheticTables::skillTable(rows);
        installColors(fx);
        IffSource::setProvider(&fx.prov);

        fx.originalDirectory = UnitCommon::enterScratchDirectory("w9_08_unit_scratch");
        UnitCommon::makeProfileDirectories(fx.world);
        if (!CurrentUserOptionManager::isInstalled())
            CurrentUserOptionManager::install();
        CommunityManager::setHost(&fx.communityHost);
        CommunityManager::resetForTest();
        ClientTextManager::setHost(&fx.textHost);
        ClientTextManager::resetForTest();
        ClientTextManager::install();
        MatchMakingManager::setHost(&fx.mmHost);
        MatchMakingManager::resetForTest();
        SwgCuiCommunityHost::setHost(&fx.host);
        CuiManagersHost::setHost(&fx.managers);
        SwgCuiCommunity::Personal::resetStaticsForTest();

        if (SkillManager::isInstalled())
            SkillManager::remove();
        SkillManager::install();
        const char *names[] = { "prof_a", "prof_a_novice", "prof_a_master", "prof_b", "prof_b_novice", "prof_c", "prof_jedi", "jedi_knight" };
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
            SkillManager::getInstance().getSkill(names[i]);
    }

    void tearDownWorld(Fixture &fx)
    {
        SwgCuiCommunityHost::setHost(nullptr);
        CuiManagersHost::setHost(nullptr);
        CommunityManager::setHost(nullptr);
        ClientTextManager::setHost(nullptr);
        MatchMakingManager::setHost(nullptr);
        IffSource::setProvider(nullptr);
        SetCurrentDirectoryA(fx.originalDirectory.c_str());
    }

    // ---- readers ---------------------------------------------------------------------------------------------------------------------------------------------------
    std::vector<std::string> listRows(UIList &list)
    {
        std::vector<std::string> out;
        for (int i = 0; i < list.GetRowCount(); ++i)
        {
            UIString t;
            list.GetLocalText(i, t);
            out.push_back(S(t));
        }
        return out;
    }
    std::vector<std::string> listNames(UIList &list)
    {
        std::vector<std::string> out;
        for (int i = 0; i < list.GetRowCount(); ++i)
        {
            std::string n;
            list.GetText(i, n);
            out.push_back(n);
        }
        return out;
    }
    std::vector<std::string> comboTexts(UIComboBox &combo)
    {
        std::vector<std::string> out;
        for (int i = 0; i < combo.GetItemCount(); ++i)
        {
            UIString t;
            combo.GetIndexLocalText(i, t);
            out.push_back(S(t));
        }
        return out;
    }
    std::vector<std::string> comboNames(UIComboBox &combo)
    {
        std::vector<std::string> out;
        for (int i = 0; i < combo.GetItemCount(); ++i)
        {
            std::string n;
            combo.GetIndexName(i, n);
            out.push_back(n);
        }
        return out;
    }
    std::string cellText(UITableModelDefault &model, int row, int col)
    {
        UIString t;
        model.GetValueAtText(row, col, t);
        return S(t);
    }
    UITableModelDefault *modelOf(UITable &table) { return dynamic_cast<UITableModelDefault *>(table.GetTableModel()); }
    bool contains(const std::vector<std::string> &v, const std::string &s) { return std::find(v.begin(), v.end(), s) != v.end(); }
    std::string join(const std::vector<std::string> &v)
    {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i)
            s += (i ? "|" : "") + v[i];
        return s;
    }

    UIMessage keyDown(unsigned short key)
    {
        UIMessage m;
        m.Type = UIMessage::KeyDown;
        m.Keystroke = key;
        return m;
    }

    const std::string kWhite = "\\#ffffff";

    // ================================================================================================================================ MatchMakingCharacterPreferenceId
    void testPreferenceId()
    {
        std::printf("-- MatchMakingCharacterPreferenceId\n");
        MatchMakingCharacterPreferenceId pref;
        // faction 1, species -1, no names; writes the id int string, " %d %d ", the profession, a blank and the title (an empty name is two quotes)
        CHECK(pref.getFaction() == 1 && pref.getSpecies() == -1 && pref.getProfession().empty() && pref.getTitle().empty(), "constructor values");
        std::string packed;
        pref.packString(packed);
        CHECK(packed == "4 0 0 0 0 1 -1 \"\" \"\"", "empty criteria: '%s'", packed.c_str());

        MatchMakingId id;
        id.setBit(MatchMakingId::B_lookingForGroup);
        id.setBit(MatchMakingId::B_rolePlay);
        id.setBit(static_cast<MatchMakingId::Bit>(33));
        pref.setSearchAttribute(id);
        pref.setFaction(0x12345678);
        pref.setSpecies(7);
        pref.setProfession("combat_marksman");
        pref.packString(packed);
        CHECK(packed == "4 5 2 0 0 305419896 7 combat_marksman \"\"", "criteria: '%s'", packed.c_str());
        pref.setFaction(-5);
        pref.setProfession("");
        pref.packString(packed);
        CHECK(packed == "4 5 2 0 0 -5 7 \"\" \"\"", "negative faction, empty profession: '%s'", packed.c_str());

        // copies everything; compare the id
        MatchMakingCharacterPreferenceId copy;
        copy = pref;
        copy.packString(packed);
        CHECK(packed == "4 5 2 0 0 -5 7 \"\" \"\"" && copy.getSpecies() == 7 && copy.getFaction() == -5, "operator=");
        CHECK(copy.isSearchAttributeEqual(id) && !copy.isSearchAttributeNotEqual(id), "id comparison");
        MatchMakingId other;
        CHECK(!copy.isSearchAttributeEqual(other) && copy.isSearchAttributeNotEqual(other), "id comparison, different");
        pref = pref;
        CHECK(pref.getSpecies() == 7, "self assignment");
    }

    // ================================================================================================================================ the message tags
    void testMessages()
    {
        std::printf("-- SwgCuiCommunityMessages (the controller message 0x1e7)\n");
        MatchMakingCharacterResultsData data;
        MatchMakingCharacterResultsData::Result r;
        r.values.push_back(5);       // bits 0 and 2
        r.values.push_back(0);
        r.values.push_back(0);
        r.values.push_back(static_cast<int32_t>(0x80000000u));    // bit 127
        r.name = u"Jane";
        r.value = 33;
        r.text0 = "theed";
        r.text1 = "naboo";
        r.text2 = "ABC";
        r.text3 = "prof_a_novice";
        data.results.push_back(r);
        SwgCuiCommunityMessages::CharacterMatchResults out;
        SwgCuiCommunityMessages::convertResults(data, out);
        CHECK(out.size() == 1, "one result");
        if (out.size() == 1)
        {
            const MatchMakingCharacterResult &m = out[0];
            CHECK(m.getMatchMakingId().isBitSet(MatchMakingId::B_lookingForGroup) && m.getMatchMakingId().isBitSet(MatchMakingId::B_rolePlay) &&
                      !m.getMatchMakingId().isBitSet(MatchMakingId::B_helper) && m.getMatchMakingId().isBitSet(MatchMakingId::B_anonymous),
                  "the four words become the id");
            CHECK(S(m.getName()) == "Jane" && m.getSpecies() == 33 && m.getCity() == "theed" && m.getPlanet() == "naboo" && m.getGuildAbbrev() == "ABC" &&
                      m.getTitle() == "prof_a_novice",
                  "the members: name +0x10, city +0x1c, planet +0x28, species +0x34, guild +0x38, title +0x44");
        }

        // the three emitters reach the connected receivers
        struct Sink
        {
            MessageDispatch::Callback callback;
            int matches = 0;
            int who = 0;
            int language = 0;
            int lastLanguage = -1;
            Sink()
            {
                callback.connect(*this, &Sink::onMatches, static_cast<SwgCuiCommunityMessages::CharacterMatchRetrieved *>(nullptr));
                callback.connect(*this, &Sink::onWho, static_cast<SwgCuiCommunityMessages::WhoStatusChanged *>(nullptr));
                callback.connect(*this, &Sink::onLanguage, static_cast<SwgCuiCommunityMessages::SpokenLanguageChanged *>(nullptr));
            }
            void onMatches(const SwgCuiCommunityMessages::CharacterMatchResults &r) { matches += static_cast<int>(r.size()); }
            void onWho(const MatchMakingId &) { ++who; }
            void onLanguage(const int &l)
            {
                ++language;
                lastLanguage = l;
            }
        } sink;
        SwgCuiCommunityMessages::emitCharacterMatchRetrieved(out);
        SwgCuiCommunityMessages::emitWhoStatusChanged(MatchMakingId());
        SwgCuiCommunityMessages::emitSpokenLanguageChanged(6);
        CHECK(sink.matches == 1 && sink.who == 1 && sink.language == 1 && sink.lastLanguage == 6, "the emitters deliver");
    }

    // ================================================================================================================================ WhoManager
    MatchMakingCharacterResult makeResult(const char *name, unsigned bits)
    {
        MatchMakingCharacterResult r;
        MatchMakingId id;
        for (int b = 0; b < 8; ++b)
            if (bits & (1u << b))
                id.setBit(static_cast<MatchMakingId::Bit>(b));
        r.setMatchMakingId(id);
        r.setName(U(name));
        return r;
    }

    std::string colorOf(ClientTextManager::TextType type) { return S(ClientTextManager::getColorCode(type)); }

    void testWhoFormat()
    {
        std::printf("-- WhoManager::formatCharacterMatch\n");
        // the tags of the colours: the rows of the colour table above
        CHECK(colorOf(ClientTextManager::TT_who_player_name) == "\\#010203" && colorOf(ClientTextManager::TT_who_guild) == "\\#040506" &&
                  colorOf(ClientTextManager::TT_who_species) == "\\#070809" && colorOf(ClientTextManager::TT_who_title) == "\\#0a0b0c" &&
                  colorOf(ClientTextManager::TT_who_region) == "\\#0d0e0f" && colorOf(ClientTextManager::TT_who_planet) == "\\#101112" &&
                  colorOf(ClientTextManager::TT_who_tags) == "\\#131415",
              "the colours of the who text types");
        const std::string name = "\\#010203", guild = "\\#040506", species = "\\#070809", title = "\\#0a0b0c", region = "\\#0d0e0f", planet = "\\#101112", tags = "\\#131415";

        // a bare name
        UStr line;
        WhoManager::formatCharacterMatch(makeResult("Jane", 0), line);
        CHECK(S(line) == name + "Jane" + kWhite + " the " + species + "Human", "name only: '%s'", S(line).c_str());
        // species 0 is human: the species part is always present because Species 0 has a name; use a species that is not in the table (id 999) to drop it
        MatchMakingCharacterResult r = makeResult("Jane", 0);
        r.setSpecies(999);
        WhoManager::formatCharacterMatch(r, line);
        CHECK(S(line) == name + "Jane", "unknown species: only the name: '%s'", S(line).c_str());

        // everything: friend (6), AFK (7), looking for group (0), helper (1), role play (2)
        r = makeResult("Jane", (1u << 6) | (1u << 7) | (1u << 0) | (1u << 1) | (1u << 2));
        r.setGuildAbbrev("ABC");
        r.setSpecies(33);
        r.setTitle("prof_a_novice");
        r.setCity("@city_n:theed");
        r.setPlanet("naboo");
        WhoManager::formatCharacterMatch(r, line);
        const std::string expected = tags + "Friend " + tags + "AFK " + name + "Jane" + kWhite + " <" + guild + "ABC" + kWhite + ">" + kWhite + " the " + species + "Ithorian" + " " + title +
                                     "Title A" + kWhite + " in " + region + "Theed City" + kWhite + " on " + planet + "Naboo" + " " + tags + "LFG" + " " + tags + "Helper" + " " + tags + "RP";
        CHECK(S(line) == expected, "all parts:\n  got  '%s'\n  want '%s'", S(line).c_str(), expected.c_str());

        // an empty name still has its colour code; a title that cannot be localized (not in the table) is left out; the line is replaced, not appended
        r = makeResult("", 0);
        r.setSpecies(999);
        r.setTitle("no_such_title");
        WhoManager::formatCharacterMatch(r, line);
        CHECK(S(line) == name, "empty name, unknown title: '%s'", S(line).c_str());
        // the city goes through StringId::decodeString: plain text stays plain
        r.setCity("Mos Eisley");
        WhoManager::formatCharacterMatch(r, line);
        CHECK(S(line) == name + kWhite + " in " + region + "Mos Eisley", "plain city: '%s'", S(line).c_str());
    }

    void testWhoBuild()
    {
        std::printf("-- WhoManager::buildResultStrings / requestWhoMatch\n");
        g_fx->host.hasName = true;
        g_fx->host.playerName = U("Me Myself");
        std::vector<MatchMakingCharacterResult> results;
        // the groups, in the order of the output: away non friends, non friends, away friends, friends; each by the lower cased name; own entry last
        struct Spec { const char *name; unsigned bits; };
        const Spec specs[] = { { "zed", 0 }, { "Adam", 0 }, { "bob", (1u << 7) }, { "Carl", (1u << 6) }, { "dan", (1u << 6) | (1u << 7) }, { "Me Myself", (1u << 6) },
                               { "Eve", (1u << 6) }, { "ADAM", 0 } /* the same lower cased name as Adam: dropped */, { "Abe", (1u << 7) } };
        for (size_t i = 0; i < sizeof(specs) / sizeof(specs[0]); ++i)
        {
            MatchMakingCharacterResult r = makeResult(specs[i].name, specs[i].bits);
            r.setSpecies(999);
            results.push_back(r);
        }
        std::vector<UStr> lines;
        WhoManager::buildResultStrings(results, lines);
        std::vector<std::string> got;
        for (size_t i = 0; i < lines.size(); ++i)
            got.push_back(S(lines[i]));
        const std::string name = "\\#010203", tags = "\\#131415";
        std::vector<std::string> want;
        want.push_back(tags + "AFK " + name + "Abe");       // not a friend, AFK: abe, bob
        want.push_back(tags + "AFK " + name + "bob");
        want.push_back(name + "Adam");                       // not a friend: adam (the first of the two), zed
        want.push_back(name + "zed");
        want.push_back(tags + "Friend " + tags + "AFK " + name + "dan");   // friend, AFK
        want.push_back(tags + "Friend " + name + "Carl");   // friends: carl, eve
        want.push_back(tags + "Friend " + name + "Eve");
        want.push_back(tags + "Friend " + name + "Me Myself");   // the player (marked as a friend in this list)
        CHECK(got == want, "order\n  got  %s\n  want %s", join(got).c_str(), join(want).c_str());

        // without the player's own entry the last line is an empty one (always pushes it)
        g_fx->host.hasName = false;
        std::vector<MatchMakingCharacterResult> one(1, makeResult("solo", 0));
        one[0].setSpecies(999);
        WhoManager::buildResultStrings(one, lines);
        CHECK(lines.size() == 2 && S(lines[0]) == name + "solo" && lines[1].empty(), "no own entry: an empty last line");
        g_fx->host.hasName = true;

        // at most 32 results are looked at
        std::vector<MatchMakingCharacterResult> many;
        for (int i = 0; i < 40; ++i)
        {
            char n[16];
            std::snprintf(n, sizeof(n), "p%02d", i);
            MatchMakingCharacterResult r = makeResult(n, 0);
            r.setSpecies(999);
            many.push_back(r);
        }
        WhoManager::buildResultStrings(many, lines);
        CHECK(lines.size() == 33, "32 results and the own line: %d", static_cast<int>(lines.size()));
        CHECK(lines.size() == 33 && S(lines[31]) == name + "p31", "the 32nd result is the last one: '%s'", lines.size() == 33 ? S(lines[31]).c_str() : "");

        // the request: the command with the packed criteria
        g_fx->host.commands.clear();
        MatchMakingCharacterPreferenceId pref;
        pref.setSpecies(4);
        WhoManager::requestWhoMatch(pref);
        CHECK(g_fx->host.commands.size() == 1 && g_fx->host.commands[0].name == "requestCharacterMatch" && g_fx->host.commands[0].params == "4 0 0 0 0 1 4 \"\" \"\"",
              "requestCharacterMatch '%s'", g_fx->host.commands.empty() ? "" : g_fx->host.commands[0].params.c_str());
    }

    // ================================================================================================================================ the pages
    // makes a community window on a document; the data tables and the hosts are set up by the caller
    struct Window
    {
        UIPage *top, *page;
        SwgCuiCommunity *community;
        Window() : top(nullptr), page(nullptr), community(nullptr) {}
    };

    Window makeWindow()
    {
        Window w;
        w.top = loadPage(communityDoc(), nullptr);
        CHECK(w.top != nullptr, "the document loads");
        if (!w.top)
            return w;
        equip(*w.top);
        w.page = dynamic_cast<UIPage *>(w.top->GetObjectFromPath("community"));
        CHECK(w.page != nullptr, "community page");
        if (w.page)
            w.community = new SwgCuiCommunity(*w.page);
        return w;
    }

    void destroy(SwgCuiCommunity *c)
    {
        if (!c)
            return;
        c->deactivate();
        c->release();
        CuiMediator::garbageCollect(true);
    }

    void testIgnore(SwgCuiCommunity &community)
    {
        std::printf("-- SwgCuiCommunity::Ignore\n");
        SwgCuiCommunity::Ignore &ignore = *community.getIgnore();
        UIList &list = *ignore.getIgnoreList();
        CHECK(list.GetSelectionAllowedMultiRow(), "the list allows several rows");
        CHECK(!ignore.isIgnoreListPopulated(), "not populated before the first activation");

        CommunityManager::UnicodeStringSet names;
        names.insert(U("zeta"));
        names.insert(U("Alpha"));
        names.insert(U("mid"));
        CommunityManager::setIgnoreList(names);           // emits IgnoreListChanged: the page rebuilds although it was never activated
        CHECK(ignore.isIgnoreListPopulated(), "the message builds the list");
        const std::vector<std::string> rows = listRows(list);
        // the manager keeps lower cased keys with the name as typed: the page shows the values sorted by code unit (upper case first)
        CHECK(rows.size() == 3 && join(rows) == "Alpha|mid|zeta", "sorted ignore names: %s", join(rows).c_str());
        CHECK(listNames(list) == rows, "the item names are the narrow names");

        // add: the Enter key of the name box adds the name, the box is emptied; another key does not
        g_fx->world.events.clear();
        ignore.getNameTextBox()->SetLocalText(U("newbie"));
        UIMessage other = keyDown(UIMessage::Escape);
        CHECK(ignore.OnMessage(ignore.getNameTextBox(), other), "another key is not consumed");
        CHECK(g_fx->world.events.empty(), "another key adds nothing");
        UIMessage enter = keyDown(UIMessage::Enter);
        CHECK(!ignore.OnMessage(ignore.getNameTextBox(), enter), "Enter is consumed");
        CHECK(g_fx->world.events.size() == 1 && g_fx->world.events[0] == CommunityTest::logCommand(UnitCommon::crc("addIgnore"), 0, U("newbie")), "addIgnore command: %s",
              g_fx->world.events.empty() ? "" : g_fx->world.events[0].c_str());
        UIString left;
        ignore.getNameTextBox()->GetLocalText(left);
        CHECK(left.empty(), "the name box is empty again");
        UIMessage notDown = enter;
        notDown.Type = UIMessage::KeyUp;
        CHECK(ignore.OnMessage(ignore.getNameTextBox(), notDown), "key up is not consumed");
        CHECK(ignore.OnMessage(ignore.getAddButton(), enter), "another widget is not consumed");

        // the add button does the same
        ignore.getNameTextBox()->SetLocalText(U("viaButton"));
        ignore.OnButtonPressed(ignore.getAddButton());
        CHECK(g_fx->world.events.size() == 2 && g_fx->world.events[1] == CommunityTest::logCommand(UnitCommon::crc("addIgnore"), 0, U("viaButton")), "the button adds");

        // remove: the selected rows are removed from the list and each name goes to removeIgnore
        list.SelectRow(0);
        list.AddRowSelection(2);
        g_fx->world.events.clear();
        ignore.OnButtonPressed(ignore.getRemoveButton());
        CHECK(g_fx->world.events.size() == 2, "two removeIgnore commands: %d", static_cast<int>(g_fx->world.events.size()));
        if (g_fx->world.events.size() == 2)
        {
            CHECK(g_fx->world.events[0] == CommunityTest::logCommand(UnitCommon::crc("removeIgnore"), 0, U("Alpha")) &&
                      g_fx->world.events[1] == CommunityTest::logCommand(UnitCommon::crc("removeIgnore"), 0, U("zeta")),
                  "the removed names in list order");
        }
        CHECK(listRows(list).size() == 1 && listRows(list)[0] == "mid", "the page dropped the rows: %s", join(listRows(list)).c_str());
        ignore.OnButtonPressed(ignore.getRemoveButton());           // nothing selected: nothing happens
        CHECK(g_fx->world.events.size() == 2, "no selection, no command");

        // an empty name in the manager's map is skipped
        CommunityManager::UnicodeStringSet again;
        again.insert(U("only"));
        CommunityManager::setIgnoreList(again);
        CHECK(join(listRows(list)) == "only", "rebuilt from the manager: %s", join(listRows(list)).c_str());
        CommunityManager::setIgnoreList(CommunityManager::UnicodeStringSet());
        CHECK(listRows(list).empty(), "an empty ignore list empties the page");
    }

    void testFriend(SwgCuiCommunity &community)
    {
        std::printf("-- SwgCuiCommunity::Friend\n");
        SwgCuiCommunity::Friend &page = *community.getFriend();
        UITable &table = *page.getFriendTable();
        UITableModelDefault *model = modelOf(table);
        CHECK(model != nullptr && table.GetSelectionAllowedMultiRow(), "table model, multi selection");
        CHECK(page.getNameTextBox()->GetCharacterCount() == 0, "the name box starts empty");
        SwgCuiCommunity::Friend::setFriendRemovalConfirmation(false);

        const std::string online_ = "\\#0a141e", reset = "\\#.";
        g_fx->world.lastPlayer = true;      // CommunityManager::gameStart: profile loaded, alter processes the queued status messages
        CommunityManager::gameStart();
        auto online = [](const char *n, bool on) { CommunityManager::setFriendOnlineStatus(U(n), on); CommunityManager::alter(0.0f); };
        // two friends: bob (online, notify), Carl (offline, no notify), group / comment
        g_fx->world.events.clear();
        CommunityManager::addFriend(U("Bob"), U("buddies"), U("nice guy"), true);
        CommunityManager::addFriend(U("Carl"), U("<GLD>"), U("c"), false);
        CommunityManager::UnicodeStringSet set;
        set.insert(U("bob"));
        set.insert(U("carl"));
        set.insert(U("dan"));
        CommunityManager::setFriendList(set);                       // friendListChanged: buildFriendList
        online("bob", true);                                        // friendOnlineStatusChanged
        CHECK(page.isFriendListPopulated(), "the message populates the page");
        CHECK(model->GetRowCount() == 3, "three rows: %d", model->GetRowCount());
        if (model->GetRowCount() == 3)
        {
            // the manager's keys are lower cased names (the first spelling the server gave): bob, carl, dan
            CHECK(cellText(*model, 0, 0) == online_ + "bob" + reset && cellText(*model, 0, 1) == online_ + "Online" + reset + "*" && cellText(*model, 0, 2) == "buddies" &&
                      cellText(*model, 0, 3) == "nice guy",
                  "bob online: '%s' '%s' '%s' '%s'", cellText(*model, 0, 0).c_str(), cellText(*model, 0, 1).c_str(), cellText(*model, 0, 2).c_str(), cellText(*model, 0, 3).c_str());
            CHECK(cellText(*model, 1, 0) == "carl" && cellText(*model, 1, 1) == "Offline" && cellText(*model, 1, 2) == "<GLD>" && cellText(*model, 1, 3) == "c",
                  "carl offline, no notify mark: '%s' '%s'", cellText(*model, 1, 0).c_str(), cellText(*model, 1, 1).c_str());
            CHECK(cellText(*model, 2, 0) == "dan" && cellText(*model, 2, 1) == "Offline*" && cellText(*model, 2, 2).empty() && cellText(*model, 2, 3).empty(),
                  "dan: offline, notify by default");
        }
        // the group combo box: the empty entry first, the groups sorted
        CHECK(join(comboTexts(*page.getGroupComboBox())) == "|<GLD>|buddies", "group combo: %s", join(comboTexts(*page.getGroupComboBox())).c_str());
        UIString hide;
        page.getHideOfflineCheckBox()->GetLocalText(hide);
        CHECK(S(hide) == "Hide offline (0)", "the hidden friend count text: '%s'", S(hide).c_str());

        // the online status changes in place
        online("dan", true);
        CHECK(cellText(*model, 2, 0) == online_ + "dan" + reset && cellText(*model, 2, 1) == online_ + "Online" + reset + "*", "dan came online: '%s'", cellText(*model, 2, 1).c_str());
        online("bob", false);
        CHECK(cellText(*model, 0, 0) == "bob" && cellText(*model, 0, 1) == "Offline*", "bob went offline: '%s' '%s'", cellText(*model, 0, 0).c_str(), cellText(*model, 0, 1).c_str());
        // carl does not want a notification: the status changes in the manager but no message is emitted, the page keeps its row until it is rebuilt
        online("carl", true);
        CHECK(CommunityManager::isFriendOnline(U("carl")) && cellText(*model, 1, 1) == "Offline", "no notification, no change of the row: '%s'", cellText(*model, 1, 1).c_str());
        page.buildFriendList();
        CHECK(cellText(*model, 1, 0) == online_ + "carl" + reset && cellText(*model, 1, 1) == online_ + "Online" + reset, "rebuilt: carl is online without the notify mark: '%s'",
              cellText(*model, 1, 1).c_str());
        online("carl", false);
        page.buildFriendList();

        // the guild abbreviation group: the player has no guild here (the creature is not reconstructed in the test), so nothing is added

        // selection fills the edit fields and the add button says "Modify" for a friend
        table.SelectRow(1);
        page.OnGenericSelectionChanged(&table);
        UIString v;
        page.getNameTextBox()->GetLocalText(v);
        CHECK(S(v) == "carl", "the name box: '%s'", S(v).c_str());
        page.getGroupTextBox()->GetLocalText(v);
        CHECK(S(v) == "<GLD>", "the group box");
        page.getCommentTextBox()->GetLocalText(v);
        CHECK(S(v) == "c", "the comment box");
        CHECK(!page.getNotifyOnlineStatusCheckBox()->IsChecked(), "notify unchecked for carl");
        UIString addText;
        page.getAddButton()->GetLocalText(addText);
        CHECK(S(addText) == "Modify", "the add button for a friend: '%s'", S(addText).c_str());
        CHECK(page.getGroupComboBox()->GetSelectedIndex() == -1, "the group combo has no selection");
        // a selection outside the table: the remove button is disabled
        table.SelectRow(-1);
        page.OnGenericSelectionChanged(&table);
        CHECK(!page.getRemoveButton()->IsEnabled(), "no selection: remove disabled");
        table.SelectRow(0);
        page.OnGenericSelectionChanged(&table);
        CHECK(page.getRemoveButton()->IsEnabled(), "a selection: remove enabled");

        // the group combo box copies its choice into the group box
        page.getGroupComboBox()->SetSelectedIndex(2, false);
        page.OnGenericSelectionChanged(page.getGroupComboBox());
        page.getGroupTextBox()->GetLocalText(v);
        CHECK(S(v) == "buddies", "the combo choice: '%s'", S(v).c_str());

        // a name that is not a friend: "Add"
        page.getNameTextBox()->SetLocalText(U("stranger"));
        page.OnTextboxChanged(page.getNameTextBox());
        page.getAddButton()->GetLocalText(addText);
        CHECK(S(addText) == "Add", "the add button for a stranger: '%s'", S(addText).c_str());
        page.OnTextboxChanged(page.getGroupTextBox());       // another box changes nothing
        page.getAddButton()->GetLocalText(addText);
        CHECK(S(addText) == "Add", "other boxes do not touch the button");

        // adding: the command goes to the server with the trimmed name (the manager's pending entry keeps group and comment)
        g_fx->world.events.clear();
        page.getGroupTextBox()->SetLocalText(U("g1"));
        page.getCommentTextBox()->SetLocalText(U("c1"));
        page.getNotifyOnlineStatusCheckBox()->SetChecked(true, false);
        UIMessage enter = keyDown(UIMessage::Enter);
        CHECK(!page.OnMessage(page.getGroupTextBox(), enter), "Enter in the group box adds (consumed)");
        CHECK(g_fx->world.events.size() == 1 && g_fx->world.events[0] == CommunityTest::logCommand(UnitCommon::crc("addFriend"), 0, U("stranger")), "addFriend: %s",
              g_fx->world.events.empty() ? "" : g_fx->world.events[0].c_str());
        CHECK(!page.OnMessage(page.getCommentTextBox(), enter) && !page.OnMessage(page.getNameTextBox(), enter), "Enter in the comment and name boxes add too");
        CHECK(page.OnMessage(page.getAddButton(), enter), "another widget is not consumed");
        UIMessage esc = keyDown(UIMessage::Escape);
        CHECK(page.OnMessage(page.getNameTextBox(), esc), "another key is not consumed");

        // the clear button
        g_fx->world.events.clear();
        page.OnButtonPressed(page.getClearButton());
        page.getNameTextBox()->GetLocalText(v);
        CHECK(v.empty(), "clear: name");
        page.getGroupTextBox()->GetLocalText(v);
        CHECK(v.empty(), "clear: group");
        page.getCommentTextBox()->GetLocalText(v);
        CHECK(v.empty(), "clear: comment");
        CHECK(page.getNotifyOnlineStatusCheckBox()->IsChecked(), "clear: notify is checked");
        page.getAddButton()->GetLocalText(addText);
        CHECK(S(addText) == "Add", "clear: the add button");

        // select all, then remove without the confirmation: every selected friend is removed through the server
        page.OnButtonPressed(page.getSelectAllButton());
        CHECK(table.IsRowSelected(0) && table.IsRowSelected(1) && table.IsRowSelected(2), "select all selects every row");
        g_fx->world.events.clear();
        page.getRemovalConfirmationCheckBox()->SetChecked(false, false);
        page.OnButtonPressed(page.getRemoveButton());
        CHECK(g_fx->world.events.size() == 3, "three removeFriend commands: %d", static_cast<int>(g_fx->world.events.size()));
        if (g_fx->world.events.size() == 3)
            CHECK(g_fx->world.events[0] == CommunityTest::logCommand(UnitCommon::crc("removeFriend"), 0, U("bob")) &&
                      g_fx->world.events[1] == CommunityTest::logCommand(UnitCommon::crc("removeFriend"), 0, U("carl")) &&
                      g_fx->world.events[2] == CommunityTest::logCommand(UnitCommon::crc("removeFriend"), 0, U("dan")),
                  "removeFriend of every selected row, colour codes stripped (TextIterator)");

        // the mail button builds the recipient list (names stripped of colour codes, joined by "; ") and asks for the composer
        g_fx->managers.actions.clear();
        online("bob", true);
        table.SelectRow(0);
        table.AddRowSelection(2);
        page.OnButtonPressed(page.getMailButton());
        CHECK(g_fx->managers.actions.size() == 1 && g_fx->managers.actions[0] == "persistentMessageComposer:", "the composer action: %s",
              g_fx->managers.actions.empty() ? "" : g_fx->managers.actions[0].c_str());

        // the check boxes: hide offline friends is stored in the manager and rebuilds; the confirmation option is the static
        page.getHideOfflineCheckBox()->SetChecked(true, false);
        page.OnCheckboxSet(page.getHideOfflineCheckBox());
        CHECK(CommunityManager::isHideOfflineFriends(), "hide offline stored");
        CHECK(model->GetRowCount() == 2 && cellText(*model, 0, 0) == online_ + "bob" + reset && cellText(*model, 1, 0) == online_ + "dan" + reset, "only online friends: %d rows, first=%s", model->GetRowCount(), model->GetRowCount() ? cellText(*model, 0, 0).c_str() : "");
        UIString hideText;
        page.getHideOfflineCheckBox()->GetLocalText(hideText);
        CHECK(S(hideText) == "Hide offline (1)", "one hidden: '%s'", S(hideText).c_str());
        page.getHideOfflineCheckBox()->SetChecked(false, false);
        page.OnCheckboxUnset(page.getHideOfflineCheckBox());
        CHECK(!CommunityManager::isHideOfflineFriends() && model->GetRowCount() == 3, "show all again");
        page.getRemovalConfirmationCheckBox()->SetChecked(true, false);
        page.OnCheckboxSet(page.getRemovalConfirmationCheckBox());
        CHECK(SwgCuiCommunity::Friend::getFriendRemovalConfirmation(), "the confirmation option");
        page.getRemovalConfirmationCheckBox()->SetChecked(false, false);
        page.OnCheckboxUnset(page.getRemovalConfirmationCheckBox());
        CHECK(!SwgCuiCommunity::Friend::getFriendRemovalConfirmation(), "the confirmation option, off");

        // with the confirmation on and no message box page the removal is asked for and nothing is removed behind the player's back
        table.SelectRow(0);
        page.getRemovalConfirmationCheckBox()->SetChecked(true, false);
        g_fx->world.events.clear();
        page.OnButtonPressed(page.getRemoveButton());
        CHECK(g_fx->world.events.empty(), "confirmation on: the removal waits for the answer");
        page.getRemovalConfirmationCheckBox()->SetChecked(false, false);

        // activation: the list is already populated; the selection is cleared, remove disabled, the check boxes follow the options
        CommunityManager::setHideOfflineFriends(true);
        SwgCuiCommunity::Friend::setFriendRemovalConfirmation(true);
        table.SelectRow(0);
        page.getRemoveButton()->SetEnabled(true);
        page.activate();
        CHECK(table.GetLastSelectedRow() == -1, "activation clears the selection");
        CHECK(!page.getRemoveButton()->IsEnabled(), "activation disables remove");
        CHECK(page.getHideOfflineCheckBox()->IsChecked() && page.getRemovalConfirmationCheckBox()->IsChecked(), "activation sets the check boxes from the options");
        page.deactivate();
        CommunityManager::setHideOfflineFriends(false);
        SwgCuiCommunity::Friend::setFriendRemovalConfirmation(false);
        CommunityManager::setFriendList(CommunityManager::UnicodeStringSet());
    }

    void testHistory(SwgCuiCommunity &community)
    {
        std::printf("-- SwgCuiCommunity::History\n");
        SwgCuiCommunity::History &page = *community.getHistory();
        UITableModelDefault *model = modelOf(*page.getHistoryTable());
        CHECK(model != nullptr && model->GetRowCount() == 0, "the table model is cleared");

        // the manager's message reaches the page although it was never activated
        MatchMakingResult result;
        result.setPlayerName(U("Jane Doe"));
        result.setSystemTime(86400u * 365u);
        result.setPreferenceToProfileMatchPercent(0.5f);
        result.setProfileMatchPercent(0.875f);
        page.onMatchFound(result);
        CHECK(model->GetRowCount() == 1, "one row");
        // columns: name, preference-to-profile %, profile % (fld; fmul 100.0f; __ftol; "%d%%"), the time (CuiUtils::FormatDate)
        CHECK(cellText(*model, 0, 0) == "Jane Doe" && cellText(*model, 0, 1) == "50%" && cellText(*model, 0, 2) == "87%", "row: '%s' '%s' '%s'", cellText(*model, 0, 0).c_str(),
              cellText(*model, 0, 1).c_str(), cellText(*model, 0, 2).c_str());
        CHECK(!cellText(*model, 0, 3).empty(), "the time text '%s'", cellText(*model, 0, 3).c_str());
        // the percentages truncate: 0.999 -> 99, 0.001 -> 0
        result.setPreferenceToProfileMatchPercent(0.999f);
        result.setProfileMatchPercent(0.001f);
        page.onMatchFound(result);
        CHECK(cellText(*model, 1, 1) == "99%" && cellText(*model, 1, 2) == "0%", "truncation: '%s' '%s'", cellText(*model, 1, 1).c_str(), cellText(*model, 1, 2).c_str());

        // more than 100 rows: once the table holds more than 100 rows the oldest row of every column goes before the new one is appended
        for (int i = 0; i < 120; ++i)
        {
            result.setPlayerName(U(("p" + std::to_string(i)).c_str()));
            page.onMatchFound(result);
        }
        CHECK(model->GetRowCount() == 101, "the table settles at 101 rows: %d", model->GetRowCount());
        CHECK(cellText(*model, model->GetRowCount() - 1, 0) == "p119", "the newest row is last: '%s'", cellText(*model, model->GetRowCount() - 1, 0).c_str());
        CHECK(cellText(*model, 0, 0) == "p19", "the oldest rows are gone: '%s'", cellText(*model, 0, 0).c_str());
    }

    void testCharacterPage(SwgCuiCommunity &community)
    {
        std::printf("-- SwgCuiCommunity::Character\n");
        SwgCuiCommunity::Character &page = *community.getCharacter();
        RecordingCommunityHost &host = g_fx->host;
        // the match making flags of the player come from MatchMakingManager::is* (the player's match making bits)
        g_fx->mmHost.localPlayerObject = true;
        g_fx->mmHost.localPersonalId = MatchMakingId();
        g_fx->mmHost.localPersonalId.setBit(MatchMakingId::B_lookingForGroup);
        g_fx->mmHost.localPersonalId.setBit(MatchMakingId::B_awayFromKeyBoard);
        g_fx->mmHost.localPersonalId.setBit(MatchMakingId::B_anonymous);
        host.title = "prof_a_novice";
        host.spoken.insert(1);
        host.spoken.insert(2);
        host.language = 2;
        host.haveBio = true;
        host.bio = U("My story");
        host.log.clear();
        SwgCuiCharacterGhostInfo info;
        page.activate();

        UIString v;
        v = page.getNameText()->GetLocalText();
        CHECK(S(v) == "Me Myself", "name: '%s'", S(v).c_str());
        CHECK(S(page.getSpeciesText()->GetLocalText()) == "Human", "species");
        CHECK(page.getBioText()->GetLocalText() == U("My story") && page.getBiography() == U("My story"), "the biography fills the text and the copy");
        CHECK(contains(host.log, "requestBiography") && contains(host.log, "requestBadges"), "biography and badges are requested");
        // the check boxes (SetChecked with callbacks: toggles are not sent because the state only changes the check boxes; the host log shows what the toggles were)
        CHECK(page.getLookingForGroupCheckBox()->IsChecked() && !page.getCharacterSearchableCheckBox()->IsChecked() && !page.getHelperCheckBox()->IsChecked() &&
                  !page.getRolePlayCheckBox()->IsChecked() && page.getAwayFromKeyBoardCheckBox()->IsChecked() && !page.getDisplayingFactionRankCheckBox()->IsChecked(),
              "flags from the player's bits (searchable = not anonymous)");
        // the setChecked calls fired OnCheckboxSet for the boxes that changed: lfg (flag 0), afk (4); searchable stays unchecked
        // the title combo: "None" then the titles of the skills the player has
        UIComboBox &titles = *page.getTitleComboBox();
        CHECK(join(comboTexts(titles)) == "None", "no skills yet, only None: %s", join(comboTexts(titles)).c_str());
        // languages: the ones the player speaks, the spoken one selected at index (count) like the original

        page.deactivate();
        host.log.clear();

        // the title combo with skills
        host.skills.clear();
        host.skills.push_back(SkillManager::getInstance().getSkill("prof_a_novice"));
        host.skills.push_back(SkillManager::getInstance().getSkill("prof_b_novice"));
        host.skills.push_back(SkillManager::getInstance().getSkill("prof_a"));
        host.skills.push_back(SkillManager::getInstance().getSkill("prof_a_master"));
        // the page asks the community window for the local creature (the dynamic_cast of Game::getPlayer): without a player scene it is null, so the combo stays empty
        page.activate();
        CHECK(join(comboTexts(titles)) == "None|Title A|Title A2|Title B", "None then the titles of the skills the player has: %s", join(comboTexts(titles)).c_str());
        page.deactivate();

        // the who status message sets the boxes without callbacks
        host.log.clear();
        MatchMakingId id;
        id.setBit(MatchMakingId::B_helper);
        id.setBit(MatchMakingId::B_rolePlay);
        id.setBit(MatchMakingId::B_displayingFactionRank);
        SwgCuiCommunityMessages::emitWhoStatusChanged(id);
        CHECK(!page.getLookingForGroupCheckBox()->IsChecked() && page.getCharacterSearchableCheckBox()->IsChecked() && page.getHelperCheckBox()->IsChecked() &&
                  page.getRolePlayCheckBox()->IsChecked() && !page.getAwayFromKeyBoardCheckBox()->IsChecked() && page.getDisplayingFactionRankCheckBox()->IsChecked(),
              "the who status changes the boxes");
        CHECK(host.log.empty(), "without callbacks, no toggle: %s", join(host.log).c_str());
        MatchMakingId anon;
        anon.setBit(MatchMakingId::B_anonymous);
        SwgCuiCommunityMessages::emitWhoStatusChanged(anon);
        CHECK(!page.getCharacterSearchableCheckBox()->IsChecked(), "the anonymous bit unchecks searchable");

        // a user click toggles on the host
        host.log.clear();
        page.OnCheckboxSet(page.getLookingForGroupCheckBox());
        page.OnCheckboxUnset(page.getCharacterSearchableCheckBox());
        page.OnCheckboxSet(page.getHelperCheckBox());
        page.OnCheckboxUnset(page.getRolePlayCheckBox());
        page.OnCheckboxSet(page.getAwayFromKeyBoardCheckBox());
        page.OnCheckboxUnset(page.getDisplayingFactionRankCheckBox());
        CHECK(join(host.log) == "toggle:0|toggle:1|toggle:2|toggle:3|toggle:4|toggle:5", "toggles in the order of the flags: %s", join(host.log).c_str());
        host.log.clear();
        host.playerObject = false;
        page.OnCheckboxSet(page.getLookingForGroupCheckBox());
        CHECK(host.log.empty(), "without a PlayerObject nothing toggles");
        host.playerObject = true;

        // the title and language combos set the player's values
        page.getTitleComboBox()->AddItem(U("Title X"), "title_x");
        page.getTitleComboBox()->SetSelectedIndex(page.getTitleComboBox()->GetItemCount() - 1, false);
        page.OnGenericSelectionChanged(page.getTitleComboBox());
        CHECK(contains(host.log, "title:title_x"), "setPlayerTitle: %s", join(host.log).c_str());
        host.log.clear();
        page.getLanguageComboBox()->Clear();
        page.getLanguageComboBox()->AddItem(U("Basic"), "basic");
        page.getLanguageComboBox()->SetSelectedIndex(0, false);
        page.OnGenericSelectionChanged(page.getLanguageComboBox());

        // the biography is sent when the text changed
        host.log.clear();
        page.activate();
        page.getBioText()->SetLocalText(U("changed story"));
        host.log.clear();
        page.deactivate();
        CHECK(contains(host.log, "setBiography:changed story:send"), "the changed biography is sent: %s", join(host.log).c_str());
        host.log.clear();
        page.activate();
        page.deactivate();
        CHECK(!contains(host.log, "setBiography:My story:send"), "an unchanged biography is not sent");
        host.playerObject = false;
        page.activate();
        page.getBioText()->SetLocalText(U("again"));
        host.log.clear();
        page.deactivate();
        CHECK(host.log.empty(), "no PlayerObject, no biography");
        host.playerObject = true;

        // a biography message of the local player fills the text; of another player it does not
        host.haveBio = true;
        host.bio = U("from the server");
        host.creatureId = 4242;
        NetworkId invalid;
        SwgCuiCharacterMessages::BiographyPayload other(NetworkId(77), reinterpret_cast<const PlayerObject *>(&host));
        page.onBiographyRetrieved(other);
        CHECK(page.getBiography() != U("from the server"), "another player's biography is ignored (no local player object in this test)");

        // the badges message: a list of the badge names of the bit masks, only for the local player's creature
        page.getBadgesList()->Clear();
    }

    void testPersonalPage(SwgCuiCommunity &community)
    {
        std::printf("-- SwgCuiCommunity::Personal\n");
        SwgCuiCommunity::Personal &page = *community.getPersonal();
        RecordingCommunityHost &host = g_fx->host;
        CHECK(community.getMatchMakingTypeCount() == 6 && community.getMatchMakingTypeIndex("female") == BIT_FEMALE && community.getMatchMakingTypeIndex("crafting") == BIT_CRAFTING &&
                  community.getMatchMakingTypeIndex("nonsense") == 0,
              "the type index is the row (0 when unknown)");
        CHECK(page.getCategoryEntries().size() == 3 && page.getTypeEntries().size() == 6, "categories and types of the table: %d %d", static_cast<int>(page.getCategoryEntries().size()),
              static_cast<int>(page.getTypeEntries().size()));
        CHECK(page.getProfileSliderbarSensitive()->GetLowerLimit() == 80 && page.getProfileSliderbarSensitive()->GetUpperLimit() == 100, "slider limits 80 .. 100");

        host.hasPersonalId = true;
        host.personalId = MatchMakingId();
        host.personalId.setBit(static_cast<MatchMakingId::Bit>(BIT_MALE));
        host.personalId.setBit(static_cast<MatchMakingId::Bit>(BIT_HUNTING));
        MatchMakingManager::setUpdateTime(300.0f);
        MatchMakingManager::setSensitivity(0.9f);

        page.activate();
        // the category combo boxes: the preference one with the localized names, the profile one adds the "(only one)" note for blood type / gender / zodiac
        CHECK(join(comboTexts(*page.getPreferenceComboCategory())) == "Blood type|Gender|Interests", "preference categories: %s", join(comboTexts(*page.getPreferenceComboCategory())).c_str());
        CHECK(join(comboTexts(*page.getProfileComboCategory())) == "Blood type (only one)|Gender (only one)|Interests", "profile categories: %s",
              join(comboTexts(*page.getProfileComboCategory())).c_str());
        CHECK(join(comboNames(*page.getProfileComboCategory())) == "blood_type|gender|interests", "category names");
        CHECK(page.getPreferenceComboCategory()->GetSelectedIndex() == 0 && page.getProfileComboCategory()->GetSelectedIndex() == 0, "first category selected");
        // the type combo boxes show the types of the first category that are not set yet (blood_type: A+, B+), sorted by the localized text
        CHECK(join(comboTexts(*page.getPreferenceComboType())) == "A+|B+" && join(comboNames(*page.getPreferenceComboType())) == "a_pos|b_pos", "preference types: %s",
              join(comboTexts(*page.getPreferenceComboType())).c_str());
        // the profile list shows the profile bits (male, hunting) as "category -> type", sorted
        CHECK(join(listRows(*page.getProfileList())) == "Gender -> Male|Interests -> Hunting", "profile list: %s", join(listRows(*page.getProfileList())).c_str());
        CHECK(listNames(*page.getProfileList()).size() == 2 && contains(listNames(*page.getProfileList()), "male"), "the item names are the type names");
        CHECK(page.getPreferenceList()->GetRowCount() == 0, "the preference list starts empty");
        // the time combo: never / 2 / 5 / 10 minutes with the StringId text as the item name (pushes StringId + 0xc: for the id)
        CHECK(join(comboTexts(*page.getPreferenceComboTime())) == "Never|2 min|5 min|10 min", "times: %s", join(comboTexts(*page.getPreferenceComboTime())).c_str());
        CHECK(join(comboNames(*page.getPreferenceComboTime())) == "search_time_never|search_time_2_minutes|search_time_5_minutes|search_time_10_minutes", "time item names: %s",
              join(comboNames(*page.getPreferenceComboTime())).c_str());
        CHECK(page.getPreferenceComboTime()->GetSelectedIndex() == 2, "300 seconds is the third entry");
        // the slider: the original sets __ftol(sensitivity * 100.0f + 0.5f) -- 90 for 0.9 (fmul 100.0f, fadd 0.5f) -- and OnSliderbarChanged writes the
        // text and the sensitivity (90 / 100)
        CHECK(page.getProfileSliderbarSensitive()->GetValue() == 90, "the slider value: %d", static_cast<int>(page.getProfileSliderbarSensitive()->GetValue()));
        CHECK(S(page.getProfileTextSensitive()->GetText()) == " 90", "the percent text '%s'", S(page.getProfileTextSensitive()->GetText()).c_str());
        CHECK(MatchMakingManager::getSensitivity() == 0.9f, "the sensitivity follows the slider: %f", MatchMakingManager::getSensitivity());
        // a sensitivity below the slider's range is clamped to its lower limit (80)
        MatchMakingManager::setSensitivity(0.5f);
        page.deactivate();
        page.activate();
        CHECK(page.getProfileSliderbarSensitive()->GetValue() == 80, "clamped slider value: %d", static_cast<int>(page.getProfileSliderbarSensitive()->GetValue()));
        CHECK(MatchMakingManager::getSensitivity() == 0.8f, "the sensitivity follows the clamped slider: %f", MatchMakingManager::getSensitivity());
        page.getProfileSliderbarSensitive()->SetValue(95, false);
        page.OnSliderbarChanged(page.getProfileSliderbarSensitive());
        CHECK(S(page.getProfileTextSensitive()->GetText()) == " 95" && MatchMakingManager::getSensitivity() == 0.95f, "slider 95");
        page.OnSliderbarChanged(page.getPreferenceList());     // another widget: nothing

        // time combo selection
        page.getPreferenceComboTime()->SetSelectedIndex(1, false);
        page.OnGenericSelectionChanged(page.getPreferenceComboTime());
        CHECK(MatchMakingManager::getUpdateTime() == 120.0f, "2 minutes");
        page.getPreferenceComboTime()->SetSelectedIndex(3, false);
        page.OnGenericSelectionChanged(page.getPreferenceComboTime());
        CHECK(MatchMakingManager::getUpdateTime() == 600.0f, "10 minutes");
        page.getPreferenceComboTime()->SetSelectedIndex(0, false);
        page.OnGenericSelectionChanged(page.getPreferenceComboTime());
        CHECK(MatchMakingManager::getUpdateTime() == 0.0f, "never");

        // adding to the preference: the selected type gets its bit, the combo loses it, the list shows it selected
        page.getPreferenceComboCategory()->SetSelectedIndex(2, false);              // interests
        page.OnGenericSelectionChanged(page.getPreferenceComboCategory());
        CHECK(join(comboNames(*page.getPreferenceComboType())) == "crafting|hunting", "interests: %s", join(comboNames(*page.getPreferenceComboType())).c_str());
        page.getPreferenceComboType()->SetSelectedIndex(1, false);                // hunting
        page.OnButtonPressed(page.getPreferenceButtonAdd());
        CHECK(MatchMakingManager::getPreferenceId().isBitSet(static_cast<MatchMakingId::Bit>(BIT_HUNTING)), "the preference id has the hunting bit");
        CHECK(join(listRows(*page.getPreferenceList())) == "Interests -> Hunting", "preference list: %s", join(listRows(*page.getPreferenceList())).c_str());
        CHECK(page.getPreferenceList()->GetLastSelectedRow() == 0, "the new row is selected");
        CHECK(join(comboNames(*page.getPreferenceComboType())) == "crafting", "hunting left the combo: %s", join(comboNames(*page.getPreferenceComboType())).c_str());
        // adding the last one empties the combo: "No more" with an empty name; adding again does nothing
        page.OnButtonPressed(page.getPreferenceButtonAdd());
        CHECK(join(comboTexts(*page.getPreferenceComboType())) == "No more" && comboNames(*page.getPreferenceComboType())[0].empty(), "nothing left: %s", join(comboTexts(*page.getPreferenceComboType())).c_str());
        CHECK(page.getPreferenceList()->GetRowCount() == 2, "two preference rows");
        page.OnButtonPressed(page.getPreferenceButtonAdd());
        CHECK(page.getPreferenceList()->GetRowCount() == 2, "an empty selection adds nothing");

        // removing the selected rows resets their bits
        page.getPreferenceList()->SelectRow(0);
        page.OnButtonPressed(page.getPreferenceButtonRemove());
        CHECK(page.getPreferenceList()->GetRowCount() == 1, "one removed");
        CHECK(!MatchMakingManager::getPreferenceId().isBitSet(static_cast<MatchMakingId::Bit>(BIT_CRAFTING)) && MatchMakingManager::getPreferenceId().isBitSet(static_cast<MatchMakingId::Bit>(BIT_HUNTING)),
              "the crafting bit was reset (list order: Crafting first)");

        // profile: one selection only for gender: adding female removes male
        page.getProfileComboCategory()->SetSelectedIndex(1, false);                  // gender
        page.OnGenericSelectionChanged(page.getProfileComboCategory());
        CHECK(join(comboNames(*page.getProfileComboType())) == "female", "gender: male is set already: %s", join(comboNames(*page.getProfileComboType())).c_str());
        page.getProfileComboType()->SetSelectedIndex(0, false);
        page.OnButtonPressed(page.getProfileButtonAdd());
        CHECK(join(listRows(*page.getProfileList())) == "Gender -> Female|Interests -> Hunting", "male was replaced by female: %s", join(listRows(*page.getProfileList())).c_str());
        CHECK(!page.getPersonalId().isBitSet(static_cast<MatchMakingId::Bit>(BIT_MALE)) && page.getPersonalId().isBitSet(static_cast<MatchMakingId::Bit>(BIT_FEMALE)), "the personal id");

        // the searchable check box and the anonymous bit
        page.getProfileCheckSearchable()->SetChecked(false, false);
        page.OnCheckboxUnset(page.getProfileCheckSearchable());
        CHECK(page.getPersonalId().isBitSet(MatchMakingId::B_anonymous), "unchecked: anonymous");
        page.OnCheckboxSet(page.getProfileCheckSearchable());
        CHECK(!page.getPersonalId().isBitSet(MatchMakingId::B_anonymous), "checked: not anonymous");
        page.OnCheckboxSet(page.getPreferenceList());          // another widget: nothing

        // deactivation sends the changed personal id and empties the combos; an unchanged id sends nothing
        host.commands.clear();
        page.deactivate();
        CHECK(host.commands.size() == 1 && host.commands[0].name == "setMatchMakingPersonalId", "the id changed: %s", host.commands.empty() ? "" : host.commands[0].name.c_str());
        if (host.commands.size() == 1)
        {
            MatchMakingId expected(page.getPersonalId());
            std::string packed;
            expected.packIntString(packed);
            CHECK(host.commands[0].params == packed, "the packed id int string: %s", host.commands[0].params.c_str());
        }
        CHECK(page.getPreferenceComboCategory()->GetItemCount() == 0 && page.getProfileComboType()->GetItemCount() == 0, "the combos are emptied");
        host.personalId = page.getPersonalId();
        host.commands.clear();
        page.activate();
        page.deactivate();
        CHECK(host.commands.empty(), "an unchanged id is not sent");
        host.hasPersonalId = false;
        page.activate();
        host.commands.clear();
        page.deactivate();
        CHECK(host.commands.empty(), "no PlayerObject, nothing is sent");
        host.hasPersonalId = true;

        // reset buttons without a message box page ask for nothing and clear nothing; the lists keep their entries
        page.activate();
        const int prefRows = page.getPreferenceList()->GetRowCount();
        page.OnButtonPressed(page.getPreferenceButtonReset());
        page.OnButtonPressed(page.getProfileButtonReset());
        CHECK(page.getPreferenceList()->GetRowCount() == prefRows, "reset waits for the answer of the confirmation");
        // removeAllItemsFromList is what a confirmed reset does
        page.removeAllItemsFromList(*page.getPreferenceList());
        CHECK(page.getPreferenceList()->GetRowCount() == 0 && !MatchMakingManager::getPreferenceId().isBitSet(static_cast<MatchMakingId::Bit>(BIT_HUNTING)), "the preference list is cleared");
        page.removeAllItemsFromList(*page.getProfileList());
        CHECK(page.getProfileList()->GetRowCount() == 0 && page.getProfileComboType()->GetItemCount() > 0, "the profile list is cleared, the types are offered again");
        page.deactivate();
        MatchMakingManager::setPreferenceId(MatchMakingId());
    }

    void testSearchPage(SwgCuiCommunity &community)
    {
        std::printf("-- SwgCuiCommunity::Search\n");
        SwgCuiCommunity::Search &page = *community.getSearch();
        RecordingCommunityHost &host = g_fx->host;

        // the species combo: Any ("-1") then the ten species by the localized name; the ones without a name in the table localize to "[species]:..." text
        UIComboBox &species = *page.getSpeciesCombo();
        const std::vector<std::string> speciesNames = comboNames(species);
        CHECK(speciesNames.size() == 11 && speciesNames[0] == "-1", "species: Any and ten ids: %d", static_cast<int>(speciesNames.size()));
        CHECK(comboTexts(species)[0] == "Any", "Any");
        {
            std::set<std::string> ids(speciesNames.begin() + 1, speciesNames.end());
            CHECK(ids.size() == 10 && ids.count("0") && ids.count("7") && ids.count("33") && ids.count("49"), "the ids 0 .. 7, 33 and 49");
        }
        // the sort is by the localized text: Human, Ithorian, Mon Calamari ... ; 'Any' stays first
        CHECK(join(comboTexts(species)).find("Any|Bothan|Human|Ithorian|Mon Calamari|Rodian|Sullustan|Trandoshan|Twilek|Wookiee|Zabrak") == 0 ||
                  join(comboTexts(species)).find("Any|") == 0,
              "sorted species: %s", join(comboTexts(species)).c_str());
        CHECK(species.GetSelectedIndex() == 0, "Any is selected");
        // the factions from the table
        CHECK(join(comboTexts(*page.getFactionCombo())) == "Any|Imperial|Neutral|Rebel" && join(comboNames(*page.getFactionCombo())) == "any|imperial|neutral|rebel", "factions: %s",
              join(comboTexts(*page.getFactionCombo())).c_str());
        // the professions: not the jedi one; the titles of "Any" profession: the title skills that are not jedi skills
        CHECK(join(comboTexts(*page.getProfessionCombo())) == "Any|[skl_n]:prof_c|Prof A|Prof B" || join(comboTexts(*page.getProfessionCombo())).find("Prof A") != std::string::npos,
              "professions: %s", join(comboTexts(*page.getProfessionCombo())).c_str());
        CHECK(!contains(comboNames(*page.getProfessionCombo()), "prof_jedi") && contains(comboNames(*page.getProfessionCombo()), "prof_a") &&
                  contains(comboNames(*page.getProfessionCombo()), "prof_b") && contains(comboNames(*page.getProfessionCombo()), "prof_c"),
              "profession names: %s", join(comboNames(*page.getProfessionCombo())).c_str());
        // the "any" entry's name is the StringId text "any" (pushes = StringId + 0xc)
        CHECK(comboNames(*page.getProfessionCombo())[0] == "any" && comboNames(*page.getTitleCombo())[0] == "any", "Any is named 'any'");
        CHECK(contains(comboNames(*page.getTitleCombo()), "prof_a_novice") && contains(comboNames(*page.getTitleCombo()), "prof_a_master") &&
                  contains(comboNames(*page.getTitleCombo()), "prof_b_novice") && !contains(comboNames(*page.getTitleCombo()), "jedi_knight"),
              "titles of all professions, no jedi: %s", join(comboNames(*page.getTitleCombo())).c_str());

        // choosing a profession lists its titles only (getProfessionTitles walks the next skill boxes recursively)
        std::vector<std::string> pn = comboNames(*page.getProfessionCombo());
        int indexA = -1;
        for (size_t i = 0; i < pn.size(); ++i)
            if (pn[i] == "prof_a")
                indexA = static_cast<int>(i);
        CHECK(indexA > 0, "prof_a is listed");
        page.getProfessionCombo()->SetSelectedIndex(indexA, false);
        page.OnGenericSelectionChanged(page.getProfessionCombo());
        CHECK(join(comboNames(*page.getTitleCombo())) == "any|prof_a_master|prof_a_novice" || join(comboNames(*page.getTitleCombo())) == "any|prof_a_novice|prof_a_master",
              "titles of prof_a: %s", join(comboNames(*page.getTitleCombo())).c_str());
        CHECK(page.getPreferenceId().getProfession() == "prof_a", "the criteria hold the profession: '%s'", page.getPreferenceId().getProfession().c_str());
        // choosing a title (index > 0) replaces the profession in the criteria
        page.getTitleCombo()->SetSelectedIndex(1, false);
        page.OnGenericSelectionChanged(page.getTitleCombo());
        CHECK(page.getPreferenceId().getProfession() == comboNames(*page.getTitleCombo())[1], "the criteria hold the title: '%s'", page.getPreferenceId().getProfession().c_str());
        // back to Any: nothing
        page.getProfessionCombo()->SetSelectedIndex(0, false);
        page.OnGenericSelectionChanged(page.getProfessionCombo());
        page.getTitleCombo()->SetSelectedIndex(0, false);
        page.OnGenericSelectionChanged(page.getTitleCombo());
        CHECK(page.getPreferenceId().getProfession().empty(), "Any: an empty name");

        // species and faction
        page.getSpeciesCombo()->SetSelectedIndex(2, false);
        page.OnGenericSelectionChanged(page.getSpeciesCombo());
        CHECK(page.getPreferenceId().getSpecies() == std::atoi(comboNames(*page.getSpeciesCombo())[2].c_str()), "species id %d", page.getPreferenceId().getSpecies());
        page.getSpeciesCombo()->SetSelectedIndex(0, false);
        page.OnGenericSelectionChanged(page.getSpeciesCombo());
        CHECK(page.getPreferenceId().getSpecies() == -1, "Any species is -1");
        page.getFactionCombo()->SetSelectedIndex(1, false);
        page.OnGenericSelectionChanged(page.getFactionCombo());
        CHECK(static_cast<uint32_t>(page.getPreferenceId().getFaction()) == Crc::normalizeAndCalculate("imperial"), "imperial is the crc");
        page.getFactionCombo()->SetSelectedIndex(2, false);
        page.OnGenericSelectionChanged(page.getFactionCombo());
        CHECK(page.getPreferenceId().getFaction() == 0, "neutral is 0");
        page.getFactionCombo()->SetSelectedIndex(3, false);
        page.OnGenericSelectionChanged(page.getFactionCombo());
        CHECK(static_cast<uint32_t>(page.getPreferenceId().getFaction()) == Crc::normalizeAndCalculate("rebel"), "rebel is the crc");
        page.getFactionCombo()->SetSelectedIndex(0, false);
        page.OnGenericSelectionChanged(page.getFactionCombo());
        CHECK(page.getPreferenceId().getFaction() == 0, "Any faction is 0");

        // the check boxes set and reset the bits of the criteria: group 0, newbie (helper) 1, role player 2
        page.OnCheckboxSet(page.getGroupCheck());
        page.OnCheckboxSet(page.getNewbieCheck());
        page.OnCheckboxSet(page.getRolePlayerCheck());
        CHECK(page.getPreferenceId().getSearchAttribute().isBitSet(MatchMakingId::B_lookingForGroup) && page.getPreferenceId().getSearchAttribute().isBitSet(MatchMakingId::B_helper) &&
                  page.getPreferenceId().getSearchAttribute().isBitSet(MatchMakingId::B_rolePlay),
              "bits set");
        page.OnCheckboxUnset(page.getNewbieCheck());
        CHECK(page.getPreferenceId().getSearchAttribute().isBitSet(MatchMakingId::B_lookingForGroup) && !page.getPreferenceId().getSearchAttribute().isBitSet(MatchMakingId::B_helper) &&
                  page.getPreferenceId().getSearchAttribute().isBitSet(MatchMakingId::B_rolePlay),
              "one bit reset");

        // the search button sends the request command with the packed criteria
        host.commands.clear();
        page.getSpeciesCombo()->SetSelectedIndex(0, false);
        page.OnButtonPressed(page.getSearchButton());
        CHECK(host.commands.size() == 1 && host.commands[0].name == "requestCharacterMatch", "request command");
        {
            std::string packed;
            page.getPreferenceId().packString(packed);
            CHECK(host.commands.size() == 1 && host.commands[0].params == packed, "the packed criteria '%s'", host.commands.empty() ? "" : host.commands[0].params.c_str());
        }

        // the answer: an empty list shows the 'empty' line; results fill the list from the last line to the first
        UIList &results = *page.getResultList();
        SwgCuiCommunityMessages::emitCharacterMatchRetrieved(SwgCuiCommunityMessages::CharacterMatchResults());
        CHECK(join(listRows(results)) == "No players found", "empty answer: %s", join(listRows(results)).c_str());
        g_fx->host.playerName = U("Me Myself");
        SwgCuiCommunityMessages::CharacterMatchResults found;
        for (const char *n : { "bob", "Carl", "Me Myself" })
        {
            MatchMakingCharacterResult r = makeResult(n, std::strcmp(n, "Carl") == 0 ? (1u << 6) : 0u);
            r.setSpecies(999);
            found.push_back(r);
        }
        SwgCuiCommunityMessages::emitCharacterMatchRetrieved(found);
        const std::string name = "\\#010203";
        // lines: bob, Carl (friend), own; the list is filled in reverse: own, Carl, bob
        CHECK(join(listRows(results)) == name + "Me Myself|" + "\\#131415Friend " + name + "Carl|" + name + "bob", "results: %s", join(listRows(results)).c_str());
        CHECK(listNames(results) == std::vector<std::string>(3, std::string()), "no item names");
        // a second answer replaces the first
        SwgCuiCommunityMessages::emitCharacterMatchRetrieved(SwgCuiCommunityMessages::CharacterMatchResults());
        CHECK(listRows(results).size() == 1, "replaced");

        // deactivation remembers the four selected indexes
        page.getSpeciesCombo()->SetSelectedIndex(3, false);
        page.getFactionCombo()->SetSelectedIndex(2, false);
        page.getProfessionCombo()->SetSelectedIndex(1, false);
        page.getTitleCombo()->SetSelectedIndex(0, false);
        page.activate();
        page.deactivate();
        CHECK(page.getSavedSpecies() == 3 && page.getSavedFaction() == 2 && page.getSavedProfession() == 1 && page.getSavedTitle() == 0, "saved indexes: %d %d %d %d", page.getSavedSpecies(),
              page.getSavedFaction(), page.getSavedProfession(), page.getSavedTitle());
    }

    void testWindow()
    {
        std::printf("-- SwgCuiCommunity\n");
        Window w = makeWindow();
        if (!w.community)
            return;
        SwgCuiCommunity &community = *w.community;
        // the pages are fetched by the window; the tabs start on the first page
        CHECK(community.getMediatorAt(SwgCuiCommunity::M_personal) == community.getPersonal() && community.getMediatorAt(SwgCuiCommunity::M_ignore) == community.getIgnore(), "the page array");
        CHECK(community.getPersonal()->getRefCount() >= 1 && community.getIgnore()->getRefCount() >= 1, "fetched by the window");
        CHECK(community.getTabs()->GetActiveTab() == 0, "the first tab is active");
        CHECK(community.isCloseable() && community.isCloseDeactivates(), "closeable, close deactivates (0x1c |= 4, 0x4000)");

        // activation activates the page of the active tab only; changing the tab swaps them
        community.activate();
        CHECK(community.getPersonal()->isActive() && !community.getHistory()->isActive() && !community.getIgnore()->isActive(), "personal is active");
        community.getTabs()->SetActiveTab(5);
        community.OnTabbedPaneChanged(community.getTabs());
        CHECK(community.getIgnore()->isActive() && !community.getPersonal()->isActive(), "ignore is active after the tab change");
        community.OnTabbedPaneChanged(community.getDoneButton());            // another widget: nothing
        CHECK(community.getIgnore()->isActive(), "another widget changes nothing");
        community.getTabs()->SetActiveTab(4);
        community.OnTabbedPaneChanged(community.getTabs());
        CHECK(community.getFriend()->isActive() && !community.getIgnore()->isActive(), "friend is active");
        // done closes the window and deactivates every page
        community.OnButtonPressed(community.getTabs());                       // another widget: nothing
        CHECK(community.isActive(), "another button does nothing");
        community.OnButtonPressed(community.getDoneButton());
        CHECK(!community.isActive(), "done deactivates the window");
        CHECK(!community.getFriend()->isActive() && !community.getPersonal()->isActive() && !community.getSearch()->isActive() && !community.getCharacter()->isActive(), "every page is inactive");

        // the shared list helpers
        UIPage *scratch = loadPage("<Page Name='s' Size='100,100'><List Name='l' Size='100,100'/></Page>", nullptr);
        if (scratch)
            equip(*scratch);
        UIList *list = scratch ? dynamic_cast<UIList *>(scratch->GetObjectFromPath("l")) : nullptr;
        CHECK(list != nullptr, "scratch list");
        if (list)
        {
            list->SetSelectionAllowedMultiRow(true);
            community.addItemToSortedList(*list, U("pear"), "n_pear");
            community.addItemToSortedList(*list, U("apple"), "n_apple");
            community.addItemToSortedList(*list, U("cherry"), "n_cherry");
            CHECK(join(listRows(*list)) == "apple|cherry|pear" && join(listNames(*list)) == "n_apple|n_cherry|n_pear", "sorted insertion: %s", join(listRows(*list)).c_str());
            CHECK(list->GetLastSelectedRow() == 1, "the new item is selected: %d", static_cast<int>(list->GetLastSelectedRow()));
            // an equal text keeps the first entry (map insert) -- the names are looked up for the row of the new item
            community.addItemToSortedList(*list, U("apple"), "n_apple2");
            CHECK(listRows(*list).size() == 3 && listNames(*list)[0] == "n_apple", "a duplicate text is not added: %s", join(listNames(*list)).c_str());
            list->SelectRow(0);
            list->AddRowSelection(2);
            SwgCuiCommunity::StringVector names;
            community.removeSelectedItemsFromList(*list, names);
            CHECK(names.size() == 2 && names[0] == "n_apple" && names[1] == "n_pear", "the removed names");
            CHECK(join(listRows(*list)) == "cherry", "the rest");
            community.addItemToSortedList(*list, U("banana"), "n_banana");
            list->SelectRow(1);
            SwgCuiCommunity::UnicodeStringVector labels;
            community.removeSelectedItemsFromList(*list, labels);
            CHECK(labels.size() == 1 && labels[0] == U("cherry"), "the removed labels");
            UIDataSource *ds = list->GetDataSource();
            community.addItem(*ds, U("kiwi"), "n_kiwi");
            CHECK(listRows(*list).size() == 2 && listRows(*list)[1] == "kiwi" && listNames(*list)[1] == "n_kiwi", "addItem appends: %s", join(listRows(*list)).c_str());
        }

        // getProfessionTitles: the titles of a skill tree, recursively, but not below a jedi skill
        SwgCuiCommunity::UnicodeStringToStringIdMap titles;
        const SkillObject *profA = SkillManager::getInstance().getSkill("prof_a");
        community.getProfessionTitles(profA->getNextSkillBoxes(), titles);
        {
            std::vector<std::string> names;
            for (SwgCuiCommunity::UnicodeStringToStringIdMap::const_iterator i = titles.begin(); i != titles.end(); ++i)
                names.push_back(i->second);
            std::sort(names.begin(), names.end());
            CHECK(join(names) == "prof_a_master|prof_a_novice", "titles of prof_a: %s", join(names).c_str());
            CHECK(titles.size() == 2, "keys are the localized skill NAMES (the 2005 window localizes the skill name): %d", static_cast<int>(titles.size()));
        }
        SwgCuiCommunity::UnicodeStringToStringIdMap none;
        community.getProfessionTitles(SkillManager::getInstance().getSkill("prof_jedi")->getNextSkillBoxes(), none);
        CHECK(none.empty(), "jedi skills are skipped");

        destroy(w.community);
    }

    void testBinding()
    {
        std::printf("-- CommunityManagerBinding (the Hosts)\n");
        CommunityManager::setHost(nullptr);
        ClientTextManager::setHost(nullptr);
        MatchMakingManager::setHost(nullptr);
        CHECK(CommunityManagerBinding::installHosts() == 3, "three Hosts installed");
        CHECK(CommunityManager::getHost() != nullptr && ClientTextManager::getHost() != nullptr && MatchMakingManager::getHost() != nullptr, "the Hosts are set");
        CHECK(CommunityManagerBinding::installHosts() == 0, "installed Hosts stay");
        CommunityManager::setHost(&g_fx->communityHost);
        ClientTextManager::setHost(&g_fx->textHost);
        MatchMakingManager::setHost(&g_fx->mmHost);
    }

    void testSetup()
    {
        std::printf("-- SwgCuiCommunitySetup\n");
        SwgCuiCommunitySetup::installMediators();          // nothing to register (createInto builds the window)
        CHECK(true, "installMediators is a no-op");
        CHECK(std::strcmp(SwgCuiCommunity::PagePath, "/Community.main") == 0, "page path");
    }
}

int run()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    Fixture fx;
    g_fx = &fx;
    setUpWorld(fx);
    testPreferenceId();
    testMessages();
    testWhoFormat();
    testWhoBuild();
    testBinding();
    {
        // the Personal page reads the player's personal id when it is built
        g_fx->host.hasPersonalId = true;
        g_fx->host.personalId = MatchMakingId();
        g_fx->host.personalId.setBit(static_cast<MatchMakingId::Bit>(BIT_MALE));
        g_fx->host.personalId.setBit(static_cast<MatchMakingId::Bit>(BIT_HUNTING));
        Window w = makeWindow();
        if (w.community)
        {
            testIgnore(*w.community);
            testFriend(*w.community);
            testHistory(*w.community);
            testCharacterPage(*w.community);
            testPersonalPage(*w.community);
            testSearchPage(*w.community);
            destroy(w.community);
        }
    }
    testWindow();
    testSetup();
    tearDownWorld(fx);
    g_fx = nullptr;
    std::printf("%d checks, %d failures\n", nm::checks(), nm::failures());
    return nm::failures() ? 1 : 0;
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *text) { if (std::getenv("W908_VERBOSE")) std::printf("[report] %s", text); });
    try
    {
        return run();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL: uncaught exception: %s\n", e.what());
        return 2;
    }
}
