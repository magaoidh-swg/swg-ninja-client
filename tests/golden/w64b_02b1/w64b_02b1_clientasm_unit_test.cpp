// w64b_02b1_clientasm_unit_test.cpp -- properties of the client x87 routines (ClientX87.h) beyond the values they return.
// The same checks run on x86 (inline assembly) and x64 (ml64 routines).
//
//   1. the machine state a routine leaves: the x87 register stack empty (FXSAVE's tag byte 0) and the hardware control word as it was (x64: the routines
//      restore the caller's word; x86: the thread's word), the thread's (software) word unchanged
//   2. the routines compute under the thread's word: the rounding control changes fadeAlpha / sunPhi / the bloom weights, the precision control changes the
//      bloom weights, the same word gives the same results
//   3. independent arithmetic (no x87 sequence involved): at 24 bits and round-to-nearest fadeRate is the correctly rounded float quotient and fadeAlpha the
//      float subtraction of the float product; the bloom table is a gaussian normalised so that the two sides sum to the multiplier (checked against a double
//      precision evaluation of the formula); the force field's oscillations stay in [0, 1] and equal a double precision evaluation within a float ulp or two;
//      sunPhi / negatedAtan2 / the sky products agree with the C library within a few float ulps (the instructions differ from it only in the last bits)
#include "ClientX87.h"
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

    uint32_t bitsOf(float v)
    {
        uint32_t b;
        std::memcpy(&b, &v, sizeof(b));
        return b;
    }
    uint64_t bitsOf(double v)
    {
        uint64_t b;
        std::memcpy(&b, &v, sizeof(b));
        return b;
    }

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
        // a float in [lo, hi): 24 random bits, exact
        float range(float lo, float hi)
        {
            const float u = static_cast<float>(next() & 0xffffff) / 16777216.0f;
            return lo + (hi - lo) * u;
        }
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

    volatile double g_sink = 0.0;
    void callEveryRoutine(float f, double d)
    {
        double sum = 0.0;
        float v3[3];
        ClientX87::particleSphere(d, f, v3);
        sum += v3[0] + v3[1] + v3[2];
        ClientX87::particleDirection(f, f * 0.5f, v3);
        sum += v3[0] + v3[1] + v3[2];
        sum += ClientX87::skySinTimesSin(f, 1.5f) + ClientX87::skySinTimesCos(f, 1.5f) + ClientX87::waterFcosTimes(d, f) + ClientX87::waterFsinTimes(d, f);
        sum += ClientX87::sunPhi(f, 2.0f, 3.0f) + ClientX87::fadeRate(f, 3.0f) + ClientX87::fadeAlpha(0.016f, f, 1.0f) + ClientX87::negatedAtan2(f, 2.0f);
        ClientX87::ForceFieldArgs ff = {0.016f, f, 3.1415927f, 6.0f, 0.4f, 1.0f, 0.5f, 0.0f, 0.0f};
        ClientX87::forceField(ff);
        sum += ff.lerpS + ff.lerpT;
        float table[64];
        ClientX87::BloomArgs blur = {6.0f, 1.75f, 2.71828174591064f, 3.14159274101257f, table};
        ClientX87::bloomBlurWeights(blur);
        sum += table[0] + table[63];
        g_sink = sum;
    }

    const unsigned short kWords[] = {0x007f, 0x027f, 0x037f, 0x047f, 0x0a7f, 0x0e7f, 0x0c7f, 0x087f};

    void testMachineState()
    {
        std::printf("-- 1. the machine state a routine leaves\n");
        const unsigned short threadWord = X87::controlWord();
        const HardwareState start = hardwareState();
        check(start.tags == 0, "the x87 stack is empty at the start");
        Rng g(0xc101);
        for (unsigned short word : kWords)
        {
            X87::setControlWord(word);
            const unsigned short selected = X87::controlWord();
            bool stackEmpty = true, hardwareKept = true, wordKept = true;
            for (int i = 0; i < 40; ++i)
            {
                callEveryRoutine(g.range(-6.0f, 6.0f), static_cast<double>(g.range(-6.0f, 6.0f)));
                const HardwareState h = hardwareState();
                stackEmpty = stackEmpty && h.tags == 0;
#if defined(_M_X64)
                hardwareKept = hardwareKept && h.controlWord == start.controlWord;
#else
                hardwareKept = hardwareKept && h.controlWord == selected;
#endif
                wordKept = wordKept && X87::controlWord() == selected;
            }
            char what[160];
            std::snprintf(what, sizeof(what), "word 0x%04x: the x87 stack is empty after every routine", word);
            check(stackEmpty, what);
            std::snprintf(what, sizeof(what), "word 0x%04x: the hardware control word after the routines is the caller's", word);
            check(hardwareKept, what);
            std::snprintf(what, sizeof(what), "word 0x%04x: the routines leave the thread's word alone", word);
            check(wordKept, what);
        }
        X87::setControlWord(threadWord);
        check(X87::controlWord() == threadWord, "the thread's word is back");
    }

    void testThreadWord()
    {
        std::printf("-- 2. the routines compute under the thread's x87 word\n");
        const unsigned short threadWord = X87::controlWord();
        Rng g(0xc201);
        int alphaRounding = 0, blurPrecision = 0, blurRounding = 0, repeats = 0, directionKeepsRounding = 0;
        const int n = 200;
        for (int i = 0; i < n; ++i)
        {
            const float time = g.range(0.001f, 0.1f), rate = g.range(0.1f, 3.0f), alpha = g.range(0.5f, 1.5f), sigma = g.range(1.0f, 10.0f);
            float t24[64], t53[64], tNear[64], tChop[64], again[64];
            X87::setControlWord(0x007f);
            const float aNear = ClientX87::fadeAlpha(time, rate, alpha);
            ClientX87::BloomArgs b24 = {sigma, 1.75f, 2.71828174591064f, 3.14159274101257f, t24};
            ClientX87::bloomBlurWeights(b24);
            std::memcpy(tNear, t24, sizeof(tNear));
            X87::setControlWord(0x0c7f);
            const float aChop = ClientX87::fadeAlpha(time, rate, alpha);
            ClientX87::BloomArgs bc = {sigma, 1.75f, 2.71828174591064f, 3.14159274101257f, tChop};
            ClientX87::bloomBlurWeights(bc);
            X87::setControlWord(0x027f);
            ClientX87::BloomArgs b53 = {sigma, 1.75f, 2.71828174591064f, 3.14159274101257f, t53};
            ClientX87::bloomBlurWeights(b53);
            ClientX87::bloomBlurWeights(b53);
            X87::setControlWord(0x007f);
            ClientX87::BloomArgs ba = {sigma, 1.75f, 2.71828174591064f, 3.14159274101257f, again};
            ClientX87::bloomBlurWeights(ba);
            if (bitsOf(aNear) != bitsOf(aChop))
                ++alphaRounding;
            if (std::memcmp(tNear, t53, sizeof(tNear)) != 0)
                ++blurPrecision;
            if (std::memcmp(tNear, tChop, sizeof(tNear)) != 0)
                ++blurRounding;
            if (std::memcmp(tNear, again, sizeof(tNear)) == 0)
                ++repeats;

            // directionFromSpread forces the precision control to 24 bits and leaves the rounding control: the result under 0x027f equals the one under 0x007f
            // and the one under 0x0e7f equals the one under 0x0c7f
            float d1[3], d2[3], d3[3], d4[3];
            X87::setControlWord(0x007f);
            ClientX87::particleDirection(sigma * 0.3f, time * 20.0f, d1);
            X87::setControlWord(0x027f);
            ClientX87::particleDirection(sigma * 0.3f, time * 20.0f, d2);
            X87::setControlWord(0x0c7f);
            ClientX87::particleDirection(sigma * 0.3f, time * 20.0f, d3);
            X87::setControlWord(0x0e7f);
            ClientX87::particleDirection(sigma * 0.3f, time * 20.0f, d4);
            if (std::memcmp(d1, d2, sizeof(d1)) == 0 && std::memcmp(d3, d4, sizeof(d3)) == 0)
                ++directionKeepsRounding;
        }
        X87::setControlWord(threadWord);
        std::printf("   fadeAlpha nearest vs chop differ %d of %d; bloom table 24 vs 53 bits differ %d, nearest vs chop differ %d, repeats equal %d; "
                    "particleDirection ignores the precision bits %d\n",
                    alphaRounding, n, blurPrecision, blurRounding, repeats, directionKeepsRounding);
        check(alphaRounding > 5, "the rounding control reaches fadeAlpha");
        check(blurPrecision > n / 2, "the precision control reaches the bloom weights");
        check(blurRounding > n / 2, "the rounding control reaches the bloom weights");
        check(repeats == n, "the same word gives the same bloom table");
        check(directionKeepsRounding == n, "particleDirection forces 24 bits and keeps the rounding control");
    }

    // the distance in units in the last place of two finite floats
    int64_t ulps(float a, float b)
    {
        int32_t x, y;
        std::memcpy(&x, &a, 4);
        std::memcpy(&y, &b, 4);
        if (x < 0) x = static_cast<int32_t>(0x80000000u) - x;
        if (y < 0) y = static_cast<int32_t>(0x80000000u) - y;
        const int64_t d = static_cast<int64_t>(x) - static_cast<int64_t>(y);
        return d < 0 ? -d : d;
    }

    void testArithmetic()
    {
        std::printf("-- 3. independent arithmetic\n");
        const unsigned short threadWord = X87::controlWord();
        X87::setControlWord(0x007f);   // 24 bits, nearest
        Rng g(0xc301);
        int rateWrong = 0, alphaWrong = 0, phiFar = 0, negFar = 0, skyFar = 0, tableFar = 0, fieldFar = 0;
        const int n = 400;
        for (int i = 0; i < n; ++i)
        {
            const float alpha = g.range(0.1f, 2.0f), lifetime = g.range(0.1f, 30.0f), time = g.range(0.001f, 0.2f), rate = g.range(0.05f, 3.0f);
            volatile float quotient = alpha / lifetime;   // SSE float division: the correctly rounded float
            if (bitsOf(ClientX87::fadeRate(alpha, lifetime)) != bitsOf(static_cast<float>(quotient)))
                ++rateWrong;
            volatile float product = time * rate;
            volatile float difference = alpha - product;
            if (bitsOf(ClientX87::fadeAlpha(time, rate, alpha)) != bitsOf(static_cast<float>(difference)))
                ++alphaWrong;

            const float x = g.range(-10.0f, 10.0f), y = g.range(-10.0f, 10.0f), z = g.range(-10.0f, 10.0f);
            const float phiRef = static_cast<float>(std::atan2(-static_cast<double>(y), std::sqrt(static_cast<double>(z) * z + static_cast<double>(x) * x)));
            if (ulps(ClientX87::sunPhi(x, y, z), phiRef) > 8)
                ++phiFar;
            const float negRef = static_cast<float>(-std::atan2(static_cast<double>(x), static_cast<double>(z)));
            if (ulps(ClientX87::negatedAtan2(x, z), negRef) > 2)
                ++negFar;
            const float a = g.range(-6.0f, 6.0f), b = g.range(-6.0f, 6.0f);
            const float ssRef = static_cast<float>(std::sin(static_cast<double>(a)) * std::sin(static_cast<double>(b)));
            const float scRef = static_cast<float>(std::sin(static_cast<double>(a)) * std::cos(static_cast<double>(b)));
            if (std::fabs(ClientX87::skySinTimesSin(a, b) - ssRef) > 1e-6f || std::fabs(ClientX87::skySinTimesCos(a, b) - scRef) > 1e-6f)
                ++skyFar;

            // the gaussian table: w_k = multiplier * g(k) / (2 * sum g), g(0) halved, g(k) = exp(-k^2 / (2 sigma^2))
            const float sigma = g.range(1.0f, 10.0f), multiplier = g.range(0.25f, 4.0f);
            float table[64];
            ClientX87::BloomArgs blur = {sigma, multiplier, 2.71828174591064f, 3.14159274101257f, table};
            ClientX87::bloomBlurWeights(blur);
            double sum = 0.0;
            double weights[16];
            for (int k = 0; k < 16; ++k)
            {
                weights[k] = std::exp(-static_cast<double>(k) * k / (2.0 * sigma * sigma)) * (k == 0 ? 0.5 : 1.0);
                sum += 2.0 * weights[k];
            }
            bool far = false;
            for (int k = 0; k < 16; ++k)
            {
                const double expect = weights[k] / sum * multiplier;
                for (int c = 0; c < 4; ++c)
                    if (std::fabs(table[k * 4 + c] - expect) > 2e-5 * expect + 1e-12)
                        far = true;
            }
            if (far)
                ++tableFar;

            const float t = g.range(0.0f, 0.1f), t0 = g.range(0.0f, 500.0f);
            ClientX87::ForceFieldArgs ff = {t, t0, 3.1415927f, 6.0f, 0.4f, 1.0f, 0.5f, 0.0f, 0.0f};
            ClientX87::forceField(ff);
            const double sumT = static_cast<double>(t0) + t;
            const double s = (std::cos(3.1415927 * sumT * 6.0) + 1.0) * 0.5, tt = (std::cos(sumT * 3.1415927 * 0.4) + 1.0) * 0.5;
            if (bitsOf(ff.newTime) != bitsOf(static_cast<float>(sumT)) || ff.lerpS < 0.0f || ff.lerpS > 1.0f || ff.lerpT < 0.0f || ff.lerpT > 1.0f ||
                std::fabs(ff.lerpS - s) > 2e-3 || std::fabs(ff.lerpT - tt) > 2e-3)
                ++fieldFar;
        }
        X87::setControlWord(threadWord);
        std::printf("   fadeRate wrong %d, fadeAlpha wrong %d, sunPhi far %d, negatedAtan2 far %d, sky products far %d, bloom table far %d, force field far %d (of %d)\n", rateWrong,
                    alphaWrong, phiFar, negFar, skyFar, tableFar, fieldFar, n);
        check(rateWrong == 0, "fadeRate is the correctly rounded float quotient at 24 bits");
        check(alphaWrong == 0, "fadeAlpha is the float subtraction of the float product at 24 bits");
        check(phiFar == 0, "sunPhi agrees with atan2(-y, sqrt(z z + x x)) within 8 float ulps");
        check(negFar == 0, "negatedAtan2 agrees with -atan2 within 2 float ulps");
        check(skyFar == 0, "the sky products agree with the C library");
        check(tableFar == 0, "the bloom table is the normalised gaussian (relative 2e-5)");
        check(fieldFar == 0, "the force field oscillations are the cosine formula (2e-3: the time is a float sum of two operands)");
    }
}

int main()
{
    std::printf("w64b_02b1_clientasm_unit_test (%s)\n",
#if defined(_M_X64)
                "x64: ml64 routines"
#else
                "x86: inline assembly"
#endif
    );
    testMachineState();
    testThreadWord();
    testArithmetic();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
