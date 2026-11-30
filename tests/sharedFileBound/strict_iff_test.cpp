// strict_iff_test.cpp -- behaviour tests of the strict IFF reader (src/shared/sharedFile/strict/StrictIff.h) on the bound Iff
// (src/shared/sharedFile/Iff.{h,cpp}).
//
// The reader is the one strict layer shared by CollisionIff, SkelIff and ApprIff.  The bound Iff is LENIENT like the retail one: enterForm /
// enterChunk return false silently on any mismatch, exitForm / exitChunk skip unread data and the read_* helpers do not check the chunk bounds.
// Each test builds a real IFF with the bound writer and checks that the strict layer turns every
// one of those lenient paths into a reported violation: a wrong tag, a truncated chunk, unconsumed children / bytes, a bad version tag.
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "StrictIff.h"
#include "TestHarness.h"

#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>

namespace
{
    struct Violation : std::runtime_error
    {
        explicit Violation(const std::string &m) : std::runtime_error(m) {}
    };

    bool g_strict = true;
    const StrictIff::Policy kPolicy = { [](const std::string &m) { throw Violation(m); }, []() { return g_strict; } };

    bool contains(const std::string &s, const char *part) { return s.find(part) != std::string::npos; }

    // FORM ROOT { FORM 0003 { CHUNK DATA { int32 7, float 1.5 } }, CHUNK NAME "abc\0" }
    void buildSample(Iff &w)
    {
        w.insertForm(TAG(R, O, O, T));
        w.insertForm(TAG(0, 0, 0, 3));
        w.insertChunk(TAG(D, A, T, A));
        const int32_t i = 7;
        const float f = 1.5f;
        w.insertChunkData(i);
        w.insertChunkData(f);
        w.exitChunk(false);
        w.exitForm(false);
        w.insertChunk(TAG(N, A, M, E));
        w.insertChunkString("abc");
        w.exitChunk(false);
        w.exitForm(false);
    }

    // run `body`, return the violation message ("" when none was reported)
    template <class F>
    std::string violationOf(F body)
    {
        try
        {
            body();
        }
        catch (const Violation &v)
        {
            return v.what();
        }
        return std::string();
    }

    void testWellFormedRead()
    {
        Iff w(64, true, true);
        buildSample(w);
        Iff r(w.getRawDataSize(), w.getRawData(), false);
        const std::string v = violationOf([&] {
            StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
            CHECK_EQ(StrictIff::enterVersionForm(r, kPolicy), 3);
            StrictIff::enterChunk(r, TAG(D, A, T, A), kPolicy);
            CHECK_EQ(StrictIff::readInt32(r, kPolicy), 7);
            CHECK_EQ(StrictIff::readFloat(r, kPolicy), 1.5f);
            StrictIff::exitChunk(r, kPolicy);
            StrictIff::exitForm(r, kPolicy);
            StrictIff::enterChunk(r, TAG(N, A, M, E), kPolicy);
            CHECK_STR(StrictIff::readString(r, kPolicy).c_str(), "abc");
            StrictIff::exitChunk(r, kPolicy);
            StrictIff::exitForm(r, kPolicy);
        });
        CHECK_STR(v.c_str(), "");
    }

    void testWrongTags()
    {
        Iff w(64, true, true);
        buildSample(w);
        {
            Iff r(w.getRawDataSize(), w.getRawData(), false);
            // the bound Iff itself is silent on a mismatch ...
            CHECK(!r.enterForm(TAG(B, A, D, D)));
            // ... the strict layer is not
            const std::string v = violationOf([&] { StrictIff::enterForm(r, TAG(B, A, D, D), kPolicy); });
            CHECK(contains(v, "expected FORM BADD"));
            CHECK(contains(v, "ROOT (form)"));          // names what was found instead
            // a refused enter does not move the cursor: the right tag still works
            const std::string ok = violationOf([&] { StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy); });
            CHECK_STR(ok.c_str(), "");
        }
        {
            Iff r(w.getRawDataSize(), w.getRawData(), false);
            StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
            const std::string v = violationOf([&] { StrictIff::enterChunk(r, TAG(D, A, T, A), kPolicy); });   // the next child is a FORM
            CHECK(contains(v, "expected chunk DATA"));
            CHECK(contains(v, "0003 (form)"));
            // optional variants are plain Iff::enter*
            CHECK(!StrictIff::enterOptionalForm(r, TAG(B, A, D, D)));
            CHECK(!StrictIff::enterOptionalChunk(r, TAG(N, A, M, E)));
            CHECK(StrictIff::enterOptionalForm(r, TAG(0, 0, 0, 3)));
            const std::string unread = violationOf([&] { StrictIff::exitForm(r, kPolicy); });                 // the DATA chunk was not read
            CHECK(contains(unread, "unconsumed child DATA (chunk) at end of FORM"));
            StrictIff::goForward(r);
            StrictIff::exitForm(r, kPolicy);
            const std::string end = violationOf([&] { StrictIff::enterChunk(r, TAG(Z, Z, Z, Z), kPolicy); });
            CHECK(contains(end, "expected chunk ZZZZ"));
        }
        {
            Iff r(w.getRawDataSize(), w.getRawData(), false);
            StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
            StrictIff::enterForm(r, TAG(0, 0, 0, 3), kPolicy);
            StrictIff::enterChunk(r, TAG(D, A, T, A), kPolicy);
            StrictIff::exitChunk(r, StrictIff::Policy{ kPolicy.fail, [] { return false; } });   // lenient exit: 8 bytes left, no violation
            StrictIff::exitForm(r, kPolicy);
            // at the end of the form there is no next child
            StrictIff::enterChunk(r, TAG(N, A, M, E), kPolicy);
            StrictIff::exitChunk(r, StrictIff::Policy{ kPolicy.fail, [] { return false; } });
            StrictIff::exitForm(r, kPolicy);
            const std::string v = violationOf([&] { StrictIff::enterVersionForm(r, kPolicy); });
            CHECK(contains(v, "expected a version FORM"));
        }
    }

    void testVersionTags()
    {
        CHECK_EQ(StrictIff::versionOf(TAG(0, 0, 0, 5), kPolicy), 5);
        CHECK_EQ(StrictIff::versionOf(TAG(0, 1, 2, 3), kPolicy), 123);
        const std::string v = violationOf([&] { StrictIff::versionOf(TAG(0, 0, X, 5), kPolicy); });
        CHECK(contains(v, "not a version tag: 00X5"));
        CHECK_STR(StrictIff::describe(0x00010203u).c_str(), "????");      // non printable characters
        CHECK_STR(StrictIff::describe(TAG(F, O, R, M)).c_str(), "FORM");

        Iff w(64, true, true);
        w.insertForm(TAG(R, O, O, T));
        w.insertForm(TAG(Z, 0, 0, 3));
        w.exitForm(false);
        w.exitForm(false);
        Iff r(w.getRawDataSize(), w.getRawData(), false);
        StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
        const std::string bad = violationOf([&] { StrictIff::enterVersionForm(r, kPolicy); });
        CHECK(contains(bad, "not a version tag: Z003"));
    }

    void testTruncatedChunks()
    {
        Iff w(64, true, true);
        w.insertForm(TAG(R, O, O, T));
        w.insertChunk(TAG(D, A, T, A));
        const float f = 2.0f;
        w.insertChunkData(f);              // only 4 bytes
        w.exitChunk(false);
        w.exitForm(false);

        {
            Iff r(w.getRawDataSize(), w.getRawData(), false);
            StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
            StrictIff::enterChunk(r, TAG(D, A, T, A), kPolicy);
            CHECK_EQ(StrictIff::readFloat(r, kPolicy), 2.0f);
            const std::string v = violationOf([&] { StrictIff::readFloat(r, kPolicy); });
            CHECK(contains(v, "truncated chunk: 4 bytes wanted, 0 left"));
        }
        {
            Iff r(w.getRawDataSize(), w.getRawData(), false);
            StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
            StrictIff::enterChunk(r, TAG(D, A, T, A), kPolicy);
            float out[3] = { 0, 0, 0 };
            const std::string v = violationOf([&] { StrictIff::readFloats(r, out, 3, kPolicy); });    // 12 bytes wanted, 4 present
            CHECK(contains(v, "truncated chunk: 12 bytes wanted, 4 left"));
            CHECK(out[0] == 0.0f);                    // nothing was read before the check
            const std::string v8 = violationOf([&] { StrictIff::readInt16(r, kPolicy); StrictIff::readInt16(r, kPolicy); StrictIff::readInt16(r, kPolicy); });
            CHECK(contains(v8, "truncated chunk: 2 bytes wanted, 0 left"));
        }
        {
            // the same read straight on the bound Iff is NOT checked: it reads into the next bytes instead of failing
            Iff r(w.getRawDataSize(), w.getRawData(), false);
            CHECK(r.enterForm(TAG(R, O, O, T)));
            CHECK(r.enterChunk(TAG(D, A, T, A)));
            CHECK_EQ(r.getChunkLengthLeft(), 4);
            (void)r.read_float();
            CHECK_EQ(r.getChunkLengthLeft(), 0);
        }
    }

    void testUnconsumedData()
    {
        Iff w(64, true, true);
        buildSample(w);
        Iff r(w.getRawDataSize(), w.getRawData(), false);
        StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
        StrictIff::enterForm(r, TAG(0, 0, 0, 3), kPolicy);
        StrictIff::enterChunk(r, TAG(D, A, T, A), kPolicy);
        CHECK_EQ(StrictIff::readInt32(r, kPolicy), 7);
        const std::string bytes = violationOf([&] { StrictIff::exitChunk(r, kPolicy); });
        CHECK(contains(bytes, "4 unconsumed bytes at end of chunk"));
        (void)StrictIff::readFloat(r, kPolicy);
        StrictIff::exitChunk(r, kPolicy);
        StrictIff::exitForm(r, kPolicy);
        // the ROOT form still has the NAME chunk
        const std::string children = violationOf([&] { StrictIff::exitForm(r, kPolicy); });
        CHECK(contains(children, "unconsumed child NAME (chunk) at end of FORM"));

        // the switch of the Fatal() users: lenient exits skip like the retail Iff
        g_strict = false;
        const std::string lenient = violationOf([&] { StrictIff::exitForm(r, kPolicy); });
        g_strict = true;
        CHECK_STR(lenient.c_str(), "");
        CHECK_EQ(r.getStackDepth(), 0);
    }

    void testStrings()
    {
        Iff w(64, true, true);
        w.insertForm(TAG(R, O, O, T));
        w.insertChunk(TAG(N, A, M, E));
        const char raw[3] = { 'a', 'b', 'c' };        // no terminator
        w.insertChunkData(raw, 3);
        w.exitChunk(false);
        w.exitForm(false);
        {
            Iff r(w.getRawDataSize(), w.getRawData(), false);
            StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
            StrictIff::enterChunk(r, TAG(N, A, M, E), kPolicy);
            const std::string v = violationOf([&] { StrictIff::readString(r, kPolicy); });
            CHECK(contains(v, "truncated chunk: 1 bytes wanted, 0 left"));
        }
        {
            Iff r(w.getRawDataSize(), w.getRawData(), false);
            StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
            StrictIff::enterChunk(r, TAG(N, A, M, E), kPolicy);
            CHECK_STR(StrictIff::readString(r, kPolicy, true).c_str(), "abc");     // lenient: runs to the end of the chunk
            StrictIff::exitChunk(r, kPolicy);
        }
    }

    void testGoForwardAndTags()
    {
        Iff w(64, true, true);
        buildSample(w);
        Iff r(w.getRawDataSize(), w.getRawData(), false);
        StrictIff::enterForm(r, TAG(R, O, O, T), kPolicy);
        StrictIff::goForward(r);                                  // skips FORM 0003
        CHECK(r.isCurrentChunk());
        StrictIff::goForward(r);                                  // skips the NAME chunk
        CHECK(r.atEndOfForm());
        StrictIff::exitForm(r, kPolicy);

        // a tag stored little endian in chunk data: the bytes "NIAM" are the Tag MAIN
        Iff t(64, true, true);
        t.insertForm(TAG(R, O, O, T));
        t.insertChunk(TAG(T, A, G, S));
        t.insertChunkData("NIAM", 4);
        t.exitChunk(false);
        t.exitForm(false);
        Iff tr(t.getRawDataSize(), t.getRawData(), false);
        StrictIff::enterForm(tr, TAG(R, O, O, T), kPolicy);
        StrictIff::enterChunk(tr, TAG(T, A, G, S), kPolicy);
        CHECK_EQ(StrictIff::readTag(tr, kPolicy), static_cast<Tag>(TAG(M, A, I, N)));
        StrictIff::exitChunk(tr, kPolicy);
        StrictIff::exitForm(tr, kPolicy);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    MemoryBlockManager::install(false);

    std::printf("testWellFormedRead\n");   testWellFormedRead();
    std::printf("testWrongTags\n");        testWrongTags();
    std::printf("testVersionTags\n");      testVersionTags();
    std::printf("testTruncatedChunks\n");  testTruncatedChunks();
    std::printf("testUnconsumedData\n");   testUnconsumedData();
    std::printf("testStrings\n");          testStrings();
    std::printf("testGoForwardAndTags\n"); testGoForwardAndTags();

    std::printf("strict_iff_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
