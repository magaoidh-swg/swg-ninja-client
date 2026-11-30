// localization_unit_test.cpp -- behaviour tests of StringId / LocalizedString / LocalizedStringTable / LocalizationManager on
// synthetic .stf data. Expected values follow the behaviour of the original client.
#include "LocalizationManager.h"
#include "LocalizedStringTable.h"
#include "StringId.h"
#include "TestHarness.h"
#include "TreeFileFactory.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using Unicode::String;

static String W(const char *s)
{
    String r;
    for (; *s; ++s)
        r.push_back(static_cast<unsigned char>(*s));
    return r;
}

static void put32(std::vector<uint8_t> &v, uint32_t x)
{
    for (int i = 0; i < 4; ++i)
        v.push_back(static_cast<uint8_t>(x >> (8 * i)));
}

struct Entry
{
    uint32_t id;
    uint32_t crc;
    String text;
    std::string name;
};

// builds a .stf image: magic 0xABCD, version byte, nextUniqueId, count, strings, names
static std::vector<uint8_t> makeStf(int version, uint32_t nextId, const std::vector<Entry> &entries)
{
    std::vector<uint8_t> v;
    put32(v, 0xabcd);
    v.push_back(static_cast<uint8_t>(version));
    put32(v, nextId);
    put32(v, static_cast<uint32_t>(entries.size()));
    for (size_t i = 0; i < entries.size(); ++i)
    {
        put32(v, entries[i].id);
        put32(v, entries[i].crc);
        put32(v, static_cast<uint32_t>(entries[i].text.size()));
        for (size_t k = 0; k < entries[i].text.size(); ++k)
        {
            v.push_back(static_cast<uint8_t>(entries[i].text[k] & 0xff));
            v.push_back(static_cast<uint8_t>(entries[i].text[k] >> 8));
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

static void testStringId()
{
    // canonical forms
    StringId a("@city_name:corellia");
    CHECK_EQ(a.getTable(), std::string("city_name"));
    CHECK_EQ(a.getText(), std::string("corellia"));
    CHECK_EQ(a.getTextIndex(), 0ul);
    StringId b("ui:123abc");
    CHECK_EQ(b.getTable(), std::string("ui"));
    CHECK(b.getText().empty());
    CHECK_EQ(b.getTextIndex(), 123ul);
    StringId c("justtext");
    CHECK(c.getTable().empty());
    CHECK_EQ(c.getText(), std::string("justtext"));
    StringId d("tbl:");
    CHECK_EQ(d.getTable(), std::string("tbl"));
    CHECK(d.getText().empty());
    CHECK_EQ(d.getTextIndex(), 0ul);
    StringId e("a:b:c");
    CHECK_EQ(e.getTable(), std::string("a"));
    CHECK_EQ(e.getText(), std::string("b:c"));
    StringId f("@@x:y");   // only ONE leading '@' is removed
    CHECK_EQ(f.getTable(), std::string("@x"));

    CHECK(a.isValid() && !a.isInvalid());
    CHECK(c.isInvalid());                 // empty table
    CHECK(d.isInvalid());                 // no text, no index
    CHECK(b.isValid());                   // index only
    CHECK_EQ(a.getCanonicalRepresentation(), std::string("city_name:corellia"));
    CHECK_EQ(a.getDebugString(), std::string("city_name:corellia"));
    CHECK(StringId() .isInvalid());

    StringId g("t:x");
    g.setTextIndex(7);
    CHECK_EQ(g.getTextIndex(), 7ul);
    g.setText("y");
    CHECK_EQ(g.getTextIndex(), 0ul);
    g.setTextIndex(9);
    g.setTable("u");
    CHECK_EQ(g.getTextIndex(), 0ul);
    g.clear();
    CHECK(g.getTable().empty() && g.getText().empty());

    // comparison: the index only matters when the text is empty
    StringId h1("t", 5ul), h2("t", 6ul), h3("t", "x"), h4("t", "x");
    CHECK(h1 != h2);
    CHECK(h3 == h4);
    h3.setTextIndex(99);
    CHECK(h3 == h4);
    CHECK(h1 < h2);
    CHECK(!(h2 < h1));
    CHECK_EQ(h1 - h2, 1);
    CHECK_EQ(h3 - h4, 0);
}

static void testLocalizedString()
{
    // CRC of the UTF-16 bytes, MSB-first CRC-32 (init/xor 0xFFFFFFFF); empty -> 0xFFFFFFFF
    LocalizedString empty(1, String());
    CHECK_EQ(empty.getCrc(), 0xFFFFFFFFul);
    const unsigned char abc[] = { 'a', 0, 'b', 0, 'c', 0 };
    LocalizedString s(2, W("abc"));
    CHECK_EQ(s.getCrc(), LocalizedString::generateCrc(abc, sizeof(abc)));
    // the classic "123456789" check value of this CRC variant (CRC-32/MPEG-2 complemented = CRC-32/BZIP2) is 0xFC891918
    CHECK_EQ(LocalizedString::generateCrc("123456789", 9), 0xFC891918ul);

    // line starts: a '\n' at index 0 is never counted (search begins at pos + 1)
    LocalizedString l1(3, W("one\ntwo\nthree"));
    CHECK_EQ(l1.getNumLines(), static_cast<size_t>(3));
    CHECK(l1.getStringLine(0) == W("one"));
    CHECK(l1.getStringLine(1) == W("two"));
    CHECK(l1.getStringLine(2) == W("three"));
    LocalizedString l2(4, W("\nabc"));
    CHECK_EQ(l2.getNumLines(), static_cast<size_t>(1));
    LocalizedString l3(5, W("a"));
    CHECK_EQ(l3.getNumLines(), static_cast<size_t>(1));
    CHECK(l3.getStringLine(7) == W("a"));
}

static void testTable()
{
    std::vector<Entry> entries(3);
    entries[0].id = 1; entries[0].crc = 0x11111111; entries[0].text = W("Hello"); entries[0].name = "greeting";
    entries[1].id = 7; entries[1].crc = 0x22222222; entries[1].text = W("World\nline2"); entries[1].name = "world_name";
    entries[2].id = 3; entries[2].crc = 0x33333333; entries[2].text = String(); entries[2].name = "empty_one";

    for (int version = 0; version <= 1; ++version)
    {
        MemoryFileFactory factory;
        factory.add("string/en/t.stf", makeStf(version, 5, entries));
        LocalizedStringTable *t = LocalizedStringTable::load(factory, "string/en/t.stf");
        CHECK(t != 0);
        if (!t)
            continue;
        CHECK_EQ(static_cast<int>(t->getVersion()), version);
        CHECK_EQ(t->getMap().size(), static_cast<size_t>(3));
        CHECK_EQ(t->getNameMap().size(), static_cast<size_t>(3));
        CHECK_EQ(t->getFileName(), std::string("string/en/t.stf"));
        CHECK(t->getLocalizedString(std::string("greeting")) != 0);
        CHECK(t->getLocalizedString(std::string("greeting"))->getString() == W("Hello"));
        CHECK_EQ(t->getIdByName("world_name"), 7ul);
        CHECK_EQ(t->getIdByName("missing"), 0ul);
        CHECK(t->getLocalizedString(std::string("missing")) == 0);
        CHECK(t->getLocalizedString(7ul) != 0);
        CHECK_EQ(t->getLocalizedString(7ul)->getNumLines(), static_cast<size_t>(2));
        // version 1 keeps the source CRC from the file, version 0 ignores it
        CHECK_EQ(t->getLocalizedString(1ul)->getSourceCrc(), version == 1 ? 0x11111111ul : LocalizedString::nullCrc);
        std::string full;
        CHECK_EQ(t->getIdByAbbrev("WORLD", full), 7ul);
        CHECK_EQ(full, std::string("world_name"));
        CHECK_EQ(t->getIdByAbbrevNocase("WORLD", full), 7ul);
        CHECK(t->getStringNameByIdSlowly(3) != 0 && *t->getStringNameByIdSlowly(3) == "empty_one");
        CHECK(t->getStringNameByIdSlowly(99) == 0);
        delete t;
    }

    MemoryFileFactory factory;
    // failure modes
    std::vector<uint8_t> good = makeStf(1, 5, entries);
    {   // bad magic
        std::vector<uint8_t> bad = good; bad[0] = 0x00;
        factory.add("bad_magic.stf", bad);
        CHECK(LocalizedStringTable::load(factory, "bad_magic.stf") == 0);
    }
    {   // unsupported version
        std::vector<uint8_t> bad = good; bad[4] = 2;
        factory.add("bad_version.stf", bad);
        CHECK(LocalizedStringTable::load(factory, "bad_version.stf") == 0);
    }
    {   // truncated anywhere
        int accepted = 0;
        for (size_t cut = 0; cut < good.size(); ++cut)
        {
            std::vector<uint8_t> part(good.begin(), good.begin() + static_cast<long>(cut));
            MemoryFileFactory f2;
            f2.add("p.stf", part);
            LocalizedStringTable *t = LocalizedStringTable::load(f2, "p.stf");
            if (t) { ++accepted; delete t; }
        }
        CHECK_EQ(accepted, 0);
    }
    {   // duplicate string id fails the load
        std::vector<Entry> dup = entries;
        dup[1].id = 1;
        factory.add("dup.stf", makeStf(1, 5, dup));
        CHECK(LocalizedStringTable::load(factory, "dup.stf") == 0);
    }
    {   // duplicate name fails the load
        std::vector<Entry> dup = entries;
        dup[1].name = "greeting";
        factory.add("dupn.stf", makeStf(1, 5, dup));
        CHECK(LocalizedStringTable::load(factory, "dupn.stf") == 0);
    }
    {   // a huge string length in a tiny file must fail cleanly
        std::vector<uint8_t> v;
        put32(v, 0xabcd); v.push_back(1); put32(v, 1); put32(v, 1); put32(v, 1); put32(v, 0); put32(v, 0xFFFFFFF0u);
        factory.add("huge.stf", v);
        CHECK(LocalizedStringTable::load(factory, "huge.stf") == 0);
    }
    CHECK(LocalizedStringTable::load(factory, "does_not_exist.stf") == 0);
}

struct BadCall { std::string id; bool tableMissing; };
static std::vector<BadCall> g_badCalls;
static void badStringHook(const StringId &id, bool tableMissing)
{
    BadCall c;
    c.id = id.getCanonicalRepresentation();
    c.tableMissing = tableMissing;
    g_badCalls.push_back(c);
}

static void testManager()
{
    std::vector<Entry> en(2);
    en[0].id = 1; en[0].crc = 0; en[0].text = W("English one"); en[0].name = "one";
    en[1].id = 2; en[1].crc = 0; en[1].text = W("English two"); en[1].name = "two";
    std::vector<Entry> de(1);
    de[0].id = 1; de[0].crc = 0; de[0].text = W("Deutsch eins"); de[0].name = "one";

    MemoryFileFactory *factory = new MemoryFileFactory;
    factory->add("string/en/menu.stf", makeStf(1, 3, en));
    factory->add("string/de/menu.stf", makeStf(1, 2, de));
    factory->add("string/en/only_en.stf", makeStf(1, 3, en));

    Unicode::UnicodeNarrowStringVector locales;
    locales.push_back("de");
    locales.push_back("en");
    LocalizationManager::install(factory, locales, true, &badStringHook, true);
    CHECK(LocalizationManager::isInstalled());
    CHECK_EQ(LocalizationManager::getManager().getLocaleName(), std::string("de"));
    CHECK_EQ(LocalizationManager::getManager("en").getLocaleName(), std::string("en"));
    CHECK_EQ(LocalizationManager::getManager("zz").getLocaleName(), std::string("de"));   // unknown -> first
    CHECK(!LocalizationManager::getManager().isUsingEnglishLocale());
    CHECK(LocalizationManager::getManager("en").isUsingEnglishLocale());

    // the path prefix globals are overwritten by every manager constructor: the LAST installed locale ("en") wins
    // (the original behaves the same); the German manager therefore also reads string/en/...
    {
        StringId one("menu", "one");
        String out;
        CHECK(one.localize(out));
        CHECK(out == W("English one"));
    }
    CHECK_EQ(factory->openCount(), static_cast<size_t>(1));
    CHECK_EQ(factory->openedNames()[0], std::string("string/en/menu.stf"));

    // cached: no second open; text index is resolved and stored in the (mutable) id
    StringId two("menu", "two");
    CHECK_EQ(two.getTextIndex(), 0ul);
    String out2;
    CHECK(two.localize(out2));
    CHECK(out2 == W("English two"));
    CHECK_EQ(two.getTextIndex(), 2ul);
    CHECK_EQ(factory->openCount(), static_cast<size_t>(1));
    // by index
    StringId byIndex("menu", 1ul);
    CHECK(byIndex.localize() == W("English one"));

    // bad name -> "table:[name]" (displayBadStringIds == true); SVC_bad_name and the hook is told "name missing"
    g_badCalls.clear();
    StringId missing("menu", "nope");
    String bad;
    CHECK(!missing.localize(bad));
    CHECK(bad == W("menu:[nope]") || bad == W("menu:[nope]menu:[nope]"));
    CHECK(!g_badCalls.empty());
    CHECK(!g_badCalls.back().tableMissing);

    // bad table -> "[table]:name"
    g_badCalls.clear();
    StringId noTable("ghost", "boo");
    String bad2;
    CHECK(!noTable.localize(bad2));
    // non-English manager: the English retry leaves "[ghost]:boo" in the buffer and the outer call appends the same text again
    CHECK(bad2 == W("[ghost]:boo[ghost]:boo"));
    CHECK(!g_badCalls.empty());
    CHECK(g_badCalls.back().tableMissing);

    // decodeString: NUL separated tokens, '@' tokens are localized
    String enc = W("A:");
    enc.push_back(0);
    enc += W("@menu:one");
    enc.push_back(0);
    enc += W(" end");
    CHECK(StringId::decodeString(enc) == W("A:English one end"));
    CHECK(StringId::decodeString(W("@menu:two")) == W("English two"));
    CHECK(StringId::decodeString(W("plain")) == W("plain"));
    CHECK(StringId::decodeString(String()).empty());
    CHECK(StringId::decodeStringId(W("@menu:two")).getText() == "two");

    // purge drops tables only the cache references
    const size_t opensBefore = factory->openCount();
    String cached;
    CHECK(StringId("menu", "one").localize(cached));
    CHECK_EQ(factory->openCount(), opensBefore);   // served from the cache
    LocalizationManager::getManager().purgeUnusedStringTables();
    String again;
    CHECK(StringId("menu", "one").localize(again));
    CHECK(again == W("English one"));
    CHECK_EQ(factory->openCount(), opensBefore + 1);   // reloaded after the purge

    LocalizationManager::remove();
    CHECK(!LocalizationManager::isInstalled());
}

static void testManagerEnglishFallback()
{
    // a German-only install: the German table is missing for "fallback" -> the English retry (string/en/ is NOT used by a
    // single "de" manager because the English prefix global is always "string/en/")
    std::vector<Entry> en(1);
    en[0].id = 1; en[0].crc = 0; en[0].text = W("Only English"); en[0].name = "x";
    std::vector<Entry> de(1);
    de[0].id = 1; de[0].crc = 0; de[0].text = W("Nur Deutsch"); de[0].name = "y";

    MemoryFileFactory *factory = new MemoryFileFactory;
    factory->add("string/en/fallback.stf", makeStf(1, 2, en));
    factory->add("string/de/mixed.stf", makeStf(1, 2, de));
    factory->add("string/en/mixed.stf", makeStf(1, 2, en));

    Unicode::UnicodeNarrowStringVector locales;
    locales.push_back("de");
    LocalizationManager::install(factory, locales, false, 0, true);

    String out;
    CHECK(StringId("fallback", "x").localize(out));
    CHECK(out == W("Only English"));   // table missing in de -> English table used, SVC_ok
    // name exists only in the English table of a table that exists in both
    String out2;
    CHECK(StringId("mixed", "y").localize(out2));
    CHECK(out2 == W("Nur Deutsch"));
    String out3;
    CHECK(StringId("mixed", "x").localize(out3));   // not in de, found in en
    CHECK(out3 == W("Only English"));
    LocalizationManager::remove();
}

int main()
{
    testStringId();
    testLocalizedString();
    testTable();
    testManager();
    testManagerEnglishFallback();
    std::printf("localization_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
