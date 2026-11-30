// ParticleMath.h -- the numeric conventions of the clientParticle runtime.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEMATH_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEMATH_H

#include "Random.h"
#include "Vector.h"

#include <cstdint>
#include <cstdlib>
#include <float.h>

#include "ClientX87.h"   // the x87 block of directionFromSpread as an ml64 routine

namespace ParticleMath
{
    const float kTwoPi = 3.1415927410125732f + 3.1415927410125732f;
    const float kDegreesToRadians = static_cast<float>(3.1415927410125732 * static_cast<double>(0.0055555556900799274f));
    const float kRandomScale = 4.656612873077393e-10f;                                                               // float 2^-31

    // (float)(int)r * 2^-31, the unit random number of the emitter code (r = Random::random())
    inline float randomUnit()
    {
        const int32_t r = Random::random();
        return static_cast<float>(static_cast<double>(r) * static_cast<double>(kRandomScale));
    }

    // (high - low) * (int)r * 2^-31 + low with every x87 operation rounded to a float (the inlined Random::randomReal(low, high) of the particle code)
    inline float randomRange(float low, float high)
    {
        const float range = high - low;
        const int32_t r = Random::random();
        const float scaled = static_cast<float>(static_cast<double>(range) * static_cast<double>(r));
        return scaled * kRandomScale + low;
    }

    // `rand() & 0x80000001 == 0` of the CRT rand: the generated value is even
    inline bool randEven() { return (std::rand() & 1) == 0; }

    // `rand() % 2`-style direction flag used for "random rotation direction" (-1 when rand is even, else 1)
    inline float randomDirection() { return randEven() ? -1.0f : 1.0f; }

    inline bool vectorEquals(const Vector &a, const Vector &b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

    // The "directional" emission: x = cos(angle) * -sin(spread), y = cos(spread), z = -(sin(angle) * -sin(spread)).  fsin / fcos results are not
    // rounded by the precision control, the product is, so the sequence is replayed on the x87 stack with the precision control forced to 24 bits.
    inline void directionFromSpread(float spread, float angle, float &x, float &y, float &z)
    {
        float out[3];
        ClientX87::particleDirection(spread, angle, out);   // the precision control forced to 24 bits around the block (ClientX87.h)
        x = out[0];
        y = out[1];
        z = out[2];
    }
}

#endif
