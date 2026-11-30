// ClientX87.h -- the x87 sequences of the client libraries as callable routines on x86 AND x64.
//
//
// x86: the inline assembly below is a VERBATIM COPY of the blocks in the product files.  The product files keep their own blocks on x86 (their object
// code is unchanged by this header); the copies give the golden set (tests/golden/w64b_02b1) and new code the same routine on both architectures.
// x64: the product files call these routines; the golden set records the x86 results and the x64 build compares them bit for bit.
#ifndef SWG_CLIENT_X87_CLIENTX87_H
#define SWG_CLIENT_X87_CLIENTX87_H

#include "LayoutAssert.h"   // SWG_PORTABLE_LAYOUT
#include "X87Precision.h"

#include <cstddef>

#if !defined(_MSC_VER) || !(defined(_M_IX86) || defined(_M_X64))
#error "ClientX87.h: the x87 routines exist for MSVC x86 (inline assembly) and x64 (ml64) only"
#endif


extern "C"
{
    // the last argument is the x87 control word to compute under (X87::controlWord() of the caller)
    void swg_client_particle_sphere(double lat, float lon, float *out, unsigned controlWord);
    void swg_client_particle_direction(float spread, float angle, float *out, unsigned controlWord);
    float swg_client_sky_sin_times_sin(float a, float b, unsigned controlWord);
    float swg_client_sky_sin_times_cos(float a, float b, unsigned controlWord);
    double swg_client_water_fcos_times(double angle, float factor, unsigned controlWord);
    double swg_client_water_fsin_times(double angle, float factor, unsigned controlWord);
    float swg_client_sun_phi(float x, float y, float z, unsigned controlWord);
    float swg_client_fade_rate(float alpha, float lifetime, unsigned controlWord);
    float swg_client_fade_alpha(float time, float rate, float alpha, unsigned controlWord);
    void swg_client_force_field(float *args, unsigned controlWord);
    void swg_client_bloom_blur_weights(float *args, unsigned controlWord);
    float swg_client_negated_atan2(float st1, float st0, unsigned controlWord);
}

namespace ClientX87
{
    // The arguments of the two routines that take many values (the layout is the one ClientX87_x64.asm reads).
    struct ForceFieldArgs
    {
        float time, newTime, pi, six, pointFour, one, half;   // newTime: in the field's m_time, out m_time + time
        float lerpS, lerpT;                                   // out
    };
    struct BloomArgs
    {
        float sigma, multiplier, e, pi;
        float *table;   // 16 constants of four floats (the 17th, the sampling step, is the caller's)
    };
    // the offsets ClientX87_x64.asm reads
    SWG_PORTABLE_LAYOUT(offsetof(ForceFieldArgs, newTime) == 4 && offsetof(ForceFieldArgs, half) == 24 && offsetof(ForceFieldArgs, lerpS) == 28 &&
                      offsetof(ForceFieldArgs, lerpT) == 32,
                  "ForceFieldArgs: the layout of swg_client_force_field");
    SWG_PORTABLE_LAYOUT(offsetof(BloomArgs, multiplier) == 4 && offsetof(BloomArgs, pi) == 12 && offsetof(BloomArgs, table) == 16,
                  "BloomArgs: the layout of swg_client_bloom_blur_weights");

    // x64: the ml64 routines, computing under the calling thread's software x87 word
    inline void particleSphere(double lat, float lon, float out[3]) { swg_client_particle_sphere(lat, lon, out, X87::controlWord()); }
    // the original forces the precision control to 24 bits around the block and leaves the rounding control as it is
    inline void particleDirection(float spread, float angle, float out[3])
    {
        swg_client_particle_direction(spread, angle, out, static_cast<unsigned>(X87::controlWord()) & ~0x300u);
    }
    inline float skySinTimesSin(float a, float b) { return swg_client_sky_sin_times_sin(a, b, X87::controlWord()); }
    inline float skySinTimesCos(float a, float b) { return swg_client_sky_sin_times_cos(a, b, X87::controlWord()); }
    inline double waterFcosTimes(double angle, float factor) { return swg_client_water_fcos_times(angle, factor, X87::controlWord()); }
    inline double waterFsinTimes(double angle, float factor) { return swg_client_water_fsin_times(angle, factor, X87::controlWord()); }
    inline float sunPhi(float x, float y, float z) { return swg_client_sun_phi(x, y, z, X87::controlWord()); }
    inline float fadeRate(float alpha, float lifetime) { return swg_client_fade_rate(alpha, lifetime, X87::controlWord()); }
    inline float fadeAlpha(float time, float rate, float alpha) { return swg_client_fade_alpha(time, rate, alpha, X87::controlWord()); }
    inline void forceField(ForceFieldArgs &a) { swg_client_force_field(&a.time, X87::controlWord()); }
    inline void bloomBlurWeights(const BloomArgs &a) { swg_client_bloom_blur_weights(const_cast<float *>(&a.sigma), X87::controlWord()); }
    inline float negatedAtan2(float st1, float st0) { return swg_client_negated_atan2(st1, st0, X87::controlWord()); }
}

#endif
