// ParallelLoadingOptions.h -- the switches of the "faster loading" improvement of the client's TreeFile.
//
#ifndef SWG_FILE_PARALLELLOADING_OPTIONS_H
#define SWG_FILE_PARALLELLOADING_OPTIONS_H

#include <cstddef>
#include <string>

class ConfigFile;

struct ParallelLoadingOptions
{
    bool enabled = false;          // the improvement as a whole ([ClientImprovements] enabled and parallelLoading)
    bool looseIndex = true;
    bool archiveIndex = true;
    bool mappedArchives = true;
    bool workers = true;
    bool readAhead = true;
    int threads = 0;               // 0: automatic
    int prefetchMegabytes = 64;
    int viewMegabytes = 96;

    // [ClientImprovements] enabled (default 1) and parallelLoading (default 1), then the sub-keys
    static ParallelLoadingOptions fromConfig(const ConfigFile &config);
    // the options the client ships with (enabled)
    static ParallelLoadingOptions defaults();
    // the worker thread count `threads` stands for on this machine
    int getWorkerThreadCount() const;
    std::string describe() const;
};

#endif
