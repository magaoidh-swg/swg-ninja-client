// SetupSharedRandom.cpp / ConfigSharedRandom -- see SetupSharedRandom.h.
#include "SetupSharedRandom.h"
#include "Random.h"
#include "ConfigFile.h"

bool ConfigSharedRandom::ms_sample = false;

void ConfigSharedRandom::install(const ConfigFile &config)
{
    ms_sample = config.getKeyBool("SharedRandom", "sample", 0, false);
}

// the profiler scope object at is not reconstructed: PerformanceTimer is outside the package
void SetupSharedRandom::install(const ConfigFile &config, int32_t seed)
{
    ConfigSharedRandom::install(config);
    Random::install(static_cast<uint32_t>(seed));
}
