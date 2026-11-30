// cuitext_unit_test.cpp -- behaviour of CuiStringVariablesManager / CuiStringGrammarManager on synthetic string tables.  The expected values are derived by
// hand.
#include "AbstractFile.h"
#include "CuiGameColorManager.h"
#include "CuiStringGrammarManager.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "LocalizationManager.h"
#include "LocalizedString.h"
#include "StringId.h"
#include "TestHarness.h"
#include "TreeFileFactory.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

typedef Unicode::String UStr;

namespace
{
    UStr W(const std::string &s) { return Unicode::narrowToWide(s); }

    void put32(std::vector<uint8_t> &v, uint32_t x)
    {
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<uint8_t>(x >> (8 * i)));
    }
    struct Entry { uint32_t id; std::string text; std::string name; };
    std::vector<uint8_t> makeStf(const std::vector<Entry> &entries)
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

    std::vector<std::string> g_warnings;
    void warnSink(int, const char *text)
    {
        std::string t = text;
        const size_t p = t.find(": ");
        const size_t q = p == std::string::npos ? std::string::npos : t.find(": ", p + 2);   // "unknown location : WARNING <crc>: msg"
        std::string msg = q == std::string::npos ? t : t.substr(q + 2);
        while (!msg.empty() && (msg.back() == 10 || msg.back() == 13))
            msg.pop_back();
        g_warnings.push_back(msg);
        if (std::getenv("SWG_TRACE_WARN"))
            std::printf("warn raw: [%s]\n", text);
    }

    struct Obj { bool creature; int gender; std::string name, species, type, title; bool player; };
    std::map<uintptr_t, Obj> g_obj;
    uintptr_t g_player = 0;

    class Host : public CuiStringVariablesManager::Host, public CuiStringGrammarManager::Host
    {
    public:
        const void *asCreature(const void *o) override { return g_obj[reinterpret_cast<uintptr_t>(o)].creature ? o : nullptr; }
        UStr getLocalizedName(const void *o) override { return W(g_obj[reinterpret_cast<uintptr_t>(o)].name); }
        int getCreatureGender(const void *o) override { return g_obj[reinterpret_cast<uintptr_t>(o)].gender; }
        UStr getSpeciesString(const void *o) override { return W(g_obj[reinterpret_cast<uintptr_t>(o)].species); }
        UStr getGameObjectTypeName(const void *o) override { return W(g_obj[reinterpret_cast<uintptr_t>(o)].type); }
        bool getPlayerTitle(const void *o, UStr &t) override
        {
            const Obj &x = g_obj[reinterpret_cast<uintptr_t>(o)];
            if (!x.player)
                return false;
            t = W(x.title);
            return true;
        }
        const void *getClientPlayer() override { return reinterpret_cast<const void *>(g_player); }
    };

    void *H(uintptr_t h) { return reinterpret_cast<void *>(h); }

    UStr run(const std::string &encoded, uintptr_t s, uintptr_t t, uintptr_t o, const std::string &sn = "", const std::string &tn = "", const std::string &on = "",
             int di = 0, float df = 0.0f)
    {
        CuiStringVariablesData d;
        d.source = H(s);
        d.target = H(t);
        d.other = H(o);
        d.sourceName = W(sn);
        d.targetName = W(tn);
        d.otherName = W(on);
        d.digit_i = di;
        d.digit_f = df;
        UStr r = W("junk");
        CuiStringVariablesManager::process(W(encoded), d, r);
        return r;
    }
    std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }

    void install(bool grammar, bool full)
    {
        MemoryFileFactory *f = new MemoryFileFactory;
        if (grammar)
        {
            std::vector<Entry> e;
            e.push_back({ 3, "it\nhim\nher", "pronoun_objective" });
            if (full)
            {
                e.push_back({ 4, "it\nhe\nshe", "pronoun_subjective" });
                e.push_back({ 5, "its\nhis\nhers", "pronoun_possessive" });
            }
            f->add("string/en/grammar.stf", makeStf(e));
        }
        std::vector<Entry> sg;
        std::string lines;
        for (int i = 0; i < 44; ++i)
            lines += (i ? "\n" : "") + std::string(i == 6 ? "~no" : "line") + std::to_string(i);
        sg.push_back({ 1, lines, "all" });
        sg.push_back({ 2, "only zero", "short" });
        std::string tildes;
        for (int i = 0; i < 44; ++i)
            tildes += (i ? "\n" : "") + std::string("~") + std::to_string(i);
        sg.push_back({ 3, tildes, "tilde" });
        f->add("string/en/social.stf", makeStf(sg));
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
        CuiStringVariablesManager::resetPronounCache();
    }
    void uninstall() { LocalizationManager::remove(); }

    void testVariables()
    {
        using M = CuiStringVariablesManager;
        CHECK_EQ(M::findVariable('T'), M::V_name);
        CHECK_EQ(M::findVariable('N'), M::V_shortName);
        CHECK_EQ(M::findVariable('S'), M::V_personalSubjectivePronoun);
        CHECK_EQ(M::findVariable('O'), M::V_personalObjectivePronoun);
        CHECK_EQ(M::findVariable('P'), M::V_possessivePronoun);
        CHECK_EQ(M::findVariable('F'), M::V_faction);
        CHECK_EQ(M::findVariable('R'), M::V_species);
        CHECK_EQ(M::findVariable('H'), M::V_honorific);
        CHECK_EQ(M::findVariable('M'), M::V_militaryRank);
        CHECK_EQ(M::findVariable('K'), M::V_title);
        CHECK_EQ(M::findVariable('D'), M::V_digit);
        CHECK_EQ(M::findVariable('U'), M::V_none);
        CHECK_EQ(M::findVariable('Z'), M::V_none);
        CHECK_EQ(M::findVariable('t'), M::V_none);
    }

    void testProcess()
    {
        g_obj.clear();
        g_obj[0x10] = { true, 0, "Bob Smith", "Human", "Creature", "Master", true };    // male creature
        g_obj[0x20] = { true, 1, "Ann Lee", "Wookiee", "Creature", "", false };         // female, no player object
        g_obj[0x30] = { false, 0, "A Rock", "", "Static thing", "", false };            // not a creature
        g_obj[0x40] = { true, 2, "  Lead", "Droid", "Creature", "X", true };            // neuter (gender 2), name with leading blanks

        install(true, true);
        g_warnings.clear();

        // names
        CHECK_EQ(N(run("%TU", 0x10, 0, 0)), std::string("Bob Smith"));
        CHECK_EQ(N(run("%TT is here", 0, 0x20, 0)), std::string("Ann Lee is here"));
        CHECK_EQ(N(run("a%TOb", 0, 0, 0x30)), std::string("aA Rockb"));
        CHECK_EQ(N(run("%TU", 0, 0, 0, "OverrideName")), std::string("OverrideName"));
        CHECK_EQ(N(run("%TU", 0x10, 0, 0, "OverrideName")), std::string("Bob Smith"));   // the object wins
        CHECK_EQ(N(run("%NU", 0x10, 0, 0)), std::string("Bob"));                           // first token
        CHECK_EQ(N(run("%NT", 0, 0, 0, "", "Zed Q")), std::string("Zed"));
        CHECK(g_warnings.empty());
        CHECK_EQ(N(run("%NU", 0x40, 0, 0)), std::string("Lead"));                          // leading whitespace skipped by the tokenizer
        // a name that cannot be tokenized
        g_warnings.clear();
        CHECK_EQ(N(run("<%NU>", 0, 0, 0, "   ")), std::string("<>"));                      // a blank name is not empty -> proceeds; no token, nothing appended
        CHECK_EQ(g_warnings.size(), size_t(1));
        CHECK_EQ(g_warnings[0], std::string("bad tokenizing name    "));
        g_warnings.clear();

        // no participant and no name: the code stays
        CHECK_EQ(N(run("x %TU y", 0, 0, 0)), std::string("x %TU y"));
        CHECK_EQ(N(run("x %SU y", 0, 0, 0)), std::string("x %SU y"));

        // pronouns by gender: male, female and neuter/non-creature
        CHECK_EQ(N(run("%SU/%OU/%PU", 0x10, 0, 0)), std::string("he/him/his"));
        CHECK_EQ(N(run("%SU/%OU/%PU", 0x20, 0, 0)), std::string("she/her/hers"));
        CHECK_EQ(N(run("%SU/%OU/%PU", 0x40, 0, 0)), std::string("it/it/its"));
        CHECK_EQ(N(run("%SU/%OU/%PU", 0x30, 0, 0)), std::string("it/it/its"));
        CHECK_EQ(N(run("%ST", 0, 0x20, 0)), std::string("she"));

        // species: creature -> species string, other object -> its game object type name, absent -> nothing
        CHECK_EQ(N(run("[%RU]", 0x10, 0, 0)), std::string("[Human]"));
        CHECK_EQ(N(run("[%RU]", 0x30, 0, 0)), std::string("[Static thing]"));
        CHECK_EQ(N(run("[%RU]", 0, 0, 0, "Named")), std::string("[]"));
        // title: only a creature with a PlayerObject
        CHECK_EQ(N(run("[%KU]", 0x10, 0, 0)), std::string("[Master]"));
        CHECK_EQ(N(run("[%KU]", 0x20, 0, 0)), std::string("[]"));
        CHECK_EQ(N(run("[%KU]", 0x30, 0, 0)), std::string("[]"));
        // faction / honorific / rank print nothing
        CHECK_EQ(N(run("[%FU%HU%MU]", 0x10, 0, 0)), std::string("[]"));

        // digits (no participant needed)
        CHECK_EQ(N(run("%DI", 0, 0, 0, "", "", "", 1234, 0.0f)), std::string("1234"));
        CHECK_EQ(N(run("%DI items", 0, 0, 0, "", "", "", -5, 0.0f)), std::string("-5 items"));
        CHECK_EQ(N(run("%DF", 0, 0, 0, "", "", "", 0, 2.5f)), std::string("2.50"));
        g_warnings.clear();
        CHECK_EQ(N(run("%DX", 0, 0, 0)), std::string("%DX"));
        CHECK_EQ(g_warnings.size(), size_t(1));
        CHECK_EQ(g_warnings[0], std::string("Unknown digit code: 'X'"));

        // invalid codes
        g_warnings.clear();
        CHECK_EQ(N(run("%QU", 0x10, 0, 0)), std::string("%QU"));
        CHECK_EQ(g_warnings.size(), size_t(1));
        CHECK_EQ(g_warnings[0], std::string("CuiStringVariablesManager: Invalid grammar element code 'Q' (in '%QU') for message [%QU]"));
        g_warnings.clear();
        CHECK_EQ(N(run("%TX", 0x10, 0, 0)), std::string("%TX"));
        CHECK_EQ(g_warnings.size(), size_t(1));
        CHECK_EQ(g_warnings[0], std::string("CuiStringVariablesManager: Invalid participant code 'X' (in '%TX') for message [%TX]"));
        g_warnings.clear();
        CHECK_EQ(N(run("%UU", 0x10, 0, 0)), std::string("%UU"));
        CHECK_EQ(g_warnings.size(), size_t(1));

        // literal handling: a '%' with fewer than two characters behind it ends the scan
        CHECK_EQ(N(run("100%", 0x10, 0, 0)), std::string("100%"));
        CHECK_EQ(N(run("100%T", 0x10, 0, 0)), std::string("100%T"));
        CHECK_EQ(N(run("a%TU%TUb", 0x10, 0, 0)), std::string("aBob SmithBob Smithb"));
        CHECK_EQ(N(run("", 0x10, 0, 0)), std::string(""));
        CHECK_EQ(N(run("no vars", 0, 0, 0)), std::string("no vars"));

        uninstall();

        // grammar table missing: warned, text still processed, pronoun codes stay
        install(false, false);
        g_warnings.clear();
        CHECK_EQ(N(run("%TU %SU", 0x10, 0, 0)), std::string("Bob Smith %SU"));
        CHECK(!g_warnings.empty() && g_warnings[0] == "No grammar table");
        uninstall();

        // only the objective pronoun present: the others find nothing and append nothing
        install(true, false);
        g_warnings.clear();
        CHECK_EQ(N(run("[%SU][%OU][%PU]", 0x10, 0, 0)), std::string("[][him][]"));
        CHECK(g_warnings.empty());
        uninstall();
    }

    void testColorManager()
    {
        using C = CuiGameColorManager;
        CHECK(!C::isInstalled());
        CHECK(C::getColorForType(C::T_player) == UIColor(0x00, 0xcc, 0xdd));   // the getter installs
        CHECK(C::isInstalled());
        CHECK(C::getColorForType(C::T_default) == UIColor::white);
        CHECK(C::getColorForType(C::T_groupLeader) == UIColor(0xff, 0x44, 0xcc));
        CHECK(C::getColorForType(C::T_miningAsteroidStatic) == UIColor(0x44, 0xff, 0x44));
        CHECK(C::getColorForType(C::T_miningAsteroidDynamic) == UIColor(0xaa, 0xff, 0xaa));
        CHECK_EQ(C::getRangeModForType(C::T_default), 1.0f);
        CHECK_EQ(C::getRangeModForType(C::T_player), 1.5f);
        CHECK_EQ(C::getRangeModForType(C::T_yourCorpse), 1000.0f);
        CHECK_EQ(C::getRangeModForType(C::T_miningAsteroidDynamic), 4000.0f);
        CHECK_EQ(C::getNameForType(C::T_npc), std::string("npc"));
        CHECK_EQ(C::getNameForType(C::T_miningAsteroidStatic), std::string("miningAsteroidStatic"));
        CHECK_EQ(static_cast<int>(C::T_numTypes), 18);

        C::NameBlinkManager m;
        const NetworkId a(7), b(8);
        CHECK(!m.shouldObjectNameBlink(a));            // not registered
        m.registerObjectToBlink(a);
        CHECK_EQ(m.getSecondsLeft(a), 5.0f);
        CHECK(!m.shouldObjectNameBlink(a));            // fraction 0 -> -0.5
        m.update(0.25f);                               // 4.75: fraction 0.75 -> blinking
        CHECK(m.shouldObjectNameBlink(a));
        m.registerObjectToBlink(a);                    // keeps the remaining time
        CHECK_EQ(m.getSecondsLeft(a), 4.75f);
        m.update(0.5f);                                // 4.25: fraction 0.25 -> dark
        CHECK(!m.shouldObjectNameBlink(a));
        m.registerObjectToBlink(b);
        CHECK_EQ(m.size(), size_t(2));
        m.update(4.5f);                                // a: -0.25 erased; b: 0.5 stays
        CHECK_EQ(m.size(), size_t(1));
        CHECK_EQ(m.getSecondsLeft(a), -1.0f);
        CHECK_EQ(m.getSecondsLeft(b), 0.5f);
    }

    void testGrammar()
    {
        g_obj.clear();
        install(true, true);
        Host host;
        CuiStringGrammarManager::setHost(&host);
        g_warnings.clear();

        UStr out = W("keep");
        // no client player yet: false, text untouched
        g_player = 0;
        CHECK(!CuiStringGrammarManager::getRawMessage(StringId("social", "all"), H(1), H(2), out));
        CHECK_EQ(N(out), std::string("keep"));
        CHECK_EQ(g_warnings.size(), size_t(1));   // the entry exists but the lookup failed
        g_warnings.clear();

        // source == player, no target: the first descriptor { first, male, none } is row 1 -> line 6, which starts with '~' (rejected); the object then
        // falls back to neuter: { first, neuter, none } is row 0 -> line 5
        g_player = 1;
        CHECK(CuiStringGrammarManager::getRawMessage(StringId("social", "all"), H(1), H(0), out));
        CHECK_EQ(N(out), std::string("line5"));
        CHECK(g_warnings.empty());

        // every candidate line starts with '~': the fallbacks run out -> both warnings, false
        CHECK(!CuiStringGrammarManager::getRawMessage(StringId("social", "tilde"), H(1), H(0), out));
        CHECK_EQ(g_warnings.size(), size_t(2));
        CHECK_EQ(g_warnings[0], std::string("CuiStringGrammarManager:: No string or fallbacks for grammar entry ~0. for first POV object=Neuter, subject=None, original object=Male, subject=None"));
        CHECK_EQ(g_warnings[1], std::string("CuiStringGrammarManager:: raw message retrieval failed for social:tilde."));
        g_warnings.clear();

        // third person, target male: { third, male, male } and { third, male, neuter } have no row; the object then falls back: { third, neuter, neuter } -> line 26
        CHECK(CuiStringGrammarManager::getRawMessage(StringId("social", "all"), H(7), H(8), out));
        CHECK_EQ(N(out), std::string("line26"));

        // second person (target is the player): { second, male, male } -> { second, male, neuter } -> { second, neuter, neuter } = line 35
        g_player = 8;
        CHECK(CuiStringGrammarManager::getRawMessage(StringId("social", "all"), H(7), H(8), out));
        CHECK_EQ(N(out), std::string("line35"));

        // first person, target == source ("self"): { first, male, self } is row 7 -> line 12
        g_player = 7;
        CHECK(CuiStringGrammarManager::getRawMessage(StringId("social", "all"), H(7), H(7), out));
        CHECK_EQ(N(out), std::string("line12"));

        // a short entry: the mapped line index is past the end -> the whole string, which does not start with '~'
        CHECK(CuiStringGrammarManager::getRawMessage(StringId("social", "short"), H(7), H(7), out));
        CHECK_EQ(N(out), std::string("only zero"));

        // missing entry / table
        g_warnings.clear();
        CHECK(!CuiStringGrammarManager::getRawMessage(StringId("social", "missing"), H(7), H(7), out));
        CHECK_EQ(g_warnings.size(), size_t(1));
        CHECK_EQ(g_warnings[0], std::string("CuiStringGrammarManager:: No string entry in table for grammar entry social:missing."));
        g_warnings.clear();
        CHECK(!CuiStringGrammarManager::getRawMessage(StringId("nosuchtable", "x"), H(7), H(7), out));
        CHECK_EQ(g_warnings.size(), size_t(1));
        CHECK_EQ(g_warnings[0], std::string("CuiStringGrammarManager:: No string table for grammar entry nosuchtable:x."));

        CuiStringGrammarManager::setHost(nullptr);
        uninstall();
    }
}

int main()
{
    FoundationDebug::setReportSink(&warnSink);
    Host host;
    CuiStringVariablesManager::setHost(&host);
    testVariables();
    testProcess();
    testGrammar();
    testColorManager();
    std::printf("cuitext_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
