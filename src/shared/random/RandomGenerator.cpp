// RandomGenerator.cpp -- see RandomGenerator.h.
#include "RandomGenerator.h"
#include "Random.h"
#include "X87Precision.h"

// idnum = 1 - Random::random (the "+1" keeps the seed different from the global generator's), iy = 0
// iv[] zeroed (0x142 dwords).
RandomGenerator::RandomGenerator()
    : idnum(1 - Random::random()), iy(0)
{
    for (int i = 0; i < NTAB; ++i)
        iv[i] = 0;
}

namespace
{
    // idnum = IA * (idnum - k*IQ) - IR*k  with k = idnum / IQ (Schrage).  The original compiles this as
    // idnum*IA - (idnum/IQ)*IM, identical modulo 2^32 and always in int32 range.
    inline int32_t schrage(int32_t idnum)
    {
        const int32_t k = idnum / RandomGenerator::IQ;
        int32_t v = RandomGenerator::IA * (idnum - k * RandomGenerator::IQ) - RandomGenerator::IR * k;
        if (v < 0)
            v += RandomGenerator::IM;
        return v;
    }
}

// ran1: first call / reseed warms the generator up and fills the shuffle table; every call then
// steps the generator, picks a table slot with iy/NDIV (x87 divide then truncate via __ftol), swaps.
int32_t RandomGenerator::random()
{
    if (idnum <= 0 || iy == 0)
    {
        idnum = (-idnum < 1) ? 1 : -idnum;
        for (int j = NTAB + 7; j >= 0; --j)
        {
            idnum = schrage(idnum);
            if (j < NTAB)
                iv[j] = idnum;
        }
        iy = iv[0];
    }
    idnum = schrage(idnum);
    // `fild iy; fdiv dword; __ftol`: the quotient is rounded to the x87 precision control (24 bits in the retail client)
    // before the truncation, so a quotient just below an integer can round up to it (seed 1134 is an example).  One double division and a
    // round to 24 bits is the single x87 rounding here: iy < 2^31 and NDIV has 23 bits, so iy/NDIV is never within 2^-53 (relative) of a 24 bit
    // tie it is not on (|iy - K * NDIV * 2^f| >= 2^f for a 25 bit K gives a relative distance of at least 2^-48).
    const X87::Rounder q;
    const int j = static_cast<int>(q(static_cast<double>(iy) / static_cast<double>(NDIV)));
    iy = iv[j];
    iv[j] = idnum;
    return iy;
}
