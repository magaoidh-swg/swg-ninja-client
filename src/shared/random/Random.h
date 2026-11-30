// Random.h -- global random number generator (wrapper around one RandomGenerator).
#ifndef SWG_SHARED_RANDOM_RANDOM_H
#define SWG_SHARED_RANDOM_RANDOM_H

#include <cstdint>

class RandomGenerator;

class Random
{
public:
    static void    install(uint32_t newSeed);
    // frees the generator; install() registers it on the ExitChain
    static void    remove();
    static bool    isInstalled() { return ms_installed; }

    static int32_t random();
    static int32_t random(int32_t range);
    static int32_t random(int32_t low, int32_t high);
    static float   randomReal();
    static float   randomReal(float range);
    static float   randomReal(float low, float high);
    static int32_t getSeed();
    static void    setSeed(uint32_t newSeed);

    // Direct access to the global generator, used by RandomGenerator() and the differential tests.
    static RandomGenerator *generator() { return ms_generator; }

private:
    static RandomGenerator *ms_generator;
    static bool             ms_installed;
    Random();
};

#endif
