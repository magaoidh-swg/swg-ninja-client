// packaging_unit_test -- behaviour tests of the shared game packaging library: error paths (the C++ exception path), documented quirks of the original,
// synthetic tables for the data driven managers and the Transceiver notifications of Waypoint.
#include "TestSupport.h"

#include "AuctionTokenArchive.h"
#include "CrcString.h"
#include "CrcStringTable.h"
#include "DataTableManager.h"
#include "GameScheduler.h"
#include "Location.h"
#include "LocationArchive.h"
#include "ObjectTemplateSupport.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "PerThreadData.h"
#include "PlanetMapManager.h"
#include "ProsePackageArchive.h"
#include "QuestManager.h"
#include "SharedObjectAttributes.h"
#include "SuiPageDataArchive.h"
#include "TextIterator.h"
#include "TextManager.h"
#include "Transceiver.h"
#include "Waypoint.h"
#include "WaypointArchive.h"
#include "WaypointDataArchive.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <set>

namespace
{
    Unicode::String wide(const std::string &s) { Unicode::String w; for (size_t i = 0; i < s.size(); ++i) w.push_back(static_cast<unsigned char>(s[i])); return w; }
    bool hasWarning(const std::string &needle)
    {
        const std::vector<std::string> &w = UtilityDiag::recordedWarnings();
        for (size_t i = 0; i < w.size(); ++i) if (w[i].find(needle) != std::string::npos) return true;
        return false;
    }

    // ------------------------------------------------------------------------------------------------------------------
    void testOutOfBand()
    {
        printf("-- OutOfBand: wire format, padding, filters, error paths\n");
        UtilityDiag::setRecording(true);

        ProsePackage pp(true);
        pp.stringId = StringId("system_msg", "you_win");
        pp.actor.id = NetworkId(1234567890123ll);
        pp.target.str = wide("target name");
        pp.other.stringId = StringId("obj_n", "thing");
        pp.digitInteger = -17;
        pp.digitFloat = 2.5f;

        // pack layout: [pad count unit][type (1 byte)][position (4 bytes)][payload], total bytes even
        Unicode::String s;
        OutOfBandPackager::pack(pp, 7, s);
        CHECK(!s.empty(), "pack produced units");
        const size_t padUnit = s[0];
        CHECK(padUnit == 0 || padUnit == 1, "pad count unit is 0 or 1 (%zu)", padUnit);
        const uint8_t *bytes = reinterpret_cast<const uint8_t *>(s.data()) + 2;
        CHECK(bytes[0] == OutOfBandPackager::OT_prosePackage, "type byte");
        int32_t position; std::memcpy(&position, bytes + 1, 4);
        CHECK(position == 7, "position");

        // odd payload sizes need the pad byte, even ones do not
        for (int len = 0; len < 6; ++len)
        {
            Unicode::String t;
            OutOfBandPackager::pack(std::string(static_cast<size_t>(len), 'x'), 0, t);        // payload = 2 bytes length + len bytes
            const size_t total = 1 + 4 + 2 + static_cast<size_t>(len);
            CHECK(t[0] == total % 2 && (t.size() - 1) * 2 == total + total % 2, "string attachment of %d bytes: pad %zu, %zu units", len, t[0] + 0u, t.size());
        }

        // round trip of every packable type, concatenated
        AuctionToken token; token.sharedTemplateName = "object/tangible/x.iff"; token.customizationData = std::string("\x01\x02\x00\x03", 4);
        WaypointDataBase wp; wp.m_appearanceNameCrc = 0xdeadbeef; wp.m_location = Location(Vector(1.f, 2.f, 3.f), NetworkId(77), 0x1234); wp.m_name = wide("way"); wp.m_color = 3; wp.m_active = true;
        OutOfBandPackager::AttributeVector av; av.push_back(std::make_pair(std::string("armorRating"), wide("12")));
        Unicode::String all;
        OutOfBandPackager::pack(pp, 1, all);
        OutOfBandPackager::pack(token, 2, all);
        OutOfBandPackager::pack(av, 3, all);
        OutOfBandPackager::pack(wp, 4, all);
        OutOfBandPackager::pack(std::string("str"), 5, all);
        UtilityDiag::resetRecorded();
        OutOfBandPackager::OutOfBandBaseVector v = OutOfBandPackager::unpack(all);
        CHECK(v.size() == 5 && UtilityDiag::recordedWarnings().empty(), "five attachments, no warnings (%zu)", v.size());
        if (v.size() == 5)
        {
            CHECK(v[0]->getTypeId() == 1 && v[0]->getPosition() == 1 && *static_cast<OutOfBand<ProsePackage> *>(v[0])->getObject() == pp, "prose");
            CHECK(v[1]->getTypeId() == 2 && static_cast<OutOfBand<AuctionToken> *>(v[1])->getObject()->customizationData == token.customizationData, "auction token (binary customization data)");
            CHECK(v[2]->getTypeId() == 3 && static_cast<OutOfBand<OutOfBandPackager::AttributeVector> *>(v[2])->getObject()->size() == 1, "attributes");
            const WaypointDataBase &w = *static_cast<OutOfBand<WaypointDataBase> *>(v[3])->getObject();
            CHECK(v[3]->getTypeId() == 4 && w.m_appearanceNameCrc == 0xdeadbeef && w.m_name == wp.m_name && w.m_color == 3 && w.m_active && w.m_location.getSceneIdCrc() == 0x1234, "waypoint");
            CHECK(v[4]->getTypeId() == 6 && *static_cast<OutOfBand<std::string> *>(v[4])->getObject() == "str" && v[4]->getPosition() == 5, "string");
        }
        // filters and counts
        {
            OutOfBandPackager::OutOfBandBaseVector one = OutOfBandPackager::unpack(all, OutOfBandPackager::OT_numTypes, 2);
            CHECK(one.size() == 2 && one[0]->getTypeId() == 1 && one[1]->getTypeId() == 2, "count 2 keeps the first two entries");
            OutOfBandPackager::OutOfBandBaseVector f = OutOfBandPackager::unpack(all, OutOfBandPackager::OT_waypointData);
            CHECK(f.size() == 1 && f[0]->getTypeId() == 4, "type filter keeps only waypoint data");
            OutOfBandBase *first = OutOfBandPackager::unpackOne(all, OutOfBandPackager::OT_waypointData);
            CHECK(first == nullptr, "unpackOne with a filter inspects only the first attachment (a prose package): nothing");
            OutOfBandBase *first2 = OutOfBandPackager::unpackOne(all);
            CHECK(first2 && first2->getTypeId() == 1, "unpackOne without filter");
        }
        for (size_t i = 0; i < v.size(); ++i) delete v[i];

        // OT_stringId can be packed but not unpacked: warning, no entry, nothing thrown
        {
            Unicode::String t;
            OutOfBandPackager::pack(StringId("t", "x"), 9, t);
            UtilityDiag::resetRecorded();
            OutOfBandPackager::OutOfBandBaseVector r = OutOfBandPackager::unpack(t);
            CHECK(hasWarning("unknown type [5]"), "unknown type 5 warning");
            for (size_t i = 0; i < r.size(); ++i) CHECK(r[i]->getTypeId() != OutOfBandPackager::OT_stringId, "no stringId entry");
            for (size_t i = 0; i < r.size(); ++i) delete r[i];
        }
        // OT_object (0) has no decoder and no warning: only the header (and its pad byte) is consumed
        {
            Unicode::String t;
            t.push_back(1);                 // pad count
            t.push_back(0x0300);            // type 0, first position byte 3
            t.push_back(0);                 // position bytes 1, 2
            t.push_back(0);                 // position byte 3, pad byte
            UtilityDiag::resetRecorded();
            OutOfBandPackager::OutOfBandBaseVector r = OutOfBandPackager::unpack(t);
            CHECK(r.empty() && UtilityDiag::recordedWarnings().empty(), "object attachments yield no entries and no warning");
        }
        // truncation at every length: never throws, keeps the complete leading attachments, warns when it breaks inside one
        {
            Unicode::String two;
            OutOfBandPackager::pack(std::string("first attachment"), 1, two);
            const size_t firstUnits = two.size();
            OutOfBandPackager::pack(pp, 2, two);
            int warned = 0, kept = 0;
            for (size_t cut = 1; cut < two.size(); ++cut)
            {
                UtilityDiag::resetRecorded();
                OutOfBandPackager::OutOfBandBaseVector r = OutOfBandPackager::unpack(two.substr(0, cut));
                if (cut >= firstUnits && r.empty()) CHECK(false, "cut %zu lost the complete first attachment", cut);
                if (cut >= firstUnits) ++kept;
                if (hasWarning("Archive read error")) ++warned;
                for (size_t i = 0; i < r.size(); ++i) { if (r[i]->getTypeId() == 6) delete static_cast<OutOfBand<std::string> *>(r[i])->getObject(); else if (r[i]->getTypeId() == 1) delete static_cast<OutOfBand<ProsePackage> *>(r[i])->getObject(); delete r[i]; }
            }
            CHECK(warned > 0 && kept > 0, "truncated strings warn (%d) and keep the complete prefix (%d)", warned, kept);
        }
        // AuctionToken with a bad archive version: warning + ReadException
        {
            Archive::ByteStream bs;
            Archive::put(bs, static_cast<int>(5));
            Archive::ReadIterator ri(bs);
            AuctionToken t;
            bool threw = false;
            UtilityDiag::resetRecorded();
            try { Archive::get(ri, t); } catch (const Archive::ReadException &) { threw = true; }
            CHECK(threw && hasWarning("invalid AuctionTokenArchive version 5"), "bad AuctionToken version");
        }
        UtilityDiag::setRecording(false);
    }

    // ------------------------------------------------------------------------------------------------------------------
    struct ChangeListener
    {
        int changes = 0;
        int loads = 0;
        void onChange(const Waypoint &) { ++changes; }
        void onLoad(Waypoint::ChangeNotification &) { ++loads; }
    };

    void testWaypoint()
    {
        printf("-- Waypoint: shared data, reference counts, notifications, name truncation\n");
        UtilityDiag::setRecording(true);
        WaypointDataBase base;
        CHECK(base.m_color == 1 && !base.m_active && base.m_appearanceNameCrc == 0 && base.m_name.empty(), "defaults: blue, inactive");
        Waypoint invalid;
        CHECK(!invalid.isValid() && invalid.getColor() == Waypoint::Blue, "default waypoint is the invalid one");
        {
            Waypoint a{NetworkId(4242)};
            CHECK(a.isValid() && a.getNetworkId().getValue() == 4242, "valid waypoint");
            Waypoint b(a);
            ChangeListener l;
            MessageDispatch::Callback cb;
            cb.connect(a.getChangeNotification(), l, &ChangeListener::onChange);
            b.setName(wide("shared"));
            CHECK(a.getName() == wide("shared") && l.changes == 1, "a copy shares the data and notifies through the shared notification");
            a.setColor(200);
            CHECK(a.getColor() == Waypoint::NumColors - 1 && b.getColor() == 7 && l.changes == 2, "colour is clamped to 7");
            a.setActive(true);
            a.setAppearanceNameCrc(77);
            a.setLocation(Location(Vector(1, 2, 3), NetworkId(5), 9));
            CHECK(l.changes == 5 && b.isActive() && b.getAppearanceNameCrc() == 77 && b.getLocation().getSceneIdCrc() == 9, "every setter notifies");
            Waypoint found = Waypoint::getWaypointById(NetworkId(4242));
            CHECK(found.getWaypointDataBase().m_appearanceNameCrc == 77 && &found.getWaypointDataBase() == &a.getWaypointDataBase(), "getWaypointById finds the shared data");
            CHECK(Waypoint::getWaypointById(NetworkId(999)).isValid() == false, "unknown id gives the invalid waypoint");
            CHECK(WaypointData::findById(NetworkId(4242)) != nullptr, "registered in the id map");
            // load notification fires when a handle is attached to other data
            ChangeListener ll;
            MessageDispatch::Callback cb2;
            Waypoint c;
            cb2.connect(c.getLoadNotification(), ll, &ChangeListener::onLoad);
            c = a;
            CHECK(ll.loads == 1 && &c.getWaypointDataBase() == &a.getWaypointDataBase(), "assignment emits the load notification");
            c = c;
            CHECK(ll.loads == 1, "self assignment does nothing");
            CHECK(a != b, "operator!= is always true");
        }
        CHECK(WaypointData::findById(NetworkId(4242)) == nullptr, "last handle gone: data removed from the id map");

        // names longer than 250 units are truncated with a warning
        {
            Waypoint w{NetworkId(1)};
            UtilityDiag::resetRecorded();
            w.setName(Unicode::String(250, 'a'));
            CHECK(w.getName().size() == 250 && UtilityDiag::recordedWarnings().empty(), "250 units are kept");
            w.setName(Unicode::String(251, 'b'));
            CHECK(w.getName().size() == 250 && hasWarning("truncating waypoint name"), "251 units are cut to 250 with a warning");
        }
        // colour names
        CHECK(Waypoint::getColorIdByName("space") == 7 && Waypoint::getColorIdByName("entrance") == 0 && Waypoint::getColorNameById(0) == "invisible" && Waypoint::getColorNameById(8).empty(), "colour names");

        // the archive keeps the legacy NetworkId slot: put writes cms_invalid, get discards it
        {
            WaypointDataBase wd; wd.m_appearanceNameCrc = 5; wd.m_name = wide("n"); wd.m_color = 6; wd.m_active = true;
            Archive::ByteStream bs;
            Archive::put(bs, wd);
            // crc(4) + location(12 + 8 + 4) + name(4 + 2) + network id(8) + color(1) + active(1)
            CHECK(bs.getSize() == 4 + 24 + 6 + 8 + 2, "WaypointDataBase wire size %zu", bs.getSize());
            const uint8_t *p = bs.getBuffer() + 4 + 24 + 6;
            CHECK(std::all_of(p, p + 8, [](uint8_t b) { return b == 0; }), "network id slot is zero");
            Archive::ReadIterator ri(bs);
            WaypointDataBase back;
            Archive::get(ri, back);
            CHECK(ri.getSize() == 0 && back.m_name == wd.m_name && back.m_color == 6 && back.m_active, "round trip");
        }
        UtilityDiag::setRecording(false);
    }

    // ------------------------------------------------------------------------------------------------------------------
    void testGameScheduler()
    {
        printf("-- GameScheduler: 60 ticks per second, truncation, ordering, re-entrancy\n");
        GameScheduler::install();
        static std::vector<int> fired;
        fired.clear();
        struct Cb
        {
            static void fire(const void *c) { fired.push_back(static_cast<int>(reinterpret_cast<uintptr_t>(c))); }
            static void again(const void *c)
            {
                fired.push_back(static_cast<int>(reinterpret_cast<uintptr_t>(c)));
                GameScheduler::addCallback(&Cb::fire, reinterpret_cast<const void *>(99), 0.0f);      // deferred until the next update
            }
        };
        GameScheduler::addCallback(&Cb::fire, reinterpret_cast<const void *>(1), 1.0f);            // 60 ticks
        GameScheduler::addCallback(&Cb::fire, reinterpret_cast<const void *>(2), 0.5f);            // 30 ticks
        GameScheduler::addCallback(&Cb::again, reinterpret_cast<const void *>(3), 0.0083f);        // 0.498 ticks -> 0: due immediately
        GameScheduler::alter(0.0f);
        CHECK(fired.size() == 1 && fired[0] == 3 && GameScheduler::getCurrentCount() == 0, "a sub-tick delay truncates to 0 and fires on the first update");
        GameScheduler::alter(0.0f);
        CHECK(fired.size() == 2 && fired[1] == 99, "the callback scheduled inside a callback ran on the NEXT update");
        GameScheduler::alter(0.5f);
        CHECK(GameScheduler::getCurrentCount() == 30 && fired.size() == 3 && fired[2] == 2, "30 ticks after half a second");
        GameScheduler::alter(0.49f);                                                                // 29.4 -> 29 ticks: 59 total, not yet due
        CHECK(GameScheduler::getCurrentCount() == 59 && fired.size() == 3, "ticks are truncated, not rounded");
        GameScheduler::alter(1.0f / 60.0f);
        CHECK(GameScheduler::getCurrentCount() == 60 && fired.size() == 4 && fired[3] == 1, "exactly one tick completes the second");
        GameScheduler::remove();
        CHECK(!GameScheduler::isInstalled(), "removed");
    }

    // ------------------------------------------------------------------------------------------------------------------
    std::string crcStringTableFile(const std::vector<std::string> &names)
    {
        std::string strings, offsets, crcs;
        for (size_t i = 0; i < names.size(); ++i)
        {
            iffw::le32(offsets, static_cast<uint32_t>(strings.size()));
            iffw::le32(crcs, CrcString::rawCrc(names[i].c_str()));
            iffw::cstr(strings, names[i]);
        }
        std::string data; iffw::le32(data, static_cast<uint32_t>(names.size()));
        return iffw::form("CSTB", iffw::form("0000", iffw::chunk("DATA", data) + iffw::chunk("CRCT", crcs) + iffw::chunk("STRT", offsets) + iffw::chunk("STNG", strings)));
    }
    std::string simpleTable(const std::vector<std::string> &cols, const std::vector<std::string> &types, const std::vector<std::vector<std::string> > &rows)
    {
        std::string colsP; iffw::le32(colsP, static_cast<uint32_t>(cols.size())); for (size_t i = 0; i < cols.size(); ++i) iffw::cstr(colsP, cols[i]);
        std::string typeP; for (size_t i = 0; i < types.size(); ++i) iffw::cstr(typeP, types[i]);
        std::string rowsP; iffw::le32(rowsP, static_cast<uint32_t>(rows.size()));
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < cols.size(); ++c)
            {
                const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                if (types[c][0] == 's') iffw::cstr(rowsP, v); else iffw::le32(rowsP, static_cast<uint32_t>(atoi(v.c_str())));
            }
        return iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", colsP) + iffw::chunk("TYPE", typeP) + iffw::chunk("ROWS", rowsP)));
    }

    void testSyntheticManagers(LayeredProvider &provider)
    {
        printf("-- PlanetMapManager / TextManager / QuestManager on synthetic tables\n");
        UtilityDiag::setRecording(true);

        // planet map categories
        {
            std::vector<std::string> cols = { "name", "index", "isCategory", "isSubCategory", "canBeActive", "faction", "factionVisibleOnly" };
            std::vector<std::string> types = { "s", "i", "i", "i", "i", "s", "i" };
            std::vector<std::vector<std::string> > rows;
            rows.push_back({ "city", "3", "1", "0", "0", "", "0" });
            rows.push_back({ "waypoint", "4", "1", "0", "0", "", "0" });
            rows.push_back({ "poi", "5", "1", "0", "0", "imperial", "1" });
            rows.push_back({ "city", "9", "1", "0", "0", "", "0" });            // duplicate name: nameTypeMap keeps 3, but the city category becomes 9
            rows.push_back({ "extra", "5", "0", "1", "0", "rebel", "0" });      // duplicate index: the first name/stringId win; the faction entry too
            provider.files["datatables/player/planet_map_cat.iff"] = simpleTable(cols, types, rows);
            PlanetMapManager::resetForTest();
            CHECK(PlanetMapManager::getWaypointCategory() == 4 && PlanetMapManager::getPoiCategory() == 5, "waypoint/poi categories");
            CHECK(PlanetMapManager::getCityCategory() == 9, "a later city row overrides the city category");
            CHECK(PlanetMapManager::findCategory("city") == 3 && PlanetMapManager::findCategoryName(5) == "poi", "first duplicate wins in the maps");
            CHECK(PlanetMapManager::findCategoryStringId(3) == StringId("map_loc_cat_n", "city") && PlanetMapManager::findCategoryStringId(200) == StringId::cms_invalid, "string ids");
            uint32_t faction = 0; bool vis = false;
            CHECK(PlanetMapManager::checkCategoryFaction(5, faction, vis) && vis && faction == CrcString::normalizeAndCalculate("imperial") && !PlanetMapManager::checkCategoryFaction(3, faction, vis), "faction");
            UtilityDiag::resetRecorded();
            PlanetMapManager::MapLocationCategories c = PlanetMapManager::resolveMapLocationCategories(NetworkId(5), wide("x"), "nope", "", 1);
            CHECK(!c.result && c.category == 0 && hasWarning("makeMapLocation failed for id=[5], name=[x], cat=[nope], subcat=[], flags=[1]"), "unknown category warning");
            c = PlanetMapManager::resolveMapLocationCategories(NetworkId(5), wide("x"), "city", "", 1);
            CHECK(c.result && c.category == 3 && c.subCategory == 0, "empty sub category is fine");
            c = PlanetMapManager::resolveMapLocationCategories(NetworkId(5), wide("x"), "city", "bogus", 1);
            CHECK(!c.result, "unknown sub category fails");
            // missing table: warning once, everything empty
            provider.files.erase("datatables/player/planet_map_cat.iff");
            PlanetMapManager::resetForTest();
            UtilityDiag::resetRecorded();
            CHECK(PlanetMapManager::findCategory("city") == 0 && hasWarning("Data file datatables/player/planet_map_cat.iff not available."), "missing table warns");
            UtilityDiag::resetRecorded();
            PlanetMapManager::getCityCategory();
            CHECK(UtilityDiag::recordedWarnings().empty(), "no second load attempt");
        }

        // text manager
        {
            std::vector<std::string> cols = { "word", "substring" };
            std::vector<std::string> types = { "s", "i" };
            std::vector<std::vector<std::string> > rows;
            rows.push_back({ "Badword", "0" });
            rows.push_back({ "sub", "1" });
            provider.files["datatables/chat/profanity_filter.iff"] = simpleTable(cols, types, rows);
            TextManager::install();
            static int r = 0;
            r = 0;
            struct R { static int next() { return r++; } };
            TextManager::setRandomSource(&R::next);
            CHECK(TextManager::getCussWordCount() == 2, "two words");
            // filter letters follow rand() % 7: 2 '#', 3 '$', 4 '%', 5 '&', 6 '*', 0 and 1 '@'
            r = 2;
            CHECK(TextManager::filterText(wide("hello BADWORD x")) == wide("hello #$%&*@@ x"), "exact words are masked letter by letter");
            r = 0;
            CHECK(TextManager::filterText(wide("a b.a.d.w.o.r.d c")) == wide("a @.@.#.$.%.&.* c"), "a word hidden by separators matches after removing them: only its letters are masked");
            r = 0;
            CHECK(TextManager::filterText(wide("xxSUBxx and subsub")) == wide("xx@@#xx and $%&*@@"), "sub-string words are masked inside other words, every occurrence");
            CHECK(!TextManager::isAppropriateText(wide("some badword here")) && TextManager::isAppropriateText(wide("clean text")), "isAppropriateText");
            CHECK(!TextManager::isAppropriateText(wide("ba\\#ff0000dword")), "colour codes cannot hide a word");
            TextManager::setRandomSource(nullptr);
            TextManager::remove();
            CHECK(TextManager::getCussWordCount() == 0 && TextManager::filterText(wide("badword")) == wide("badword"), "removed");

            // TextIterator escapes
            TextIterator ti(wide("a\\#ff00ffb\\#.c\\#pent d\\>123e\\@12f\\xg"));
            CHECK(ti.getPrintableText() == wide("abc defxg"), "printable text without escape sequences (a palette entry stops before its space; an unknown escape drops only the backslash)");
            TextIterator t2(wide("ab\\#ff0000cd"));
            t2.getPrintableText();
            t2.insertCurrentColorCodeAtPrintablePosition(1);
            CHECK(t2.getRawText() == wide("a\\#ff0000" "b\\#ff0000cd"), "the remembered colour code is inserted before the second printable unit");
            TextIterator t3(wide("\\#ff0000xy"));
            t3.insertTextAtFirstPrintablePosition(wide("<"));
            CHECK(t3.getRawText() == wide("\\#ff0000<xy"), "insert at the first printable position goes after the leading escapes");
        }

        // quests
        {
            provider.files["misc/quest_crc_string_table.iff"] = crcStringTableFile({ "quest_a", "quest_b", "quest_missing" });
            std::vector<std::string> sc = { "JOURNAL_ENTRY_TITLE", "JOURNAL_ENTRY_DESCRIPTION", "PREREQUISITE_QUESTS", "EXCLUSION_QUESTS", "ALLOW_REPEATS", "CATEGORY" };
            std::vector<std::string> st = { "s", "s", "s", "s", "i", "s" };
            std::vector<std::vector<std::string> > rows;
            rows.push_back({ "@quest/q_a:title", "@quest/q_a:desc", "quest_b,quest_a", "", "1", "@quest/cat:main" });
            provider.files["datatables/questlist/quest_a.iff"] = simpleTable(sc, st, rows);
            std::vector<std::string> sc2 = sc; sc2.push_back("COMPLETE_WHEN_TASKS_COMPLETE");
            std::vector<std::string> st2 = st; st2.push_back("i");
            rows.clear();
            rows.push_back({ "", "", "", "quest_a", "0", "", "1" });
            provider.files["datatables/questlist/quest_b.iff"] = simpleTable(sc2, st2, rows);
            std::vector<std::string> tc = { "PREREQUISITE_TASKS", "EXCLUSION_TASKS", "ATTACH_SCRIPT", "JOURNAL_ENTRY_TITLE", "JOURNAL_ENTRY_DESCRIPTION", "TASKS_ON_COMPLETE", "TASKS_ON_FAIL", "TARGET", "PARAMETER", "IS_VISIBLE", "SHOW_SYSTEM_MESSAGES", "ALLOW_REPEATS" };
            std::vector<std::string> tt = { "s", "s", "s", "s", "s", "s", "s", "s", "s", "i", "i", "i" };
            rows.clear();
            rows.push_back({ "", "", "script.a", "@q:t0", "@q:d0", "1,2", "3", "tgt", "par", "1", "0", "1" });
            rows.push_back({ "0", "5,6x", "", "", "", "", "", "", "", "0", "1", "0" });
            provider.files["datatables/questtask/quest_a.iff"] = simpleTable(tc, tt, rows);
            provider.files["datatables/questtask/quest_b.iff"] = simpleTable(tc, tt, std::vector<std::vector<std::string> >());
            // quest_missing has no tables at all: it exists but has no data (the questlist table is optional)
            QuestManager::install();
            CHECK(QuestManager::getNumberOfQuests() == 3, "all listed quests are created eagerly");
            const Quest *a = QuestManager::getQuest(std::string("quest_a"));
            const Quest *b = QuestManager::getQuest(CrcString::rawCrc("quest_b"));
            const Quest *m = QuestManager::getQuest(std::string("quest_missing"));
            CHECK(a && b && m && QuestManager::getQuest(std::string("Quest_A")) == a && !QuestManager::getQuest(std::string("nope")), "lookups by name (case-insensitive via normalisation) and crc");
            CHECK(QuestManager::getQuestName(CrcString::rawCrc("quest_b")) == "quest_b" && QuestManager::getQuestName(1).empty(), "getQuestName");
            if (a && b && m)
            {
                CHECK(a->getJournalEntryTitle() == StringId("@quest/q_a:title") && a->isRepeatable() && a->getCategory() == StringId("quest/cat", "main"), "quest_a data");
                // PREREQUISITE_QUESTS "quest_b,quest_a": the original hashes every non-final segment WITHOUT its last character
                CHECK(a->getPrerequisiteQuests().size() == 2 && a->getPrerequisiteQuests()[0] == CrcString::rawCrc("quest_") && a->getPrerequisiteQuests()[1] == CrcString::rawCrc("quest_a"),
                      "prerequisite list: the off-by-one of the original is reproduced");
                CHECK(b->getExclusionQuests().size() == 1 && b->getExclusionQuests()[0] == CrcString::rawCrc("quest_a") && b->getCompleteQuestWhenTasksComplete() && !a->getCompleteQuestWhenTasksComplete(), "quest_b");
                CHECK(a->getNumberOfTasks() == 2 && b->getNumberOfTasks() == 0 && m->getNumberOfTasks() == 0 && a->getTask(2) == nullptr && a->getTask(-1) == nullptr, "task counts");
                const QuestTask *t0 = a->getTask(0), *t1 = a->getTask(1);
                CHECK(t0 && t1 && t0->getAttachScript() == "script.a" && t0->getTasksOnComplete() == std::vector<int>({ 1, 2 }) && t0->getTasksOnFail() == std::vector<int>({ 3 }) && t0->isVisible() && t0->isRepeatable() && !t0->showSystemMessages(), "task 0");
                CHECK(t1->getPrerequisiteTasks() == std::vector<int>({ 0 }) && t1->getExclusionTasks() == std::vector<int>({ 5, 6 }) && !t1->isVisible() && t1->showSystemMessages() && t1->getMusicOnActivate().empty(), "task 1 (atoi stops at the x)");
                CHECK(&t0->getQuest() == a && t0->getId() == 0 && t1->getId() == 1, "task owner / ids");
            }
            QuestManager::reloadQuests();
            CHECK(QuestManager::getNumberOfQuests() == 3 && QuestManager::getQuest(std::string("quest_a")) != nullptr, "reload");
            QuestManager::remove();
            CHECK(QuestManager::getNumberOfQuests() == 0 && QuestManager::getQuest(CrcString::rawCrc("quest_a")) == nullptr, "remove deletes every quest");
        }
        UtilityDiag::setRecording(false);
    }

    // ------------------------------------------------------------------------------------------------------------------
    void testSui()
    {
        printf("-- SuiCommand / SuiPageData behaviour\n");
        UtilityDiag::setRecording(true);
        SuiPageData page(12, "Script.page");
        SuiCommand add(SuiCommand::SCT_addChildWidget, "root");
        add.initAddChildWidget("Button", "btn");
        CHECK(page.addCommand(add) && page.getCommands().size() == 1, "addCommand");
        std::string t, n;
        add.getAddChildWidget(t, n);
        CHECK(t == "Button" && n == "btn" && add.getTargetWidget() == "root", "getAddChildWidget");
        CHECK(page.subscribeToEvent(1, "btn", "cbA"), "first subscription is new");
        CHECK(!page.subscribeToEvent(1, "btn", "cbB"), "second subscription to the same event/widget only changes the callback");
        int ev = 0; std::string cb;
        page.findSubscribeToEventCommand(1, "btn")->getSubscribeToEventCallback(ev, cb);
        CHECK(ev == 1 && cb == "cbB", "callback replaced");
        page.subscribeToPropertyForEvent(1, "btn", "other", "Text");
        page.subscribeToPropertyForEvent(8, "txt", "txt", "LocalText");
        SuiCommand::WidgetPropertyVector props;
        page.findSubscribeToEventCommand(1, "btn")->getPropertySubscriptionsForEvent(props);
        CHECK(props.size() == 1 && props[0].widgetName == "other" && props[0].propertyName == "Text", "property subscription pairs");
        UtilityDiag::resetRecorded();
        SuiCommand dup(SuiCommand::SCT_subscribeToEvent, "btn");
        dup.initSubscribeToEvent(1, "x");
        CHECK(!page.addCommand(dup) && hasWarning("duplicate SCT_subscribeToEvent command.  Type=[1], target=[btn]"), "duplicate subscription is refused with a warning");
        CHECK(page.findSubscribeToEventCommandByIndex(0) == page.findSubscribeToEventCommand(1, "btn") && page.findSubscribeToEventCommandByIndex(1) == page.findSubscribeToEventCommand(8, "txt") && page.findSubscribeToEventCommandByIndex(2) == nullptr, "index lookup counts only subscription commands");

        SuiPageData update;
        CHECK(page.getPageUpdate(0, update) && update.getCommands().size() == 1 && update.getCommands()[0].getType() == SuiCommand::SCT_addChildWidget, "page update drops subscription commands");
        CHECK(!page.getPageUpdate(-1, update) && !page.getPageUpdate(3, update) && page.getPageUpdate(2, update) && update.getCommands().empty(), "page update index range");

        page.setAssociatedObjectIdWithMaxRange(NetworkId(99), 12.5f);
        Archive::ByteStream bs;
        Archive::put(bs, page);
        Archive::ReadIterator ri(bs);
        SuiPageData back;
        Archive::get(ri, back);
        CHECK(ri.getSize() == 0 && back == page && back.getAssociatedObjectId().getValue() == 99 && back.getMaxRangeFromObject() == 12.5f, "page round trip");
        // too short parameter lists warn and leave the outputs alone
        UtilityDiag::resetRecorded();
        SuiCommand shortCmd(SuiCommand::SCT_setProperty, "w");
        std::string pn = "keep"; Unicode::String pv = wide("keep");
        shortCmd.getSetProperty(pn, pv);
        CHECK(pn == "keep" && hasWarning("getSetProperty() invalid number of narrow parameters [1] for type [3]"), "getSetProperty on an uninitialised command");
        UtilityDiag::resetRecorded();
        shortCmd.modifyEventCallback("c");
        CHECK(hasWarning("modifyEventCallback on uninitialized callback for widget [w]"), "modifyEventCallback warning");
        UtilityDiag::setRecording(false);
    }

    void testAttributes()
    {
        printf("-- SharedObjectAttributes\n");
        CHECK(SharedObjectAttributes::AllNamesCount == 118, "118 names");
        std::set<std::string> uniq;
        for (size_t i = 0; i < SharedObjectAttributes::AllNamesCount; ++i) uniq.insert(SharedObjectAttributes::AllNames[i]);
        CHECK(uniq.size() == 118, "names are unique");
        CHECK(SharedObjectAttributes::armorRating == "armorRating" && SharedObjectAttributes::StringTables::Name == "obj_attr_n", "values");
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    DataTableManager::install(true);               // cell pools of every DataTable
    PerThreadData::install();                       // the exit chain of the managers lives in the per-thread data
    LayeredProvider provider;
    IffSource::setProvider(&provider);
    ObjectTemplateSupport::setFileOpener([&provider](const std::string &n, std::vector<uint8_t> &out) { return provider.read(n, out); });
    provider.files["misc/planet_crc_string_table.iff"] = crcStringTableFile({ "tatooine", "naboo" });

    // an exception escaping a test (e.g. a Fatal() of the library) is a failure, not a crash
#define RUN_TEST(call) try { call; } catch (const std::exception &e) { ++g_fail; printf("FAIL: exception escaped %s: %s\n", #call, e.what()); }
    RUN_TEST(testOutOfBand());
    RUN_TEST(testWaypoint());
    RUN_TEST(testGameScheduler());
    RUN_TEST(testSyntheticManagers(provider));
    RUN_TEST(testSui());
    RUN_TEST(testAttributes());
#undef RUN_TEST

    printf("\npackaging_unit_test: %d checks passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
