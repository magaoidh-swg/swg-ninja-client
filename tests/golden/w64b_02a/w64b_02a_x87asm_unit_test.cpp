// w64b_02a_x87asm_unit_test.cpp -- properties of the x87 routines of the shared libraries beyond the values they return.
// The same checks run on x86 (inline assembly) and x64 (ml64 routines).
//
//   1. the machine state a routine leaves: the x87 register stack empty (FXSAVE's tag byte 0) and the hardware control word as it was (x64: the routines
//      restore the caller's word, as the x64 calling convention requires; x86: the word the thread selected), the thread's (software) word unchanged
//   2. the routines compute under the thread's word: at 24 bit precision the rounded results have at most 24 significant bits, the precision and the
//      rounding control change the results, the same word gives the same results
//   3. the routines X87Instructions.h gives x64 in place of the inline blocks of the product equal those blocks: X87.h's fsin / fpatan / ln / pow / fsinFloat,
//      X87Math::sin, X87::fpatanToFloat, PolySolver::cubeRoot's pow, YawedBox's fcos / fsin and ShapeUtils::transform_yt's fpatan (on x86 this compares two
//      inline-assembly bodies, the product's and X87Instructions.h's; on x64 it holds by construction and is checked anyway)
//   4. GroundLoadWork's workers compute under the caller's x87 word (x64: the software word, captureFpuState / applyFpuState)
//   5. (with --client, the client install) the terrain generator's precision guard: ChunkGenerator::generateHeightExpensive gives the same heights whatever
//      precision the calling thread had, and leaves the thread's word as it was (x64: X87::PrecisionScope on the software word)
#include "AxialBox.h"
#include "ChunkGenerator.h"
#include "ClientInstall.h"
#include "GroundLoadWork.h"
#include "PolySolver.h"
#include "ShapeUtils.h"
#include "Terrain.h"
#include "TerrainModificationHelper.h"
#include "Transform.h"
#include "Vector.h"
#include "X87.h"
#include "X87Instructions.h"
#include "X87Math.h"
#include "X87Precision.h"

#include <immintrin.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    int g_failures = 0;
    int g_checks = 0;

    void check(bool ok, const char *what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL: %s\n", what);
        }
    }

    uint64_t bitsOf(double v)
    {
        uint64_t b;
        std::memcpy(&b, &v, sizeof(b));
        return b;
    }
    uint32_t bitsOf(float v)
    {
        uint32_t b;
        std::memcpy(&b, &v, sizeof(b));
        return b;
    }
    bool same(double a, double b) { return bitsOf(a) == bitsOf(b); }
    bool same(float a, float b) { return bitsOf(a) == bitsOf(b); }

    // an xorshift stream, floats built from bits only
    struct Rng
    {
        uint64_t s;
        explicit Rng(uint64_t seed) : s(seed) {}
        uint32_t next()
        {
            s ^= s << 13;
            s ^= s >> 7;
            s ^= s << 17;
            return static_cast<uint32_t>(s >> 16);
        }
        // a double with the exponent 2^e, e in [lo, hi), random mantissa and sign
        double wide(int lo, int hi)
        {
            const uint64_t exponent = static_cast<uint64_t>(1023 + lo + static_cast<int>(next() % static_cast<uint32_t>(hi - lo)));
            const uint64_t bits = (exponent << 52) | (static_cast<uint64_t>(next() & 0xfffff) << 32) | next() | (static_cast<uint64_t>(next() & 1u) << 63);
            double v;
            std::memcpy(&v, &bits, sizeof(v));
            return v;
        }
        double positive(int lo, int hi)
        {
            const double v = wide(lo, hi);
            return v < 0.0 ? -v : v;
        }
        float floatIn(int lo, int hi) { return static_cast<float>(wide(lo, hi)); }
    };

    // the x87 state of the hardware (FXSAVE): control word, the abridged tag byte (a bit per register in use)
    struct HardwareState
    {
        unsigned short controlWord;
        unsigned char tags;
    };
    HardwareState hardwareState()
    {
        alignas(16) unsigned char area[512];
        std::memset(area, 0, sizeof(area));
        _fxsave(area);
        HardwareState h;
        h.controlWord = static_cast<unsigned short>(area[0] | (area[1] << 8));
        h.tags = area[4];
        return h;
    }

    // one call of every x87 routine of the shared libraries (the results are discarded)
    volatile double g_sink = 0.0;
    void callEveryRoutine(double a, float f)
    {
        double sum = 0.0;
        sum += X87::Instr::fsin(a) + X87::Instr::fsinToFloat(a) + X87::Instr::fcos(a) + X87::Instr::fcosToFloat(a) + X87::Instr::fptan(a);
        sum += X87::Instr::fpatan(a, 0.5) + X87::Instr::fpatanToFloat(a, -2.0) + X87::Instr::ln(a < 0 ? -a : a) + X87::Instr::powPositive(0.75, a);
        sum += X87::Instr::acosToFloat(0.25) + X87::fpatanToFloat(f, 3.0f) + X87Math::sin(a);
        float asFloat = 0.0f;
        sum += swg::terrain::x87::lnRatio(3.0, 1.5) + swg::terrain::x87::lnOverFloat(7.0, f) + swg::terrain::x87::powPositiveWithFloat(0.3, 1.7, &asFloat) + asFloat;
        sum += swg::terrain::x87::directionValue(1.0, a, 0.75f);
        Transform t;
        t.yaw_l(f);
        t.pitch_l(f);
        t.roll_l(f);
        sum += t.matrix[0][0];
        swg::terrain::Transform2d m;
        swg::terrain::rotateTransform2d(m, f);
        sum += m.m00;
        double cubic[4] = {0.5, -3.0, 0.0, 1.0};   // three real roots: the fpatan / fcos sequence
        double roots[3];
        sum += PolySolver::solveCubic(cubic, roots) + PolySolver::cubeRoot(a);
        const YawedBox box(AxialBox(Vector(-1.0f, -1.0f, -1.0f), Vector(1.0f, 2.0f, 3.0f)), f);
        sum += box.axisX.x;
        g_sink = sum;
    }

    const unsigned short kWords[] = {0x007f, 0x027f, 0x037f, 0x047f, 0x0a7f, 0x0e7f, 0x0c7f, 0x087f};

    // ---- 1. the machine state after the routines ---------------------------------------------------------------------------------------------------
    void testMachineState()
    {
        std::printf("-- 1. the machine state a routine leaves\n");
        const unsigned short threadWord = X87::controlWord();
        const HardwareState start = hardwareState();
        std::printf("   thread word 0x%04x, hardware word 0x%04x, tags 0x%02x at the start\n", threadWord, start.controlWord, start.tags);
        check(start.tags == 0, "the x87 stack is empty at the start");
        Rng g(0xb101);
        for (unsigned short word : kWords)
        {
            X87::setControlWord(word);
            const unsigned short selected = X87::controlWord();
            bool stackEmpty = true, hardwareKept = true, wordKept = true;
            for (int i = 0; i < 50; ++i)
            {
                callEveryRoutine(g.wide(-10, 70), g.floatIn(-8, 4));
                const HardwareState h = hardwareState();
                stackEmpty = stackEmpty && h.tags == 0;
#if defined(_M_X64)
                hardwareKept = hardwareKept && h.controlWord == start.controlWord;   // x64: the routines load the caller's word back
#else
                hardwareKept = hardwareKept && h.controlWord == selected;            // x86: the thread's word is the hardware word
#endif
                wordKept = wordKept && X87::controlWord() == selected;
            }
            char what[200];
            std::snprintf(what, sizeof(what), "word 0x%04x (reads 0x%04x): the x87 stack is empty after every routine", word, selected);
            check(stackEmpty, what);
            std::snprintf(what, sizeof(what), "word 0x%04x: the hardware control word after the routines is the %s", word,
#if defined(_M_X64)
                          "caller's (the x64 convention)"
#else
                          "thread's"
#endif
            );
            check(hardwareKept, what);
            std::snprintf(what, sizeof(what), "word 0x%04x: the routines leave the thread's word alone", word);
            check(wordKept, what);
        }
        X87::setControlWord(threadWord);
        check(X87::controlWord() == threadWord, "the thread's word is back");
    }

    // ---- 2. the routines compute under the thread's word -------------------------------------------------------------------------------------------
    // at 24 bit precision a result of an fadd / fmul / faddp that is stored as a double has at most 24 significant bits (its 29 low mantissa bits are 0)
    bool fits24(double v)
    {
        const uint64_t b = bitsOf(v);
        return (b & 0x7ff0000000000000ull) == 0 || (b & 0x7ff0000000000000ull) == 0x7ff0000000000000ull || (b & 0x1fffffffull) == 0;
    }

    void testThreadWord()
    {
        std::printf("-- 2. the routines compute under the thread's x87 word\n");
        const unsigned short threadWord = X87::controlWord();
        Rng g(0xb201);
        int pc24Fits = 0, pc53Wide = 0, roundingDiffers = 0, precisionDiffers = 0, repeatsEqual = 0;
        const int n = 300;
        for (int i = 0; i < n; ++i)
        {
            const double y = g.wide(-4, 4), x = g.wide(-4, 4), base = g.positive(-10, 0), exponent = g.wide(-3, 3), v = g.positive(-20, 20);
            const float k = g.floatIn(-2, 2), angle = g.floatIn(-6, 3);
            Transform t;
            t.matrix[0][0] = g.floatIn(-2, 2);
            t.matrix[0][2] = g.floatIn(-2, 2);

            X87::setControlWord(0x007f);   // 24 bit, nearest
            const double dir24 = swg::terrain::x87::directionValue(y, x, k), pow24 = X87::Instr::powPositive(base, exponent);
            const double ratio24 = swg::terrain::x87::lnRatio(v, 3.0);
            const float acos24 = X87::Instr::acosToFloat(y / 16.0);
            Transform yaw24 = t;
            yaw24.yaw_l(angle);
            const double dir24again = swg::terrain::x87::directionValue(y, x, k);
            X87::setControlWord(0x027f);   // 53 bit, nearest
            const double dir53 = swg::terrain::x87::directionValue(y, x, k), pow53 = X87::Instr::powPositive(base, exponent);
            const float acos53 = X87::Instr::acosToFloat(y / 16.0);
            Transform yaw53 = t;
            yaw53.yaw_l(angle);
            X87::setControlWord(0x0e7f);   // 53 bit, chop
            const double dirChop = swg::terrain::x87::directionValue(y, x, k);
            X87::setControlWord(threadWord);

            if (fits24(dir24) && fits24(pow24) && fits24(ratio24))
                ++pc24Fits;
            if (!fits24(dir53) || !fits24(pow53))
                ++pc53Wide;
            if (!same(dirChop, dir53))
                ++roundingDiffers;
            if (!same(acos24, acos53) || !same(yaw24.matrix[0][0], yaw53.matrix[0][0]) || !same(yaw24.matrix[0][2], yaw53.matrix[0][2]))
                ++precisionDiffers;
            if (same(dir24, dir24again))
                ++repeatsEqual;
        }
        std::printf("   %d of %d: 24 bit results fit 24 bits; %d have wider 53 bit results; rounding control changed %d; precision changed acos / yaw_l in %d\n",
                    pc24Fits, n, pc53Wide, roundingDiffers, precisionDiffers);
        check(pc24Fits == n, "at 24 bit precision directionValue, the CRT pow and lnRatio round to 24 bits (every case)");
        check(pc53Wide > n / 2, "at 53 bit precision most results are wider than 24 bits");
        check(roundingDiffers > 0, "the rounding control of the word reaches the routines (chop differs from nearest)");
        check(precisionDiffers > 0, "the precision control of the word reaches acosToFloat / Transform::yaw_l");
        check(repeatsEqual == n, "the same word gives the same result");
        check(X87::controlWord() == threadWord, "the thread's word is back");
    }

    // ---- 3. X87Instructions.h equals the product's inline blocks -------------------------------------------------------------------------------------
    void testSameAsProduct()
    {
        std::printf("-- 3. the routines of X87Instructions.h equal the product's x87 blocks\n");
        const unsigned short threadWord = X87::controlWord();
        Rng g(0xb301);
        int mismatches[10] = {};
        const char *const names[10] = {"X87.h fsin", "X87.h fpatan", "X87.h ln", "X87.h powPositive (fld base; fld exponent; fxch)", "X87.h fsinFloat",
                                       "X87Math::sin", "X87::fpatanToFloat", "PolySolver::cubeRoot (CRT pow of x^(1/3))", "YawedBox fcos / fsin",
                                       "ShapeUtils::transform_yt fpatan"};
        int cases = 0;
        for (unsigned short word : kWords)
        {
            for (int i = 0; i < 150; ++i)
            {
                const double a = (i % 10 == 0) ? g.wide(55, 70) : g.wide(-8, 6);
                const double y = g.wide(-6, 6), x = (i % 13 == 0) ? 0.0 : g.wide(-6, 6), v = g.positive(-40, 40);
                const double base = g.positive(-30, 30), exponent = g.wide(-4, 4), cube = g.wide(-40, 40);
                const float yf = g.floatIn(-6, 6), xf = g.floatIn(-6, 6), yaw = g.floatIn(-6, 3);
                Transform t;
                t.matrix[0][2] = g.floatIn(-3, 3);
                t.matrix[2][2] = (i % 17 == 0) ? 0.0f : g.floatIn(-3, 3);
                const AxialBox box(Vector(-1.0f, -2.0f, -3.0f), Vector(4.0f, 5.0f, 6.0f));

                X87::setControlWord(word);
                const bool m0 = !same(swg::terrain::x87::fsin(a), X87::Instr::fsin(a));
                const bool m1 = !same(swg::terrain::x87::fpatan(y, x), X87::Instr::fpatan(y, x));
                const bool m2 = !same(swg::terrain::x87::ln(v), X87::Instr::ln(v));
                const bool m3 = !same(swg::terrain::x87::powPositive(base, exponent), X87::Instr::powPositive(base, exponent));
                const bool m4 = !same(swg::terrain::x87::fsinFloat(a), X87::Instr::fsinToFloat(a));
                const bool m5 = !same(X87Math::sin(a), X87::Instr::fsin(a));
                const bool m6 = !same(X87::fpatanToFloat(yf, xf), X87::Instr::fpatanToFloat(static_cast<double>(yf), static_cast<double>(xf)));
                const double third = 0.3333333333333333;   // PolySolver's kThird
                const double expected = cube > 0.0 ? X87::Instr::powPositive(cube, third) : -X87::Instr::powPositive(-cube, third);
                const bool m7 = !same(PolySolver::cubeRoot(cube), expected);
                const YawedBox turned(box, yaw);
                const bool m8 = !same(turned.axisX.x, X87::Instr::fcosToFloat(static_cast<double>(yaw))) ||
                                !same(turned.axisZ.x, X87::Instr::fsinToFloat(static_cast<double>(yaw)));
                const YawedBox moved = ShapeUtils::transform_yt(box, t);
                const float movedYaw = X87::Instr::fpatanToFloat(static_cast<double>(t.matrix[0][2]), static_cast<double>(t.matrix[2][2]));
                const bool m9 = !same(moved.axisX.x, X87::Instr::fcosToFloat(static_cast<double>(movedYaw)));
                X87::setControlWord(threadWord);
                const bool m[10] = {m0, m1, m2, m3, m4, m5, m6, m7, m8, m9};
                for (int k = 0; k < 10; ++k)
                    mismatches[k] += m[k] ? 1 : 0;
                ++cases;
            }
        }
        for (int k = 0; k < 10; ++k)
        {
            char what[200];
            std::snprintf(what, sizeof(what), "%s equals X87Instructions.h (%d of %d cases differ, 8 control words)", names[k], mismatches[k], cases);
            check(mismatches[k] == 0, what);
        }
    }

    // ---- 4. GroundLoadWork's workers ------------------------------------------------------------------------------------------------------------------
    void testGroundLoadWork()
    {
        std::printf("-- 4. GroundLoadWork's workers compute under the caller's x87 word\n");
        GroundLoadWork::setNumberOfWorkersForTesting(3);
        const unsigned short threadWord = X87::controlWord();
        const DWORD caller = GetCurrentThreadId();
        int itemsOnWorkers = 0;
        for (unsigned short word : kWords)
        {
            X87::setControlWord(word);
            const unsigned short selected = X87::controlWord();
            std::atomic<int> wrong{0};
            std::atomic<int> onWorkers{0};
            std::atomic<int> resultsDiffer{0};
            const double expected = X87::Instr::powPositive(0.3, 1.7) + swg::terrain::x87::directionValue(1.0, 3.0, 1.1f);
            GroundLoadWork::parallelFor(400, [&](int) {
                if (X87::controlWord() != selected)
                    wrong.fetch_add(1);
                if (!same(X87::Instr::powPositive(0.3, 1.7) + swg::terrain::x87::directionValue(1.0, 3.0, 1.1f), expected))
                    resultsDiffer.fetch_add(1);
                if (GetCurrentThreadId() != caller)
                    onWorkers.fetch_add(1);
                volatile double w = 1.0;
                for (int k = 0; k < 3000; ++k)
                    w = w * 1.0000001 + 1e-9;
            });
            X87::setControlWord(threadWord);
            itemsOnWorkers += onWorkers.load();
            char what[200];
            std::snprintf(what, sizeof(what), "word 0x%04x: every item read the caller's word (%d wrong, %d items on workers)", word, wrong.load(), onWorkers.load());
            check(wrong.load() == 0, what);
            std::snprintf(what, sizeof(what), "word 0x%04x: every item computed the caller's x87 results (%d differ)", word, resultsDiffer.load());
            check(resultsDiffer.load() == 0, what);
        }
        check(itemsOnWorkers > 0, "the workers ran items (otherwise the checks above saw only the caller)");
        check(GroundLoadWork::getStatistics().fpuMismatches == 0, "no worker failed to take the job's x87 / SSE state");
        std::atomic<int> wrong{0};
        GroundLoadWork::parallelFor(200, [&](int) {
            if (X87::controlWord() != threadWord)
                wrong.fetch_add(1);
        });
        check(wrong.load() == 0, "a job after those runs with the caller's (start) word again: the workers restored their own words");
        std::printf("   %d items ran on workers\n", itemsOnWorkers);
    }

    // ---- 5. the terrain generator's precision guard -------------------------------------------------------------------------------------------------------
    void testTerrainGuard(const std::string &clientDir)
    {
        std::printf("-- 5. the terrain generator's precision guard (generateHeightExpensive)\n");
        ClientInstall inst;
        std::vector<uint8_t> bytes;
        if (clientDir.empty() || !inst.load(clientDir) || !inst.vfs.open("terrain/naboo.trn", bytes) || bytes.empty())
        {
            std::printf("   SKIPPED: no client install with terrain/naboo.trn at '%s'\n", clientDir.c_str());
            return;
        }
        using namespace swg::terrain;
        Terrain t;
        ParseReport report;
        check(t.load(bytes, report), "naboo.trn parses");
        const TerrainFileReader reader = [&](const std::string &name, std::vector<uint8_t> &out) { return inst.vfs.open(name, out); };
        const unsigned short threadWord = X87::controlWord();
        // A generator keeps state between calls (its caches), so the comparison is between whole sequences: fresh generators of each precision run the same
        // samples in the same order, once with the thread at 24 bits and once at 53 bits.
        const int n = 48;
        std::vector<float> heights[2][2];   // [thread word 24 / 53][generator PC24 / PC53]
        int wordChanged = 0;
        for (int phase = 0; phase < 2; ++phase)
        {
            const unsigned short word = phase == 0 ? 0x007f : 0x027f;
            const ChunkGenerator gen24(t, FpPrecision::PC24, reader);
            const ChunkGenerator gen53(t, FpPrecision::PC53, reader);
            Rng g(0xb501);
            for (int i = 0; i < n; ++i)
            {
                const float x = static_cast<float>(static_cast<int>(g.next() % 16000u) - 8000) * 0.97f;
                const float z = static_cast<float>(static_cast<int>(g.next() % 16000u) - 8000) * 0.93f;
                X87::setControlWord(word);
                heights[phase][0].push_back(gen24.generateHeightExpensive(x, z));
                wordChanged += X87::controlWord() != word ? 1 : 0;
                heights[phase][1].push_back(gen53.generateHeightExpensive(x, z));
                wordChanged += X87::controlWord() != word ? 1 : 0;
                X87::setControlWord(threadWord);
            }
        }
        int guardDiffers = 0, precisionMatters = 0;
        for (int i = 0; i < n; ++i)
        {
            const size_t k = static_cast<size_t>(i);
            guardDiffers += (!same(heights[0][0][k], heights[1][0][k]) || !same(heights[0][1][k], heights[1][1][k])) ? 1 : 0;
            precisionMatters += !same(heights[0][0][k], heights[0][1][k]) ? 1 : 0;
        }
        std::printf("   %d samples: the thread's precision changed %d heights, the generator's precision %d, the word after a call differed %d times\n", n,
                    guardDiffers, precisionMatters, wordChanged);
        check(guardDiffers == 0, "a generator computes at its own precision whatever the thread's word is (the guard selects it)");
        check(wordChanged == 0, "the guard restores the thread's word");
        check(precisionMatters > 0, "the two precisions give different heights (otherwise the check above proves nothing)");
    }
}

int main(int argc, char **argv)
{
    std::string clientDir;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], "--client") == 0)
            clientDir = argv[i + 1];
#if defined(_M_X64)
    std::printf("w64b_02a_x87asm_unit_test (x64: ml64 routines under the software x87 word)\n");
#else
    std::printf("w64b_02a_x87asm_unit_test (x86: inline assembly under the hardware x87 word)\n");
#endif
    testMachineState();
    testThreadWord();
    testSameAsProduct();
    testGroundLoadWork();
    testTerrainGuard(clientDir);
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
