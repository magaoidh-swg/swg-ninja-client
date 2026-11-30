// CuiPreferences.cpp -- see CuiPreferences.h.
#include "CuiPreferences.h"

#include "Callback.h"
#include "ConfigClientUserInterface.h"
#include "ConfigFile.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiSettingsExternals.h"
#include "Fatal.h"
#include "LocalMachineOptionManager.h"
#include "UIBaseObject.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIPalette.h"
#include "UIString.h"
#include "UITypeID.h"
#include "X87Precision.h"

#include <cstring>
#include <string>

namespace
{
    // ---- the original globals, with their initial values (the image's .data / static initialisers) ---------------------------------------------------------
    bool s_installed = false;
    float s_cameraInertia = 0.0f;                   // "cameraInertia"
    int s_drawNetworkIds = 0;                       // "drawNetworkIds"
    bool s_drawObjectNames = true;                  // "drawObjectNames"
    bool s_drawSelfName = false;                    // "drawSelfName"
    bool s_allowTargetAnything = false;             // "allowTargetAnything"
    bool s_debugExamine = false;                    // "debugExamine"
    bool s_autoJoinChatRoomOnCreate = true;         // "autoJoinChatRoomOnCreate"
    float s_objectNameRange = 0.0f;                 // "objectNameRange"
    float s_hudOpacity = 0.0f;                      // "hudOpacity"
    bool s_confirmObjDelete = true;                 // "confirmObjDelete"
    float s_tooltipDelaySecs = 0.0f;                // "tooltipDelaySecs"
    bool s_groundRadarTerrainEnabled = true;        // "groundRadarTerrainEnabled"
    bool s_netStatusEnabled = false;                // "netStatusEnabled"
    bool s_pointerModeMouseCameraEnabled = true;    // "pointerModeMouseCameraEnabled"
    bool s_mouseModeDefault[3] = { false, false, false };   // "mouseModeDefault[Game::ST_ground]" / "[Game::ST_space]"
    bool s_turnStrafesDuringMouseModeToggle = false;        // "turnStrafesDuringMouseModeToggle"
    bool s_modalChat[3] = { false, false, false };          // "modalChat[Game::ST_ground]" / "[Game::ST_space]"
    bool s_useNewbieTutorial = true;                // "useNewbieTutorial"
    bool s_useExpMonitor = false;                   // "useExpMonitor"
    bool s_useWaypointMonitor = true;               // "useWaypointMonitor"
    bool s_showGroupWaypoints = false;
    bool s_targetNothingUntargets = true;           // "targetNothingUntargets"
    bool s_autoInviteReject = false;                // "autoInviteReject"
    float s_firstPersonCameraInertia = 0.0f;        // "firstPersonameraInertia"
    float s_objectNameFontSizeFactor = 1.0f;        // "objectNameFontSizeFactor"
    bool s_drawObjectNamesPlayers = false;          // "drawObjectNamesPlayers"
    bool s_drawObjectNamesGroup = false;            // "drawObjectNamesGroup"
    bool s_drawObjectNamesNpcs = false;             // "drawObjectNamesNpcs"
    bool s_drawObjectNamesGuild = false;            // "drawObjectNamesGuild"
    bool s_drawObjectNamesSigns = false;            // "drawObjectNamesSigns"
    bool s_showModifiersWindow = false;             // "showModifiersWindow"
    bool s_useModelessInterface = false;            // "useModelessInterface"
    bool s_useSwgMouseMap = false;                  // "useSwgMouseMap"
    int s_reticleSelect = 0;                        // "reticleSelect"
    int s_radarSelect = 0;                          // "radarSelect"
    bool s_renderVariableTargetingReticle = false;  // "renderVariableTargetingReticle"
    bool s_useSpaceDebugWindows = false;
    bool s_shipAutolevel = false;                   // "shipAutolevel"
    bool s_joystickInverted = false;                // "joystickInverted"
    float s_cockpitCameraYOffset = 0.0f;            // "cockpitCameraYOffset"
    bool s_cockpitCameraRecenterOnShipMovement = false;   // "cockpitCameraRecenterOnShipMovement"
    bool s_autoInviteRejectConfig = false;          // ConfigClientGame ([ClientGame] autoInviteReject, default false)
    bool s_shipAutolevelConfig = false;             // ConfigClientGame ([ClientGame] shipAutolevelDefault, default false)

    bool s_showSystemMessages = true;               // "showSystemMessages"
    bool s_chatAutoEmote = true;                    // "chatAutoEmote"
    bool s_confirmCrafting = true;                  // "confirmCrafting"
    bool s_showPopupHelp = true;                    // "showPopupHelp"
    bool s_showIconNames = true;                    // "showIconNames"
    float s_objectIconSize = 1.0f;                  // "objectIconSize"
    float s_systemMessageDuration = 1.0f;           // "systemMessageDuration"
    bool s_showWaypointArrowsOnscreen = true;       // "showWaypointArrowsOnscreen"
    bool s_dropShadowUiEnabled = true;              // "dropShadowUiEnabled"
    bool s_dropShadowObjectNamesEnabled = true;     // "dropShadowObjectNamesEnabled"
    bool s_rotateInventoryObjects = true;           // "rotateInventoryObjects"
    bool s_showInterestingAppearance = true;        // "showInterestingAppearance"
    bool s_showAFKSpeech = true;                    // "showAFKSpeech"
    bool s_showNPCSpeech = true;                    // "showNPCSpeech"
    bool s_screenShake = true;                      // "screenShake"
    bool s_showGameObjectArrowsOnRadar = true;      // "showObjectArrowsOnRadar"
    bool s_showRadarNPCs = true;                    // "showRadarNPCs"
    float s_joystickDeadZone = 0.1f;                // "joystickDeadZone"
    int s_shipDestroyDetailBias = 2;                // "shipDestroyDetailBias"
    int s_capshipDestroyDetailBias = 1;
    float s_shipDebrisLifespan = 10.0f;             // "shipDebrisLifespan"
    float s_variableTargetingReticlePercentage = 0.5f;   // "variableTargetingReticlePercentage"
    float s_globalNebulaRange = 16384.0f;           // "globalNebulaRange"
    bool s_autoSortInventoryContents = true;        // "autoSortInventoryContents"
    bool s_autoSortDataPadContents = true;          // "autoSortDataPadContents"
    int s_pilotMouseMode = 1;                       // "pilotMouseMode"
    float s_joystickSensitivity = 1.0f;             // "joystickSensitivity"
    int s_povHatMode = 2;                           // "povHatMode"
    float s_povHatPanSpeed = 1.0f;                  // "povHatPanSpeed"
    float s_cockpitCameraSnapSpeed = 1.0f;          // "cockpitCameraSnapSpeed"
    float s_cockpitCameraZoomMultiplier = 1.5f;     // "cockpitCameraZoomMultiplier"

    // the static initialisers of the TU
    float s_povHatSnapAngle = 3.14159274101257f * 0.333333343267441f;   // "povHatSnapAngle" (pi * 0.3333333)
    float s_globalNebulaDensity = 60.0f;            // "globalNebulaDensity"
    float s_spaceCameraElasticity = 0.3f;           // "spaceCameraElasticity"
    std::string s_paletteName;                      // "paletteName"
    std::string s_overrideSpacePalette = "Alpha_Blue";   // "overrideSpacePalette"
    std::string s_spacePaletteFolder = "/styles.space.palette";
    std::string s_groundPaletteFolder = "/styles.palette";
    const int s_forcePrefixLength = 6;              // strlen("force_")
    const char *const s_forcePrefix = "force_";

    CuiPreferences::StringVector s_paletteNames;

    // the twelve callbacks, created by install
    enum { CB_useExpMonitor, CB_useWaypointMonitor, CB_showGroupWaypoints, CB_keybindingsChanged, CB_objectIcon, CB_modifiersWindow, CB_showInterestingAppearance,
           CB_reticleSelect, CB_radarSelect, CB_spaceCameraElasticity, CB_variableTargetingReticlePercentage, CB_paletteChanged, CB_count };
    Callback *s_callbacks[CB_count] = {};

    Callback &callback(int which)
    {
        if (!s_callbacks[which])
        {
            s_callbacks[which] = new Callback;
            s_callbacks[which]->fetch();
        }
        return *s_callbacks[which];
    }

    void fire(int which) { callback(which).performCallback(); }

    const char *const section = "ClientUserInterface";

    int sceneType() { return CuiSettingsExternals::hooks().getSceneType(); }

    bool getUseModelessInterfaceImpl()
    {
        return sceneType() == 1 ? false : s_useModelessInterface;
    }

    void saveOptions()
    {
        CurrentUserOptionManager::save();
        LocalMachineOptionManager::save();
    }

    // the folder of the palettes of the current scene (pick it by == "the scene type is 1")
    UIBaseObject *findPaletteFolder(bool isSpace, std::string &path)
    {
        path = isSpace ? s_spacePaletteFolder : s_groundPaletteFolder;
        UIPage *const root = UIManager::gUIManager().GetRootPage();
        UIBaseObject *const folder = root ? root->GetObjectFromPath(path.c_str()) : nullptr;
        if (!folder || !folder->IsA(TUINamespace))
        {
            Warning("No palette folder found at [%s]", path.c_str());
            return nullptr;
        }
        return folder;
    }

    bool startsWithForce(const std::string &name)
    {
#ifdef _WIN32
        return _strnicmp(name.c_str(), s_forcePrefix, static_cast<size_t>(s_forcePrefixLength)) == 0;
#else
        return strncasecmp(name.c_str(), s_forcePrefix, static_cast<size_t>(s_forcePrefixLength)) == 0;
#endif
    }

    void registerLocalBool(bool &v, const char *key) { LocalMachineOptionManager::registerOption(v, section, key); }
    void registerLocalFloat(float &v, const char *key) { LocalMachineOptionManager::registerOption(v, section, key); }
    void registerLocalInt(int &v, const char *key) { LocalMachineOptionManager::registerOption(v, section, key); }
    void registerUserBool(bool &v, const char *key) { CurrentUserOptionManager::registerOption(v, section, key); }
    void registerUserFloat(float &v, const char *key) { CurrentUserOptionManager::registerOption(v, section, key); }
}

// =================================================================================================================================================================
// life cycle

void CuiPreferences::install(const ConfigFile *clientGameConfig)
{
    for (int i = 0; i < CB_count; ++i)
        callback(i);                                                   // new Callback + fetch for each of the twelve

    s_cameraInertia = ConfigClientUserInterface::getCameraInertia();
    s_firstPersonCameraInertia = ConfigClientUserInterface::getFirstPersonCameraInertia();
    s_drawNetworkIds = ConfigClientUserInterface::getDrawNetworkIds();
    s_drawObjectNames = ConfigClientUserInterface::getDrawObjectNames();
    s_drawSelfName = ConfigClientUserInterface::getDrawSelfName();
    s_allowTargetAnything = ConfigClientUserInterface::getAllowTargetAnything();
    s_debugExamine = ConfigClientUserInterface::getDebugExamine();
    s_autoJoinChatRoomOnCreate = ConfigClientUserInterface::getAutoJoinChatRoomOnCreate();
    s_objectNameRange = ConfigClientUserInterface::getObjectNameRange();
    s_hudOpacity = ConfigClientUserInterface::getHudOpacity();
    s_confirmObjDelete = ConfigClientUserInterface::getConfirmObjDelete();
    s_tooltipDelaySecs = ConfigClientUserInterface::getTooltipDelaySecs();
    s_groundRadarTerrainEnabled = ConfigClientUserInterface::getGroundRadarTerrainEnabled();
    s_netStatusEnabled = ConfigClientUserInterface::getNetStatusEnabled();
    s_pointerModeMouseCameraEnabled = ConfigClientUserInterface::getPointerModeMouseCameraEnabled();
    s_mouseModeDefault[0] = ConfigClientUserInterface::getMouseModeDefault();
    s_mouseModeDefault[1] = false;
    s_turnStrafesDuringMouseModeToggle = ConfigClientUserInterface::getTurnStrafesDuringMouseModeToggle();
    s_modalChat[0] = ConfigClientUserInterface::getModalChat();
    s_modalChat[1] = true;
    s_useNewbieTutorial = ConfigClientUserInterface::getUseNewbieTutorial();
    s_useExpMonitor = ConfigClientUserInterface::getUseExpMonitor();
    s_useWaypointMonitor = false;
    s_showGroupWaypoints = false;
    s_targetNothingUntargets = ConfigClientUserInterface::getTargetNothingUntargets();
    s_autoInviteRejectConfig = clientGameConfig ? clientGameConfig->getKeyBool("ClientGame", "autoInviteReject", 0, false) : false;
    s_autoInviteReject = s_autoInviteRejectConfig;                                           // ConfigClientGame
    s_objectNameFontSizeFactor = ConfigClientUserInterface::getObjectNameFontSizeFactor();
    s_paletteName = ConfigClientUserInterface::getPaletteName();
    s_drawObjectNamesPlayers = ConfigClientUserInterface::getDrawObjectNamesPlayers();
    s_drawObjectNamesGroup = ConfigClientUserInterface::getDrawObjectNamesGroup();
    s_drawObjectNamesNpcs = ConfigClientUserInterface::getDrawObjectNamesNpcs();
    s_drawObjectNamesGuild = ConfigClientUserInterface::getDrawObjectNamesGuild();
    s_drawObjectNamesSigns = true;
    s_showSystemMessages = true;
    s_chatAutoEmote = true;
    s_confirmCrafting = true;
    s_showPopupHelp = true;
    s_showIconNames = true;
    s_objectIconSize = 1.0f;
    s_systemMessageDuration = 1.0f;
    s_showWaypointArrowsOnscreen = true;
    s_dropShadowUiEnabled = true;
    s_dropShadowObjectNamesEnabled = true;
    s_rotateInventoryObjects = true;
    s_showInterestingAppearance = true;
    s_showModifiersWindow = false;
    s_showAFKSpeech = true;
    s_showNPCSpeech = true;
    s_screenShake = true;
    s_reticleSelect = 0;
    s_radarSelect = 0;
    s_showGameObjectArrowsOnRadar = true;
    s_showRadarNPCs = true;
    s_spaceCameraElasticity = 0.3f;     // 0x3e99999a
    s_shipAutolevelConfig = clientGameConfig ? clientGameConfig->getKeyBool("ClientGame", "shipAutolevelDefault", 0, false) : false;
    s_shipAutolevel = s_shipAutolevelConfig;                                                 // ConfigClientGame

    // the machine wide options (swgemu_machineoptions.iff) -- LocalMachineOptionManager
    registerLocalFloat(s_cameraInertia, "cameraInertia");
    registerLocalFloat(s_firstPersonCameraInertia, "firstPersonameraInertia");
    registerLocalInt(s_drawNetworkIds, "drawNetworkIds");
    registerLocalBool(s_drawObjectNames, "drawObjectNames");
    registerLocalBool(s_drawSelfName, "drawSelfName");
    registerLocalBool(s_allowTargetAnything, "allowTargetAnything");
    registerLocalBool(s_debugExamine, "debugExamine");
    registerLocalBool(s_autoJoinChatRoomOnCreate, "autoJoinChatRoomOnCreate");
    registerLocalFloat(s_objectNameRange, "objectNameRange");
    registerLocalBool(s_confirmObjDelete, "confirmObjDelete");
    registerLocalFloat(s_tooltipDelaySecs, "tooltipDelaySecs");
    registerLocalBool(s_groundRadarTerrainEnabled, "groundRadarTerrainEnabled");
    registerLocalBool(s_netStatusEnabled, "netStatusEnabled");
    registerLocalBool(s_pointerModeMouseCameraEnabled, "pointerModeMouseCameraEnabled");
    registerLocalBool(s_useNewbieTutorial, "useNewbieTutorial");
    registerLocalBool(s_targetNothingUntargets, "targetNothingUntargets");
    registerLocalBool(s_autoInviteReject, "autoInviteReject");
    registerLocalFloat(s_objectNameFontSizeFactor, "objectNameFontSizeFactor");
    registerLocalBool(s_drawObjectNamesPlayers, "drawObjectNamesPlayers");
    registerLocalBool(s_drawObjectNamesGroup, "drawObjectNamesGroup");
    registerLocalBool(s_drawObjectNamesNpcs, "drawObjectNamesNpcs");
    registerLocalBool(s_drawObjectNamesGuild, "drawObjectNamesGuild");
    registerLocalBool(s_drawObjectNamesSigns, "drawObjectNamesSigns");
    registerLocalBool(s_showSystemMessages, "showSystemMessages");
    registerLocalBool(s_chatAutoEmote, "chatAutoEmote");
    registerLocalBool(s_confirmCrafting, "confirmCrafting");
    registerLocalBool(s_showPopupHelp, "showPopupHelp");
    registerLocalBool(s_showIconNames, "showIconNames");
    registerLocalFloat(s_objectIconSize, "objectIconSize");
    registerLocalFloat(s_systemMessageDuration, "systemMessageDuration");
    registerLocalBool(s_useWaypointMonitor, "useWaypointMonitor");
    registerLocalBool(s_showWaypointArrowsOnscreen, "showWaypointArrowsOnscreen");
    registerLocalBool(s_dropShadowUiEnabled, "dropShadowUiEnabled");
    registerLocalBool(s_dropShadowObjectNamesEnabled, "dropShadowObjectNamesEnabled");
    registerLocalBool(s_rotateInventoryObjects, "rotateInventoryObjects");
    registerLocalBool(s_showInterestingAppearance, "showInterestingAppearance");
    registerLocalBool(s_showModifiersWindow, "showModifiersWindow");
    registerLocalBool(s_showAFKSpeech, "showAFKSpeech");
    registerLocalBool(s_showNPCSpeech, "showNPCSpeech");
    registerLocalBool(s_screenShake, "screenShake");
    registerLocalInt(s_reticleSelect, "reticleSelect");
    registerLocalInt(s_radarSelect, "radarSelect");
    registerLocalFloat(s_spaceCameraElasticity, "spaceCameraElasticity");
    registerLocalInt(s_shipDestroyDetailBias, "shipDestroyDetailBias");
    registerLocalFloat(s_shipDebrisLifespan, "shipDebrisLifespan");
    registerLocalFloat(s_globalNebulaDensity, "globalNebulaDensity");
    registerLocalFloat(s_globalNebulaRange, "globalNebulaRange");
    registerLocalBool(s_shipAutolevel, "shipAutolevel");
    registerLocalBool(s_autoSortInventoryContents, "autoSortInventoryContents");
    registerLocalBool(s_autoSortDataPadContents, "autoSortDataPadContents");
    registerLocalInt(s_pilotMouseMode, "pilotMouseMode");
    registerLocalBool(s_joystickInverted, "joystickInverted");
    registerLocalFloat(s_joystickSensitivity, "joystickSensitivity");
    registerLocalFloat(s_joystickDeadZone, "joystickDeadZone");
    registerLocalInt(s_povHatMode, "povHatMode");
    registerLocalFloat(s_povHatPanSpeed, "povHatPanSpeed");
    registerLocalFloat(s_cockpitCameraSnapSpeed, "cockpitCameraSnapSpeed");
    registerLocalFloat(s_cockpitCameraYOffset, "cockpitCameraYOffset");
    registerLocalFloat(s_cockpitCameraZoomMultiplier, "cockpitCameraZoomMultiplier");
    registerLocalBool(s_cockpitCameraRecenterOnShipMovement, "cockpitCameraRecenterOnShipMovement");
    registerLocalFloat(s_povHatSnapAngle, "povHatSnapAngle");

    // the per-user options (CurrentUserOptionManager), the two machine wide strings
    CurrentUserOptionManager::registerOption(s_useModelessInterface, section, "useModelessInterface");
    CurrentUserOptionManager::registerOption(s_showGameObjectArrowsOnRadar, section, "showObjectArrowsOnRadar");
    CurrentUserOptionManager::registerOption(s_showRadarNPCs, section, "showRadarNPCs");
    CurrentUserOptionManager::registerOption(s_useSwgMouseMap, section, "useSwgMouseMap");
    CurrentUserOptionManager::registerOption(s_paletteName, section, "paletteName");
    registerUserFloat(s_hudOpacity, "hudOpacity");
    CurrentUserOptionManager::registerOption(s_mouseModeDefault[0], section, "mouseModeDefault[Game::ST_ground]");
    CurrentUserOptionManager::registerOption(s_mouseModeDefault[1], section, "mouseModeDefault[Game::ST_space]");
    CurrentUserOptionManager::registerOption(s_turnStrafesDuringMouseModeToggle, section, "turnStrafesDuringMouseModeToggle");
    CurrentUserOptionManager::registerOption(s_modalChat[0], section, "modalChat[Game::ST_ground]");
    CurrentUserOptionManager::registerOption(s_modalChat[1], section, "modalChat[Game::ST_space]");
    CurrentUserOptionManager::registerOption(s_useExpMonitor, section, "useExpMonitor");
    LocalMachineOptionManager::registerOption(s_overrideSpacePalette, section, "overrideSpacePalette");
    registerUserFloat(s_spaceCameraElasticity, "spaceCameraElasticity");
    registerUserFloat(s_variableTargetingReticlePercentage, "variableTargetingReticlePercentage");
    CurrentUserOptionManager::registerOption(s_renderVariableTargetingReticle, section, "renderVariableTargetingReticle");

    s_installed = true;
}

void CuiPreferences::remove()
{
    s_installed = false;
    for (int i = 0; i < CB_count; ++i)
    {
        if (s_callbacks[i])
            s_callbacks[i]->release();
        s_callbacks[i] = nullptr;
    }
}

bool CuiPreferences::isInstalled() { return s_installed; }

void CuiPreferences::refreshValues()
{
    setTooltipDelaySecs(s_tooltipDelaySecs);
    setMouseModeDefault(getMouseModeDefault());
    setCameraInertia(s_cameraInertia);
    setVariableTargetingReticlePercentage(s_variableTargetingReticlePercentage);
    setPaletteName(s_paletteName, false, true);
    if (CuiSettingsExternals::hooks().getJoystickCount() < 1 && s_pilotMouseMode == PMM_cockpitCamera)
        s_pilotMouseMode = PMM_virtualJoystick;
}

// =================================================================================================================================================================
// camera

float CuiPreferences::getCameraInertia() { return s_cameraInertia; }

void CuiPreferences::setCameraInertia(float f)
{
    s_cameraInertia = f;
    CuiSettingsExternals::hooks().setCameraInertia(f);
}

float CuiPreferences::getFirstPersonCameraInertia() { return s_firstPersonCameraInertia; }
void CuiPreferences::setFirstPersonCameraInertia(float f) { s_firstPersonCameraInertia = f; }

// =================================================================================================================================================================
// object names

int CuiPreferences::getDrawNetworkIds() { return s_drawNetworkIds; }
void CuiPreferences::setDrawNetworkIds(int i) { s_drawNetworkIds = i; }
bool CuiPreferences::getDrawObjectNames() { return s_drawObjectNames; }
void CuiPreferences::setDrawObjectNames(bool b) { s_drawObjectNames = b; }
bool CuiPreferences::getDrawSelfName() { return s_drawSelfName; }
void CuiPreferences::setDrawSelfName(bool b) { s_drawSelfName = b; }
bool CuiPreferences::getDrawObjectNamesPlayers() { return s_drawObjectNamesPlayers; }
void CuiPreferences::setDrawObjectNamesPlayers(bool b) { s_drawObjectNamesPlayers = b; }
bool CuiPreferences::getDrawObjectNamesGroup() { return s_drawObjectNamesGroup; }
void CuiPreferences::setDrawObjectNamesGroup(bool b) { s_drawObjectNamesGroup = b; }
bool CuiPreferences::getDrawObjectNamesNpcs() { return s_drawObjectNamesNpcs; }
void CuiPreferences::setDrawObjectNamesNpcs(bool b) { s_drawObjectNamesNpcs = b; }
bool CuiPreferences::getDrawObjectNamesGuild() { return s_drawObjectNamesGuild; }
void CuiPreferences::setDrawObjectNamesGuild(bool b) { s_drawObjectNamesGuild = b; }
bool CuiPreferences::getDrawObjectNamesSigns() { return s_drawObjectNamesSigns; }
void CuiPreferences::setDrawObjectNamesSigns(bool b) { s_drawObjectNamesSigns = b; }
float CuiPreferences::getObjectNameRange() { return s_objectNameRange; }
void CuiPreferences::setObjectNameRange(float f) { s_objectNameRange = f; }
float CuiPreferences::getObjectNameFontSizeFactor() { return s_objectNameFontSizeFactor; }
void CuiPreferences::setObjectNameFontSizeFactor(float f) { s_objectNameFontSizeFactor = f; }

// =================================================================================================================================================================
// targeting / examine / chat / crafting

bool CuiPreferences::getAllowTargetAnything() { return s_allowTargetAnything; }
void CuiPreferences::setAllowTargetAnything(bool b) { s_allowTargetAnything = b; }
bool CuiPreferences::getDebugExamine() { return s_debugExamine; }
void CuiPreferences::setDebugExamine(bool b) { s_debugExamine = b; }
bool CuiPreferences::getAutoJoinChatRoomOnCreate() { return s_autoJoinChatRoomOnCreate; }
void CuiPreferences::setAutoJoinChatRoomOnCreate(bool b) { s_autoJoinChatRoomOnCreate = b; }
bool CuiPreferences::getConfirmObjDelete() { return s_confirmObjDelete; }
void CuiPreferences::setConfirmObjDelete(bool b) { s_confirmObjDelete = b; }
bool CuiPreferences::getTargetNothingUntargets() { return s_targetNothingUntargets; }
void CuiPreferences::setTargetNothingUntargets(bool b) { s_targetNothingUntargets = b; }
bool CuiPreferences::getAutoInviteReject() { return s_autoInviteReject; }
void CuiPreferences::setAutoInviteReject(bool b) { s_autoInviteReject = b; }
bool CuiPreferences::getAutoInviteRejectDefault() { return s_autoInviteRejectConfig; }
bool CuiPreferences::getShipAutolevelDefault() { return s_shipAutolevelConfig; }
bool CuiPreferences::getShowSystemMessages() { return s_showSystemMessages; }
void CuiPreferences::setShowSystemMessages(bool b) { s_showSystemMessages = b; }
bool CuiPreferences::getChatAutoEmote() { return s_chatAutoEmote; }
void CuiPreferences::setChatAutoEmote(bool b) { s_chatAutoEmote = b; }
bool CuiPreferences::getConfirmCrafting() { return s_confirmCrafting; }
void CuiPreferences::setConfirmCrafting(bool b) { s_confirmCrafting = b; }
bool CuiPreferences::getShowPopupHelp() { return s_showPopupHelp; }
void CuiPreferences::setShowPopupHelp(bool b) { s_showPopupHelp = b; }
bool CuiPreferences::getShowAFKSpeech() { return s_showAFKSpeech; }
void CuiPreferences::setShowAFKSpeech(bool b) { s_showAFKSpeech = b; }
bool CuiPreferences::getShowNPCSpeech() { return s_showNPCSpeech; }
void CuiPreferences::setShowNPCSpeech(bool b) { s_showNPCSpeech = b; }
bool CuiPreferences::getUseNewbieTutorial() { return s_useNewbieTutorial; }
void CuiPreferences::setUseNewbieTutorial(bool b) { s_useNewbieTutorial = b; }

// =================================================================================================================================================================
// HUD

float CuiPreferences::getHudOpacity() { return s_hudOpacity; }
void CuiPreferences::setHudOpacity(float f) { s_hudOpacity = f; }
float CuiPreferences::getTooltipDelaySecs() { return s_tooltipDelaySecs; }

void CuiPreferences::setTooltipDelaySecs(float f)
{
    s_tooltipDelaySecs = f;
    CuiSettingsExternals::hooks().setTooltipDelay(f);   // UIManager +0x14 = (int)(f * 60.0f)
}

bool CuiPreferences::getGroundRadarTerrainEnabled() { return s_groundRadarTerrainEnabled; }
void CuiPreferences::setGroundRadarTerrainEnabled(bool b) { s_groundRadarTerrainEnabled = b; }
bool CuiPreferences::getNetStatusEnabled() { return s_netStatusEnabled; }

void CuiPreferences::setNetStatusEnabled(bool b)
{
    if (s_netStatusEnabled == b)
        return;
    s_netStatusEnabled = b;
    CuiSettingsExternals::hooks().performAction("netStatus", b ? "1" : "0");
}

bool CuiPreferences::getShowIconNames() { return s_showIconNames; }

void CuiPreferences::setShowIconNames(bool b)
{
    s_showIconNames = b;
    fire(CB_objectIcon);
}

float CuiPreferences::getObjectIconSize() { return s_objectIconSize; }

void CuiPreferences::setObjectIconSize(float f)
{
    float v;
    if (2.0f < f)
        v = 2.0f;
    else if (f < 0.5f)
        v = 0.5f;
    else
        v = f;
    s_objectIconSize = v;
    fire(CB_objectIcon);
}

float CuiPreferences::getObjectIconMinSize() { return 0.5f; }
float CuiPreferences::getObjectIconMaxSize() { return 2.0f; }
float CuiPreferences::getSystemMessageDuration() { return s_systemMessageDuration; }
void CuiPreferences::setSystemMessageDuration(float f) { s_systemMessageDuration = f; }
bool CuiPreferences::getShowWaypointArrowsOnscreen() { return s_showWaypointArrowsOnscreen; }
void CuiPreferences::setShowWaypointArrowsOnscreen(bool b) { s_showWaypointArrowsOnscreen = b; }
bool CuiPreferences::getDropShadowUiEnabled() { return s_dropShadowUiEnabled; }
void CuiPreferences::setDropShadowUiEnabled(bool b) { s_dropShadowUiEnabled = b; }
bool CuiPreferences::getDropShadowObjectNamesEnabled() { return s_dropShadowObjectNamesEnabled; }
void CuiPreferences::setDropShadowObjectNamesEnabled(bool b) { s_dropShadowObjectNamesEnabled = b; }
bool CuiPreferences::getRotateInventoryObjects() { return s_rotateInventoryObjects; }

void CuiPreferences::setRotateInventoryObjects(bool b)
{
    s_rotateInventoryObjects = b;
    fire(CB_objectIcon);
}

bool CuiPreferences::getShowInterestingAppearance() { return s_showInterestingAppearance; }

void CuiPreferences::setShowInterestingAppearance(bool b)
{
    if (s_showInterestingAppearance != b)
    {
        s_showInterestingAppearance = b;
        fire(CB_showInterestingAppearance);
    }
}

bool CuiPreferences::getShowModifiersWindow() { return s_showModifiersWindow; }

void CuiPreferences::setShowModifiersWindow(bool b)
{
    s_showModifiersWindow = b;
    fire(CB_modifiersWindow);
}

bool CuiPreferences::getScreenShake() { return s_screenShake; }
void CuiPreferences::setScreenShake(bool b) { s_screenShake = b; }
bool CuiPreferences::getShowGameObjectArrowsOnRadar() { return s_showGameObjectArrowsOnRadar; }
void CuiPreferences::setShowGameObjectArrowsOnRadar(bool b) { s_showGameObjectArrowsOnRadar = b; }
bool CuiPreferences::getShowRadarNPCs() { return s_showRadarNPCs; }
void CuiPreferences::setShowRadarNPCs(bool b) { s_showRadarNPCs = b; }
bool CuiPreferences::getUseExpMonitor() { return s_useExpMonitor; }

void CuiPreferences::setUseExpMonitor(bool b)
{
    if (s_useExpMonitor == b)
        return;
    s_useExpMonitor = b;
    fire(CB_useExpMonitor);
    CuiSettingsExternals::hooks().performAction("expMonitor", "");
    saveOptions();
}

bool CuiPreferences::getUseWaypointMonitor() { return s_useWaypointMonitor; }

void CuiPreferences::setUseWaypointMonitor(bool b)
{
    if (s_useWaypointMonitor == b)
        return;
    s_useWaypointMonitor = b;
    fire(CB_useWaypointMonitor);
    CuiSettingsExternals::hooks().performAction("waypointMonitor", "");
    saveOptions();
}

bool CuiPreferences::getShowGroupWaypoints() { return s_showGroupWaypoints; }

void CuiPreferences::setShowGroupWaypoints(bool b)
{
    if (s_showGroupWaypoints == b)
        return;
    s_showGroupWaypoints = b;
    fire(CB_showGroupWaypoints);
    saveOptions();
}

// =================================================================================================================================================================
// mouse / input

bool CuiPreferences::getPointerModeMouseCameraEnabled() { return s_pointerModeMouseCameraEnabled; }
void CuiPreferences::setPointerModeMouseCameraEnabled(bool b) { s_pointerModeMouseCameraEnabled = b; }

bool CuiPreferences::getMouseModeDefault()
{
    const int scene = sceneType();
    if (scene >= 0 && scene < 3)
        return s_mouseModeDefault[scene];
    Warning("CuiPreferences::getMouseModeDefault invalid scene type [%d]", scene);
    return false;
}

void CuiPreferences::setMouseModeDefault(bool b)
{
    const int scene = sceneType();
    if (scene < 0 || scene >= 3)
    {
        Warning("CuiPreferences::setMouseModeDefault invalid scene type [%d]", scene);
        return;
    }
    s_mouseModeDefault[scene] = b;
    if (CuiManager::isInstalled())
        CuiSettingsExternals::hooks().setPointerToggledOn(b);         // CuiManager::getIoWin
}

bool CuiPreferences::getTurnStrafesDuringMouseModeToggle() { return s_turnStrafesDuringMouseModeToggle; }
void CuiPreferences::setTurnStrafesDuringMouseModeToggle(bool b) { s_turnStrafesDuringMouseModeToggle = b; }

bool CuiPreferences::isTurnStrafe()
{
    if (!s_turnStrafesDuringMouseModeToggle)
        return false;
    const bool mouseModeDefault = getMouseModeDefault();
    const bool pointerInputActive = CuiSettingsExternals::hooks().getPointerInputActive();
    if (mouseModeDefault != pointerInputActive)
        return true;
    const int mouseLookState = CuiSettingsExternals::hooks().getMouseLookState();
    return mouseLookState == 2 || mouseLookState == 3;
}

bool CuiPreferences::getModalChat()
{
    const int scene = sceneType();
    if (scene >= 0 && scene < 3)
        return s_modalChat[scene];
    Warning("CuiPreferences::getModalChat invalid scene type [%d]", scene);
    return false;
}

void CuiPreferences::setModalChat(bool b)
{
    const int scene = sceneType();
    if (scene >= 0 && scene < 3)
    {
        s_modalChat[scene] = getUseModelessInterfaceImpl() ? true : b;
        return;
    }
    Warning("CuiPreferences::setModalChat invalid scene type [%d]", scene);
}

bool CuiPreferences::getUseModelessInterface() { return getUseModelessInterfaceImpl(); }

void CuiPreferences::setUseModelessInterface(bool b)
{
    s_useModelessInterface = b;
    setModalChat(true);
}

bool CuiPreferences::getUseSwgMouseMap() { return s_useSwgMouseMap; }
void CuiPreferences::setUseSwgMouseMap(bool b) { s_useSwgMouseMap = b; }

// =================================================================================================================================================================
// palette

const std::string &CuiPreferences::getPaletteName() { return s_paletteName; }

bool CuiPreferences::setPaletteName(const std::string &name, bool testForce, bool setName)
{
    if (name.empty())
        return false;

    const bool isSpace = sceneType() == 1;
    std::string folderPath;
    UIBaseObject *const folder = findPaletteFolder(isSpace, folderPath);
    if (!folder)
        return false;

    UIBaseObject *const found = folder->GetChild(name.c_str());      // vtable +0x4c
    UIPalette *const palette = (found && found->IsA(TUIPalette)) ? static_cast<UIPalette *>(found) : nullptr;
    if (!palette)
    {
        Warning("No such palette [%s]", name.c_str());
        return false;
    }

    if (isSpace && !palette->GetSpaceEnabled())      // +0x35: the palette is not for the space scene -> the override palette
        return setPaletteName(s_overrideSpacePalette, testForce, false);

    if (testForce && startsWithForce(name) && !CuiSettingsExternals::hooks().playerHasForce())
    {
        Warning("No such palette [%s]", name.c_str());
        return false;
    }

    UIPage *const root = UIManager::gUIManager().GetRootPage();
    if (root)
        root->SetProperty(UILowerString("palette"), UIUnicode::narrowToWide(palette->GetFullPath()));
    palette->ApplyToUI();

    if (setName)
    {
        fire(CB_paletteChanged);
        if (&name != &s_paletteName)
            s_paletteName = name;
    }
    return true;
}

const CuiPreferences::StringVector &CuiPreferences::getPaletteNames(bool testForce)
{
    s_paletteNames.clear();
    const bool isSpace = sceneType() == 1;
    std::string folderPath;
    UIBaseObject *const folder = findPaletteFolder(isSpace, folderPath);
    if (!folder)
        return s_paletteNames;

    bool mayUseForce = !testForce;
    if (testForce)
        mayUseForce = CuiSettingsExternals::hooks().playerHasForce();

    UIBaseObject::UIObjectList children;
    folder->GetChildren(children);
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        UIBaseObject *const child = *it;
        if (!child || !child->IsA(TUIPalette))
            continue;
        const UIPalette *const palette = static_cast<const UIPalette *>(child);
        if (isSpace && !palette->GetSpaceEnabled())
            continue;
        if (!mayUseForce && startsWithForce(child->GetName()))
            continue;
        s_paletteNames.push_back(child->GetName());
    }
    return s_paletteNames;
}

// =================================================================================================================================================================
// space

int CuiPreferences::getReticleSelect() { return s_reticleSelect; }

void CuiPreferences::setReticleSelect(int i)
{
    s_reticleSelect = i;
    fire(CB_reticleSelect);
}

int CuiPreferences::getRadarSelect() { return s_radarSelect; }

void CuiPreferences::setRadarSelect(int i)
{
    s_radarSelect = i;
    fire(CB_radarSelect);
}

float CuiPreferences::getSpaceCameraElasticity() { return s_spaceCameraElasticity; }

void CuiPreferences::setSpaceCameraElasticity(float f)
{
    if (f == s_spaceCameraElasticity)      // fcomp: only an ordered, equal value is skipped
        return;
    const float maxValue = getSpaceCameraElasticityMaxSize();
    const float minValue = getSpaceCameraElasticityMinSize();
    const float upper = (maxValue < f) ? maxValue : f;
    s_spaceCameraElasticity = (minValue < upper) ? upper : minValue;
    fire(CB_spaceCameraElasticity);
}

float CuiPreferences::getSpaceCameraElasticityMinSize() { return 0.0f; }
float CuiPreferences::getSpaceCameraElasticityMaxSize() { return 0.5f; }
float CuiPreferences::getSpaceCameraElasticityDefault() { return 0.3f; }

float CuiPreferences::getVariableTargetingReticlePercentage() { return s_variableTargetingReticlePercentage; }

void CuiPreferences::setVariableTargetingReticlePercentage(float f)
{
    const float minValue = getVariableTargetingReticlePercentageMinimumSize();
    const float maxValue = getVariableTargetingReticlePercentageMaximumSize();
    if (f < minValue)
        s_variableTargetingReticlePercentage = minValue;
    else if (maxValue < f)
        s_variableTargetingReticlePercentage = maxValue;
    else
        s_variableTargetingReticlePercentage = f;
    fire(CB_variableTargetingReticlePercentage);
}

float CuiPreferences::getVariableTargetingReticlePercentageMinimumSize() { return 0.25f; }
float CuiPreferences::getVariableTargetingReticlePercentageMaximumSize() { return 1.0f; }
bool CuiPreferences::getRenderVariableTargetingReticle() { return s_renderVariableTargetingReticle; }
void CuiPreferences::setRenderVariableTargetingReticle(bool b) { s_renderVariableTargetingReticle = b; }
int CuiPreferences::getShipDestroyDetailBias() { return s_shipDestroyDetailBias; }
void CuiPreferences::setShipDestroyDetailBias(int i) { s_shipDestroyDetailBias = i; }
int CuiPreferences::getCapshipDestroyDetailBias() { return s_capshipDestroyDetailBias; }
void CuiPreferences::setCapshipDestroyDetailBias(int i) { s_capshipDestroyDetailBias = i; }
float CuiPreferences::getShipDebrisLifespan() { return s_shipDebrisLifespan; }
void CuiPreferences::setShipDebrisLifespan(float f) { s_shipDebrisLifespan = f; }
bool CuiPreferences::getUseSpaceDebugWindows() { return s_useSpaceDebugWindows; }
void CuiPreferences::setUseSpaceDebugWindows(bool b) { s_useSpaceDebugWindows = b; }
float CuiPreferences::getGlobalNebulaDensity() { return s_globalNebulaDensity; }
void CuiPreferences::setGlobalNebulaDensity(float f) { s_globalNebulaDensity = f; }
float CuiPreferences::getGlobalNebulaDensityDefault() { return 60.0f; }
float CuiPreferences::getGlobalNebulaRange() { return s_globalNebulaRange; }
void CuiPreferences::setGlobalNebulaRange(float f) { s_globalNebulaRange = f; }
bool CuiPreferences::getShipAutolevel() { return s_shipAutolevel; }
void CuiPreferences::setShipAutolevel(bool b) { s_shipAutolevel = b; }
bool CuiPreferences::getAutoSortInventoryContents() { return s_autoSortInventoryContents; }
void CuiPreferences::setAutoSortInventoryContents(bool b) { s_autoSortInventoryContents = b; }
bool CuiPreferences::getAutoSortDataPadContents() { return s_autoSortDataPadContents; }
void CuiPreferences::setAutoSortDataPadContents(bool b) { s_autoSortDataPadContents = b; }
int CuiPreferences::getPilotMouseMode() { return s_pilotMouseMode; }

int CuiPreferences::getPilotMouseModeResolved()
{
    if (s_pilotMouseMode == PMM_automatic)
        return (CuiSettingsExternals::hooks().getJoystickCount() > 0 ? 1 : 0) + PMM_virtualJoystick;   // a joystick -> the cockpit camera, none -> the virtual joystick
    return s_pilotMouseMode;
}

void CuiPreferences::setPilotMouseMode(int mode) { s_pilotMouseMode = mode; }
bool CuiPreferences::isJoystickInverted() { return s_joystickInverted; }
void CuiPreferences::setJoystickInverted(bool b) { s_joystickInverted = b; }
float CuiPreferences::getJoystickSensitivity() { return s_joystickSensitivity; }
void CuiPreferences::setJoystickSensitivity(float f) { s_joystickSensitivity = f; }
float CuiPreferences::getJoystickDeadZone() { return s_joystickDeadZone; }
void CuiPreferences::setJoystickDeadZone(float f) { s_joystickDeadZone = f; }
int CuiPreferences::getPovHatMode() { return s_povHatMode; }
void CuiPreferences::setPovHatMode(int mode) { s_povHatMode = mode; }
float CuiPreferences::getPovHatPanSpeed() { return s_povHatPanSpeed; }
void CuiPreferences::setPovHatPanSpeed(float f) { s_povHatPanSpeed = f; }
float CuiPreferences::getCockpitCameraSnapSpeed() { return s_cockpitCameraSnapSpeed; }
void CuiPreferences::setCockpitCameraSnapSpeed(float f) { s_cockpitCameraSnapSpeed = f; }
float CuiPreferences::getCockpitCameraYOffset() { return s_cockpitCameraYOffset; }
void CuiPreferences::setCockpitCameraYOffset(float f) { s_cockpitCameraYOffset = f; }
float CuiPreferences::getCockpitCameraZoomMultiplier() { return s_cockpitCameraZoomMultiplier; }
void CuiPreferences::setCockpitCameraZoomMultiplier(float f) { s_cockpitCameraZoomMultiplier = f; }
bool CuiPreferences::getCockpitCameraRecenterOnShipMovement() { return s_cockpitCameraRecenterOnShipMovement; }
void CuiPreferences::setCockpitCameraRecenterOnShipMovement(bool b) { s_cockpitCameraRecenterOnShipMovement = b; }
float CuiPreferences::getPovHatSnapAngle() { return s_povHatSnapAngle; }
void CuiPreferences::setPovHatSnapAngle(float radians) { s_povHatSnapAngle = radians; }

void CuiPreferences::setPovHatSnapAngleDegrees(float degrees)
{
    const float pi = 3.14159274101257f;
    const float perDegree = 0.00555555569008f;
    // fld pi / fmul degrees / fmul perDegree / fstp: the product stays in the register (rounded at the control word's precision) until the final store
    X87::Rounder q;
    const double radians = q(q(static_cast<double>(pi) * static_cast<double>(degrees)) * static_cast<double>(perDegree));
    setPovHatSnapAngle(static_cast<float>(radians));
}

// =================================================================================================================================================================
// callbacks

Callback &CuiPreferences::getUseExpMonitorCallback() { return callback(CB_useExpMonitor); }
Callback &CuiPreferences::getUseWaypointMonitorCallback() { return callback(CB_useWaypointMonitor); }
Callback &CuiPreferences::getShowGroupWaypointsCallback() { return callback(CB_showGroupWaypoints); }
Callback &CuiPreferences::getKeybindingsChangedCallback() { return callback(CB_keybindingsChanged); }
Callback &CuiPreferences::getObjectIconCallback() { return callback(CB_objectIcon); }
Callback &CuiPreferences::getModifiersWindowCallback() { return callback(CB_modifiersWindow); }
Callback &CuiPreferences::getShowInterestingAppearanceCallback() { return callback(CB_showInterestingAppearance); }
Callback &CuiPreferences::getReticleSelectCallback() { return callback(CB_reticleSelect); }
Callback &CuiPreferences::getRadarSelectCallback() { return callback(CB_radarSelect); }
Callback &CuiPreferences::getSpaceCameraElasticityCallback() { return callback(CB_spaceCameraElasticity); }
Callback &CuiPreferences::getVariableTargetingReticlePercentageCallback() { return callback(CB_variableTargetingReticlePercentage); }
Callback &CuiPreferences::getPaletteChangedCallback() { return callback(CB_paletteChanged); }
void CuiPreferences::signalKeybindingsChanged() { fire(CB_useExpMonitor); }
