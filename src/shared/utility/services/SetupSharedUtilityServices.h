// SetupSharedUtilityServices.h -- the services part of SetupSharedUtility::install.
#ifndef SWG_UTILITY_SERVICES_SETUPSHAREDUTILITYSERVICES_H
#define SWG_UTILITY_SERVICES_SETUPSHAREDUTILITYSERVICES_H

class ConfigFile;

class SetupSharedUtilityServices
{
public:
    typedef void (*Step)();

    static void installBeforeDataTables(const ConfigFile &config);
    static void installAfterDataTables(bool allowFileCaching);
    // Convenience: before, then dataTableStep (may be null), then after.  Also hands the ConfigFile to OptionManager.
    static void install(const ConfigFile &config, bool allowFileCaching, Step dataTableStep);
};

#endif
