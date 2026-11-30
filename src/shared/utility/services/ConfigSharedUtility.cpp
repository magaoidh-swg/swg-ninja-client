// ConfigSharedUtility.cpp -- see ConfigSharedUtility.h.
#include "ConfigSharedUtility.h"
#include "ConfigFile.h"
#include <string>

namespace
{
    bool        s_disableFileCaching = false;
    std::string s_cache;                        // a char const * in the original; the ConfigFile owns the text there
    int         s_chunkSize = 0x20;
    bool        s_logOptionManager = false;
}

void ConfigSharedUtility::install(const ConfigFile &config)
{
    s_disableFileCaching = config.getKeyBool("SharedUtility", "disableFileCaching", 0, false);
    s_cache = config.getKeyString("SharedUtility", "cache", 0, "");
    s_chunkSize = config.getKeyInt("SharedUtility", "chunkSize", 0, 0x20);
    s_logOptionManager = config.getKeyBool("SharedUtility", "logOptionManager", 0, false);
}

void ConfigSharedUtility::installDefaults()
{
    install(ConfigFile());
}

bool ConfigSharedUtility::getDisableFileCaching() { return s_disableFileCaching; }
const char *ConfigSharedUtility::getUseCacheFile() { return s_cache.c_str(); }
int ConfigSharedUtility::getChunkSize() { return s_chunkSize; }
bool ConfigSharedUtility::getLogOptionManager() { return s_logOptionManager; }
