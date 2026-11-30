// DiagnosticsConfig.h -- ConfigFile access helpers shared by sharedDebug / sharedLog.
#ifndef SWG_DIAGNOSTICS_DIAGNOSTICSCONFIG_H
#define SWG_DIAGNOSTICS_DIAGNOSTICSCONFIG_H

#include "ConfigFile.h"

#include <string>

namespace DiagnosticsConfig
{
    inline bool getKeyBool(const ConfigFile *config, const char *section, const char *key, bool defaultValue)
    {
        if (!config)
            return defaultValue;
        const int count = config->getKeyCount(section, key);
        if (count <= 0)
            return defaultValue;
        return config->getKeyBool(section, key, count - 1, defaultValue);
    }

    inline int getKeyInt(const ConfigFile *config, const char *section, const char *key, int defaultValue)
    {
        if (!config)
            return defaultValue;
        const int count = config->getKeyCount(section, key);
        if (count <= 0)
            return defaultValue;
        return config->getKeyInt(section, key, count - 1, defaultValue);
    }

    // returns false (and leaves `value` untouched) when the index-th occurrence does not exist
    inline bool getKeyString(const ConfigFile *config, const char *section, const char *key, int index, std::string &value)
    {
        if (!config || index < 0)
            return false;
        const int count = config->getKeyCount(section, key);
        if (index >= count)
            return false;
        value = config->getKeyString(section, key, index, std::string());
        return true;
    }
}

#endif
