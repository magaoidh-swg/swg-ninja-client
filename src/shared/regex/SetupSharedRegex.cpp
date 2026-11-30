// SetupSharedRegex.cpp -- see SetupSharedRegex.h.
#include "SetupSharedRegex.h"

#include "ConfigFile.h"
#include "ExitChain.h"
#include "InstallTimer.h"

#include <cstdlib>

namespace
{
    bool ms_installed;
    bool ms_sample;
    SetupSharedRegex::AllocateFunction ms_savedMalloc;
    SetupSharedRegex::FreeFunction ms_savedFree;

    void *crtMalloc(size_t size) { return std::malloc(size); }
    void crtFree(void *pointer) { std::free(pointer); }

    SetupSharedRegex::AllocateFunction ms_pcreMalloc = &crtMalloc;   // PTR
    SetupSharedRegex::FreeFunction ms_pcreFree = &crtFree;           // PTR
}

SetupSharedRegex::AllocateFunction &SetupSharedRegex::pcreMalloc() { return ms_pcreMalloc; }
SetupSharedRegex::FreeFunction &SetupSharedRegex::pcreFree() { return ms_pcreFree; }

void *SetupSharedRegex::allocate(size_t size) { return std::malloc(size); }

void SetupSharedRegex::release(void *pointer) { std::free(pointer); }

void SetupSharedRegex::install(const ConfigFile *config)
{
    InstallTimer const installTimer("SetupSharedRegex::install");

    ms_sample = config ? config->getKeyBool("SharedRegex", "sample", 0, false) : false;
    ms_savedMalloc = ms_pcreMalloc;
    ms_savedFree = ms_pcreFree;
    ms_pcreMalloc = &SetupSharedRegex::allocate;
    ms_pcreFree = &SetupSharedRegex::release;
    ms_installed = true;
    ExitChain::add(SetupSharedRegex::remove, "SetupSharedRegex", 0, false);
}

void SetupSharedRegex::remove()
{
    ms_pcreMalloc = ms_savedMalloc;
    ms_pcreFree = ms_savedFree;
    ms_installed = false;
}

bool SetupSharedRegex::isInstalled() { return ms_installed; }
bool SetupSharedRegex::getSample() { return ms_sample; }
