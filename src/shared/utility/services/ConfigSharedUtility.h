// ConfigSharedUtility.h -- [SharedUtility] configuration values.
#ifndef SWG_UTILITY_SERVICES_CONFIGSHAREDUTILITY_H
#define SWG_UTILITY_SERVICES_CONFIGSHAREDUTILITY_H

class ConfigFile;

class ConfigSharedUtility
{
public:
    static void install(const ConfigFile &config);
    static void installDefaults();                   // same state as install() with an empty ConfigFile

    static bool        getDisableFileCaching();
    static const char *getUseCacheFile();            // key "cache"; never null here ("" when unset)
    static int         getChunkSize();
    static bool        getLogOptionManager();
};

#endif
