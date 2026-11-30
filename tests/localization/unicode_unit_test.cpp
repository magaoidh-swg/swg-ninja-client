// unicode_unit_test.cpp -- behaviour tests of sharedUnicode. Expected values are derived from the behaviour of the
// original client.
#include "TestHarness.h"
#include "UnicodeUtils.h"
#include "Archive.h"
#include "Unicode.h"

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

static void testConstants()
{
    // the whitespace set of the original client: space, LF, CR, TAB -- no U+3000 in this build
    CHECK_EQ(String(Unicode::whitespace).size(), static_cast<size_t>(4));
    CHECK(String(Unicode::whitespace).find(static_cast<Unicode::unicode_char_t>(0x3000)) == String::npos);
    CHECK_EQ(sizeof(Unicode::unicode_char_t), static_cast<size_t>(2));
}

static void testConversions()
{
    CHECK(Unicode::narrowToWide(std::string("Hello")) == W("Hello"));
    CHECK(Unicode::wideToNarrow(W("Hello")) == "Hello");
    // narrow bytes >= 0x80 are zero-extended, wide units are truncated to 8 bits
    CHECK_EQ(Unicode::narrowToWide(std::string("\xe9"))[0], static_cast<Unicode::unicode_char_t>(0xe9));
    String w;
    w.push_back(0x1234);
    CHECK_EQ(static_cast<unsigned char>(Unicode::wideToNarrow(w)[0]), static_cast<unsigned char>(0x34));

    // UTF-8
    String euro;
    euro.push_back(0x20ac);
    CHECK(Unicode::wideToUTF8(euro) == "\xe2\x82\xac");
    CHECK(Unicode::utf8ToWide(std::string("\xe2\x82\xac")) == euro);
    String e2;
    e2.push_back(0x00e9);
    CHECK(Unicode::wideToUTF8(e2) == "\xc3\xa9");
    CHECK(Unicode::utf8ToWide(std::string("\xc3\xa9")) == e2);
    CHECK(Unicode::UTF8ToUnicode("\xe2\x82\xac") == euro);
    CHECK_EQ(Unicode::utf8Size(euro), 3u);
    CHECK_EQ(Unicode::utf8Size(W("ab")), 2u);

    // UTF16_convertCharToUTF8: boundaries (0x80 is still one byte in this client, 0x81 starts the two byte form)
    char buf[4];
    CHECK_EQ(Unicode::UTF16_convertCharToUTF8(0x80, buf, 4), 1);
    CHECK_EQ(Unicode::UTF16_convertCharToUTF8(0x81, buf, 4), 2);
    CHECK_EQ(Unicode::UTF16_convertCharToUTF8(0x7ff, buf, 4), 2);
    CHECK_EQ(Unicode::UTF16_convertCharToUTF8(0x800, buf, 4), 3);
    CHECK_EQ(Unicode::UTF16_convertCharToUTF8(0x800, buf, 2), 0);
    CHECK_EQ(Unicode::UTF8_charSize("a"), 1);
    CHECK_EQ(Unicode::UTF8_charSize("\xc3"), 2);
    CHECK_EQ(Unicode::UTF8_charSize("\xe2"), 3);
}

static void testCase()
{
    CHECK(Unicode::toLower(W("ABC xyz [@`{")) == W("abc xyz [@`{"));
    CHECK(Unicode::toUpper(W("abc XYZ [@`{")) == W("ABC XYZ [@`{"));
    String hi;
    hi.push_back(0x00c9);   // E acute: the wide helpers are ASCII-only
    CHECK(Unicode::toLower(hi) == hi);
    CHECK(Unicode::toUpper(Unicode::toLower(W("MiXeD"))) == W("MIXED"));
    CHECK(Unicode::toLower(std::string("ABC")) == "abc");
    CHECK(Unicode::toUpper(std::string("abc")) == "ABC");
}

static void testTokens()
{
    size_t end = 0;
    String tok;
    const String s = W("  alpha beta\tgamma");
    CHECK(Unicode::getFirstToken(s, 0, end, tok));
    CHECK(tok == W("alpha"));
    CHECK_EQ(end, static_cast<size_t>(7));
    CHECK(Unicode::getFirstToken(s, end, end, tok));
    CHECK(tok == W("beta"));
    CHECK(Unicode::getFirstToken(s, end, end, tok));
    CHECK(tok == W("gamma"));
    CHECK_EQ(end, String::npos);
    CHECK(!Unicode::getFirstToken(W("   "), 0, end, tok));

    Unicode::UnicodeStringVector v;
    CHECK(Unicode::tokenize(W("  one two  \"three four\" five "), v));
    CHECK_EQ(v.size(), static_cast<size_t>(4));
    CHECK(v[0] == W("one"));
    CHECK(v[2] == W("three four"));
    CHECK(v[3] == W("five"));
    // one leading '/' is removed after trimming; an empty quoted token is kept
    CHECK(Unicode::tokenize(W("/cmd \"\" x"), v));
    CHECK_EQ(v.size(), static_cast<size_t>(3));
    CHECK(v[0] == W("cmd"));
    CHECK(v[1].empty());
    // All-whitespace input: getTrim returns the string UNCHANGED when it holds no character outside the set, so
    // tokenize does not take its "trimmed string is empty" early exit (the only path that returns false) and
    // returns true with no tokens (find_first_not_of(' ') fails at once). The original client behaves the same way.
    CHECK(Unicode::tokenize(W("   "), v));
    CHECK(v.empty());
    CHECK(!Unicode::tokenize(String(), v));
    CHECK(v.empty());

    // tokenPos bookkeeping: the last token that starts at or before tokenPos
    size_t which = 99, ts = 99, te = 99;
    CHECK(Unicode::tokenize(W("aa bb cc"), v, 4, which, ts, te));
    CHECK_EQ(which, static_cast<size_t>(1));
    CHECK_EQ(ts, static_cast<size_t>(3));
    CHECK_EQ(te, static_cast<size_t>(5));

    CHECK_EQ(Unicode::toInt(W("  42xyz")), 42);
    CHECK_EQ(Unicode::toInt(String()), 0);
    CHECK(!Unicode::isUnicode(W("plain")));
    String u = W("a");
    u.push_back(0x100);
    CHECK(Unicode::isUnicode(u));
}

static void testArchive()
{
    Archive::ByteStream bs;
    String s = W("Hi");
    s.push_back(0x20ac);
    Archive::put(bs, s);
    // u32 count + UTF-16LE units
    const uint8_t expect[] = { 3, 0, 0, 0, 'H', 0, 'i', 0, 0xac, 0x20 };
    CHECK_EQ(bs.getSize(), sizeof(expect));
    CHECK(std::memcmp(bs.getBuffer(), expect, sizeof(expect)) == 0);
    Archive::ReadIterator it = bs.begin();
    String back;
    Archive::get(it, back);
    CHECK(back == s);
    CHECK_EQ(it.getSize(), static_cast<size_t>(0));
    // truncated stream: count larger than the data
    const uint8_t bad[] = { 5, 0, 0, 0, 'a', 0 };
    Archive::ReadIterator it2(bad, sizeof(bad));
    bool threw = false;
    try { Archive::get(it2, back); } catch (const Archive::ReadException &) { threw = true; }
    CHECK(threw);
}

int main()
{
    testConstants();
    testConversions();
    testCase();
    testTokens();
    testArchive();
    std::printf("unicode_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
