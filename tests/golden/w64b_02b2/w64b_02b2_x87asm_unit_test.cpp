// w64b_02b2_x87asm_unit_test.cpp -- properties of the client x87 routines (X87ClientSequences.h) beyond the values they return.
// The same checks run on x86 (inline assembly) and x64 (ml64 routines).
//
//   1. the machine state a routine leaves: the x87 register stack empty (FXSAVE's tag byte 0), the hardware control word as it was (x64: the routines restore
//      the caller's word, as the x64 calling convention requires; x86: the word the thread selected), the thread's (software) word unchanged
//   2. an independent oracle where the sequence has one: the sync stamp seconds (fild * 0.001f stored as a float) is the exactly rounded product at 24 and 64
//      bit precision (an integer computation), the others agree with the C library within the tolerance of a float / double result
//   3. the thread's word reaches the routines: the precision and the rounding control change results of the sequences whose arithmetic they round
#include "Transform.h"
#include "Vector.h"
#include "X87ClientSequences.h"
#include "X87Instructions.h"
#include "X87Precision.h"

#include <immintrin.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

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

    struct Rng
    {
        uint64_t s;
        explicit Rng(uint64_t seed) : s(seed) {}
        uint32_t next()
        {
            s = s * 6364136223846793005ull + 1442695040888963407ull;
            return static_cast<uint32_t>(s >> 33);
        }
        float range(float lo, float hi) { return lo + (hi - lo) * (static_cast<float>(next() & 0xffffff) / 16777216.0f); }
    };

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

    uint32_t bitsOf(float v)
    {
        uint32_t b;
        std::memcpy(&b, &v, sizeof(b));
        return b;
    }

    volatile double g_sink = 0.0;
    void callEveryRoutine(float f, double d)
    {
        double sum = 0.0;
        sum += X87Client::radarNormRoot(d, d * 0.5, std::fabs(d) + 1.0) + X87Client::radarExtMul(d, 0.75);
        sum += X87Client::tanHalf(f) + X87Client::cotHalf(f) + X87Client::wanderDegreesToRadians(d) + X87Client::fildMulToFloat(static_cast<int>(d), 0.001f);
        float io[7] = {f, 1.5f, 40.0f, 1.1f, 0.0f, 0.0f, 0.0f};
        for (int shape = 0; shape < 4; ++shape)
        {
            X87Client::curvePoint(shape, io);
            sum += io[4] + io[5] + io[6];
        }
        const float yaw[5] = {f, 0.25f, 0.5f, -0.5f, 0.75f};
        const float v3[3] = {f, 1.0f, -2.0f};
        const float heading[4] = {0.3f, f, 3.1415927f, 180.0f};
        sum += X87Client::yawCorrection(yaw) + X87Client::computePitch(v3) + X87Client::turns(f, 0.5f, 6.2831855f) + static_cast<double>(X87Client::headingTruncated(heading));
        g_sink = sum;
    }

    const unsigned short kWords[] = {0x007f, 0x027f, 0x037f, 0x047f, 0x0a7f, 0x0e7f, 0x0c7f, 0x087f};

    void testMachineState()
    {
        std::printf("-- 1. the machine state a routine leaves\n");
        const HardwareState start = hardwareState();
        check(start.tags == 0, "the x87 stack is empty at the start");
        Rng g(0xc101);
        for (unsigned short word : kWords)
        {
            X87::setControlWord(word);
            const unsigned short selected = X87::controlWord();
            bool stackEmpty = true, hardwareKept = true, wordKept = true;
            for (int i = 0; i < 50; ++i)
            {
                callEveryRoutine(g.range(-8.0f, 8.0f), static_cast<double>(g.range(-500.0f, 500.0f)));
                const HardwareState h = hardwareState();
                stackEmpty = stackEmpty && h.tags == 0;
#if defined(_M_X64)
                hardwareKept = hardwareKept && h.controlWord == start.controlWord;
#else
                hardwareKept = hardwareKept && h.controlWord == selected;
#endif
                wordKept = wordKept && X87::controlWord() == selected;
            }
            char what[200];
            std::snprintf(what, sizeof(what), "word 0x%04x: the x87 stack is empty after every routine", word);
            check(stackEmpty, what);
            std::snprintf(what, sizeof(what), "word 0x%04x: the hardware control word is the caller's after every routine", word);
            check(hardwareKept, what);
            std::snprintf(what, sizeof(what), "word 0x%04x: the thread's word is unchanged", word);
            check(wordKept, what);
        }
        X87::setControlWord(0x027f);
    }

    // the exactly rounded float of delta * 0.001f (round to nearest even), an integer computation: 0.001f = 8589935 * 2^-33
    float exactProduct(int delta)
    {
        const int64_t m = 8589935;   // the 24 bit mantissa of 0.001f
        const int64_t p = static_cast<int64_t>(delta) * m;   // |p| < 2^55
        if (p == 0)
            return 0.0f;
        const bool negative = p < 0;
        uint64_t exact = static_cast<uint64_t>(negative ? -p : p);
        int bits = 0;
        while ((exact >> bits) != 0)
            ++bits;
        const int drop = bits > 24 ? bits - 24 : 0;
        uint64_t kept = exact >> drop;
        if (drop > 0)
        {
            const uint64_t remainder = exact & ((1ull << drop) - 1);
            const uint64_t halfway = 1ull << (drop - 1);
            if (remainder > halfway || (remainder == halfway && (kept & 1u)))
                ++kept;
        }
        double value = static_cast<double>(kept) * std::ldexp(1.0, drop - 33);   // exact: kept <= 2^24
        return static_cast<float>(negative ? -value : value);
    }

    void testOracles()
    {
        std::printf("-- 2. independent oracles\n");
        Rng g(0xc201);
        for (unsigned short word : {static_cast<unsigned short>(0x007f), static_cast<unsigned short>(0x037f)})
        {
            X87::setControlWord(word);
            int different = 0;
            for (int i = 0; i < 20000; ++i)
            {
                const int delta = (i % 5 == 0) ? static_cast<int>(g.next() * 2654435761u) : static_cast<int>(g.next() % 400001) - 200000;
                if (X87Client::fildMulToFloat(delta, 0.001f) != exactProduct(delta))
                    ++different;
            }
            char what[160];
            std::snprintf(what, sizeof(what), "word 0x%04x: fild * 0.001f is the exactly rounded float (20000 deltas, %d differ)", word, different);
            check(different == 0, what);
        }
        X87::setControlWord(0x027f);

        int bad = 0;
        for (int i = 0; i < 500; ++i)
        {
            const float angle = g.range(-3.0f, 3.0f);
            const float t = X87Client::tanHalf(angle);
            const float c = X87Client::cotHalf(angle);
            const double wantTan = std::tan(static_cast<double>(angle) * 0.5);
            if (!(std::fabs(t - wantTan) <= 1e-6 * std::fabs(wantTan) + 1e-30) || !(std::fabs(c - 1.0 / wantTan) <= 2e-6 * std::fabs(1.0 / wantTan)))
                ++bad;
            float io[7] = {angle, 1.5f, 40.0f, 1.1f, 0.0f, 0.0f, 0.0f};
            X87Client::curvePoint(0, io);
            const double x = std::cos(static_cast<double>(angle)) * 1.5 * 40.0;
            if (!(std::fabs(io[4] - x) <= 1e-5 * (std::fabs(x) + 1.0)) || !(std::fabs(io[6] - std::sin(static_cast<double>(angle)) * 60.0) <= 1e-4))
                ++bad;
            X87Client::curvePoint(1, io);
            if (!(std::fabs(io[4] + x) <= 1e-5 * (std::fabs(x) + 1.0)))
                ++bad;
            const float heading[4] = {g.range(-1.0f, 1.0f), g.range(-1.0f, 1.0f), 3.1415927f, 180.0f};
            const double degrees = std::atan2(static_cast<double>(heading[0]), static_cast<double>(heading[1])) / 3.14159265358979 * 180.0;
            if (std::fabs(static_cast<double>(X87Client::headingTruncated(heading)) - degrees) > 1.0001)
                ++bad;
            const float v[3] = {g.range(-9.0f, 9.0f), g.range(-9.0f, 9.0f), g.range(-9.0f, 9.0f)};
            const double pitch = std::atan2(-static_cast<double>(v[1]), std::sqrt(static_cast<double>(v[2]) * v[2] + static_cast<double>(v[0]) * v[0]));
            if (std::fabs(X87Client::computePitch(v) - pitch) > 1e-5)
                ++bad;
            const double a = g.range(-900.0f, 900.0f), b = g.range(-900.0f, 900.0f), big = std::fabs(a) + std::fabs(b) + 1.0;
            const double root = X87Client::radarNormRoot(a, b, big);
            const double want = std::sqrt((a / big) * (a / big) + (b / big) * (b / big));
            if (!(std::fabs(root - want) <= 1e-15 * want + 1e-300))
                ++bad;
            if (std::fabs(X87Client::radarExtMul(a, b) - a * b) > 1e-12 * std::fabs(a * b))
                ++bad;
            const double deg = g.range(-720.0f, 720.0f);
            if (std::fabs(X87Client::wanderDegreesToRadians(deg) - deg * 3.14159265358979 / 180.0) > 1e-5 * (std::fabs(deg) * 0.0175 + 1e-3))
                ++bad;
        }
        char what[160];
        std::snprintf(what, sizeof(what), "the routines agree with the C library (500 rounds, %d out of tolerance)", bad);
        check(bad == 0, what);
    }

    void testWordReachesRoutines()
    {
        std::printf("-- 3. the thread's word reaches the routines\n");
        Rng g(0xc301);
        int precisionChanged = 0, roundingChanged = 0;
        for (int i = 0; i < 300; ++i)
        {
            const int delta = static_cast<int>(g.next() % 2000001) - 1000000;
            const float factor = 0.001f;
            const double deg = g.range(-720.0f, 720.0f) * 1.0000001;
            const float v[5] = {g.range(-3.0f, 3.0f), g.range(-1.0f, 1.0f), g.range(-1.0f, 1.0f), g.range(-1.0f, 1.0f), g.range(-1.0f, 1.0f)};
            X87::setControlWord(0x007f);
            const uint32_t a24 = bitsOf(X87Client::wanderDegreesToRadians(deg)) ^ bitsOf(X87Client::fildMulToFloat(delta, factor)) ^ bitsOf(X87Client::yawCorrection(v));
            X87::setControlWord(0x037f);
            const uint32_t a64 = bitsOf(X87Client::wanderDegreesToRadians(deg)) ^ bitsOf(X87Client::fildMulToFloat(delta, factor)) ^ bitsOf(X87Client::yawCorrection(v));
            X87::setControlWord(0x0c7f);
            const uint32_t chop24 = bitsOf(X87Client::wanderDegreesToRadians(deg)) ^ bitsOf(X87Client::fildMulToFloat(delta, factor)) ^ bitsOf(X87Client::yawCorrection(v));
            X87::setControlWord(0x007f);
            const uint32_t again = bitsOf(X87Client::wanderDegreesToRadians(deg)) ^ bitsOf(X87Client::fildMulToFloat(delta, factor)) ^ bitsOf(X87Client::yawCorrection(v));
            if (a24 != a64)
                ++precisionChanged;
            if (a24 != chop24)
                ++roundingChanged;
            check(a24 == again, "the same word gives the same results");
        }
        X87::setControlWord(0x027f);
        char what[160];
        std::snprintf(what, sizeof(what), "the precision control changes results (%d of 300)", precisionChanged);
        check(precisionChanged > 0, what);
        std::snprintf(what, sizeof(what), "the rounding control changes results (%d of 300)", roundingChanged);
        check(roundingChanged > 0, what);
    }
}

int main()
{
    testMachineState();
    testOracles();
    testWordReachesRoutines();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
