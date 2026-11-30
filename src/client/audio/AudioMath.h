// AudioMath.h -- the pure numeric kernels of clientAudio, with the x87 semantics of SwgClient_r made explicit.
//
// The retail client runs with the x87 control word 0x3f/0x27f (24 bit precision, see FloatingPointUnit.h), so every
// x87 arithmetic result is rounded to a 24 bit mantissa == IEEE single precision (exponent range stays extended, which only
// matters for denormals).  Plain `float` arithmetic compiled to SSE therefore reproduces the original bit for bit, with two
// exceptions that this header handles:
//   * `fild` loads an integer exactly (no rounding to 24 bits) -- the random interpolation
//         ((max - min) * rand * 2^-31) + min  (e.g. fild r; fld max; fsub min; fmulp; fmul 2^-31; fadd min)
//     rounds the product `diff * r` ONCE, not after converting r to float first.  randomInterval() reproduces that with exact
//     integer arithmetic.
//   * the CRT pow() used for the pitch ratio is a double precision call.
#ifndef SWG_CLIENT_AUDIO_AUDIOMATH_H
#define SWG_CLIENT_AUDIO_AUDIOMATH_H

#include <cmath>
#include <cstdint>
#include <cstring>

namespace AudioMath
{
    // fl24(a * r) for a float `a` and an exactly represented 31 bit integer `r` (round to nearest even).
    inline float mulFloatByInt(float a, int32_t r)
    {
        uint32_t bits;
        std::memcpy(&bits, &a, 4);
        const uint32_t expField = (bits >> 23) & 0xff;
        if (r == 0 || expField == 0 || expField == 0xff)       // zero, denormal, inf, nan: let the FPU path decide
            return a * static_cast<float>(r);
        const bool negative = ((bits >> 31) != 0) != (r < 0);
        const uint64_t magnitude = r < 0 ? static_cast<uint64_t>(-static_cast<int64_t>(r)) : static_cast<uint64_t>(r);
        const uint64_t mant = static_cast<uint64_t>((bits & 0x7fffff) | 0x800000);   // 24 bit significand
        uint64_t product = mant * magnitude;                       // exact, < 2^55
        int exponent = static_cast<int>(expField) - 127 - 23;      // value = product * 2^exponent
        int width = 0;
        for (uint64_t p = product; p; p >>= 1) ++width;
        if (width > 24)
        {
            const int shift = width - 24;
            const uint64_t half = 1ull << (shift - 1);
            const uint64_t remainder = product & ((1ull << shift) - 1);
            product >>= shift;
            if (remainder > half || (remainder == half && (product & 1)))
                ++product;                                         // may carry to 2^24; still exactly representable
            exponent += shift;
        }
        const float result = std::ldexp(static_cast<float>(product), exponent);
        return negative ? -result : result;
    }

    // ((max - min) * r * 2^-31) + min with the x87 rounding sequence and friends.  `r` is Random::random.
    inline float randomInterval(float min, float max, int32_t r)
    {
        const float diff = max - min;
        float scaled = mulFloatByInt(diff, r);
        scaled = scaled * 4.656612873077393e-10f;                  // 0x30000000 == 2^-31 exactly
        return scaled + min;
    }

    // distance * 2^(power - 1) (loop of power-1 doublings when power > 1)
    inline float fallOffDistance(float minDistance, int fallOffPower)
    {
        float v = minDistance;
        if (1 < fallOffPower)
        {
            int n = fallOffPower - 1;
            do
            {
                --n;
                v = v + v;
            } while (n != 0);
        }
        return v;
    }

    // 2^(pitchDelta / 12) with the single precision 1/12 constant 0x3daaaaab and the CRT pow
    inline float playBackRateDelta(float pitchDelta)
    {
        if (pitchDelta == 0.0f)
            return 1.0f;
        const float exponent = pitchDelta * 0.083333336f;
        return static_cast<float>(std::pow(2.0, static_cast<double>(exponent)));
    }

    inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

    // pure part: distance attenuation of a sound with attenuation != none.
    //   distance            Sound2::getDistanceFromListener
    //   distanceAtMaxVolume template->getDistanceAtMaxVolume()
    //   cutOff              getDistanceAtVolumeCutOff() == fallOffDistance(distanceAtMaxVolume)
    inline float attenuation(float distance, float distanceAtMaxVolume, float cutOff)
    {
        if (cutOff < distance)
            return 0.0f;
        if (0.0f < distance)
        {
            if (distance < distanceAtMaxVolume)
                return 1.0f;
            const float span = cutOff - distanceAtMaxVolume;
            if (0.0f < span)
            {
                const float v = 1.0f - (distance - distanceAtMaxVolume) / span;
                if (v < 0.0f) return 0.0f;
                if (v <= 1.0f) return v;
                return 1.0f;
            }
        }
        return 1.0f;
    }
}

#endif
