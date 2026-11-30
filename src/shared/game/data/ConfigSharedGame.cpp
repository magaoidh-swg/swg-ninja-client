// ConfigSharedGame.cpp -- see ConfigSharedGame.h.
#include "ConfigSharedGame.h"

#include "ConfigFile.h"
#include <cstring>

namespace
{
    // statics (values before install are the zero-initialised storage; install always runs first in SetupSharedGame)
    bool s_sample = false;
    std::string s_defaultLocale;
    std::string s_fontLocale;
    bool s_debugStringIds = false;
    std::string s_schematicGroupDataTable;
    bool s_fatalOnBadFormData = false;
    bool s_spamAsteroidGenerationData = false;
    bool s_displayBadStringIds = false;
    int s_maxCreatureSkillModBonus = 0;
    bool s_imageDesignerVerboseOutput = false;
    int s_imageDesignerCosmeticSessionTime = 0;
    int s_imageDesignerPhysicalSessionTime = 0;
    int s_imageDesignerStatMigrationSessionTime = 0;
}

void ConfigSharedGame::install(const ConfigFile &config)
{
    const char *const section = "SharedGame";
    s_sample = config.getKeyBool(section, "sample", 0, false);
    s_defaultLocale = config.getKeyString(section, "defaultLocale", 0, "en");
    s_fontLocale = config.getKeyString(section, "fontLocale", 0, "en");
    s_debugStringIds = config.getKeyBool(section, "debugStringIds", 0, true);
    s_schematicGroupDataTable = config.getKeyString(section, "schematicGroupDataTable", 0, "datatables/crafting/schematic_group.iff");
    s_fatalOnBadFormData = config.getKeyBool(section, "fatalOnBadFormData", 0, false);
    s_spamAsteroidGenerationData = config.getKeyBool(section, "spamAsteroidGenerationData", 0, false);
    s_displayBadStringIds = config.getKeyBool(section, "displayBadStringIds", 0, true);
    s_maxCreatureSkillModBonus = config.getKeyInt(section, "maxCreatureSkillModBonus", 0, 25);
    s_imageDesignerVerboseOutput = config.getKeyBool(section, "imageDesignerVerboseOutput", 0, false);
    s_imageDesignerCosmeticSessionTime = config.getKeyInt(section, "imageDesignerCosmeticSessionTimeSeconds", 0, 0);
    s_imageDesignerPhysicalSessionTime = config.getKeyInt(section, "imageDesignerPhysicalSessionTimeSeconds", 0, 0);
    s_imageDesignerStatMigrationSessionTime = config.getKeyInt(section, "imageDesignerStatMigrationSessionTimeSeconds", 0, 240);
}

const std::string &ConfigSharedGame::getDefaultLocale() { return s_defaultLocale; }
bool ConfigSharedGame::getJapanese() { return std::strncmp("ja", s_defaultLocale.c_str(), 2) == 0; }
const std::string &ConfigSharedGame::getFontLocale() { return s_fontLocale; }
bool ConfigSharedGame::getDebugStringIds() { return s_debugStringIds; }
const std::string &ConfigSharedGame::getSchematicGroupDataTable() { return s_schematicGroupDataTable; }
bool ConfigSharedGame::getDisplayBadStringIds() { return s_displayBadStringIds; }
bool ConfigSharedGame::getFatalOnBadFormData() { return s_fatalOnBadFormData; }
int ConfigSharedGame::getMaxCreatureSkillModBonus() { return s_maxCreatureSkillModBonus; }
int ConfigSharedGame::getImageDesignerCosmeticSessionTime() { return s_imageDesignerCosmeticSessionTime; }
int ConfigSharedGame::getImageDesignerPhysicalSessionTime() { return s_imageDesignerPhysicalSessionTime; }
int ConfigSharedGame::getImageDesignerStatMigrationSessionTime() { return s_imageDesignerStatMigrationSessionTime; }
bool ConfigSharedGame::getSample() { return s_sample; }
bool ConfigSharedGame::getSpamAsteroidGenerationData() { return s_spamAsteroidGenerationData; }
bool ConfigSharedGame::getImageDesignerVerboseOutput() { return s_imageDesignerVerboseOutput; }
