// ConfigSharedGame.h -- [SharedGame] section of the client config.
//
#ifndef SWG_SHARED_GAME_DATA_CONFIGSHAREDGAME_H
#define SWG_SHARED_GAME_DATA_CONFIGSHAREDGAME_H

#include <string>

class ConfigFile;

class ConfigSharedGame
{
public:
    static void install(const ConfigFile &config);

    static const std::string &getDefaultLocale();
    static bool getJapanese();
    static const std::string &getFontLocale();
    static bool getDebugStringIds();
    static const std::string &getSchematicGroupDataTable();     // default "datatables/crafting/schematic_group.iff"
    static bool getDisplayBadStringIds();
    static bool getFatalOnBadFormData();
    static int getMaxCreatureSkillModBonus();
    static int getImageDesignerCosmeticSessionTime();
    static int getImageDesignerPhysicalSessionTime();
    static int getImageDesignerStatMigrationSessionTime();

    // write-only in the binary
    static bool getSample();
    static bool getSpamAsteroidGenerationData();
    static bool getImageDesignerVerboseOutput();
};

#endif
