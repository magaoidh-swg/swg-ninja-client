// ParallelLoadingOptions.cpp -- see ParallelLoadingOptions.h (improvement, no original counterpart).
#include "ParallelLoadingOptions.h"
#include "ClientImprovements.h"
#include "ConfigFile.h"

#include <algorithm>
#include <cstdio>
#include <thread>

namespace
{
    const char *const kSection = ClientImprovements::cms_section;
}

ParallelLoadingOptions ParallelLoadingOptions::defaults()
{
    ParallelLoadingOptions options;
    options.enabled = true;
    return options;
}

ParallelLoadingOptions ParallelLoadingOptions::fromConfig(const ConfigFile &config)
{
    ParallelLoadingOptions options;
    options.enabled = ClientImprovements::isOn(config, "parallelLoading");      // the shared reader of [ClientImprovements] (same keys, same defaults)
    if (!options.enabled)
        return options;
    options.looseIndex = config.getKeyBool(kSection, "parallelLoadingLooseIndex", 0, true);
    options.archiveIndex = config.getKeyBool(kSection, "parallelLoadingArchiveIndex", 0, true);
    options.mappedArchives = config.getKeyBool(kSection, "parallelLoadingMappedArchives", 0, true);
    options.workers = config.getKeyBool(kSection, "parallelLoadingWorkers", 0, true);
    options.readAhead = config.getKeyBool(kSection, "parallelLoadingReadAhead", 0, true);
    options.threads = std::max(0, std::min(16, config.getKeyInt(kSection, "parallelLoadingThreads", 0, 0)));
    options.prefetchMegabytes = std::max(0, std::min(512, config.getKeyInt(kSection, "parallelLoadingPrefetchMegabytes", 0, 64)));
    options.viewMegabytes = std::max(8, std::min(512, config.getKeyInt(kSection, "parallelLoadingViewMegabytes", 0, 96)));
    return options;
}

int ParallelLoadingOptions::getWorkerThreadCount() const
{
    if (threads > 0)
        return threads;
    // the main thread, the asynchronous loader and the terrain's chunk worker are busy while a scene loads: the rest of the processors, 1 .. 4
    const int processors = static_cast<int>(std::thread::hardware_concurrency());
    return std::max(1, std::min(4, processors - 3));
}

std::string ParallelLoadingOptions::describe() const
{
    if (!enabled)
        return "off";
    char text[256];
    std::snprintf(text, sizeof(text), "on (loose file index %d, archive index %d, mapped archives %d (%d MB of views), workers %d (%d threads, read ahead %d, %d MB))",
                  looseIndex ? 1 : 0, archiveIndex ? 1 : 0, mappedArchives ? 1 : 0, viewMegabytes, workers ? 1 : 0, workers ? getWorkerThreadCount() : 0,
                  workers && readAhead ? 1 : 0, prefetchMegabytes);
    return text;
}
