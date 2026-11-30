// SpaceControlExternals.h -- the seams between the ship controllers / cockpit cameras / hyperspace stages / space targeting / space death
// and the neighbouring packages that are NOT part of them (GroundScene, the user interface preferences and system messages, the nebula and projectile
// managers, the audio and particle facades).
//
// The CuiPreferences values that the controllers and cameras read are plain data (SpaceControlExternals::preferences()); their defaults are the initial values
// of the original globals (registered with ConfigFile/CurrentUserOptionManager under [ClientUserInterface]).
#ifndef SWG_CLIENT_GAME_SPACECONTROL_SPACECONTROLEXTERNALS_H
#define SWG_CLIENT_GAME_SPACECONTROL_SPACECONTROLEXTERNALS_H

#include "NetworkId.h"
#include "Transform.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <string>

class Callback;
class ClientObject;
class GameNetworkMessage;
class MessageQueue;
class CellProperty;
class Object;
class ShipObject;

namespace SpaceControlExternals
{
    // The CuiPreferences state read by the controllers (all [ClientUserInterface] options).
    struct Preferences
    {
        float joystickDeadZone;           // "joystickDeadZone", initial 0.1
        float joystickSensitivity;        // "joystickSensitivity", initial 1.0
        int pilotMouseMode;               // "pilotMouseMode", initial 1 = automatic (0 none, 1 automatic, 2 virtual joystick, 3 cockpit camera)
        bool shipAutolevel;               // "shipAutolevel", initial = [ClientGame] shipAutolevelDefault
        bool joystickInverted;            // "joystickInverted", initial false
        int joystickCount;                // the number of joysticks the DirectInput layer found
        float variableTargetingReticlePercentage;   // "variableTargetingReticlePercentage", initial 0.5
        int povHatMode;                   // "povHatMode", initial 2 (0 none, 1 pan, 2 snap)
        float povHatPanSpeed;             // "povHatPanSpeed", initial 1.0
        float cockpitCameraSnapSpeed;     // "cockpitCameraSnapSpeed", initial 1.0
        float cockpitCameraYOffset;       // "cockpitCameraYOffset", initial 0
        float cockpitCameraZoomMultiplier;   // "cockpitCameraZoomMultiplier", initial 1.5
        bool cockpitCameraRecenterOnShipMovement;   // "cockpitCameraRecenterOnShipMovement", initial false
        float povHatSnapAngle;            // "povHatSnapAngle", initial pi * 0.3333333
        float spaceCameraElasticity;      // "spaceCameraElasticity", initial 0.3 (0x3e99999a)
        Preferences() : joystickDeadZone(0.1f), joystickSensitivity(1.0f), pilotMouseMode(1), shipAutolevel(false), joystickInverted(false), joystickCount(0),
                        variableTargetingReticlePercentage(0.5f), povHatMode(2), povHatPanSpeed(1.0f), cockpitCameraSnapSpeed(1.0f), cockpitCameraYOffset(0.0f),
                        cockpitCameraZoomMultiplier(1.5f), cockpitCameraRecenterOnShipMovement(false), povHatSnapAngle(3.14159274101257f * 0.333333343267441f),
                        spaceCameraElasticity(0.3f) {}
    };
    Preferences &preferences();

    // the CuiPreferences callback that fires when the variable targeting reticle percentage changes: ClientShipTargeting attaches its receiver
    Callback &variableTargetingReticlePercentageCallback();
    void setVariableTargetingReticlePercentage(float percentage);   // sets the preference and fires the callback

    enum PilotMouseMode { PMM_none = 0, PMM_automatic = 1, PMM_virtualJoystick = 2, PMM_cockpitCamera = 3 };
    // CuiPreferences::getPilotMouseModeAutomatic: the automatic mode resolves to the cockpit camera when a joystick exists, else the virtual joystick
    int getPilotMouseModeAutomatic();
    // the dead zone clamped to [0, 0.5] and the sensitivity clamped to [0.1, 10] as the controller reads them
    float getJoystickDeadZone();
    float getJoystickSensitivity();

    // The user interface strings the controllers send as system messages.  The retail client sends them through
    // CuiSystemMessageManager::sendFakeSystemMessage with a text; the original's text builder yields an EMPTY string (it does no
    // table lookup).  The hook receives that string.
    enum SystemMessage
    {
        SM_autopilotEngaged,
        SM_autopilotDisengaged,    // an engaged autopilot is switched off with the message flag set
        SM_autopilotCollision,     // the look-ahead collision test aborts the autopilot
        SM_zoneEdgeWarning         // the ship leaves the zone volume
    };

    struct Hooks
    {
        // ConfigFile::getKeyFloat(section, key, default) of the process wide ConfigFile.  Default: the default value.
        float (*configGetFloat)(const char *section, const char *key, float defaultValue);

        // ---- Game / GroundScene ---------------------------------------------------------------------------------------------------------------------
        // The controller message queue of the GroundScene (dynamic_cast<GroundScene *>(Game::getScene)), which the input map fills each frame.  Default: NULL, logs UNIMPLEMENTED.
        MessageQueue *(*getGameMessageQueue)();
        // The current camera mode of the GroundScene (+0x9c); returns false when there is no GroundScene.  Default: false
        bool (*getGroundSceneCameraMode)(int &mode);
        // GroundScene::setCurrentCamera(cameraId) -- used by the hyperspace stages and the player ship mount
        void (*setCurrentCamera)(int cameraId);
        // CuiSystemMessageManager::sendFakeSystemMessage(text, false).  Default: logs UNIMPLEMENTED.
        void (*sendSystemMessage)(SystemMessage which, const Unicode::String &text);

        // GameNetwork::send(message, reliable).  Default: GameNetwork::send.
        void (*sendNetworkMessage)(const GameNetworkMessage &message, bool reliable);

        // ---- cameras ------------------------------------------------------------------------------------------------------------------------------
        // ClientHeadTracking::getEnabled / getYawAndPitch (the head tracker device).  Defaults: disabled / (0, 0).
        bool (*headTrackingEnabled)();
        void (*headTrackingGetYawAndPitch)(float &yaw, float &pitch);
        // The space dust of a camera (DustAppearance on a new Object, RenderWorld::addObjectNotifications, addChildObject_o): only built when
        // the terrain appearance is a SpaceTerrainAppearanceTemplate.  Returns the dust object attached to `parent` or NULL.  Default: NULL (UNIMPLEMENTED once).
        Object *(*createDust)(Object &parent, Object &target);
        // removeFromWorld (vtable +0xc) and delete (vtable +0) of a dust object
        void (*destroyDust)(Object *dust);

        // ---- 0x3f5 ShipDamageMessage (PlayerShipController::handleMessage) -------------------------------------------------------------------------
        // The message is relayed to the process wide transceivers and the damage log; both belong to the user interface.
        void (*shipDamageMessage)(const NetworkId &attacker, const void *messageData);

        // ---- nebula manager (NebulaManagerClient) --------------------------------------------------------------------------------------------------
        void (*nebulaHandleServerHit)(ClientObject &ship, uint16_t lightningId, int8_t side, float damage);
        void (*nebulaHandleServerEnvironmentalDamage)(ClientObject &ship, int nebulaId, int8_t side, float damage);

        // ---- collision --------------------------------------------------------------------------------------------------------------------------------
        // ClientWorld::collide of the turret camera boom (flags 0xcd): true and the hit point when the segment start..end is blocked
        bool (*collideCamera)(CellProperty *cell, const Vector &start_w, const Vector &end_w, Vector &hitPoint_w);
        // A sphere sweep of the collision world (not a function of this package): the autopilot look-ahead test sweeps the ship's collision sphere from
        // its position along (velocity * 10) and reports the first blocking object.  Arguments as the original: the ship, the sweep start (the ship's
        // world position), the sweep end and the hit point out.  Returns true when the sweep is blocked.  Default: false (nothing blocks), logs UNIMPLEMENTED.
        bool (*collisionSweepBlocked)(Object &ship, const Vector &velocity_p, const Vector &end_w, Vector &blockedAt_w);
    };

    Hooks &hooks();
    void resetHooks();

    // logs "UNIMPLEMENTED: <what>" once per distinct text
    void unimplemented(const char *what);
}

#endif
