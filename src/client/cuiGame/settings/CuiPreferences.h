// CuiPreferences.h -- the user interface preferences every screen reads (chat bubbles, object names, mouse mode, radar, the space HUD tuning ...), with the
// callbacks that tell the screens a value changed, and the persistence through the two option managers.
//
//
// Persistence: install registers the machine wide values with LocalMachineOptionManager (swgemu_machineoptions.iff) and the per-user ones with
// CurrentUserOptionManager (profile options file), under the section "ClientUserInterface"; a setter that the options screens drive saves through
// CurrentUserOptionManager::save / LocalMachineOptionManager::save (the "use exp monitor" and "use waypoint monitor" setters do, the other setters leave the
// saving to the options screen that called them -- SwgCuiOpt saves on close).
//
// The neighbours the original calls directly (CuiActionManager, the UIManager tooltip delay, Game, DirectInput, CuiIoWin) are reached through
// CuiSettingsExternals.
#ifndef SWG_CLIENT_CUIGAME_SETTINGS_CUIPREFERENCES_H
#define SWG_CLIENT_CUIGAME_SETTINGS_CUIPREFERENCES_H

#include <string>
#include <vector>

class Callback;
class ConfigFile;

class CuiPreferences
{
public:
    typedef std::vector<std::string> StringVector;

    enum PilotMouseMode { PMM_none, PMM_automatic, PMM_virtualJoystick, PMM_cockpitCamera };
    enum PovHatMode { PHM_none, PHM_pan, PHM_snap };

    // ---- life cycle ---------------------------------------------------------------------------------------------------------------------------------------
    // creates the twelve callbacks, takes the defaults from ConfigClientUserInterface and the two [ClientGame] keys, registers the options with the
    // option managers (installed by the caller before, exactly like the original).  `clientGameConfig` supplies [ClientGame] autoInviteReject and
    // shipAutolevelDefault, which the original reads through ConfigClientGame; null = their defaults (false).
    static void install(const ConfigFile *clientGameConfig = nullptr);
    static void remove();                    // installed = false, the twelve callbacks released
    static bool isInstalled();
    static void refreshValues();             // re-applies tooltip delay, mouse mode, camera inertia, targeting reticle, palette; pilot mouse mode 3 without a joystick -> 2

    // ---- camera -------------------------------------------------------------------------------------------------------------------------------------------
    static float getCameraInertia();
    static void setCameraInertia(float f);                   // also CuiManager::setCameraInertia
    static float getFirstPersonCameraInertia();
    static void setFirstPersonCameraInertia(float f);

    // ---- object names / ids -------------------------------------------------------------------------------------------------------------------------------
    static int getDrawNetworkIds();
    static void setDrawNetworkIds(int i);
    static bool getDrawObjectNames();
    static void setDrawObjectNames(bool b);
    static bool getDrawSelfName();
    static void setDrawSelfName(bool b);
    static bool getDrawObjectNamesPlayers();
    static void setDrawObjectNamesPlayers(bool b);
    static bool getDrawObjectNamesGroup();
    static void setDrawObjectNamesGroup(bool b);
    static bool getDrawObjectNamesNpcs();
    static void setDrawObjectNamesNpcs(bool b);
    static bool getDrawObjectNamesGuild();
    static void setDrawObjectNamesGuild(bool b);
    static bool getDrawObjectNamesSigns();
    static void setDrawObjectNamesSigns(bool b);
    static float getObjectNameRange();
    static void setObjectNameRange(float f);
    static float getObjectNameFontSizeFactor();
    static void setObjectNameFontSizeFactor(float f);

    // ---- targeting / examine / chat / crafting --------------------------------------------------------------------------------------------------------------
    static bool getAllowTargetAnything();
    static void setAllowTargetAnything(bool b);
    static bool getDebugExamine();
    static void setDebugExamine(bool b);
    static bool getAutoJoinChatRoomOnCreate();
    static void setAutoJoinChatRoomOnCreate(bool b);
    static bool getConfirmObjDelete();
    static void setConfirmObjDelete(bool b);
    static bool getTargetNothingUntargets();
    static void setTargetNothingUntargets(bool b);
    static bool getAutoInviteReject();
    static void setAutoInviteReject(bool b);
    // not CuiPreferences functions: the [ClientGame] values install read, i.e. what the ConfigClientGame accessors of autoInviteReject / shipAutolevelDefault
    // return in the original; the options panes use them as the default getters of their check boxes (the reconstructed ConfigClientGame has no such keys)
    static bool getAutoInviteRejectDefault();
    static bool getShipAutolevelDefault();
    static bool getShowSystemMessages();
    static void setShowSystemMessages(bool b);
    static bool getChatAutoEmote();
    static void setChatAutoEmote(bool b);
    static bool getConfirmCrafting();
    static void setConfirmCrafting(bool b);
    static bool getShowPopupHelp();
    static void setShowPopupHelp(bool b);
    static bool getShowAFKSpeech();
    static void setShowAFKSpeech(bool b);
    static bool getShowNPCSpeech();
    static void setShowNPCSpeech(bool b);
    static bool getUseNewbieTutorial();
    static void setUseNewbieTutorial(bool b);

    // ---- HUD ------------------------------------------------------------------------------------------------------------------------------------------------
    static float getHudOpacity();
    static void setHudOpacity(float f);
    static float getTooltipDelaySecs();
    static void setTooltipDelaySecs(float f);                // also UIManager tooltip delay
    static bool getGroundRadarTerrainEnabled();
    static void setGroundRadarTerrainEnabled(bool b);
    static bool getNetStatusEnabled();
    static void setNetStatusEnabled(bool b);                 // also the CuiAction "netStatus" with "1" / "0"
    static bool getShowIconNames();
    static void setShowIconNames(bool b);                    // fires the object icon callback
    static float getObjectIconSize();
    static void setObjectIconSize(float f);                  // clamped to [0.5, 2.0], fires the object icon callback
    static float getObjectIconMinSize();
    static float getObjectIconMaxSize();
    static float getSystemMessageDuration();
    static void setSystemMessageDuration(float f);
    static bool getShowWaypointArrowsOnscreen();
    static void setShowWaypointArrowsOnscreen(bool b);
    static bool getDropShadowUiEnabled();                    // (inlined by the original callers)
    static void setDropShadowUiEnabled(bool b);
    static bool getDropShadowObjectNamesEnabled();           // (inlined by the original callers)
    static void setDropShadowObjectNamesEnabled(bool b);
    static bool getRotateInventoryObjects();
    static void setRotateInventoryObjects(bool b);           // fires the object icon callback
    static bool getShowInterestingAppearance();
    static void setShowInterestingAppearance(bool b);        // fires the interesting appearance callback when the value changes
    static bool getShowModifiersWindow();
    static void setShowModifiersWindow(bool b);              // fires the modifiers window callback
    static bool getScreenShake();
    static void setScreenShake(bool b);
    static bool getShowGameObjectArrowsOnRadar();
    static void setShowGameObjectArrowsOnRadar(bool b);
    static bool getShowRadarNPCs();
    static void setShowRadarNPCs(bool b);
    static bool getUseExpMonitor();
    static void setUseExpMonitor(bool b);                    // callback, CuiAction "expMonitor", saves both option managers
    static bool getUseWaypointMonitor();
    static void setUseWaypointMonitor(bool b);               // callback, CuiAction "waypointMonitor", saves both option managers
    static bool getShowGroupWaypoints();
    static void setShowGroupWaypoints(bool b);               // callback, saves both option managers

    // ---- mouse / input ----------------------------------------------------------------------------------------------------------------------------------------
    static bool getPointerModeMouseCameraEnabled();
    static void setPointerModeMouseCameraEnabled(bool b);
    static bool getMouseModeDefault();                       // indexed by the scene type; "invalid scene type" warning above 2
    static void setMouseModeDefault(bool b);                 // also CuiIoWin::setPointerToggledOn while CuiManager is installed
    static bool getTurnStrafesDuringMouseModeToggle();
    static void setTurnStrafesDuringMouseModeToggle(bool b);
    static bool isTurnStrafe();
    static bool getModalChat();                              // indexed by the scene type
    static void setModalChat(bool b);                        // forced to true while the modeless interface is in use
    static bool getUseModelessInterface();                   // "lies": false in the space scene
    static void setUseModelessInterface(bool b);             // also setModalChat(true)
    static bool getUseSwgMouseMap();
    static void setUseSwgMouseMap(bool b);

    // ---- palette --------------------------------------------------------------------------------------------------------------------------------------------
    static const std::string &getPaletteName();
    static bool setPaletteName(const std::string &name, bool testForce, bool setName = true);
    static const StringVector &getPaletteNames(bool testForce);

    // ---- space ----------------------------------------------------------------------------------------------------------------------------------------------
    static int getReticleSelect();
    static void setReticleSelect(int i);                     // fires the reticle select callback
    static int getRadarSelect();
    static void setRadarSelect(int i);                       // fires the radar select callback
    static float getSpaceCameraElasticity();
    static void setSpaceCameraElasticity(float f);           // clamped to [0, 0.5], fires the callback on a change
    static float getSpaceCameraElasticityMinSize();
    static float getSpaceCameraElasticityMaxSize();
    static float getSpaceCameraElasticityDefault();
    static float getVariableTargetingReticlePercentage();
    static void setVariableTargetingReticlePercentage(float f);   // clamped to [0.25, 1], fires the callback
    static float getVariableTargetingReticlePercentageMinimumSize();
    static float getVariableTargetingReticlePercentageMaximumSize();
    static bool getRenderVariableTargetingReticle();
    static void setRenderVariableTargetingReticle(bool b);
    static int getShipDestroyDetailBias();
    static void setShipDestroyDetailBias(int i);
    static int getCapshipDestroyDetailBias();
    static void setCapshipDestroyDetailBias(int i);
    static float getShipDebrisLifespan();
    static void setShipDebrisLifespan(float f);
    static bool getUseSpaceDebugWindows();
    static void setUseSpaceDebugWindows(bool b);
    static float getGlobalNebulaDensity();
    static void setGlobalNebulaDensity(float f);
    static float getGlobalNebulaDensityDefault();
    static float getGlobalNebulaRange();
    static void setGlobalNebulaRange(float f);
    static bool getShipAutolevel();
    static void setShipAutolevel(bool b);
    static bool getAutoSortInventoryContents();
    static void setAutoSortInventoryContents(bool b);
    static bool getAutoSortDataPadContents();
    static void setAutoSortDataPadContents(bool b);
    static int getPilotMouseMode();
    static int getPilotMouseModeResolved();                  // automatic -> virtual joystick, or cockpit camera when a joystick is present... (see .cpp)
    static void setPilotMouseMode(int mode);
    static bool isJoystickInverted();
    static void setJoystickInverted(bool b);
    static float getJoystickSensitivity();
    static void setJoystickSensitivity(float f);
    static float getJoystickDeadZone();
    static void setJoystickDeadZone(float f);
    static int getPovHatMode();
    static void setPovHatMode(int mode);
    static float getPovHatPanSpeed();
    static void setPovHatPanSpeed(float f);
    static float getCockpitCameraSnapSpeed();
    static void setCockpitCameraSnapSpeed(float f);
    static float getCockpitCameraYOffset();
    static void setCockpitCameraYOffset(float f);
    static float getCockpitCameraZoomMultiplier();
    static void setCockpitCameraZoomMultiplier(float f);
    static bool getCockpitCameraRecenterOnShipMovement();
    static void setCockpitCameraRecenterOnShipMovement(bool b);
    static float getPovHatSnapAngle();
    static void setPovHatSnapAngle(float radians);
    static void setPovHatSnapAngleDegrees(float degrees);

    // ---- callbacks (the screens attach receivers; install creates them) ---------------------------------------------------------------------------------------
    static Callback &getUseExpMonitorCallback();
    static Callback &getUseWaypointMonitorCallback();
    static Callback &getShowGroupWaypointsCallback();
    static Callback &getKeybindingsChangedCallback();
    static Callback &getObjectIconCallback();
    static Callback &getModifiersWindowCallback();
    static Callback &getShowInterestingAppearanceCallback();
    static Callback &getReticleSelectCallback();
    static Callback &getRadarSelectCallback();
    static Callback &getSpaceCameraElasticityCallback();
    static Callback &getVariableTargetingReticlePercentageCallback();
    static Callback &getPaletteChangedCallback();
    // fires (the callback of getUseExpMonitorCallback) -- the original's "signalKeybindingsChanged" signals the wrong callback
    static void signalKeybindingsChanged();
};

#endif
