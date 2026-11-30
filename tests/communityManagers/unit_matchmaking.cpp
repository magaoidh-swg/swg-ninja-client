// unit_matchmaking.cpp -- MatchMakingManager unit tests (see communitymanagers_unit_test.cpp).
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86)
#include "UnitCommon.h"

#include "CommunityManager.h"
#include "CuiStringIdsCommunity.h"
#include "IffSource.h"
#include "MatchMakingManager.h"
#include "Transceiver.h"

#include <float.h>
#include <initializer_list>

using namespace CommunityTest;
using namespace UnitCommon;

namespace
{
    typedef MatchMakingManager MMM;

    class StringTap : public MessageDispatch::Transceiver<const MMM::Messages::MatchFoundResultString::MatchMakingResultString &, MMM::Messages::MatchFoundResultString>
    {
    public:
        explicit StringTap(std::vector<std::string> &log) : m_log(log) { listenForAny(); }
        void receiveMessage(const Unicode::String &s) override { m_log.push_back("string:" + hexOf(s)); }
        std::vector<std::string> &m_log;
    };
    class ResultTap : public MessageDispatch::Transceiver<const MMM::Messages::MatchFoundResult::Result &, MMM::Messages::MatchFoundResult>
    {
    public:
        explicit ResultTap(std::vector<std::string> &log) : m_log(log) { listenForAny(); }
        void receiveMessage(const MatchMakingResult &r) override
        {
            char b[96];
            std::snprintf(b, sizeof(b), "|%u|%08x|%08x", r.getSystemTime(), static_cast<unsigned>(floatBits(r.getPreferenceToProfileMatchPercent())),
                          static_cast<unsigned>(floatBits(r.getProfileMatchPercent())));
            m_log.push_back("result:" + hexOf(r.getPlayerName()) + b);
        }
        std::vector<std::string> &m_log;
    };

    int s_nextRandom = 0;
    int fakeRandom() { return s_nextRandom; }

    FakeCreature creature(int64_t id, const char *name, std::initializer_list<int> bits)
    {
        FakeCreature c;
        c.id = id;
        c.name = wide(name);
        for (std::initializer_list<int>::const_iterator i = bits.begin(); i != bits.end(); ++i)
            c.personalId.setBit(static_cast<MatchMakingId::Bit>(*i));
        return c;
    }

    // the text of a quick match: the title (the query as source name), the matched names one per line, then the verdict
    Unicode::String quickText(const Unicode::String &query, const std::vector<std::string> &names, const Unicode::String &verdict)
    {
        const Unicode::String newline(1, static_cast<Unicode::unicode_char_t>('\n'));
        Unicode::String t = wide(processIdText("ui_cmnty", "quick_match_title", varsText(0, 0, 0, 0, 0.0f, query, Unicode::String(), Unicode::String()))) + newline;
        for (size_t i = 0; i < names.size(); ++i)
            t += wide(names[i]) + newline;
        return t + verdict;
    }
}

void testMatchMakingManager()
{
    std::printf("-- MatchMakingManager\n");
    installLocalization();
    World world;
    MatchMakingHost host(world);
    MMM::setHost(&host);
    MMM::resetForTest();
    MMM::setRandomSource(&fakeRandom);

    CmTables::MapProvider provider;
    std::vector<std::vector<std::string> > rows;
    rows.push_back(std::vector<std::string>{ "Group", "Raid" });
    rows.push_back(std::vector<std::string>{ "Group", "Dungeon" });
    rows.push_back(std::vector<std::string>{ "Work", "Crafting" });
    rows.push_back(std::vector<std::string>{ "Work", "Hunting" });
    rows.push_back(std::vector<std::string>{ "Group", "Raid" });
    provider.files["datatables/matchmaking/matchmaking.iff"] = CmTables::matchMakingTable(rows);
    IffSource::setProvider(&provider);
    MMM::install();

    const MMM::Categories &categories = MMM::getCategoriesForTest();
    CHK(categories.size() == 2, "two categories");
    if (categories.size() == 2)
    {
        const MMM::TypeNameToBitMap &group = categories.find("[ui_cmnty]:group")->second;
        CHK(group.size() == 2 && group.find("[ui_cmnty]:raid")->second == 0 && group.find("[ui_cmnty]:dungeon")->second == 1,
            "types of Group (a duplicate type row is ignored)");
        const MMM::TypeNameToBitMap &work = categories.find("[ui_cmnty]:work")->second;
        CHK(work.size() == 2 && work.find("[ui_cmnty]:crafting")->second == 2 && work.find("[ui_cmnty]:hunting")->second == 3, "types of Work: the bit is the row number");
    }

    // ---- settings --------------------------------------------------------------------------------------------------------------------------------
    MMM::setSensitivity(-1.0f);
    CHK(MMM::getSensitivity() == 0.0f, "sensitivity clamps at 0");
    MMM::setSensitivity(7.0f);
    CHK(MMM::getSensitivity() == 1.0f, "sensitivity clamps at 1");
    MMM::setSensitivity(0.5f);
    CHK(MMM::getSensitivity() == 0.5f, "sensitivity");
    MMM::setUpdateTime(-1.0f);
    CHK(MMM::getUpdateTime() == 0.0f, "a negative update time is refused");
    MMM::setUpdateTime(10.0f);
    CHK(MMM::getUpdateTime() == 10.0f, "update time");

    MatchMakingId preference;
    preference.setBit(static_cast<MatchMakingId::Bit>(0));
    preference.setBit(static_cast<MatchMakingId::Bit>(1));
    MMM::setPreferenceId(preference);
    CHK(MMM::getPreferenceId() == preference && MMM::getPreferenceIdIntStringForTest() == "4 3 0 0 0", MMM::getPreferenceIdIntStringForTest().c_str());
    MMM::loadUserSettings();
    CHK(MMM::getPreferenceId() == preference, "loadUserSettings unpacks the option string");

    // the match making bits of the local player object
    host.localPlayerObject = false;
    CHK(!MMM::isAnonymous() && !MMM::isRolePlay() && !MMM::isHelper() && !MMM::isLookingForGroup() && !MMM::isAwayFromKeyBoard() && !MMM::isDisplayingFactionRank(),
        "no player object: all false");
    host.localPlayerObject = true;
    host.localPersonalId.setBit(MatchMakingId::B_rolePlay);
    host.localPersonalId.setBit(MatchMakingId::B_displayingFactionRank);
    CHK(!MMM::isAnonymous() && MMM::isRolePlay() && !MMM::isHelper() && !MMM::isLookingForGroup() && !MMM::isAwayFromKeyBoard() && MMM::isDisplayingFactionRank(),
        "role play, faction rank");
    host.localPersonalId.setBit(MatchMakingId::B_anonymous);
    host.localPersonalId.setBit(MatchMakingId::B_helper);
    host.localPersonalId.setBit(MatchMakingId::B_lookingForGroup);
    host.localPersonalId.setBit(MatchMakingId::B_awayFromKeyBoard);
    CHK(MMM::isAnonymous() && MMM::isHelper() && MMM::isLookingForGroup() && MMM::isAwayFromKeyBoard(), "the other bits");
    host.localPersonalId = MatchMakingId();
    host.localPersonalId.setBit(static_cast<MatchMakingId::Bit>(0));

    // ---- the world -------------------------------------------------------------------------------------------------------------------------------
    host.tangibles.push_back(creature(900, "Me", { 0 }));            // handle 1: the local player's creature
    host.tangibles.push_back(creature(1001, "Alice", { 0 }));        // 0.5
    host.tangibles.push_back(creature(1002, "Bob", { 0, 1 }));       // 1.0
    host.tangibles.push_back(creature(1003, "Cara", { 2 }));         // 0.0
    host.tangibles.push_back(creature(1004, "Dave", { 0, 1 }));      // ignored below
    host.tangibles.push_back(creature(1005, "Eve", { 0, 1, 127 }));  // anonymous
    host.tangibles.push_back(creature(1006, "Finn", { 0 }));
    host.tangibles[6].hasPlayerObject = false;                       // not a player
    host.playerHandle = 1;
    CommunityManager::UnicodeStringSet ignored;
    ignored.insert(wide("dave"));
    CommunityManager::setIgnoreList(ignored);

    MMM::findMatches(host.getPlayer());
    CHK(MMM::getQueuedMatchCountForTest() == 2, "Alice and Bob are queued (not me, not 0.0, not ignored, not anonymous, no player object)");
    MMM::findMatches(host.getPlayer());
    CHK(MMM::getQueuedMatchCountForTest() == 2, "already queued matches are not queued twice");
    MMM::resetForTest();
    MMM::setSensitivity(0.75f);
    MMM::setPreferenceId(preference);
    MMM::findMatches(host.getPlayer());
    CHK(MMM::getQueuedMatchCountForTest() == 1, "sensitivity 0.75: only Bob (1.0) qualifies");
    MMM::findMatches(nullptr);

    // the sensitivity is compared with the UNROUNDED st(0) quotient (`fst dword [ebp-0x1c]; fcomp dword [sensitivity]`): preference {0, 1, 2}
    // against Alice {0} and Cara {2} is 1/3, against Bob {0, 1} 2/3; the sensitivity 1.0f / 3.0f (0x3EAAAAAB) is above 1/3.  At 53 bits only Bob qualifies;
    // at 24 bits the quotient is the float 0x3EAAAAAB itself and Alice, Bob and Cara qualify.
    for (int pass = 0; pass < 2; ++pass)
    {
        MMM::resetForTest();
        MatchMakingId third;
        third.setBit(static_cast<MatchMakingId::Bit>(0));
        third.setBit(static_cast<MatchMakingId::Bit>(1));
        third.setBit(static_cast<MatchMakingId::Bit>(2));
        MMM::setPreferenceId(third);
        MMM::setSensitivity(1.0f / 3.0f);
        unsigned int saved = 0, unused = 0;
        swgTestControlfp(&saved, 0, 0);
        swgTestControlfp(&unused, pass == 0 ? _PC_24 : _PC_53, _MCW_PC);
        MMM::findMatches(host.getPlayer());
        swgTestControlfp(&unused, saved & _MCW_PC, _MCW_PC);
        CHK(MMM::getQueuedMatchCountForTest() == (pass == 0 ? 3u : 1u), pass == 0 ? "sensitivity 1/3 at 24 bits: Alice, Bob, Cara" : "sensitivity 1/3 at 53 bits: only Bob");
    }

    // ---- alter: the timed search, the cleaner and the announcements ---------------------------------------------------------------------------
    std::vector<std::string> log;
    StringTap stringTap(log);
    ResultTap resultTap(log);
    MMM::resetForTest();
    MMM::setUpdateTime(10.0f);
    MMM::setSensitivity(0.5f);
    MMM::setPreferenceId(preference);
    MMM::alter(5.0f);
    CHK(MMM::getQueuedMatchCountForTest() == 0, "5 s: the search has not run yet");
    MMM::alter(5.0f);
    CHK(MMM::getQueuedMatchCountForTest() == 2 && log.empty(), "10 s: the search ran");
    s_nextRandom = 1;
    MMM::alter(10.0f);   // 20 s: announce the match picked by rand() % 2 = 1, the second by NetworkId = Bob
    {
        const std::string vars = varsText(0, 0, 0, 100, 0.0f, Unicode::String(), wide("Bob"), Unicode::String());
        CHK(log.size() == 2 && log[0] == "string:" + hexOf(wide(processIdText("ui_cmnty", "match_found_prose", vars))) && log[1] == "result:Bob|1000|3f800000|3f800000",
            log.empty() ? "" : log[0].c_str());
        CHK(MMM::getQueuedMatchCountForTest() == 1 && MMM::getDisplayedMatchCountForTest() == 1, "queued -> displayed");
    }

    // the cleaner drops displayed matches whose object vanished (every 4 seconds)
    host.tangibles[2].inWorld = false;
    MMM::alter(4.0f);
    CHK(MMM::getDisplayedMatchCountForTest() == 0, "the cleaner removed the match whose object is gone");
    host.tangibles[2].inWorld = true;

    // an announced object that is not a client object: marked displayed without text
    MMM::resetForTest();
    MMM::setUpdateTime(1.0f);
    MMM::setSensitivity(0.0f);
    MMM::setPreferenceId(preference);
    for (size_t i = 2; i < host.tangibles.size(); ++i)
        host.tangibles[i].hasPlayerObject = false;
    host.tangibles[1].isClientObject = false;
    MMM::alter(1.0f);
    CHK(MMM::getQueuedMatchCountForTest() == 1, "only Alice");
    log.clear();
    s_nextRandom = 0;
    MMM::alter(19.0f);
    CHK(log.empty() && MMM::getDisplayedMatchCountForTest() == 1 && MMM::getQueuedMatchCountForTest() == 0, "no client object: no text, still marked displayed");
    host.tangibles[1].isClientObject = true;
    for (size_t i = 2; i < host.tangibles.size(); ++i)
        host.tangibles[i].hasPlayerObject = (i != 6);

    // the percentage shown: digit_i = (int)(percent * 100.0f) at the precision of the x87 control word (0.57f * 100 = 56.99999: 57 at 24 bits, 56 at 53 bits)
    for (int pass = 0; pass < 2; ++pass)
    {
        MMM::resetForTest();
        MatchMakingId pref;
        for (int i = 0; i < 100; ++i)
            pref.setBit(static_cast<MatchMakingId::Bit>(i));
        MMM::setPreferenceId(pref);
        MMM::setSensitivity(0.0f);
        MMM::setUpdateTime(1.0f);
        for (size_t i = 2; i < host.tangibles.size(); ++i)
            host.tangibles[i].hasPlayerObject = false;
        host.tangibles[1].personalId = MatchMakingId();
        for (int i = 0; i < 57; ++i)
            host.tangibles[1].personalId.setBit(static_cast<MatchMakingId::Bit>(i));
        unsigned int saved = 0, unused = 0;
        swgTestControlfp(&saved, 0, 0);
        swgTestControlfp(&unused, pass == 0 ? _PC_24 : _PC_53, _MCW_PC);
        MMM::alter(1.0f);
        log.clear();
        s_nextRandom = 0;
        MMM::alter(19.0f);
        swgTestControlfp(&unused, saved & _MCW_PC, _MCW_PC);
        const std::string vars = varsText(0, 0, 0, pass == 0 ? 57 : 56, 0.0f, Unicode::String(), wide("Alice"), Unicode::String());
        CHK(log.size() == 2 && log[0] == "string:" + hexOf(wide(processIdText("ui_cmnty", "match_found_prose", vars))), pass == 0 ? "57 at 24 bits" : "56 at 53 bits");
    }
    for (size_t i = 2; i < host.tangibles.size(); ++i)
        host.tangibles[i].hasPlayerObject = (i != 6);
    MMM::setUpdateTime(0.0f);

    // ---- quick matches ---------------------------------------------------------------------------------------------------------------------------
    MMM::resetForTest();
    MMM::install();
    ignored.clear();
    CommunityManager::setIgnoreList(ignored);
    host.tangibles[0].personalId = MatchMakingId();                               // Me: nothing
    host.tangibles[1].personalId = MatchMakingId();
    host.tangibles[1].personalId.setBit(static_cast<MatchMakingId::Bit>(0));      // Alice: Raid
    host.tangibles[2].personalId = MatchMakingId();
    host.tangibles[2].personalId.setBit(static_cast<MatchMakingId::Bit>(3));      // Bob: Hunting
    host.tangibles[3].personalId = MatchMakingId();
    host.tangibles[3].personalId.setBit(static_cast<MatchMakingId::Bit>(1));      // Cara: Dungeon
    host.tangibles[4].personalId = MatchMakingId();
    host.tangibles[4].personalId.setBit(static_cast<MatchMakingId::Bit>(0));      // Dave: Raid
    host.tangibles[4].personalId.setBit(static_cast<MatchMakingId::Bit>(2));
    host.tangibles[5].personalId = MatchMakingId();
    host.tangibles[5].personalId.setBit(static_cast<MatchMakingId::Bit>(0));      // Eve: Raid but anonymous
    host.tangibles[5].personalId.setBit(MatchMakingId::B_anonymous);
    log.clear();

    std::vector<std::string> names;
    const Unicode::String none = wide("[ui_cmnty]:quick_match_none");
    const Unicode::String one = wide("[ui_cmnty]:quick_match_one");
    const Unicode::String bad = wide("[ui_cmnty]:quick_match_bad_parameters");
    const Unicode::String manyOf2 = wide(processIdText("ui_cmnty", "quick_match_many", varsText(0, 0, 0, 2, 0.0f, Unicode::String(), Unicode::String(), Unicode::String())));
    const Unicode::String manyOf3 = wide(processIdText("ui_cmnty", "quick_match_many", varsText(0, 0, 0, 3, 0.0f, Unicode::String(), Unicode::String(), Unicode::String())));

    // an exact category match: every type of the category (Group = Raid + Dungeon): Alice, Cara, Dave (Eve is anonymous)
    MMM::findQuickMatch(wide("[ui_cmnty]:GROUP"));
    names.clear();
    names.push_back("Alice");
    names.push_back("Cara");
    names.push_back("Dave");
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("[ui_cmnty]:GROUP"), names, manyOf3)), log.empty() ? "no event" : log.back().c_str());
    // an exact type match: Hunting -> Bob only
    log.clear();
    MMM::findQuickMatch(wide("[ui_cmnty]:hunting"));
    names.clear();
    names.push_back("Bob");
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("[ui_cmnty]:hunting"), names, one)), log.empty() ? "no event" : log.back().c_str());
    // a partial category match (the first category containing the text, by key order): "grou" -> Group
    log.clear();
    MMM::findQuickMatch(wide("grou"));
    names.clear();
    names.push_back("Alice");
    names.push_back("Cara");
    names.push_back("Dave");
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("grou"), names, manyOf3)), log.empty() ? "no event" : log.back().c_str());
    // "ui_cmnty" is part of every key: the first category by key order is Group
    log.clear();
    MMM::findQuickMatch(wide("ui_cmnty"));
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("ui_cmnty"), names, manyOf3)), "first category by key order");
    // a partial type match: no category contains "rai"; the first type that does is Raid (bit 0): Alice, Dave
    log.clear();
    MMM::findQuickMatch(wide("rai"));
    names.clear();
    names.push_back("Alice");
    names.push_back("Dave");
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("rai"), names, manyOf2)), log.empty() ? "no event" : log.back().c_str());
    // nothing matches the query: the bad parameters text
    log.clear();
    MMM::findQuickMatch(wide("zzz"));
    names.clear();
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("zzz"), names, bad)), "no match for the query");
    // the one player with the Crafting bit (Dave, bits 0 and 2)
    log.clear();
    MMM::findQuickMatch(wide("[ui_cmnty]:crafting"));
    names.clear();
    names.push_back("Dave");
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("[ui_cmnty]:crafting"), names, one)), "exactly one match");
    // a type nobody has: none
    host.tangibles[4].personalId = MatchMakingId();
    log.clear();
    MMM::findQuickMatch(wide("[ui_cmnty]:crafting"));
    names.clear();
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("[ui_cmnty]:crafting"), names, none)), "nobody matches: none");
    host.tangibles[4].personalId.setBit(static_cast<MatchMakingId::Bit>(0));
    host.tangibles[4].personalId.setBit(static_cast<MatchMakingId::Bit>(2));
    // ignored players are left out
    ignored.insert(wide("alice"));
    CommunityManager::setIgnoreList(ignored);
    log.clear();
    MMM::findQuickMatch(wide("[ui_cmnty]:raid"));
    names.clear();
    names.push_back("Dave");
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("[ui_cmnty]:raid"), names, one)), "ignored players are not listed");
    // no local player object: nobody is listed
    host.localPlayerObject = false;
    log.clear();
    MMM::findQuickMatch(wide("[ui_cmnty]:raid"));
    names.clear();
    CHK(log.size() == 1 && log.back() == "string:" + hexOf(quickText(wide("[ui_cmnty]:raid"), names, none)), "without a player object: none");
    host.localPlayerObject = true;
    ignored.clear();
    CommunityManager::setIgnoreList(ignored);

    MMM::remove();
    CHK(MMM::getQueuedMatchCountForTest() == 0 && MMM::getDisplayedMatchCountForTest() == 0, "remove");
    IffSource::setProvider(nullptr);
    MMM::setRandomSource(nullptr);
    MMM::setHost(nullptr);
}
