// ConfigClientGame.h -- the camera / scene subset of ConfigClientGame (the [ClientGame] section of swgemu.cfg).
//
#ifndef SWG_CLIENT_GAME_CAMERA_CONFIGCLIENTGAME_H
#define SWG_CLIENT_GAME_CAMERA_CONFIGCLIENTGAME_H

#include <string>

class ConfigFile;

class ConfigClientGame
{
public:
    // camera / scene subset. The tail of the original registers the saved values with the LocalMachineOptionManager; when that
    // manager is not installed the registration is skipped and logged as UNIMPLEMENTED.
    static void install(const ConfigFile &config);
    static void remove();
    static bool isInstalled();
    // restore every value to its default without a ConfigFile (tests)
    static void installDefaults();

    // ---- camera -------------------------------------------------------------------------------------------------------------------
    static float getMovementSpeed();                 // movementSpeed (2.0)
    static float getCameraNearPlane();               // cameraNearPlane (0.25)
    static float getCameraFarPlane();                // cameraFarPlane (512.0)
    static float getCameraFarPlaneSpace();           // cameraFarPlaneSpace (8192.0)
    static float getCameraFieldOfView();             // cameraFieldOfView (60.0, degrees)
    static float getFreeCameraSpeedFast();           // freeCameraSpeedFast (30.0)
    static float getFreeCameraSpeedSlow();           // freeCameraSpeedSlow (7.0)
    static float getFreeChaseCameraMaximumZoom();    // freeChaseCameraMaximumZoom (1.0)
    static float getFreeChaseCameraZoomSpeed();      // freeChaseCameraZoomSpeed (0.1)
    static float getMouseSensitivity();              // mouseSensitivity (1.0)
    static bool  getInvertMouse();                   // invertMouse (false)
    static bool  getShowAttachmentsInFirstPerson();  // showAttachmentsInFirstPerson (false)
    static float getHackMovementSpeed();             // hackMovementSpeed (1.0)
    static bool  getRunWhenMoving();                 // runWhenMoving (true)
    // keys several packages read (each used to parse its own copy of the [ClientGame] section)
    static bool  getProfanityFiltered();             // profanityFiltered (true); Game::install copies it
    static float getTargetingRangeGround();          // targetingRangeGround (160.0)  }  Game::getTargetingRange answers one of the two
    static float getTargetingRangeSpace();           // targetingRangeSpace (2048.0)  }
    // GroundScene::draw ends the game after the intro camera spin when this is set (autoQuitAfterLoadScreen, false); DebugPortalCamera reads the other two
    static bool  getAutoQuitAfterLoadScreen();
    static float getDebugPortalCameraPathConstantStepRate();   // debugPortalCameraPathConstantStepRate (0.0: the frame time is used)
    static bool  getDebugPortalCameraPathDragPlayer();         // debugPortalCameraPathDragPlayer (false)
    // Not part: the FreeChaseCamera constructor reads [ClientGame] spinYawDegreesPerSecond itself with
    // ConfigFile::getKeyFloat and a default computed from the current spin speed.  The reconstruction's ConfigFile is an instance, not
    // a global, so install() records whether the key is present and its value; this returns the value, or `defaultValue` when the key is absent
    // exactly what returns for a missing section / key.
    static float getSpinYawDegreesPerSecond(float defaultValue);
    // ---- scene --------------------------------------------------------------------------------------------------------------------
    static const std::string &getGroundScene();      // groundScene (empty)
    static const std::string &getObjectViewer();     // objectViewer (empty)
    static int   getViewerFlags();                   // viewerFlags (0)
    static bool  getDisableLensFlares();             // disableLensFlares (false)
    static bool  getFogDisable();                    // fogDisable (false)
    static bool  getDebugPrint();                    // debugPrint (false)
    static float getMusicVolume();                   // musicVolume (1.0)
    static const std::string &getPlayerName();       // playerName ("player")
    static const std::string &getAvatarSelection();  // avatarSelection (empty)
    static float getSinglePlayerStartLocationX();
    static float getSinglePlayerStartLocationY();
    static float getSinglePlayerStartLocationZ();
    // the single player GroundScene reads its start position through (X, Y, Z) and its +0xa0 byte (no world
    // snapshot), which ConfigClientGame::install sets to 0 with no key (so the single player scene always loads the snapshot)
    static bool  getSinglePlayerDisableWorldSnapshot();
    static bool  getUseCustomInputMaps();            // useCustomInputMaps (false)
    static bool  getAllowDefaultTemplateParams();    // allowDefaultTemplateParams (false)
    // the administrator / CSR switch [ClientGame] 0fd345d9 (opaque hash name; of the install, default false).
    // returns it; its callers are the CSR command functions, CuiCommandTableParser::rebuild, the inventory's
    // container range check and the biography / creation screens.  Before this pass three packages read the key from the ConfigFile
    // themselves (InventoryScreenHost, CommandHandlerBindings) or left it unbound (the "commands" parser).
    static bool  getAdminEnabled();                  // [ClientGame] 0fd345d9 (false)
    // StartTrailsAction::update starts every trail of a combat action when this is set (forceTrailsOnAllActions, read
    // by the install, default false)
    // ClientRegionManager::update shows "region_entered" when this is set (showClientRegionChanges, default TRUE in the install)
    static bool  getShowClientRegionChanges();       // showClientRegionChanges (true)
    static bool  getForceTrailsOnAllActions();       // forceTrailsOnAllActions (false)

    // test seams (no counterpart in the original): direct writes of the data-section variables
    static void setFreeCameraSpeeds(float fast, float slow);
    static void setFreeChaseCameraMaximumZoom(float zoom);
    static void setInvertMouse(bool invert);
    static void setForceTrailsOnAllActions(bool force);
};

#endif
