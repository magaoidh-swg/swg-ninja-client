// SetupSharedRegex.h -- sharedRegex installation (the PCRE allocator hooks).
#ifndef SWG_SHAREDREGEX_SETUPSHAREDREGEX_H
#define SWG_SHAREDREGEX_SETUPSHAREDREGEX_H

#include <cstddef>

class ConfigFile;

class SetupSharedRegex
{
public:
    typedef void *(*AllocateFunction)(size_t);
    typedef void (*FreeFunction)(void *);

    // the PCRE-visible allocator slots (PTR); defaults are the CRT heap
    static AllocateFunction &pcreMalloc();
    static FreeFunction &pcreFree();

    static void install(const ConfigFile *config);
    static void remove();
    static bool isInstalled();
    static bool getSample();

    static void *allocate(size_t size);
    static void release(void *pointer);
};

#endif
