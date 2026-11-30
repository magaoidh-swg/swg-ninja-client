// SetupSharedUtility.h -- DataTableManager part of SetupSharedUtility::install().
//
#ifndef SWG_SHARED_UTILITY_SETUPSHAREDUTILITY_H
#define SWG_SHARED_UTILITY_SETUPSHAREDUTILITY_H

class SetupSharedUtility
{
public:
    static void install();     // DataTableManager portion only
    static void remove();      // DataTableManager::remove + clears the installed flag
    static bool isInstalled();
};

#endif
