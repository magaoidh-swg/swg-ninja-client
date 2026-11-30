// ConfigSharedGame.cpp -- see ConfigSharedGame.h.
#include "ConfigSharedGame.h"

#include "ConfigFile.h"
#include <cstring>

namespace
{
    // statics (values before install are the zero-initialised storage; install always runs first in SetupSharedGame)
    bool s_sample = false;                                       // f74
    std::string s_defaultLocale;                                 // f70
    std::string s_fontLocale;                                    // f6c
    bool s_debugStringIds = false;                               // f68
    std::string s_schematicGroupDataTable;                       // f64
    bool s_fatalOnBadFormData = false;                           // f49
    bool s_spamAsteroidGenerationData = false;                   // f48
    bool s_displayBadStringIds = false;                          // f60
    int s_maxCreatureSkillModBonus = 0;                          // f5c
    bool s_imageDesignerVerboseOutput = false;                   // f58
    int s_imageDesignerCosmeticSessionTime = 0;                  // f54
    int s_imageDesignerPhysicalSessionTime = 0;                  // f50
    int s_imageDesignerStatMigrationSessionTime = 0;             // f4c
}

void ConfigSharedGame::install(const ConfigFile &c)
{
    const char *const section = "SharedGame";
    s_sample = c.getKeyBool(section, "sample", 0, false);
    s_defaultLocale = c.getKeyString(section, "defaultLocale", 0, "en");
    s_fontLocale = c.getKeyString(section, "fontLocale", 0, "en");
    s_debugStringIds = c.getKeyBool(section, "debugStringIds", 0, true);
    s_schematicGroupDataTable = c.getKeyString(section, "schematicGroupDataTable", 0, "datatables/crafting/schematic_group.iff");
    s_fatalOnBadFormData = c.getKeyBool(section, "fatalOnBadFormData", 0, false);
    s_spamAsteroidGenerationData = c.getKeyBool(section, "spamAsteroidGenerationData", 0, false);
    s_displayBadStringIds = c.getKeyBool(section, "displayBadStringIds", 0, true);
    s_maxCreatureSkillModBonus = c.getKeyInt(section, "maxCreatureSkillModBonus", 0, 25);
    s_imageDesignerVerboseOutput = c.getKeyBool(section, "imageDesignerVerboseOutput", 0, false);
    s_imageDesignerCosmeticSessionTime = c.getKeyInt(section, "imageDesignerCosmeticSessionTimeSeconds", 0, 0);
    s_imageDesignerPhysicalSessionTime = c.getKeyInt(section, "imageDesignerPhysicalSessionTimeSeconds", 0, 0);
    s_imageDesignerStatMigrationSessionTime = c.getKeyInt(section, "imageDesignerStatMigrationSessionTimeSeconds", 0, 240);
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
