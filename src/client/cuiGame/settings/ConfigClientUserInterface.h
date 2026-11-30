// ConfigClientUserInterface.h -- the [ClientUserInterface] section of swgemu.cfg, minus the chat keys.
//
//
// What the original does with the values (consumers named by address): cameraInertia / firstPersonCameraInertia / drawNetworkIds / drawObjectNames / ... are the
// DEFAULTS of CuiPreferences::install (reads them ..); numberOfSecondsUntilCuiSave is the CuiSettings autosave period
// settingsEnabled gates CuiSettings load / save.
#ifndef SWG_CLIENT_CUIGAME_SETTINGS_CONFIGCLIENTUSERINTERFACE_H
#define SWG_CLIENT_CUIGAME_SETTINGS_CONFIGCLIENTUSERINTERFACE_H

#include <string>

class ConfigFile;

class ConfigClientUserInterface
{
public:
    static void install(const ConfigFile &config);   // without the chat keys
    static void installDefaults();                    // the default of every key (no ConfigFile)

    // ---- floats ---------------------------------------------------------------------------------------------------------------------------------------------
    static float getCameraInertia();                  // "cameraInertia" 3.5
    static float getFirstPersonCameraInertia();       // "firstPersonameraInertia" 5.0  (the key has the original's typo)
    static float getDamageOverHeadSizeModifier();     // "damageOverHeadSizeModifer" 1.5  (typo too)
    static float getObjectNameRange();                // "objectNameRange" 32.0
    static float getDamageDelay();                    // "damageDelay" 0.75
    static float getHudOpacity();                     // "hudOpacity" 1.0
    static float getTooltipDelaySecs();               // "tooltipDelaySecs" 0.66
    static float getObjectNameFontSizeFactor();       // "objectNameFontSizeFactor" 0.8
    static float getNumberOfSecondsUntilCuiSave();    // "numberOfSecondsUntilCuiSave" 600.0

    // ---- ints -----------------------------------------------------------------------------------------------------------------------------------------------
    static void getReticleDeadZoneSize(int &x, int &y);   // "reticleDeadZoneSizeX" / "reticleDeadZoneSizeY" 200 / 200
    static int getDrawNetworkIds();                   // "drawNetworkIds" 0
    static int getConnectionServerPingPeriodMs();     // "connectionServerPingPeriodMs" 1000
    static int getConnectionServerPingWindow();       // "connectionServerPingWindow" 20
    static int getSplashTimeoutSeconds();             // "splashTimeoutSeconds" 5

    // ---- bools ----------------------------------------------------------------------------------------------------------------------------------------------
    static bool getDrawObjectNames();                 // "drawObjectNames" false
    static bool getDrawSelfName();                    // "drawSelfName" false
    static bool getAllowRadialMenuPickup();           // "allowRadialMenuPickup" false
    static bool getAllowTargetAnything();             // "allowTargetAnything" false
    static bool getDebugExamine();                    // "debugExamine" false
    static bool getEnableStartupBugReporting();       // (no accessor; read directly)  "enableStartupBugReporting" false
    static bool getShowDamageOverHeadOthers();        // "showDamageOverHeadOthers" true
    static bool getShowDamageOverHeadSelf();          // "showDamageOverHeadSelf" true
    static bool getAutoJoinChatRoomOnCreate();        // "autoJoinChatRoomOnCreate" true
    static bool getAlwaysSetMouseCursor();            // "alwaysSetMouseCursor" false
    static bool getTestGroupWithNpcs();               // "testGroupWithNpcs" false
    static bool getTestImageDesignWithNpcs();         // "testImageDesignWithNpcs" false
    static bool getJoystickMovesPointer();            // "joystickMovesPointer" false
    static bool getConfirmObjDelete();                // "confirmObjDelete" true
    static bool getSettingsEnabled();                 // "settingsEnabled" true
    static bool getNetStatusEnabled();                // "netStatusEnabled" false
    static bool getPointerModeMouseCameraEnabled();   // "pointerModeMouseCameraEnabled" true
    static bool getMouseModeDefault();                // "mouseModeDefault" false
    static bool getTurnStrafesDuringMouseModeToggle();   // "turnStrafesDuringMouseModeToggle" false
    static bool getUseNewbieTutorial();               // "useNewbieTutorial" true
    static bool getUseExpMonitor();                   // "useExpMonitor" false
    static bool getTargetNothingUntargets();          // "targetNothingUntargets" true
    static bool getGroundRadarTerrainEnabled();       // "groundRadarTerrainEnabled" true
    static bool getModalChat();                       // "modalChat" false
    static bool getDrawObjectNamesPlayers();          // "drawObjectNamesPlayers" true
    static bool getDrawObjectNamesGroup();            // "drawObjectNamesGroup" true
    static bool getDrawObjectNamesNpcs();             // "drawObjectNamesNpcs" false
    static bool getDrawObjectNamesGuild();            // "drawObjectNamesGuild" true
    static bool getFatalOnBadKnowledgeBaseEntry();    // "fatalOnBadKnowledgeBaseEntry" false
    static bool getFatalOnBadPoiEntry();              // "fatalOnBadPoiEntry" false
    static bool getDisplayLoadingBoxes();             // "displayLoadingBoxes" false

    // ---- strings (the original accessors return the address of the std::string) ----------------------------------------------------------------------------
    static const std::string &getUiRootName();        // "uiRootName" "ui_root.ui"
    static const std::string &getUiRootPath();        // "uiRootPath" "ui/"
    static const std::string &getIconPathState();     // "iconPathState" "/styles.icon.state"
    static const std::string &getIconPathPosture();   // "iconPathPosture" "/styles.icon.posture"
    static const std::string &getIconPathCommand();   // (no accessor)  "iconPathCommand" "/styles.icon.command"
    static const std::string &getPaletteName();       // "paletteName" "alpha_blue"
    static const std::string &getMessageOfTheDayTable();   // "messageOfTheDayTable" ""

    static const char *getSectionName();              // "ClientUserInterface"
};

#endif
