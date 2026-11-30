// ConfigClientUserInterface.cpp -- see ConfigClientUserInterface.h.
#include "ConfigClientUserInterface.h"

#include "ConfigFile.h"

namespace
{
    const char *const section = "ClientUserInterface";

    // the statics, in the order install assigns them -
    int s_reticleDeadZoneSizeX = 200;
    int s_reticleDeadZoneSizeY = 200;
    float s_cameraInertia = 3.5f;
    int s_drawNetworkIds = 0;
    bool s_drawObjectNames = false;
    bool s_drawSelfName = false;
    bool s_allowRadialMenuPickup = false;
    std::string s_uiRootPath = "ui/";
    std::string s_uiRootName = "ui_root.ui";
    bool s_allowTargetAnything = false;
    bool s_debugExamine = false;
    int s_connectionServerPingPeriodMs = 1000;
    int s_connectionServerPingWindow = 20;
    int s_splashTimeoutSeconds = 5;
    std::string s_iconPathState = "/styles.icon.state";
    std::string s_iconPathPosture = "/styles.icon.posture";
    std::string s_iconPathCommand = "/styles.icon.command";
    bool s_enableStartupBugReporting = false;
    bool s_showDamageOverHeadOthers = true;
    bool s_showDamageOverHeadSelf = true;
    float s_damageOverHeadSizeModifier = 1.5f;
    bool s_autoJoinChatRoomOnCreate = true;
    float s_objectNameRange = 32.0f;
    bool s_alwaysSetMouseCursor = false;
    float s_damageDelay = 0.75f;
    bool s_testGroupWithNpcs = false;
    bool s_testImageDesignWithNpcs = false;
    bool s_joystickMovesPointer = false;
    float s_hudOpacity = 1.0f;
    bool s_confirmObjDelete = true;
    float s_tooltipDelaySecs = 0.66f;
    bool s_groundRadarTerrainEnabled = true;
    bool s_settingsEnabled = true;
    bool s_netStatusEnabled = false;
    bool s_pointerModeMouseCameraEnabled = true;
    bool s_mouseModeDefault = false;
    bool s_turnStrafesDuringMouseModeToggle = false;
    bool s_modalChat = false;
    bool s_useNewbieTutorial = true;
    bool s_useExpMonitor = false;
    bool s_targetNothingUntargets = true;
    float s_firstPersonCameraInertia = 5.0f;
    float s_objectNameFontSizeFactor = 0.8f;
    std::string s_paletteName = "alpha_blue";
    bool s_drawObjectNamesPlayers = true;
    bool s_drawObjectNamesGroup = true;
    bool s_drawObjectNamesNpcs = false;
    bool s_drawObjectNamesGuild = true;
    bool s_fatalOnBadKnowledgeBaseEntry = false;
    bool s_fatalOnBadPoiEntry = false;
    bool s_displayLoadingBoxes = false;
    std::string s_messageOfTheDayTable;              // the default is the empty string
    float s_numberOfSecondsUntilCuiSave = 600.0f;
}

#define CCUI_BOOL(var, key, def) var = config.getKeyBool(section, key, 0, def)
#define CCUI_INT(var, key, def) var = config.getKeyInt(section, key, 0, def)
#define CCUI_FLOAT(var, key, def) var = config.getKeyFloat(section, key, 0, def)
#define CCUI_STRING(var, key, def) var = config.getKeyString(section, key, 0, def)

void ConfigClientUserInterface::install(const ConfigFile &config)
{
    // the chat bubble keys and the chat font keys are read by ConfigClientUserInterfaceChat / the chat bubble manager
    CCUI_INT(s_reticleDeadZoneSizeX, "reticleDeadZoneSizeX", 200);
    CCUI_INT(s_reticleDeadZoneSizeY, "reticleDeadZoneSizeY", 200);
    CCUI_FLOAT(s_cameraInertia, "cameraInertia", 3.5f);
    CCUI_INT(s_drawNetworkIds, "drawNetworkIds", 0);
    CCUI_BOOL(s_drawObjectNames, "drawObjectNames", false);
    CCUI_BOOL(s_drawSelfName, "drawSelfName", false);
    CCUI_BOOL(s_allowRadialMenuPickup, "allowRadialMenuPickup", false);
    CCUI_STRING(s_uiRootPath, "uiRootPath", "ui/");
    CCUI_STRING(s_uiRootName, "uiRootName", "ui_root.ui");
    CCUI_BOOL(s_allowTargetAnything, "allowTargetAnything", false);
    CCUI_BOOL(s_debugExamine, "debugExamine", false);
    CCUI_INT(s_connectionServerPingPeriodMs, "connectionServerPingPeriodMs", 1000);
    CCUI_INT(s_connectionServerPingWindow, "connectionServerPingWindow", 20);
    CCUI_INT(s_splashTimeoutSeconds, "splashTimeoutSeconds", 5);
    CCUI_STRING(s_iconPathState, "iconPathState", "/styles.icon.state");
    CCUI_STRING(s_iconPathPosture, "iconPathPosture", "/styles.icon.posture");
    CCUI_STRING(s_iconPathCommand, "iconPathCommand", "/styles.icon.command");
    CCUI_BOOL(s_enableStartupBugReporting, "enableStartupBugReporting", false);
    CCUI_BOOL(s_showDamageOverHeadOthers, "showDamageOverHeadOthers", true);
    CCUI_BOOL(s_showDamageOverHeadSelf, "showDamageOverHeadSelf", true);
    CCUI_FLOAT(s_damageOverHeadSizeModifier, "damageOverHeadSizeModifer", 1.5f);
    CCUI_BOOL(s_autoJoinChatRoomOnCreate, "autoJoinChatRoomOnCreate", true);
    CCUI_FLOAT(s_objectNameRange, "objectNameRange", 32.0f);
    CCUI_BOOL(s_alwaysSetMouseCursor, "alwaysSetMouseCursor", false);
    CCUI_FLOAT(s_damageDelay, "damageDelay", 0.75f);
    CCUI_BOOL(s_testGroupWithNpcs, "testGroupWithNpcs", false);
    CCUI_BOOL(s_testImageDesignWithNpcs, "testImageDesignWithNpcs", false);
    CCUI_BOOL(s_joystickMovesPointer, "joystickMovesPointer", false);
    CCUI_FLOAT(s_hudOpacity, "hudOpacity", 1.0f);
    CCUI_BOOL(s_confirmObjDelete, "confirmObjDelete", true);
    CCUI_FLOAT(s_tooltipDelaySecs, "tooltipDelaySecs", 0.66f);
    CCUI_BOOL(s_groundRadarTerrainEnabled, "groundRadarTerrainEnabled", true);
    CCUI_BOOL(s_settingsEnabled, "settingsEnabled", true);
    CCUI_BOOL(s_netStatusEnabled, "netStatusEnabled", false);
    CCUI_BOOL(s_pointerModeMouseCameraEnabled, "pointerModeMouseCameraEnabled", true);
    CCUI_BOOL(s_mouseModeDefault, "mouseModeDefault", false);
    CCUI_BOOL(s_turnStrafesDuringMouseModeToggle, "turnStrafesDuringMouseModeToggle", false);
    CCUI_BOOL(s_modalChat, "modalChat", false);
    CCUI_BOOL(s_useNewbieTutorial, "useNewbieTutorial", true);
    CCUI_BOOL(s_useExpMonitor, "useExpMonitor", false);
    CCUI_BOOL(s_targetNothingUntargets, "targetNothingUntargets", true);
    CCUI_FLOAT(s_firstPersonCameraInertia, "firstPersonameraInertia", 5.0f);
    CCUI_FLOAT(s_objectNameFontSizeFactor, "objectNameFontSizeFactor", 0.8f);
    CCUI_STRING(s_paletteName, "paletteName", "alpha_blue");
    CCUI_BOOL(s_drawObjectNamesPlayers, "drawObjectNamesPlayers", true);
    CCUI_BOOL(s_drawObjectNamesGroup, "drawObjectNamesGroup", true);
    CCUI_BOOL(s_drawObjectNamesNpcs, "drawObjectNamesNpcs", false);
    CCUI_BOOL(s_drawObjectNamesGuild, "drawObjectNamesGuild", true);
    CCUI_BOOL(s_fatalOnBadKnowledgeBaseEntry, "fatalOnBadKnowledgeBaseEntry", false);
    CCUI_BOOL(s_fatalOnBadPoiEntry, "fatalOnBadPoiEntry", false);
    CCUI_BOOL(s_displayLoadingBoxes, "displayLoadingBoxes", false);
    CCUI_STRING(s_messageOfTheDayTable, "messageOfTheDayTable", "");
    CCUI_FLOAT(s_numberOfSecondsUntilCuiSave, "numberOfSecondsUntilCuiSave", 600.0f);
}

#undef CCUI_BOOL
#undef CCUI_INT
#undef CCUI_FLOAT
#undef CCUI_STRING

void ConfigClientUserInterface::installDefaults()
{
    ConfigFile empty;
    install(empty);
}

float ConfigClientUserInterface::getCameraInertia() { return s_cameraInertia; }
float ConfigClientUserInterface::getFirstPersonCameraInertia() { return s_firstPersonCameraInertia; }
float ConfigClientUserInterface::getDamageOverHeadSizeModifier() { return s_damageOverHeadSizeModifier; }
float ConfigClientUserInterface::getObjectNameRange() { return s_objectNameRange; }
float ConfigClientUserInterface::getDamageDelay() { return s_damageDelay; }
float ConfigClientUserInterface::getHudOpacity() { return s_hudOpacity; }
float ConfigClientUserInterface::getTooltipDelaySecs() { return s_tooltipDelaySecs; }
float ConfigClientUserInterface::getObjectNameFontSizeFactor() { return s_objectNameFontSizeFactor; }
float ConfigClientUserInterface::getNumberOfSecondsUntilCuiSave() { return s_numberOfSecondsUntilCuiSave; }

void ConfigClientUserInterface::getReticleDeadZoneSize(int &x, int &y)
{
    x = s_reticleDeadZoneSizeX;
    y = s_reticleDeadZoneSizeY;
}

int ConfigClientUserInterface::getDrawNetworkIds() { return s_drawNetworkIds; }
int ConfigClientUserInterface::getConnectionServerPingPeriodMs() { return s_connectionServerPingPeriodMs; }
int ConfigClientUserInterface::getConnectionServerPingWindow() { return s_connectionServerPingWindow; }
int ConfigClientUserInterface::getSplashTimeoutSeconds() { return s_splashTimeoutSeconds; }

bool ConfigClientUserInterface::getDrawObjectNames() { return s_drawObjectNames; }
bool ConfigClientUserInterface::getDrawSelfName() { return s_drawSelfName; }
bool ConfigClientUserInterface::getAllowRadialMenuPickup() { return s_allowRadialMenuPickup; }
bool ConfigClientUserInterface::getAllowTargetAnything() { return s_allowTargetAnything; }
bool ConfigClientUserInterface::getDebugExamine() { return s_debugExamine; }
bool ConfigClientUserInterface::getEnableStartupBugReporting() { return s_enableStartupBugReporting; }
bool ConfigClientUserInterface::getShowDamageOverHeadOthers() { return s_showDamageOverHeadOthers; }
bool ConfigClientUserInterface::getShowDamageOverHeadSelf() { return s_showDamageOverHeadSelf; }
bool ConfigClientUserInterface::getAutoJoinChatRoomOnCreate() { return s_autoJoinChatRoomOnCreate; }
bool ConfigClientUserInterface::getAlwaysSetMouseCursor() { return s_alwaysSetMouseCursor; }
bool ConfigClientUserInterface::getTestGroupWithNpcs() { return s_testGroupWithNpcs; }
bool ConfigClientUserInterface::getTestImageDesignWithNpcs() { return s_testImageDesignWithNpcs; }
bool ConfigClientUserInterface::getJoystickMovesPointer() { return s_joystickMovesPointer; }
bool ConfigClientUserInterface::getConfirmObjDelete() { return s_confirmObjDelete; }
bool ConfigClientUserInterface::getSettingsEnabled() { return s_settingsEnabled; }
bool ConfigClientUserInterface::getNetStatusEnabled() { return s_netStatusEnabled; }
bool ConfigClientUserInterface::getPointerModeMouseCameraEnabled() { return s_pointerModeMouseCameraEnabled; }
bool ConfigClientUserInterface::getMouseModeDefault() { return s_mouseModeDefault; }
bool ConfigClientUserInterface::getTurnStrafesDuringMouseModeToggle() { return s_turnStrafesDuringMouseModeToggle; }
bool ConfigClientUserInterface::getUseNewbieTutorial() { return s_useNewbieTutorial; }
bool ConfigClientUserInterface::getUseExpMonitor() { return s_useExpMonitor; }
bool ConfigClientUserInterface::getTargetNothingUntargets() { return s_targetNothingUntargets; }
bool ConfigClientUserInterface::getGroundRadarTerrainEnabled() { return s_groundRadarTerrainEnabled; }
bool ConfigClientUserInterface::getModalChat() { return s_modalChat; }
bool ConfigClientUserInterface::getDrawObjectNamesPlayers() { return s_drawObjectNamesPlayers; }
bool ConfigClientUserInterface::getDrawObjectNamesGroup() { return s_drawObjectNamesGroup; }
bool ConfigClientUserInterface::getDrawObjectNamesNpcs() { return s_drawObjectNamesNpcs; }
bool ConfigClientUserInterface::getDrawObjectNamesGuild() { return s_drawObjectNamesGuild; }
bool ConfigClientUserInterface::getFatalOnBadKnowledgeBaseEntry() { return s_fatalOnBadKnowledgeBaseEntry; }
bool ConfigClientUserInterface::getFatalOnBadPoiEntry() { return s_fatalOnBadPoiEntry; }
bool ConfigClientUserInterface::getDisplayLoadingBoxes() { return s_displayLoadingBoxes; }

const std::string &ConfigClientUserInterface::getUiRootName() { return s_uiRootName; }
const std::string &ConfigClientUserInterface::getUiRootPath() { return s_uiRootPath; }
const std::string &ConfigClientUserInterface::getIconPathState() { return s_iconPathState; }
const std::string &ConfigClientUserInterface::getIconPathPosture() { return s_iconPathPosture; }
const std::string &ConfigClientUserInterface::getIconPathCommand() { return s_iconPathCommand; }
const std::string &ConfigClientUserInterface::getPaletteName() { return s_paletteName; }
const std::string &ConfigClientUserInterface::getMessageOfTheDayTable() { return s_messageOfTheDayTable; }

const char *ConfigClientUserInterface::getSectionName() { return section; }
