// foundation_core_test.cpp -- behaviour tests for the sharedFoundation services.
// Expected values are derived from the behaviour of the original and, for the
// CRC/normalisation vectors, from an independent computation with the original CRC table.
#include "TestHarness.h"

#include "ApplicationVersion.h"
#include "Clock.h"
#include "ConfigFile.h"
#include "ConfigSharedFoundation.h"
#include "Crc.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "FloatingPointUnit.h"
#include "MemoryBlockManager.h"
#include "MessageQueue.h"
#include "NetworkId.h"
#include "Os.h"
#include "PerThreadData.h"
#include "PerformanceTimer.h"
#include "SetupSharedFoundation.h"
#include "Watcher.h"

#include <cfloat>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <thread>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// ---------------------------------------------------------------------------------------------------------------------
// Fatal / Warning capture
namespace
{
    std::vector<std::string> g_reports;
    std::vector<std::string> g_fatals;

    void captureReport(int, const char *text) { g_reports.push_back(text); }
    void captureFatal(const char *text) { g_fatals.push_back(text); }

    std::string formatTest(const char *prefix, size_t size, const char *format, ...)
    {
        va_list args;
        va_start(args, format);
        std::string s = FoundationDebug::formatMessage(prefix, size, format, args);
        va_end(args);
        return s;
    }

    char hex8[16];
    const char *crcHex(const char *s)
    {
        std::snprintf(hex8, sizeof(hex8), "%08x", (unsigned)Crc::calculate(s));
        return hex8;
    }
}

static void testFatal()
{
    FoundationDebug::setReportSink(&captureReport);
    FoundationDebug::setFatalHook(&captureFatal);
    FoundationDebug::clearFatalPreamble();
    FoundationDebug::resetWarningCount();

    // "unknown location : <prefix> <raw crc of the FORMAT string, %08x>: <text>\n"
    std::string expected = std::string("unknown location : FATAL ") + crcHex("Hello %d") + ": Hello 5\n";
    CHECK_STR(formatTest("FATAL", 0x8000, "Hello %d", 5).c_str(), expected.c_str());

    // overflow: buffer exhausted -> last two characters become "+\n"
    std::string over = formatTest("FATAL", 40, "abcdefghijkl");
    CHECK_EQ(over.size(), (size_t)39);
    CHECK(over.substr(over.size() - 2) == "+\n");
    // exact fit (message + newline fill the final slot) is clobbered by the marker as well
    std::string head = std::string("unknown location : FATAL ") + crcHex("abc") + ": ";
    std::string fit = formatTest("FATAL", head.size() + 1 + 3 + 1, "abc");
    CHECK_EQ(fit.size(), head.size() + 3 + 1);
    CHECK(fit.substr(fit.size() - 2) == "+\n");
    // one slot of slack: ordinary message + newline
    std::string roomy = formatTest("FATAL", head.size() + 1 + 3 + 2, "abc");
    CHECK(roomy == head + "abc\n");

    // Warning counts and reports with the WARNING prefix; no hook interaction
    Warning("careful %s", "now");
    CHECK_EQ(FoundationDebug::getWarningCount(), 1);
    CHECK(g_reports.size() == 1);
    CHECK(g_reports.back().find("WARNING") != std::string::npos);
    CHECK(g_reports.back().find("careful now\n") != std::string::npos);

    // WarningStrictFatal -> Warning unless strict
    FoundationDebug::setStrict(false);
    WarningStrictFatal("soft %d", 1);
    CHECK_EQ(FoundationDebug::getWarningCount(), 2);
    CHECK(g_fatals.empty());
    FoundationDebug::setStrict(true);
    WarningStrictFatal("hard %d", 2);
    CHECK_EQ(FoundationDebug::getWarningCount(), 2);   // not counted: escalated to Fatal
    CHECK_EQ(g_fatals.size(), (size_t)1);
    CHECK(g_fatals[0].find("FATAL") != std::string::npos && g_fatals[0].find("hard 2") != std::string::npos);
    FoundationDebug::setStrict(false);

    // Fatal with preamble (appends "<program>: <version>\n" before the message)
    g_fatals.clear();
    FoundationDebug::appendFatalPreamble("prog: stage.1\n");
    Fatal("boom %s", "x");
    CHECK_EQ(g_fatals.size(), (size_t)1);
    CHECK(g_fatals[0].compare(0, 14, "prog: stage.1\n") == 0);
    CHECK(g_fatals[0].find("boom x\n") != std::string::npos);
    FoundationDebug::clearFatalPreamble();

    // throw-on-fatal
    FoundationDebug::setFatalHook(nullptr);
    FoundationDebug::setThrowOnFatal(true);
    bool threw = false;
    try { Fatal("thrown"); }
    catch (const FatalException &e) { threw = std::strstr(e.what(), "thrown") != nullptr; }
    CHECK(threw);
    FoundationDebug::setThrowOnFatal(false);
    FoundationDebug::setFatalHook(&captureFatal);
}

// ---------------------------------------------------------------------------------------------------------------------
static void testPerThreadDataAndExitChain()
{
    PerThreadData::install();
    CHECK(PerThreadData::getData() != nullptr);
    CHECK(!ExitChain::isFataling());
    CHECK(!ExitChain::isRunning());

    // another thread has no per-thread data until threadInstall
    bool otherHadData = true, otherInstalled = false;
    std::thread t([&] {
        otherHadData = PerThreadData::getData() != nullptr;
        PerThreadData::threadInstall();
        otherInstalled = PerThreadData::getData() != nullptr && !ExitChain::isFataling();
        PerThreadData::threadRemove();
    });
    t.join();
    CHECK(!otherHadData);
    CHECK(otherInstalled);

    // ordering: descending priority, equal priority -> newest first
    static std::vector<int> order;
    order.clear();
    struct Fn
    {
        static void a() { order.push_back(1); }
        static void b() { order.push_back(2); }
        static void c() { order.push_back(3); }
        static void d() { order.push_back(4); }
        static void e() { order.push_back(5); }
    };
    ExitChain::add(&Fn::a, "a", 0);
    ExitChain::add(&Fn::b, "b", 10);
    ExitChain::add(&Fn::c, "c", 0);   // same priority as a, added later -> runs before a
    ExitChain::add(&Fn::d, "d", -5);
    ExitChain::add(&Fn::e, "e", 10);  // same priority as b, added later -> runs before b
    ExitChain::remove(&Fn::d);
    ExitChain::run();
    CHECK(order == (std::vector<int>{5, 2, 3, 1}));
    CHECK(ExitChain::isRunning());
    order.clear();
    ExitChain::run();                 // second run is a no-op (running flag stays set)
    CHECK(order.empty());
    PerThreadData::remove();
    CHECK(PerThreadData::getData() == nullptr);

    // fataling: only `always` entries run, nodes are not freed; fatal() = set flag + run
    PerThreadData::install();
    order.clear();
    ExitChain::add(&Fn::a, "a", 0, false);
    ExitChain::add(&Fn::b, "b", 0, true);
    ExitChain::fatal();
    CHECK(ExitChain::isFataling());
    CHECK(order == (std::vector<int>{2}));
    PerThreadData::remove();

    // add during run (callback adds a lower-priority entry that must still be executed)
    PerThreadData::install();
    order.clear();
    struct Chain
    {
        static void first() { order.push_back(10); ExitChain::add(&second, "second", -1); }
        static void second() { order.push_back(20); }
    };
    ExitChain::add(&Chain::first, "first", 5);
    ExitChain::quit();                // quit forwards to run
    CHECK(order == (std::vector<int>{10, 20}));
    PerThreadData::remove();

    // restore for the remaining tests
    PerThreadData::install();
}

// ---------------------------------------------------------------------------------------------------------------------
static void testCrcStrings()
{
    // rawCrc: null -> 0, "" -> 0; vectors from an independent computation with the original table
    CHECK_EQ(CrcString::rawCrc(static_cast<const char *>(nullptr)), 0u);
    CHECK_EQ(CrcString::rawCrc(""), 0u);
    CHECK_EQ(CrcString::rawCrc("a"), 0x19939b6bu);
    CHECK_EQ(CrcString::rawCrc("abc"), 0x648cbb73u);
    CHECK_EQ(CrcString::rawCrc("hello world"), 0x44f71378u);
    CHECK_EQ(CrcString::rawCrc("terrain/tatooine.trn"), 0x6806b98cu);
    CHECK_EQ(CrcString::rawCrc(reinterpret_cast<const unsigned char *>("abcdef"), 3), 0x648cbb73u);

    // normalize
    struct V { const char *in; const char *out; unsigned crc; };
    const V vectors[] = {
        { "", "", 0x0u },
        { "A/B", "a/b", 0x3c7e69afu },
        { "\\\\Foo\\\\Bar\\", "foo/bar/", 0x4e8259a1u },
        { "/a//b", "a/b", 0x3c7e69afu },
        { ".foo", "foo", 0x49fec4a5u },
        { "a/./b", "a/b", 0x3c7e69afu },
        { "a.b", "a.b", 0xee67a873u },
        { "a/.b", "a/b", 0x3c7e69afu },
        { "..\\x", "x", 0x774bb014u },
        { "Data/Texture/Foo.DDS", "data/texture/foo.dds", 0xf698b90du },
        { "TRAILING/", "trailing/", 0xa04c6827u },
        { "a\\B/c.D", "a/b/c.d", 0xba254654u },
    };
    for (size_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); ++i)
    {
        char out[600];
        CrcString::normalize(out, vectors[i].in);
        CHECK_STR(out, vectors[i].out);
        TemporaryCrcString t(vectors[i].in, true);
        CHECK_STR(t.getString(), vectors[i].out);
        CHECK_EQ(t.getCrc(), vectors[i].crc);
        CHECK_EQ(CrcString::normalizeAndCalculate(vectors[i].in), vectors[i].crc);
        CHECK_EQ(CrcLowerString::calculateCrc(vectors[i].in), vectors[i].crc);
        CHECK_EQ(t.getCrc(), Crc::calculate(vectors[i].out));   // cross-check with swg_shared_foundation
    }

    // non-normalising path keeps case, only the CRC is computed
    TemporaryCrcString raw("Mixed/Case.IFF", false);
    CHECK_STR(raw.getString(), "Mixed/Case.IFF");
    CHECK_EQ(raw.getCrc(), Crc::calculate("Mixed/Case.IFF"));

    // 255+ characters survive normalisation (still < the 512 byte buffer)
    std::string longName(300, 'Q');
    TemporaryCrcString big(longName.c_str(), true);
    CHECK_EQ(std::strlen(big.getString()), (size_t)300);
    CHECK_EQ(big.getString()[0], 'q');

    // (const char*, crc) trusts the supplied crc; clear() resets to the null crc
    TemporaryCrcString given("zzz", 0x12345678u);
    CHECK_EQ(given.getCrc(), 0x12345678u);
    CHECK(!given.isEmpty());
    given.clear();
    CHECK(given.isEmpty());
    CHECK_EQ(given.getCrc(), 0u);
    TemporaryCrcString emptyDefault;
    CHECK(emptyDefault.isEmpty());
    CHECK_EQ(emptyDefault.getCrc(), 0u);

    // ordering: crc first, then unsigned byte-wise compare
    {
        ConstCharCrcString lo("x", 1u), hi("a", 2u), hi2("b", 2u), hi3("b", 2u);
        CHECK(lo < hi);
        CHECK(!(hi < lo));
        CHECK(hi < hi2);                // equal crc: "a" < "b"
        CHECK(hi2 > hi);
        CHECK(!(hi2 < hi3) && !(hi3 < hi2));
        CHECK(hi2 == hi3);
        CHECK(hi2 != hi);
        CHECK(hi2 <= hi3 && hi2 >= hi3);
        CHECK(hi <= hi2 && !(hi >= hi2));
        // bytes >= 0x80 compare unsigned
        ConstCharCrcString s7f("\x7f", 9u), s80("\x80", 9u);
        CHECK(s7f < s80);
        CHECK(s80 > s7f);
        // same crc, different string => not equal
        CHECK(!(ConstCharCrcString("p", 3u) == ConstCharCrcString("q", 3u)));
    }

    // ConstCharCrcString: raw crc over the borrowed pointer; clear/set are no-ops
    {
        const char *s = "Static/Name";
        ConstCharCrcString c(s);
        CHECK_EQ(c.getCrc(), Crc::calculate(s));          // NOT normalised
        CHECK(c.getString() == s);
        c.clear();
        c.set("other", true);
        CHECK(c.getString() == s);
        ConstCharCrcString copy(c);
        CHECK(copy.getString() == s && copy.getCrc() == c.getCrc());
    }
}

static void testPersistentCrcString()
{
    PersistentCrcString::install();
    CrcLowerString::install();

    // pool selection by strlen+1: <=8, <=16, <=32, <=48, <=64, else heap
    struct P { size_t len; int element; };
    const P cases[] = { { 0, 8 }, { 7, 8 }, { 8, 16 }, { 15, 16 }, { 16, 32 }, { 31, 32 }, { 32, 48 }, { 47, 48 }, { 48, 64 }, { 63, 64 }, { 64, 0 } };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        std::string s(cases[i].len, 'x');
        PersistentCrcString p(s.c_str(), false);
        if (cases[i].len == 0)
        {
            // empty string still allocates from the smallest pool (strlen+1 == 1)
            CHECK(p.getManagerForTesting() && p.getManagerForTesting()->getElementSize() == 8);
            CHECK(p.isEmpty());
            continue;
        }
        if (cases[i].element == 0)
        {
            CHECK(p.getManagerForTesting() == nullptr);
            CHECK(p.ownsHeapStorage());
        }
        else
        {
            CHECK(p.getManagerForTesting() != nullptr);
            CHECK_EQ(p.getManagerForTesting()->getElementSize(), cases[i].element);
        }
        CHECK_STR(p.getString(), s.c_str());
        CHECK_EQ(p.getCrc(), Crc::calculate(s.c_str()));
    }

    // null string constructor -> empty, getString returns ""
    PersistentCrcString none(static_cast<const char *>(nullptr), true);
    CHECK(none.isEmpty());
    CHECK_STR(none.getString(), "");
    CHECK_EQ(none.getCrc(), 0u);

    // copy from CrcString: empty source stays empty; non-empty copies string AND crc verbatim
    TemporaryCrcString src("Alpha/Beta", true);
    PersistentCrcString copy(src);
    CHECK_STR(copy.getString(), "alpha/beta");
    CHECK_EQ(copy.getCrc(), src.getCrc());
    TemporaryCrcString blank;
    PersistentCrcString copyBlank(blank);
    CHECK(copyBlank.isEmpty());

    // assignment and set/clear
    PersistentCrcString target("old", false);
    target = src;
    CHECK(target == src);
    target.clear();
    CHECK(target.isEmpty());
    CHECK_EQ(target.getCrc(), 0u);
    target.set("MiXed", true);
    CHECK_STR(target.getString(), "mixed");

    // storage is returned to the pool on destruction: next allocation reuses the freed slot (LIFO)
    MemoryBlockManager *pool8 = nullptr;
    void *firstAddress = nullptr;
    {
        PersistentCrcString a("abc", false);
        pool8 = a.getManagerForTesting();
        firstAddress = const_cast<char *>(a.getString());
    }
    PersistentCrcString b("xyz", false);
    CHECK(b.getManagerForTesting() == pool8);
    CHECK(b.getString() == firstAddress);

    // static-string flavour: borrowed pointer, never freed, crc = raw crc
    const char *literal = "Literal";
    {
        PersistentCrcString st(PersistentCrcString::StaticString, literal);
        CHECK(st.getString() == literal);
        CHECK_EQ(st.getCrc(), Crc::calculate(literal));
    }

    // CrcLowerString always lower-cases and allocates from its own 0x10-byte pool
    CrcLowerString lower("Hello/WORLD.Dds");
    CHECK_STR(lower.getString(), "hello/world.dds");
    CHECK_EQ(lower.getCrc(), Crc::calculate("hello/world.dds"));
    CrcLowerString *heapLower = new CrcLowerString("A.B");
    CHECK_STR(heapLower->getString(), "a.b");
    delete heapLower;
    // compare helper: case-insensitive on the argument, crc first
    CHECK_EQ(lower.compare("HELLO/WORLD.DDS", lower.getCrc()), 0);
    CHECK_EQ(lower.compare("hello/world.dds", lower.getCrc() + 1), -1);
    CHECK_EQ(lower.compare("hello/world.dds", lower.getCrc() - 1), 1);
    CHECK_EQ(lower.compare("HELLO/WORLE.DDS", lower.getCrc()), -1);
    CHECK_EQ(lower.compare("HELLO/WORLC.DDS", lower.getCrc()), 1);
    CHECK(CrcLowerString::getEmpty().isEmpty() && CrcLowerString::getEmpty().getCrc() == 0u);
    CHECK(PersistentCrcString::getEmpty().isEmpty() && PersistentCrcString::getEmpty().getCrc() == 0u);
    ConstCharCrcLowerString constLower("Already.lower");
    CHECK_STR(constLower.getString(), "Already.lower");       // not normalised (uses the static ctor)
    CHECK_EQ(constLower.getCrc(), Crc::calculate("Already.lower"));
}

// ---------------------------------------------------------------------------------------------------------------------
static void testMemoryBlockManager()
{
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
    CHECK_EQ(sizeof(MemoryBlockManager), (size_t)0x10);
#endif
    CHECK_EQ(sizeof(PerformanceTimer), (size_t)0x10);

    {   // private manager: 4 elements per block, element size clamped to >= 4
        MemoryBlockManager m("t", false, 1, 4, 0, 0);
        CHECK_EQ(m.getElementSize(), 4);
        // block growth: elements of a fresh block are handed out last-to-first (pushes ascending)
        void *p0 = m.allocate();
        void *p1 = m.allocate();
        void *p2 = m.allocate();
        void *p3 = m.allocate();
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
        CHECK(p1 == static_cast<char *>(p0) - 4 && p2 == static_cast<char *>(p1) - 4 && p3 == static_cast<char *>(p2) - 4);
#endif
        CHECK_EQ(m.getAllocatedCount(), 4);
        // free-list reuse is LIFO (push, pop)
        m.free(p1);
        m.free(p3);
        CHECK(m.allocate() == p3);
        CHECK(m.allocate() == p1);
        // 5th live element forces a second block
        void *p4 = m.allocate();
        CHECK(p4 != nullptr);
        CHECK_EQ(m.getAllocatedCount(), 5);
        m.free(nullptr);   // ignores null
        CHECK_EQ(m.getAllocatedCount(), 5);
        m.free(p0); m.free(p1); m.free(p2); m.free(p3); m.free(p4);
        CHECK_EQ(m.getAllocatedCount(), 0);
    }
    {   // maximum block count -> allocate returns nullptr when full
        MemoryBlockManager m("limit", false, 16, 2, 0, 1);
        void *a = m.allocate();
        void *b = m.allocate();
        CHECK(a && b);
        CHECK(m.isFull());
        CHECK(m.allocate() == nullptr);
        CHECK_EQ(m.getAllocatedCount(), 2);
        m.free(a);
        CHECK(!m.isFull());
        CHECK(m.allocate() == a);
        m.free(a); m.free(b);
    }
    {   // minimumBlockCount pre-allocates blocks
        MemoryBlockManager m("pre", false, 8, 4, 2, 0);
        void *first[8];
        for (int i = 0; i < 8; ++i) first[i] = m.allocate();
        CHECK(first[0] && first[7]);
        for (int i = 0; i < 8; ++i) m.free(first[i]);
    }
    {   // shared managers of equal element size share one pool; distinct sizes do not (map keyed by size)
        const int before = MemoryBlockManager::getSharedBlockDataCount();
        MemoryBlockManager *s1 = new MemoryBlockManager("s1", true, 24, 0, 0, 0);
        MemoryBlockManager *s2 = new MemoryBlockManager("s2", true, 24, 99, 0, 0);   // elementsPerBlock ignored on the shared path
        MemoryBlockManager *s3 = new MemoryBlockManager("s3", true, 28, 0, 0, 0);
        CHECK_EQ(MemoryBlockManager::getSharedBlockDataCount(), before + 2);
        void *a = s1->allocate();
        void *b = s2->allocate();      // same pool: next slot of the same 64-element block (downwards)
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
        CHECK(b == static_cast<char *>(a) - 24);
#endif
        s1->free(a);
        CHECK(s2->allocate() == a);    // freed through s1, reused through s2
        s2->free(a);
        s2->free(b);
        delete s1;                     // another reference remains -> pool survives
        CHECK_EQ(MemoryBlockManager::getSharedBlockDataCount(), before + 2);
        delete s2;                     // last reference -> map entry erased
        CHECK_EQ(MemoryBlockManager::getSharedBlockDataCount(), before + 1);
        delete s3;
        CHECK_EQ(MemoryBlockManager::getSharedBlockDataCount(), before);
    }
    {   // forceAllNonShared turns shared requests private
        MemoryBlockManager::setForceAllNonShared(true);
        const int before = MemoryBlockManager::getSharedBlockDataCount();
        MemoryBlockManager m("forced", true, 40, 0, 0, 0);
        CHECK_EQ(MemoryBlockManager::getSharedBlockDataCount(), before);
        void *p = m.allocate();
        CHECK(p != nullptr);
        m.free(p);
        MemoryBlockManager::setForceAllNonShared(false);
    }
    {   // dtor with outstanding allocations does nothing (leaves state)
        MemoryBlockManager *leaky = new MemoryBlockManager("leak", false, 8, 4, 0, 0);
        void *p = leaky->allocate();
        delete leaky;   // must not crash; original leaves the object untouched
        (void)p;
    }
    MemoryBlockManager::install(false);
    CHECK(!MemoryBlockManager::getDebugDumpOnRemove());
}

// ---------------------------------------------------------------------------------------------------------------------
// Clock with an injected QPC/QPF
namespace
{
    int64_t g_freq = 1000;
    int64_t g_now = 0;
    int64_t g_autoStep = 0;
    std::vector<unsigned> g_sleeps;

    bool fakeFrequency(int64_t *f) { *f = g_freq; return true; }
    bool fakeCounter(int64_t *c) { *c = g_now; g_now += g_autoStep; return true; }
    void fakeSleep(unsigned ms) { g_sleeps.push_back(ms); g_now += g_freq * ms / 1000; }
    const Clock::Platform fakePlatform = { &fakeFrequency, &fakeCounter, &fakeSleep };
    bool failFrequency(int64_t *) { return false; }
    const Clock::Platform failPlatform = { &failFrequency, &fakeCounter, &fakeSleep };
}

static void testClock()
{
    ConfigSharedFoundation::Defaults d;
    ConfigSharedFoundation::installDefaults(d);          // minFrameRate 1.0, frameRateLimit 0
    CHECK(ConfigSharedFoundation::getMinFrameRate() == 1.0f);

    Clock::setPlatform(&fakePlatform);
    g_freq = 1000; g_now = 5000; g_autoStep = 0; g_sleeps.clear();
    Clock::install(true, false);
    CHECK(Clock::isInstalled());
    CHECK(Clock::getFrequency() == 1000.0f);
    CHECK(Clock::getMaxFrameTime() == 1.0f);              // 1 / minFrameRate
    CHECK_EQ(Clock::getStartTimeSeconds(), 5);            // timeSeconds() right after install: counter/freq
    CHECK_EQ(Clock::lastFrameTimeMs(), (int64_t)5000);    // totalTimeMs = (float)counter / freq * 1000

    g_now = 5500;
    Clock::update();
    CHECK(Clock::frameTime() == 0.5f);
    CHECK(Clock::invFrameTime() == 2.0f);
    CHECK_EQ(Clock::lastFrameTimeMs(), (int64_t)5500);

    // dt larger than 1/minFrameRate is clamped
    g_now += 5000;
    Clock::update();
    CHECK(Clock::frameTime() == 1.0f);
    CHECK_EQ(Clock::lastFrameTimeMs(), (int64_t)10500);

    // minFrameRate -> max frame time; 0 disables the clamp
    Clock::setMinFrameRate(30.0f);
    CHECK(Clock::getMaxFrameTime() == 1.0f / 30.0f);
    g_now += 1000;                                        // 1 s elapsed
    Clock::update();
    CHECK(Clock::frameTime() == 1.0f / 30.0f);
    Clock::setMinFrameRate(0.0f);
    CHECK(Clock::getMaxFrameTime() == FLT_MAX);
    g_now += 3000;
    Clock::update();
    CHECK(Clock::frameTime() == 3.0f);

    // frozen frames keep frameTime (Os flag read) but still advance the reference counter
    const float kept = Clock::frameTime();
    Os::setFrameTimeFrozen(true);
    g_now += 700;
    Clock::update();
    CHECK(Clock::frameTime() == kept);
    Os::setFrameTimeFrozen(false);
    g_now += 250;
    Clock::update();
    CHECK(Clock::frameTime() == 0.25f);

    // timeMs / timeSeconds measured from the last update
    g_now += 500;
    CHECK_EQ(Clock::timeMs(), (int64_t)(Clock::lastFrameTimeMs() + 500));
    CHECK_EQ(Clock::timeSeconds(), (int64_t)((Clock::lastFrameTimeMs() + 500) / 1000));

    // limitFrameRate: target = frequency / limit ticks; Sleep((target-elapsed)/freq*1000) when > 2 ms
    Clock::setMinFrameRate(1.0f);
    g_now = 20000; Clock::update();                       // reference point: last := 20000
    Clock::setFrameRateLimit(10.0f);                      // target = 1000/10 = 100 ticks
    CHECK(Clock::getFrameRateLimit() == 10.0f);
    g_sleeps.clear();
    g_now = 20030;                                        // 30 ticks into the frame
    Clock::limitFrameRate();
    CHECK_EQ(g_sleeps.size(), (size_t)1);
    CHECK_EQ(g_sleeps[0], 70u);                           // (100-30)/1000*1000
    CHECK_EQ(g_now, (int64_t)20100);

    // no sleep when the remaining time is <= 2 ms: spin on the counter instead
    g_sleeps.clear();
    g_now = 20000; g_autoStep = 25;                       // each QPC read advances 25 ticks
    Clock::limitFrameRate();                              // reads: 20000,20025,20050,20075,20100 -> stop
    CHECK(g_sleeps.empty() || g_sleeps[0] > 2);           // the early reads see >2 ms remaining and do sleep; assert no tiny sleeps:
    for (size_t i = 0; i < g_sleeps.size(); ++i) CHECK(g_sleeps[i] > 2);
    g_autoStep = 0;

    // limit == 0 -> returns immediately without touching the counter
    Clock::setFrameRateLimit(0.0f);
    g_sleeps.clear();
    g_now = 20001;
    Clock::limitFrameRate();
    CHECK(g_sleeps.empty());
    CHECK_EQ(g_now, (int64_t)20001);

    // usesSleep == false: pure spin
    Clock::remove();
    g_now = 30000; g_autoStep = 0;
    Clock::install(false, false);
    Clock::setFrameRateLimit(100.0f);                     // target 10 ticks
    g_sleeps.clear();
    g_now = 30000; g_autoStep = 3;
    Clock::limitFrameRate();
    CHECK(g_sleeps.empty());
    CHECK(g_now >= 30010);
    g_autoStep = 0;

    // time zone (getter): localtime(0) runs the CRT's one-shot tzset, then _timezone (seconds WEST of
    // UTC) is stored and negated when < 0xa8c0 (signed). main() set TZ=EST5 first: _timezone 18000 -> -18000.
    {
        Clock::remove();
        g_now = 30000; g_autoStep = 0;
        Clock::install(false, false);
        CHECK_EQ(Clock::getTimeZoneSeconds(), -18000);
        // east of UTC: TZ=CET-1 -> _timezone -3600 -> negated -> 3600 (the CRT's tzset is one-shot, so re-run it explicitly)
        Clock::remove();
        _putenv_s("TZ", "CET-1");
        _tzset();
        Clock::install(false, false);
        CHECK_EQ(Clock::getTimeZoneSeconds(), 3600);
        _putenv_s("TZ", "EST5");
        _tzset();
    }

    // QPF failure is a Fatal ("Clock::install QPF failed")
    g_fatals.clear();
    FoundationDebug::setFatalHook(&captureFatal);
    Clock::setPlatform(&failPlatform);
    Clock::install(false, false);
    CHECK(!g_fatals.empty() && g_fatals[0].find("Clock::install QPF failed") != std::string::npos);

    Clock::setPlatform(nullptr);
    Clock::remove();
}

// ---------------------------------------------------------------------------------------------------------------------
static void testClockRecalibrationThread()
{
    // real platform, recalibration thread on: install/remove must start and stop the "Clock" thread cleanly
    Clock::setPlatform(nullptr);
    Clock::install(false, true);
    Clock::update();
    CHECK(Clock::frameTime() >= 0.0f);
    Clock::remove();   // stop flag + wake + join
    CHECK(!Clock::isInstalled());
}

// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    bool fakeFreq2(int64_t *f) { *f = 2000000; return true; }
    int64_t g_pcNow = 0;
    bool fakeCounter2(int64_t *c) { *c = g_pcNow; return true; }
    const PerformanceTimer::CounterSource fakePc = { &fakeFreq2, &fakeCounter2 };
}

static void testPerformanceTimer()
{
    PerformanceTimer::setCounterSource(&fakePc);
    PerformanceTimer::install();
    CHECK_EQ(PerformanceTimer::getFrequency(), (int64_t)2000000);
    PerformanceTimer t;
    CHECK(t.getElapsedTime() == 0.0f);
    g_pcNow = 1000000; t.start();
    g_pcNow = 3000000; t.stop();
    CHECK(t.getElapsedTime() == 1.0f);                   // 2,000,000 ticks / 2,000,000 Hz
    g_pcNow = 4000000; t.start();                        // restart
    g_pcNow = 4500000; t.stop();
    CHECK(t.getElapsedTime() == 0.25f);
    // resume(): start := now - (stop - start) so the previous 0.25 s carries over
    g_pcNow = 10000000; t.resume();
    g_pcNow = 10500000; t.stop();
    CHECK(t.getElapsedTime() == 0.5f);
    PerformanceTimer::setCounterSource(nullptr);
    PerformanceTimer::install();
    PerformanceTimer real;
    real.start(); Sleep(20); real.stop();
    CHECK(real.getElapsedTime() > 0.005f && real.getElapsedTime() < 5.0f);
}

// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    class WObject
    {
    public:
        WatchedByList &getWatchedByList() const { return m_list; }
        int value = 7;
    private:
        mutable WatchedByList m_list;
    };
}

static void testWatcher()
{
    WatchedByList::install();
    Watcher<WObject> a, b;
    CHECK(a.getPointer() == nullptr);
    {
        WObject *o = new WObject;
        a = o;
        b = a;                                            // copy registers with the same target
        CHECK(a.getPointer() == o && b.getPointer() == o);
        CHECK_EQ(o->getWatchedByList().getCount(), 2);
        Watcher<WObject> c(o);
        CHECK_EQ(o->getWatchedByList().getCount(), 3);
        c = static_cast<WObject *>(nullptr);              // unregisters
        CHECK_EQ(o->getWatchedByList().getCount(), 2);
        CHECK(a == b);
        CHECK(c.getPointer() == nullptr);
        delete o;                                         // ~WatchedByList nulls every remaining watcher
    }
    CHECK(a.getPointer() == nullptr);
    CHECK(b.getPointer() == nullptr);

    // retargeting moves the registration; destroying a watcher unregisters (swap-with-last erase)
    WObject x, y;
    Watcher<WObject> w1(&x), w2(&x), w3(&x);
    CHECK_EQ(x.getWatchedByList().getCount(), 3);
    w1 = &y;
    CHECK_EQ(x.getWatchedByList().getCount(), 2);
    CHECK_EQ(y.getWatchedByList().getCount(), 1);
    {
        Watcher<WObject> temp(&x);
        CHECK_EQ(x.getWatchedByList().getCount(), 3);
    }
    CHECK_EQ(x.getWatchedByList().getCount(), 2);
    CHECK(w2->value == 7 && (*w3).value == 7);
    ConstWatcher<WObject> cw(&x);
    CHECK(cw.getPointer() == &x);
    CHECK_EQ(x.getWatchedByList().getCount(), 3);

    // vector pool: acquiring creates 0x100 spare vectors; released vectors return to the pool
    const int pooled = WatchedByList::getPooledVectorCount();
    {
        WObject z;
        Watcher<WObject> wz(&z);
        CHECK_EQ(WatchedByList::getPooledVectorCount(), pooled > 0 ? pooled - 1 : 0xff);
    }
    CHECK(WatchedByList::getPooledVectorCount() >= pooled);
}

// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    int g_dataAlive = 0;
    struct TestData : MessageQueue::Data
    {
        explicit TestData(int v) : value(v) { ++g_dataAlive; }
        virtual ~TestData() { --g_dataAlive; }
        int value;
    };
    int g_notifications = 0;
    struct TestNotification : MessageQueue::Notification
    {
        virtual void onChanged() const { ++g_notifications; }
    };
}

static void testMessageQueue()
{
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
    CHECK_EQ(sizeof(MessageQueue), (size_t)0x14);
#endif
    g_fatals.clear();
    FoundationDebug::setStrict(false);
    FoundationDebug::setFatalHook(&captureFatal);
    FoundationDebug::setReportSink(&captureReport);

    {
    MessageQueue q(4);
    CHECK_EQ(q.getNumberOfMessages(), 0);
    q.appendMessage(11, 1.5f, 0x5u);
    q.appendMessage(22, 2.5f, new TestData(9), 0x6u);
    CHECK_EQ(q.getNumberOfMessages(), 0);                // visible only after beginFrame()
    CHECK_EQ(q.getNumberOfPendingMessages(), 2);
    CHECK_EQ(g_dataAlive, 1);

    q.beginFrame();                                      // swap read/write
    CHECK_EQ(q.getNumberOfMessages(), 2);
    CHECK_EQ(q.getNumberOfPendingMessages(), 0);
    int m = 0; float v = 0; uint32_t f = 0; MessageQueue::Data *d = nullptr;
    q.getMessage(0, &m, &v, &f);
    CHECK(m == 11 && v == 1.5f && f == 5u);
    q.getMessage(1, &m, &v, &d, &f);
    CHECK(m == 22 && v == 2.5f && f == 6u && d != nullptr);
    CHECK_EQ(static_cast<TestData *>(d)->value, 9);
    q.getMessage(1, &m, &v, &d);                         // flags optional
    q.setMessageFlags(0, 0xabcu);
    q.getMessage(0, &m, &v, &f);
    CHECK_EQ(f, 0xabcu);

    // clearMessage zeroes the id, clearMessageData releases ownership without deleting
    q.clearMessage(0);
    q.getMessage(0, &m, &v);
    CHECK_EQ(m, 0);
    q.getMessage(1, &m, &v, &d);
    q.clearMessageData(1);
    MessageQueue::Data *none = reinterpret_cast<MessageQueue::Data *>(1);
    q.getMessage(1, &m, &v, &none);
    CHECK(none == nullptr);
    CHECK_EQ(g_dataAlive, 1);                            // still alive: the caller owns it now
    delete d;
    CHECK_EQ(g_dataAlive, 0);

    // data still owned by the queue is deleted by the NEXT beginFrame (stale read list recycled) and by the destructor
    q.appendMessage(33, 0.0f, new TestData(1));
    q.beginFrame();
    CHECK_EQ(g_dataAlive, 1);
    q.beginFrame();                                      // read list becomes the (empty) old write list; stale list cleared
    CHECK_EQ(g_dataAlive, 0);
    q.appendMessage(44, 0.0f, new TestData(2));
    CHECK_EQ(g_dataAlive, 1);

    // notification fires on every append (vtable slot 1 -> onChanged)
    TestNotification n;
    q.setNotification(&n);
    q.appendMessage(55, 0.0f);
    q.appendMessage(66, 0.0f, new TestData(3));
    CHECK_EQ(g_notifications, 2);
    q.setNotification(nullptr);

    // message id 0 is rejected via WarningStrictFatal("bad message"): warning when not strict, fatal when strict
    FoundationDebug::resetWarningCount();
    q.appendMessage(0, 1.0f);
    CHECK_EQ(FoundationDebug::getWarningCount(), 1);
    CHECK_EQ(q.getNumberOfPendingMessages(), 3);         // 44, 55, 66 -- 0 was not appended
    FoundationDebug::setStrict(true);
    {
        TestData *rejected = new TestData(4);
        q.appendMessage(0, 1.0f, rejected);              // rejected: the queue never takes ownership
        delete rejected;
    }
    CHECK(!g_fatals.empty() && g_fatals.back().find("bad message") != std::string::npos);
    FoundationDebug::setStrict(false);
    CHECK_EQ(g_dataAlive, 2);                            // data 2 and 3 are still owned by the write list
    }
    CHECK_EQ(g_dataAlive, 0);                            // ~MessageQueue deletes the remaining data
}

// ---------------------------------------------------------------------------------------------------------------------
static void testNetworkId()
{
    CHECK_EQ(sizeof(NetworkId), (size_t)8);
    NetworkId zero;
    CHECK(!zero.isValid());
    CHECK_STR(zero.getValueString().c_str(), "0");           // formatted with "%I64i"
    NetworkId big(static_cast<int64_t>(4294967296LL * 3 + 17));
    CHECK_STR(big.getValueString().c_str(), "12884901905");
    NetworkId neg(static_cast<int64_t>(-5));
    CHECK_STR(neg.getValueString().c_str(), "-5");
    NetworkId parsed(std::string("1234567890123"));          // parsed with sscanf "%I64i"
    CHECK(parsed.getValue() == 1234567890123LL);
    CHECK(NetworkId(std::string("0x10")).getValue() == 16);  // %i accepts hex ...
    CHECK(NetworkId(std::string("010")).getValue() == 8);    // ... and octal
    CHECK(NetworkId(std::string("garbage")).getValue() == 0);
    CHECK(NetworkId(std::string("-77")).getValue() == -77);
    CHECK(parsed == NetworkId(static_cast<int64_t>(1234567890123LL)));
    CHECK(parsed != zero);
    CHECK(neg < zero && zero < parsed);                      // signed 64-bit ordering
    CHECK(NetworkId::cms_invalid == zero);
    CHECK(NetworkId(std::string(NetworkId(static_cast<int64_t>(-9876543210123LL)).getValueString())).getValue() == -9876543210123LL);
}

// ---------------------------------------------------------------------------------------------------------------------
static void testConfigAndFpu()
{
    ConfigFile cfg;
    cfg.loadString("[SharedFoundation]\nminFrameRate=2.5\nverboseWarnings=true\nfatalCallStackDepth=7\nprocessPriority=-1\n"
                   "fpuExceptionOverflow=true\nfpuExceptionInvalid=true\ndemoMode=0\n"
                   "[SharedDebug]\nstrict=true\n",
                   ".");
    ConfigSharedFoundation::Defaults d;
    d.frameRateLimit = 60.0f;
    d.demoMode = true;
    ConfigSharedFoundation::install(cfg, d);
    CHECK(ConfigSharedFoundation::getMinFrameRate() == 2.5f);
    CHECK(ConfigSharedFoundation::getVerboseWarnings());
    CHECK_EQ(ConfigSharedFoundation::getFatalCallStackDepth(), 7);
    CHECK_EQ(ConfigSharedFoundation::getProcessPriority(), -1);
    CHECK(ConfigSharedFoundation::getFrameRateLimit() == 60.0f);   // comes from Defaults, never from the file
    CHECK(!ConfigSharedFoundation::getDemoMode());                  // file value overrides the default (key present)
    CHECK(ConfigSharedFoundation::getFpuExceptionOverflow() && ConfigSharedFoundation::getFpuExceptionInvalid());
    CHECK(!ConfigSharedFoundation::getFpuExceptionUnderflow());
    // untouched keys keep the original defaults
    CHECK_EQ(ConfigSharedFoundation::getDefaultRemoteDebugPort(), 0x115d);
    CHECK_EQ(ConfigSharedFoundation::getWarningCallStackDepth(), -1);
    CHECK(ConfigSharedFoundation::getLookUpCallStackNames());
    CHECK(ConfigSharedFoundation::getMemoryManagerReportAllocations());
    CHECK(ConfigSharedFoundation::getMemoryManagerReportOnOutOfMemory());
    CHECK(!ConfigSharedFoundation::getMemoryBlockManagerDebugDumpOnRemove());
    CHECK(!ConfigSharedFoundation::getVerboseHardwareLogging());
    CHECK(!ConfigSharedFoundation::getCauseAccessViolation());
    CHECK(ConfigSharedFoundation::getDebugReportLongFrameTime() == 0.25f);
    ConfigSharedFoundation::setVerboseWarnings(false);
    CHECK(!ConfigSharedFoundation::getVerboseWarnings());

    // defaults struct feeds demoMode/verboseWarnings when the keys are absent
    ConfigFile empty;
    ConfigSharedFoundation::Defaults d2;
    d2.demoMode = true; d2.verboseWarnings = true;
    ConfigSharedFoundation::install(empty, d2);
    CHECK(ConfigSharedFoundation::getDemoMode() && ConfigSharedFoundation::getVerboseWarnings());

    // FPU control word: current 0x27f -> (0x27f & 0xf0ff) | 0x3f == 0x7f, enabled exceptions clear their mask bit
    ConfigSharedFoundation::install(cfg, d);
    FloatingPointUnit::installFromControlWord(0x027f);
    CHECK_EQ(FloatingPointUnit::getSavedControlWord(), (uint16_t)0x76);   // overflow (bit 3) and invalid (bit 0) enabled
    CHECK(FloatingPointUnit::getExceptionEnabled(FloatingPointUnit::E_overflow));
    CHECK(FloatingPointUnit::getExceptionEnabled(FloatingPointUnit::E_invalid));
    CHECK(!FloatingPointUnit::getExceptionEnabled(FloatingPointUnit::E_zeroDivide));
    FloatingPointUnit::installFromControlWord(0x0fff);                    // rounding/precision bits cleared
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x0f00, 0);
    // setRounding / setException
    FloatingPointUnit::setRounding(1);
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x0c00, 0x0c00);
    FloatingPointUnit::setRounding(2);
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x0c00, 0x0400);
    FloatingPointUnit::setRounding(3);
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x0c00, 0x0800);
    FloatingPointUnit::setRounding(0);
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x0c00, 0);
    FloatingPointUnit::setException(FloatingPointUnit::E_zeroDivide, true);
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x04, 0);
    FloatingPointUnit::setException(FloatingPointUnit::E_zeroDivide, false);
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x04, 0x04);
    // setPrecision picks the bits from the PREVIOUS mode (original bug, reproduced)
    FloatingPointUnit::installFromControlWord(0x027f);                    // resets the mode to 0
    FloatingPointUnit::setPrecision(2);                                   // previous mode 0 -> bits 0x000
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x0300, 0);
    FloatingPointUnit::setPrecision(1);                                   // previous mode 2 -> bits 0x300
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x0300, 0x0300);
    FloatingPointUnit::setPrecision(0);                                   // previous mode 1 -> bits 0x200
    CHECK_EQ(FloatingPointUnit::getSavedControlWord() & 0x0300, 0x0200);
}

// ---------------------------------------------------------------------------------------------------------------------
static void testOs()
{
    Os::install();
    CHECK(Os::isInstalled());
    CHECK(Os::isMainThread());
    CHECK_EQ(Os::getThreadId(), (uint32_t)GetCurrentThreadId());
    CHECK_EQ(Os::getProcessId(), (uint32_t)GetCurrentProcessId());
    bool otherIsMain = true;
    std::thread t([&] { otherIsMain = Os::isMainThread(); });
    t.join();
    CHECK(!otherIsMain);                                     // compares against the installing thread
    CHECK(std::strlen(Os::getProgramName()) > 0);
    CHECK(std::strstr(Os::getProgramName(), Os::getShortProgramName()) != nullptr);
    CHECK(std::strchr(Os::getShortProgramName(), '\\') == nullptr);
    CHECK(Os::getNumberOfProcessors() >= 1);
    CHECK_EQ(Os::getHardwareInfoLines().size(), (size_t)4);
    CHECK(Os::getHardwareInfoLines()[0].compare(0, 5, "Ram: ") == 0);
    CHECK(Os::getHardwareInfoLines()[3].compare(0, 9, "NumProc: ") == 0);

    // writeFile round trip + failure path
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    std::string dir = std::string(tmp) + "swg_foundation_os_test_" + std::to_string(GetCurrentProcessId());
    std::string nested = dir + "\\a\\b\\c\\";
    CHECK(Os::createDirectories(nested.c_str()));            // creates every missing level
    CHECK(GetFileAttributesA((dir + "\\a\\b\\c").c_str()) != INVALID_FILE_ATTRIBUTES);
    CHECK(Os::createDirectories((dir + "/a/b/c").c_str()));  // already exists: still true
    std::string file = nested + "payload.bin";
    const char payload[] = "SWG\0payload";
    CHECK(Os::writeFile(file.c_str(), payload, (int)sizeof(payload)));
    HANDLE h = CreateFileA(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    char back[64] = {};
    DWORD got = 0;
    CHECK(h != INVALID_HANDLE_VALUE);
    ReadFile(h, back, sizeof(back), &got, nullptr);
    CloseHandle(h);
    CHECK_EQ(got, (DWORD)sizeof(payload));
    CHECK(std::memcmp(back, payload, sizeof(payload)) == 0);
    FoundationDebug::resetWarningCount();
    CHECK(!Os::writeFile((dir + "\\no\\such\\dir\\x.bin").c_str(), payload, 3));   // "unable to create file" warning
    CHECK_EQ(FoundationDebug::getWarningCount(), 1);
    char abs[MAX_PATH];
    CHECK(Os::getAbsolutePath("foo\\bar", abs, sizeof(abs)));
    CHECK(std::strchr(abs, '\\') == nullptr);                // backslashes become '/'
    CHECK(std::strstr(abs, "foo/bar") != nullptr);

    // cleanup
    DeleteFileA(file.c_str());
    RemoveDirectoryA((dir + "\\a\\b\\c").c_str());
    RemoveDirectoryA((dir + "\\a\\b").c_str());
    RemoveDirectoryA((dir + "\\a").c_str());
    RemoveDirectoryA(dir.c_str());

    // child-thread-died latch
    g_fatals.clear();
    Os::checkChildThreadDied();
    CHECK(g_fatals.empty());
    Os::setChildThreadDied(true);
    Os::checkChildThreadDied();
    CHECK(!g_fatals.empty() && g_fatals[0].find("child thread died") != std::string::npos);
    Os::setChildThreadDied(false);

    // Os::update (non-window): counts updates, clears the frozen flag, runs Clock::update
    Clock::setPlatform(&fakePlatform);
    g_freq = 1000; g_now = 100; g_autoStep = 0;
    ConfigSharedFoundation::installDefaults(ConfigSharedFoundation::Defaults());
    Clock::install(false, false);
    Os::setFrameTimeFrozen(true);
    const int updates = Os::getNumberOfUpdates();
    g_now = 350;
    CHECK(Os::update());
    CHECK_EQ(Os::getNumberOfUpdates(), updates + 1);
    CHECK(!Os::isFrameTimeFrozen());
    CHECK(Clock::frameTime() == 0.25f);
    Clock::remove();
    Clock::setPlatform(nullptr);
    Os::remove();
    CHECK(!Os::isInstalled());
    CHECK(Os::isMainThread());                               // not installed => always true
}

// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    int s_crashInstallCalls = 0;
    bool s_clockInstalledAtCrashInstall = false;
    void recordCrashReportInstall()
    {
        ++s_crashInstallCalls;
        s_clockInstalledAtCrashInstall = Clock::isInstalled();
    }
}

static void testSetup()
{
    SetupSharedFoundation::Data game(SetupSharedFoundation::Data::D_game);
    CHECK(game.createWindow && !game.clockUsesSleep && game.clockUsesRecalibrationThread);
    CHECK(game.processMessagePump);
    SetupSharedFoundation::Data console(SetupSharedFoundation::Data::D_console);
    CHECK(!console.createWindow && !console.clockUsesSleep && !console.clockUsesRecalibrationThread);
    CHECK(console.processMessagePump && !console.useWindowHandle && console.argc == 0);
    CHECK_STR(SetupSharedFoundation::getApplicationVersion(), "stage.119798");
    CHECK_STR(SetupSharedFoundation::getApplicationVersionNumber(), "119798");
    CHECK(ApplicationVersion::isBranded() && !ApplicationVersion::isBootlegBuild() && ApplicationVersion::isPublishBuild());
    ApplicationVersion::setMarkerForTesting("ApplicationVersionMarker 011 dev.42");
    CHECK(!ApplicationVersion::isBranded() && ApplicationVersion::isBootlegBuild());
    CHECK_STR(ApplicationVersion::getInternalVersion(), "unknown.0");
    CHECK_STR(ApplicationVersion::getPublicVersion(), "0");
    ApplicationVersion::setMarkerForTesting("ApplicationVersionMarker 100 nodots");
    CHECK_STR(ApplicationVersion::getPublicVersion(), "0");
    CHECK_STR(ApplicationVersion::getInternalVersion(), "nodots");
    ApplicationVersion::setMarkerForTesting("ApplicationVersionMarker 101 a.");
    CHECK_STR(ApplicationVersion::getPublicVersion(), "0");
    ApplicationVersion::setMarkerForTesting(nullptr);

    // full install/remove cycle (console flavour: no window), real clock without the recalibration thread
    FoundationDebug::clearFatalPreamble();
    ConfigFile cfg;
    cfg.loadString("[SharedFoundation]\nminFrameRate=5\n[SharedDebug]\nstrict=false\n", ".");
    console.frameRateLimit = 0.0f;
    console.verboseWarnings = false;
    // the step (CrashReportInformation::install) runs through the hook the application registers, right after Clock::install
    s_crashInstallCalls = 0;
    s_clockInstalledAtCrashInstall = false;
    SetupSharedFoundation::setCrashReportInformationInstall(&recordCrashReportInstall);
    SetupSharedFoundation::install(console, &cfg);
    SetupSharedFoundation::setCrashReportInformationInstall(nullptr);
    CHECK(s_crashInstallCalls == 1);
    CHECK(s_clockInstalledAtCrashInstall);
    CHECK(SetupSharedFoundation::isInstalled());
    CHECK(Os::isInstalled());
    CHECK(Clock::isInstalled());
    CHECK(ConfigSharedFoundation::getMinFrameRate() == 5.0f);
    CHECK(Clock::getMaxFrameTime() == 0.2f);
    CHECK(PerThreadData::getData() != nullptr);
    std::string preamble = FoundationDebug::getFatalPreamble();
    CHECK(preamble.find(Os::getShortProgramName()) != std::string::npos);                     // "<program>: <version>\n"
    CHECK(preamble.find(": stage.119798\n") != std::string::npos);
    Warning("one warning");
    SetupSharedFoundation::remove();
    CHECK(!SetupSharedFoundation::isInstalled());
    CHECK(!Os::isInstalled());                                                                // Os::remove ran from the ExitChain
    CHECK(!Clock::isInstalled());                                                             // Clock::remove too
    bool sawWarningCount = false;
    for (size_t i = 0; i < g_reports.size(); ++i)
        if (g_reports[i].find("warnings logged") != std::string::npos) sawWarningCount = true;
    CHECK(sawWarningCount);
}

int main()
{
    // Fixed time zone for the whole process BEFORE anything can run the CRT's one-shot lazy tzset, so testClock can tell whether
    // Clock::install triggers it (original: localtime(0)) -- without it the CRT reports its default 28800.
    _putenv_s("TZ", "EST5");
    FoundationDebug::setReportSink(&captureReport);
    FoundationDebug::setFatalHook(&captureFatal);

    testFatal();
    testPerThreadDataAndExitChain();
    testCrcStrings();
    testPersistentCrcString();
    testMemoryBlockManager();
    testClock();
    testClockRecalibrationThread();
    testPerformanceTimer();
    testWatcher();
    testMessageQueue();
    testNetworkId();
    testConfigAndFpu();
    testOs();
    testSetup();

    std::printf("foundation_core_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
