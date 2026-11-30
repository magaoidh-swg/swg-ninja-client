// ConfigClientAudio.cpp -- see ConfigClientAudio.h.
#include "ConfigClientAudio.h"

#include "AudioServices.h"
#include "ConfigFile.h"
#include "ExitChain.h"

namespace
{
    int   s_maxCached2dSampleSize = 0x20000;      // static initial value
    float s_obstruction = 0.6f;
    float s_occlusion = 0.95f;
}

void ConfigClientAudio::install()
{
    int kib = 0x40;
    float obstruction = s_obstruction;
    float occlusion = s_occlusion;
    const ConfigFile *config = AudioOptions::getConfigFile();
    if (config)
    {
        kib = config->getKeyInt("ClientAudio", "maxCached2dSampleSize", 0, 0x40);
        obstruction = config->getKeyFloat("ClientAudio", "obstruction", 0, obstruction);
        occlusion = config->getKeyFloat("ClientAudio", "occlusion", 0, occlusion);
    }
    if (kib < 0)
        kib = 0;
    else if (0x200 < kib)
        kib = 0x200;
    s_maxCached2dSampleSize = kib << 10;
    s_obstruction = obstruction;
    s_occlusion = occlusion;
    ExitChain::add(&ConfigClientAudio::remove, "ConfigClientAudio::remove");
}

void ConfigClientAudio::remove() {}                                  // a single `ret`

int   ConfigClientAudio::getMaxCached2dSampleSize() { return s_maxCached2dSampleSize; }
float ConfigClientAudio::getObstruction() { return s_obstruction; }
float ConfigClientAudio::getOcclusion() { return s_occlusion; }
