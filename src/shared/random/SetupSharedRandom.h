// SetupSharedRandom.h / ConfigSharedRandom.h -- sharedRandom module setup.
#ifndef SWG_SHARED_RANDOM_SETUP_H
#define SWG_SHARED_RANDOM_SETUP_H

#include <cstdint>

class ConfigFile;

class ConfigSharedRandom
{
public:
    static void install(const ConfigFile &config);
    static bool getSample() { return ms_sample; }
private:
    static bool ms_sample;
};

class SetupSharedRandom
{
public:
    static void install(const ConfigFile &config, int32_t seed);
};

#endif
