// RandomGenerator.h -- "ran1" (Numerical Recipes in C p.280) Park-Miller generator with a 322-entry shuffle table.
#ifndef SWG_SHARED_RANDOM_RANDOMGENERATOR_H
#define SWG_SHARED_RANDOM_RANDOMGENERATOR_H

#include <cstdint>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class RandomGenerator
{
public:
    enum { IM = 2147483647, NTAB = 322, IA = 16807, IQ = 127773, IR = 2836 };
    static constexpr float NDIV = 6669205.0f;   // value read

    // Default ctor: seeds from the global generator (idnum = 1 - Random::random).
    RandomGenerator();
    explicit RandomGenerator(uint32_t seed) : idnum(-static_cast<int32_t>(seed)), iy(0) { for (int i = 0; i < NTAB; ++i) iv[i] = 0; }

    int32_t random();

    // The client has no out-of-line randomReal: every caller inlines "(double)random() * 4.656613e-10" (1/2^31, fild) with
    // the product kept in x87 extended precision.  These helpers model that expression.
    float   randomReal() { return static_cast<float>(static_cast<double>(random()) * 4.656613e-10f); }
    float   randomReal(float low, float high)
    {
        const double range = static_cast<double>(high) - low;
        return static_cast<float>((static_cast<double>(random()) * range) * 4.656613e-10f + low);
    }
    float   randomReal(float range) { return randomReal(0.0f, range); }
    int32_t random(int32_t low, int32_t high) { return random() % (high - low + 1) + low; }
    int32_t random(int32_t range) { return random(0, range); }

    int32_t getSeed() const { return iy; }
    void    setSeed(uint32_t newSeed) { iy = 0; idnum = -static_cast<int32_t>(newSeed); }

    // Raw state access for the tests.
    int32_t rawIdnum() const { return idnum; }
    const int32_t *rawTable() const { return iv; }

private:
    int32_t idnum;
    int32_t iy;
    int32_t iv[NTAB];
};

SWG_ORIGINAL_LAYOUT(sizeof(RandomGenerator) == 0x510, "RandomGenerator size recovered from operator new(0x510)");

#endif
