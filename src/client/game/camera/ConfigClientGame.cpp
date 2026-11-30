// ConfigClientGame.cpp -- see ConfigClientGame.h (camera / scene subset).
#include "ConfigClientGame.h"
#include "CameraExternals.h"

#include "ConfigFile.h"
#include "LocalMachineOptionManager.h"

namespace
{
    struct Values
    {
        std::string objectViewer;
        int         viewerFlags = 0;
        bool        disableLensFlares = false;
        std::string groundScene;
        float       musicVolume = 1.0f;
        bool        fogDisable = false;
        bool        debugPrint = false;
        float       movementSpeed = 2.0f;
        float       cameraNearPlane = 0.25f;
        float       cameraFarPlane = 512.0f;
        float       cameraFarPlaneSpace = 8192.0f;
        float       cameraFieldOfView = 60.0f;
        std::string playerName = "player";
        std::string avatarSelection;
        float       startX = 0.0f, startY = 0.0f, startZ = 0.0f;   // 10 / 0c
        bool        allowDefaultTemplateParams = false;
        float       freeCameraSpeedFast = 30.0f;
        float       freeCameraSpeedSlow = 7.0f;
        bool        useCustomInputMaps = false;
        float       freeChaseCameraMaximumZoom = 1.0f;
        bool        invertMouse = false;
        bool        showAttachmentsInFirstPerson = false;
        float       hackMovementSpeed = 1.0f;
        float       freeChaseCameraZoomSpeed = 0.1f;
        float       mouseSensitivity = 1.0f;
        bool        runWhenMoving = true;
        // the three keys more than one package read (the HUD's targeting range, the profanity flag Game::install copies)
        bool        profanityFiltered = true;
        float       targetingRangeGround = 160.0f;
        float       targetingRangeSpace = 2048.0f;
        // the keys of the intro camera spin and of the debug portal camera
        bool        autoQuitAfterLoadScreen = false;
        float       debugPortalCameraPathConstantStepRate = 0.0f;
        bool        adminEnabled = false;                         // [ClientGame] 0fd345d9
        bool        debugPortalCameraPathDragPlayer = false;
        bool        forceTrailsOnAllActions = false;
        bool        showClientRegionChanges = true;                // the install's default is TRUE
        // read by FreeChaseCamera::FreeChaseCamera, not by (see the header)
        bool        hasSpinYawDegreesPerSecond = false;
        float       spinYawDegreesPerSecond = 0.0f;
    };

    Values s_values;
    bool s_installed = false;
}

void ConfigClientGame::installDefaults() { s_values = Values(); }

void ConfigClientGame::install(const ConfigFile &config)
{
    static const char *const section = "ClientGame";
    Values v;
    v.objectViewer = config.getKeyString(section, "objectViewer", 0, "");
    v.viewerFlags = config.getKeyInt(section, "viewerFlags", 0, 0);
    v.disableLensFlares = config.getKeyBool(section, "disableLensFlares", 0, false);
    v.groundScene = config.getKeyString(section, "groundScene", 0, "");
    v.musicVolume = config.getKeyFloat(section, "musicVolume", 0, 1.0f);
    v.fogDisable = config.getKeyBool(section, "fogDisable", 0, false);
    v.debugPrint = config.getKeyBool(section, "debugPrint", 0, false);
    v.movementSpeed = config.getKeyFloat(section, "movementSpeed", 0, 2.0f);
    v.cameraNearPlane = config.getKeyFloat(section, "cameraNearPlane", 0, 0.25f);
    v.cameraFarPlane = config.getKeyFloat(section, "cameraFarPlane", 0, 512.0f);
    v.cameraFarPlaneSpace = config.getKeyFloat(section, "cameraFarPlaneSpace", 0, 8192.0f);
    v.cameraFieldOfView = config.getKeyFloat(section, "cameraFieldOfView", 0, 60.0f);
    v.playerName = config.getKeyString(section, "playerName", 0, "player");
    v.avatarSelection = config.getKeyString(section, "avatarSelection", 0, "");
    v.startX = config.getKeyFloat(section, "singlePlayerStartLocationX", 0, 0.0f);
    v.startY = config.getKeyFloat(section, "singlePlayerStartLocationY", 0, 0.0f);
    v.startZ = config.getKeyFloat(section, "singlePlayerStartLocationZ", 0, 0.0f);
    v.allowDefaultTemplateParams = config.getKeyBool(section, "allowDefaultTemplateParams", 0, false);
    v.freeCameraSpeedFast = config.getKeyFloat(section, "freeCameraSpeedFast", 0, 30.0f);
    v.freeCameraSpeedSlow = config.getKeyFloat(section, "freeCameraSpeedSlow", 0, 7.0f);
    v.useCustomInputMaps = config.getKeyBool(section, "useCustomInputMaps", 0, false);
    v.freeChaseCameraMaximumZoom = config.getKeyFloat(section, "freeChaseCameraMaximumZoom", 0, 1.0f);
    v.invertMouse = config.getKeyBool(section, "invertMouse", 0, false);
    v.showAttachmentsInFirstPerson = config.getKeyBool(section, "showAttachmentsInFirstPerson", 0, false);
    v.hackMovementSpeed = config.getKeyFloat(section, "hackMovementSpeed", 0, 1.0f);
    v.freeChaseCameraZoomSpeed = config.getKeyFloat(section, "freeChaseCameraZoomSpeed", 0, 0.1f);
    v.mouseSensitivity = config.getKeyFloat(section, "mouseSensitivity", 0, 1.0f);
    v.runWhenMoving = config.getKeyBool(section, "runWhenMoving", 0, true);
    v.profanityFiltered = config.getKeyBool(section, "profanityFiltered", 0, true);
    v.targetingRangeGround = config.getKeyFloat(section, "targetingRangeGround", 0, 160.0f);
    v.targetingRangeSpace = config.getKeyFloat(section, "targetingRangeSpace", 0, 2048.0f);
    v.autoQuitAfterLoadScreen = config.getKeyBool(section, "autoQuitAfterLoadScreen", 0, false);
    v.debugPortalCameraPathConstantStepRate = config.getKeyFloat(section, "debugPortalCameraPathConstantStepRate", 0, 0.0f);
    v.debugPortalCameraPathDragPlayer = config.getKeyBool(section, "debugPortalCameraPathDragPlayer", 0, false);
    v.adminEnabled = config.getKeyBool(section, "0fd345d9", 0, false);
    v.showClientRegionChanges = config.getKeyBool(section, "showClientRegionChanges", 0, true);   // ConfigFile::getKeyBool(.., true)
    v.forceTrailsOnAllActions = config.getKeyBool(section, "forceTrailsOnAllActions", 0, false);
    v.hasSpinYawDegreesPerSecond = config.getKeyCount(section, "spinYawDegreesPerSecond") > 0;
    v.spinYawDegreesPerSecond = config.getKeyFloat(section, "spinYawDegreesPerSecond", 0, 0.0f);
    s_values = v;
    s_installed = true;

    // the tail of registers (LocalMachineOptionManager bool / float) the values a saved option file overrides
    if (LocalMachineOptionManager::isInstalled())
    {
        LocalMachineOptionManager::registerOption(s_values.showAttachmentsInFirstPerson, section, "showAttachmentsInFirstPerson");
        LocalMachineOptionManager::registerOption(s_values.freeCameraSpeedSlow, section, "freeCameraSpeedSlow");
        LocalMachineOptionManager::registerOption(s_values.freeCameraSpeedFast, section, "freeCameraSpeedFast");
    }
    else
        CameraExternals::unimplemented("ConfigClientGame::install: LocalMachineOptionManager is not installed, saved camera options are not applied");
}

void ConfigClientGame::remove() { s_installed = false; }
bool ConfigClientGame::isInstalled() { return s_installed; }

float ConfigClientGame::getMovementSpeed() { return s_values.movementSpeed; }
float ConfigClientGame::getCameraNearPlane() { return s_values.cameraNearPlane; }
float ConfigClientGame::getCameraFarPlane() { return s_values.cameraFarPlane; }
float ConfigClientGame::getCameraFarPlaneSpace() { return s_values.cameraFarPlaneSpace; }
float ConfigClientGame::getCameraFieldOfView() { return s_values.cameraFieldOfView; }
float ConfigClientGame::getFreeCameraSpeedFast() { return s_values.freeCameraSpeedFast; }
float ConfigClientGame::getFreeCameraSpeedSlow() { return s_values.freeCameraSpeedSlow; }
float ConfigClientGame::getFreeChaseCameraMaximumZoom() { return s_values.freeChaseCameraMaximumZoom; }
float ConfigClientGame::getFreeChaseCameraZoomSpeed() { return s_values.freeChaseCameraZoomSpeed; }
float ConfigClientGame::getMouseSensitivity() { return s_values.mouseSensitivity; }
bool ConfigClientGame::getInvertMouse() { return s_values.invertMouse; }
bool ConfigClientGame::getShowAttachmentsInFirstPerson() { return s_values.showAttachmentsInFirstPerson; }
float ConfigClientGame::getHackMovementSpeed() { return s_values.hackMovementSpeed; }
bool ConfigClientGame::getRunWhenMoving() { return s_values.runWhenMoving; }
bool ConfigClientGame::getProfanityFiltered() { return s_values.profanityFiltered; }
float ConfigClientGame::getTargetingRangeGround() { return s_values.targetingRangeGround; }
float ConfigClientGame::getTargetingRangeSpace() { return s_values.targetingRangeSpace; }
bool ConfigClientGame::getAutoQuitAfterLoadScreen() { return s_values.autoQuitAfterLoadScreen; }
float ConfigClientGame::getDebugPortalCameraPathConstantStepRate() { return s_values.debugPortalCameraPathConstantStepRate; }
bool ConfigClientGame::getDebugPortalCameraPathDragPlayer() { return s_values.debugPortalCameraPathDragPlayer; }
float ConfigClientGame::getSpinYawDegreesPerSecond(float defaultValue)
{
    return s_values.hasSpinYawDegreesPerSecond ? s_values.spinYawDegreesPerSecond : defaultValue;
}
const std::string &ConfigClientGame::getGroundScene() { return s_values.groundScene; }
const std::string &ConfigClientGame::getObjectViewer() { return s_values.objectViewer; }
int ConfigClientGame::getViewerFlags() { return s_values.viewerFlags; }
bool ConfigClientGame::getDisableLensFlares() { return s_values.disableLensFlares; }
bool ConfigClientGame::getFogDisable() { return s_values.fogDisable; }
bool ConfigClientGame::getDebugPrint() { return s_values.debugPrint; }
float ConfigClientGame::getMusicVolume() { return s_values.musicVolume; }
const std::string &ConfigClientGame::getPlayerName() { return s_values.playerName; }
const std::string &ConfigClientGame::getAvatarSelection() { return s_values.avatarSelection; }
float ConfigClientGame::getSinglePlayerStartLocationX() { return s_values.startX; }
float ConfigClientGame::getSinglePlayerStartLocationY() { return s_values.startY; }
float ConfigClientGame::getSinglePlayerStartLocationZ() { return s_values.startZ; }
bool ConfigClientGame::getUseCustomInputMaps() { return s_values.useCustomInputMaps; }
bool ConfigClientGame::getAllowDefaultTemplateParams() { return s_values.allowDefaultTemplateParams; }
bool ConfigClientGame::getAdminEnabled() { return s_values.adminEnabled; }
bool ConfigClientGame::getShowClientRegionChanges() { return s_values.showClientRegionChanges; }
bool ConfigClientGame::getForceTrailsOnAllActions() { return s_values.forceTrailsOnAllActions; }
// The install stores 0 unconditionally (between useCustomInputMaps and worldSnapshotIgnorePobChanges), so this is always false.
bool ConfigClientGame::getSinglePlayerDisableWorldSnapshot() { return false; }

void ConfigClientGame::setFreeCameraSpeeds(float fast, float slow)
{
    s_values.freeCameraSpeedFast = fast;
    s_values.freeCameraSpeedSlow = slow;
}
void ConfigClientGame::setFreeChaseCameraMaximumZoom(float zoom) { s_values.freeChaseCameraMaximumZoom = zoom; }
void ConfigClientGame::setInvertMouse(bool invert) { s_values.invertMouse = invert; }
void ConfigClientGame::setForceTrailsOnAllActions(bool force) { s_values.forceTrailsOnAllActions = force; }
