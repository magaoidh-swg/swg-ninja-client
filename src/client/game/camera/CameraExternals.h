// CameraExternals.h -- the seams between the clientGame cameras and the classes of other libraries they call.
//
#ifndef SWG_CLIENT_GAME_CAMERA_CAMERAEXTERNALS_H
#define SWG_CLIENT_GAME_CAMERA_CAMERAEXTERNALS_H

#include <cstdint>
#include <vector>

class CellProperty;
class Object;
class ObjectNotification;
class Transform;
class Vector;

namespace CameraExternals
{
    struct Hooks
    {
        // ---- RenderWorld -------------------------------------------------------------------------------------------------------
        // hides the DPVS objects of `object` and its children for the next RenderWorld::drawScene (recursive over the child objects)
        void (*renderWorldHideObject)(Object *object);
        // RenderWorld::drawScene(camera) -- the whole portal / DPVS render of one camera
        void (*renderWorldDrawScene)(Object *camera);

        // ---- Game / ConfigClientGame state ----------------------------------------------------------------------------------------
        // name of the screen shader selected in the options; NULL / empty = none
        const char *(*getScreenShaderName)();

        // ---- files (sharedFile): FreeChaseCamera reads camera/freechasecamera.iff -------------------------------------------------
        // Loads a whole file at a logical path (TreeFile::open + read); false when it does not exist.
        bool (*loadFile)(const char *path, std::vector<uint8_t> &out);

        // ---- FreeChaseCamera environment: CreatureObject / ShipObject / PlayerCreatureController / Game / CollisionWorld ---------------------
        // These classes live in other libraries.  Creatures, ships and mounts are passed as Object * (they derive from Object with single
        // inheritance, so the addresses are the same).  The defaults log "UNIMPLEMENTED" and answer "there is no creature / no ship / no hit".
        // target->asClientObject->asCreatureObject, NULL when the target is not a creature
        Object *(*getCreature)(Object *target);
        // dynamic_cast<ShipObject *>(target)
        Object *(*castToShip)(Object *target);
        // dynamic_cast<PlayerCreatureController *> on creature->getController() (Object +0x2c); the result is opaque
        void *(*castToPlayerCreatureController)(Object *creature);
        // PlayerCreatureController virtual slot 12 (+0x30): the current speed of the controlled creature
        float (*playerControllerGetSpeed)(void *controller);
        // thiscall on the controller: tells the controller the camera yaw
        void (*playerControllerSetCameraYaw)(void *controller, float yaw, bool moveRelativeToCamera);
        // thiscall on the creature, returns float10: the turn rate in degrees per second at `speed`
        float (*creatureGetTurnRate)(Object *creature, float speed, bool ignoreMountOverride);
        // thiscall: CreatureObject::hasState(state); state 0x1b is the mounted state used by the camera
        bool (*creatureHasState)(Object *creature, int state);
        // thiscall, returns edx:eax: the pair (low, high) that identifies the creature's current appearance state
        void (*creatureGetStateKey)(Object *creature, int *low, int *high);
        // creature + 0x3d4 (a byte read in line): the posture; creature + 0x734 (float read in line): the scale
        int (*creatureGetPosture)(Object *creature);
        float (*creatureGetScale)(Object *creature);
        // thiscall: the mount of the creature, NULL when it has none
        Object *(*creatureGetMount)(Object *creature);
        // thiscall: the game object type of an object (ClientObject::getGameObjectType through the object template)
        uint32_t (*objectGetGameObjectType)(Object *object);
        // thiscall, returns float10: the seat height of a mount
        float (*mountGetSeatHeight)(Object *mount);
        // does the object's template name contain "jetpack"
        bool (*objectIsJetpack)(Object *object);
        // thiscall: sets the byte at object + 0x3bc (hides / shows the attachment mesh)
        void (*objectSetAttachmentFlag)(Object *object, bool value);
        // a call on target->asClientObject() and the virtual call +0x74 of its result: true when the target's equipment slot holds an
        // attachment (the camera then leaves the appearance flag alone in the "show" case)
        bool (*clientObjectHasAttachment)(Object *target);
        // appearance (target + 0x28) vtable slot 29 (+0x74) returns a block whose byte +0x64 is the first person flag: sets the byte and returns true,
        // or returns false when the appearance has no such block
        bool (*appearanceSetFirstPersonFlag)(Object *target, bool value);
        // the user interface and Game state read by FreeChaseCamera::alter:
        //   CuiPreferences::isTurnStrafe (the turn keys strafe while the mouse steers)
        //   CuiPreferences::getUseModelessInterface
        //   Game::isSpace (no roll correction in a space scene)
        //   the CuiIoWin mouse look state the original code treats as a cursor mode 0..3
        bool (*preferencesIsTurnStrafe)();
        bool (*preferencesGetUseModelessInterface)();
        bool (*gameIsSpace)();
        int (*gameGetCursorMode)();
        // cdecl: CollisionWorld segment query from `start` to `end` in the cell; on a hit returns true and the contact point
        bool (*collideSegment)(CellProperty *cell, const Vector &start, const Vector &end, Vector &hitPoint);
        // the chat / system message that announces a camera mode change (mode 0 or 1)
        void (*announceCameraMode)(int mode);

        // ---- DebugPortalCamera -------------------------------------------------------------------------------------------------------
        // Game::getPlayer: the player object of the scene (the camera path playback reads its controller)
        Object *(*gameGetPlayer)();
        // thiscall on the PlayerCreatureController: sends the transform to the server as a DataTransform controller message (PlayerCreatureController::sendDataTransform)
        void (*playerControllerWarpClient)(void *controller, const Transform &transform);
    };

    Hooks &hooks();
    void resetHooks();
    // logs "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    bool wasUnimplementedLogged(const char *what);
}

#endif
