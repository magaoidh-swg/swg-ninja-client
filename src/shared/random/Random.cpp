// Random.cpp -- see Random.h.
#include "Random.h"
#include "RandomGenerator.h"
#include "ExitChain.h"

RandomGenerator *Random::ms_generator = nullptr;
bool Random::ms_installed = false;

void Random::install(uint32_t newSeed)
{
    ms_installed = true;
    ExitChain::add(Random::remove, "Random::remove", 0, false);
    ms_generator = new RandomGenerator(newSeed);   // idnum = -seed, iy = 0, iv[] = 0
}

void Random::remove()
{
    ms_installed = false;
    delete ms_generator;
    ms_generator = nullptr;
}

int32_t Random::random()                          { return ms_generator->random(); }
int32_t Random::random(int32_t range)             { return ms_generator->random(range); }
int32_t Random::random(int32_t low, int32_t high) { return ms_generator->random(low, high); }
float   Random::randomReal()                      { return ms_generator->randomReal(); }
float   Random::randomReal(float range)           { return ms_generator->randomReal(range); }
float   Random::randomReal(float low, float high) { return ms_generator->randomReal(low, high); }
int32_t Random::getSeed()                         { return ms_generator->getSeed(); }
void    Random::setSeed(uint32_t newSeed)         { ms_generator->setSeed(newSeed); }
