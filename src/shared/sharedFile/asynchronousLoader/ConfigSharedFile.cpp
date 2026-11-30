// ConfigSharedFile.cpp -- see ../ConfigSharedFile.h.  (Compiled into swg_shared_asynchronous_loader, which both file libraries link: the
// asynchronous loader reads its three keys on either of them.)
#include "../ConfigSharedFile.h"
#include <vector>

namespace
{
    bool s_enableAsynchronousLoader = true;
    int  s_asynchronousLoaderPriority;
    int  s_asynchronousLoaderCallbacksPerFrame;
    bool s_validateIff;
    std::vector<const char *> s_preloads;
}

void ConfigSharedFile::install()
{
    const SharedFileConfig::Source *source = SharedFileConfig::getSource();
    if (!source)
    {
        // no configuration: every key takes its default (as ConfigFile::getKey* does for a missing key)
        s_enableAsynchronousLoader = true;
        s_asynchronousLoaderPriority = 0;
        s_asynchronousLoaderCallbacksPerFrame = 0;
        s_validateIff = false;
        s_preloads.clear();
        return;
    }
    s_enableAsynchronousLoader = source->getKeyBool("SharedFile", "enableAsynchronousLoader", 0, true);
    s_asynchronousLoaderPriority = source->getKeyInt("SharedFile", "asynchronousLoaderPriority", 0, 0);
    s_asynchronousLoaderCallbacksPerFrame = source->getKeyInt("SharedFile", "asynchronousLoaderCallbacksPerFrame", 0, 0);
    s_validateIff = source->getKeyBool("SharedFile", "validateIff", 0, false);
    s_preloads.clear();
    const char *value;
    for (int index = 0; (value = source->getKeyString("SharedFile", "preload", index, nullptr)) != nullptr; ++index)
        s_preloads.push_back(value);
}

bool ConfigSharedFile::getEnableAsynchronousLoader() { return s_enableAsynchronousLoader; }
int ConfigSharedFile::getAsynchronousLoaderPriority() { return s_asynchronousLoaderPriority; }
int ConfigSharedFile::getAsynchronousLoaderCallbacksPerFrame() { return s_asynchronousLoaderCallbacksPerFrame; }
bool ConfigSharedFile::getValidateIff() { return s_validateIff; }
int ConfigSharedFile::getNumberOfTreeFilePreloads() { return static_cast<int>(s_preloads.size()); }
const char *ConfigSharedFile::getTreeFilePreload(int index) { return s_preloads[static_cast<size_t>(index)]; }
