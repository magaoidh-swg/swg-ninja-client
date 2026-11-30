// AppearanceManager.h -- maps a shared object template name to one appearance file per column of datatables/appearance/appearance_table.iff.
//
#ifndef SWG_SHARED_GAME_PLAYER_APPEARANCEMANAGER_H
#define SWG_SHARED_GAME_PLAYER_APPEARANCEMANAGER_H

#include <string>

class ConfigFile;

class AppearanceManager
{
public:
    static void install(const ConfigFile &config);
    static bool isInstalled();
    static bool isAppearanceManaged(const std::string &fileName);
    static bool getAppearanceName(std::string &targetName, const std::string &sourceName, int sourceColumn);

    // test support
    static int getManagedCount();
    static bool getVerboseWarnings();
    static void remove();                                                                                // the exit chain callback
};

#endif
