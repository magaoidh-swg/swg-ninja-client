// SpaceControlExternals.cpp -- default (conservative, logging) implementations of the seams declared in SpaceControlExternals.h.
#include "SpaceControlExternals.h"

#include "Callback.h"
#include "ClientObjectExternals.h"
#include "Game.h"
#include "GameNetwork.h"
#include "GroundScene.h"

namespace
{
    using SpaceControlExternals::unimplemented;

    // unbound: the controllers and cameras see no input (logged once).  SetupClientGame binds Game::getGameMessageQueue (the GroundScene message queue)
    MessageQueue *d_getGameMessageQueue() { unimplemented("Game message queue (GroundScene): no ship / camera input is read"); return 0; }
    // style lookup: dynamic_cast<GroundScene *>(Game::getScene) (with the descriptors)
    GroundScene *groundScene() { return dynamic_cast<GroundScene *>(Game::getScene()); }
    bool d_getGroundSceneCameraMode(int &mode)
    {
        GroundScene *const scene = groundScene();
        if (!scene)
            return false;
        mode = scene->getCurrentCameraIndex();
        return true;
    }
    void d_setCurrentCamera(int cameraId)
    {
        if (GroundScene *const scene = groundScene())
            scene->setCurrentCamera(cameraId);
    }
    float d_configGetFloat(const char *, const char *, float defaultValue) { return defaultValue; }
    void d_sendSystemMessage(SpaceControlExternals::SystemMessage, const Unicode::String &) { unimplemented("CuiSystemMessageManager::sendFakeSystemMessage"); }
    void d_sendNetworkMessage(const GameNetworkMessage &message, bool reliable) { GameNetwork::send(message, reliable); }
    void d_shipDamageMessage(const NetworkId &, const void *) { unimplemented("ShipDamageMessage relay to the transceivers and the damage log"); }
    void d_nebulaHandleServerHit(ClientObject &, uint16_t, int8_t, float) { unimplemented("NebulaManagerClient::handleServerHit"); }
    void d_nebulaHandleServerEnvironmentalDamage(ClientObject &, int, int8_t, float) { unimplemented("NebulaManagerClient::handleServerEnvironmentalDamage"); }
    bool d_headTrackingEnabled() { return false; }
    void d_headTrackingGetYawAndPitch(float &yaw, float &pitch) { yaw = 0.0f; pitch = 0.0f; }
    Object *d_createDust(Object &, Object &) { unimplemented("DustAppearance space dust"); return 0; }
    void d_destroyDust(Object *) {}
    bool d_collideCamera(CellProperty *, const Vector &, const Vector &, Vector &) { unimplemented("ClientWorld::collide for the turret camera boom: the camera never collides"); return false; }
    bool d_collisionSweepBlocked(Object &, const Vector &, const Vector &, Vector &) { unimplemented("collision sphere sweep: the autopilot look-ahead never sees an obstacle"); return false; }

    void setDefaults(SpaceControlExternals::Hooks &h)
    {
        h.configGetFloat = &d_configGetFloat;
        h.getGameMessageQueue = &d_getGameMessageQueue;
        h.getGroundSceneCameraMode = &d_getGroundSceneCameraMode;
        h.setCurrentCamera = &d_setCurrentCamera;
        h.sendSystemMessage = &d_sendSystemMessage;
        h.headTrackingEnabled = &d_headTrackingEnabled;
        h.headTrackingGetYawAndPitch = &d_headTrackingGetYawAndPitch;
        h.createDust = &d_createDust;
        h.destroyDust = &d_destroyDust;
        h.sendNetworkMessage = &d_sendNetworkMessage;
        h.shipDamageMessage = &d_shipDamageMessage;
        h.nebulaHandleServerHit = &d_nebulaHandleServerHit;
        h.nebulaHandleServerEnvironmentalDamage = &d_nebulaHandleServerEnvironmentalDamage;
        h.collideCamera = &d_collideCamera;
        h.collisionSweepBlocked = &d_collisionSweepBlocked;
    }

    SpaceControlExternals::Hooks &storage()
    {
        static SpaceControlExternals::Hooks s_hooks;
        static bool s_initialized = false;
        if (!s_initialized)
        {
            s_initialized = true;
            setDefaults(s_hooks);
        }
        return s_hooks;
    }

    SpaceControlExternals::Preferences s_preferences;
}

namespace SpaceControlExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { setDefaults(storage()); }
    void unimplemented(const char *what) { ClientObjectExternals::unimplemented(what); }
    Preferences &preferences() { return s_preferences; }

    Callback &variableTargetingReticlePercentageCallback()
    {
        static Callback *const callback = new Callback;   // never released: a process wide preference object
        return *callback;
    }

    void setVariableTargetingReticlePercentage(float percentage)
    {
        s_preferences.variableTargetingReticlePercentage = percentage;
        variableTargetingReticlePercentageCallback().performCallback();
    }

    int getPilotMouseModeAutomatic()
    {
        const int mode = s_preferences.pilotMouseMode;
        if (mode == PMM_automatic)
            return (s_preferences.joystickCount > 0 ? 1 : 0) + PMM_virtualJoystick;   // the joystick count: returns
        return mode;
    }

    // the controller clamps the value to [0, 0.5] at the call site
    float getJoystickDeadZone()
    {
        const float v = s_preferences.joystickDeadZone;
        return v >= 0.0f ? (v <= 0.5f ? v : 0.5f) : 0.0f;
    }

    // read by the controller, clamped to [0.1, 10] at the call site
    float getJoystickSensitivity()
    {
        const float v = s_preferences.joystickSensitivity;
        return v >= 0.1f ? (v > 10.0f ? 10.0f : v) : 0.1f;
    }
}
