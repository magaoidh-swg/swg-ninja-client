// PlayerControlExternals.h -- the seams between the player control package (PlayerCreatureController, the client command functions, the camera binding,
// the audio adapter) and the code of other libraries it calls (Game / GroundScene state, ShipObject seats, the player Light, the terrain
// map, the user interface prose output, the input cursor).
//
#ifndef SWG_CLIENT_GAME_PLAYER_PLAYERCONTROLEXTERNALS_H
#define SWG_CLIENT_GAME_PLAYER_PLAYERCONTROLEXTERNALS_H

#include "Unicode.h"
#include "Vector.h"

#include <cstdint>

class Object;

namespace PlayerControlExternals
{
    struct Hooks
    {
        // Game / GroundScene state read by PlayerCreatureController::realAlter
        // the cursor is visible (the UI has the pointer + 0xc or the modal count > 0).  Default: false.
        bool (*gameCursorVisible)();
        // by the camera mode of the GroundScene (+0x9c): 2 -> FreeChaseCamera::isHidden, 0 -> CockpitCamera::isFirstPerson, 1/3/5 -> true,
        // anything else false.  When true the character is steered by the camera (it turns with the mouse look yaw and walks without
        // forward input).  Default: false.
        bool (*groundSceneCameraSteersPlayer)();
        // the cursor position (window pixels).  Default: the screen centre.
        void (*getCursorPosition)(int &x, int &y);
        // the width / height of the client window.  Default: 0 x 0.
        void (*getScreenSize)(uint32_t &width, uint32_t &height);
        // the container watcher flag, written by the player object callbacks: while it is false and the inventory is full
        // the player cannot move.  Default: false.
        bool (*inventoryOverloadFlag)();
        // ConfigClientGame [ClientGame] disableMovementInventoryOverload (getKeyInt default 2): the margin on top of the inventory capacity.
        // Default: 2 (the key's default).
        int (*inventoryOverloadMargin)();

        // ---- ship seats (ShipObject / turrets, ship controllers and cockpit cameras live in other libraries) ---------------------------------------------------
        // walks the containment chain of the object calling virtual slot 30 asShipObject, 0x78: the ship the object sits in; Default: NULL.
        Object *(*getShipOfObject)(Object *object);
        // Game::getPlayerCreature followed.  Default: NULL.
        Object *(*getShipOfPlayer)();
        // the seat object of a ship (turret) for the seat index (seat type - 4).  Default: NULL, logs UNIMPLEMENTED.
        Object *(*findShipSeatObject)(Object *ship, int seatIndex);
        // a ship seat input message (0x409..0x431: turret / gunner commands) is converted to a target selection of the seated player.
        void (*dispatchSeatMessage)(int message, Object *seatObject, Object *player);
        // the transform of the game camera when the player flies a ship (the movement frame); Default: NULL.
        Object *(*getGameCamera)();

        // ---- player Light (message 4: toggle the player's light) -----------------------------------------------------------------------------------------
        // operator new(0x128) + Light constructor(type 3 = point light, colour); then range = 8.0, +0x100 = 0
        // +0x104 = 0.1, +0x108 = 0 and the light is added to the world (vtable +8).  Returns the Light as an Object.  Default: NULL.
        Object *(*createPlayerLight)();
        // the deleting destructor (vtable +0); `removeFromWorld` first calls vtable +0xc (the message 4 toggle does, the controller destructor does not).
        void (*destroyPlayerLight)(Object *light, bool removeFromWorld);
        // Light::setRange (+0xfc = range; the DPVS test model of the point lights is rebuilt) and the linear attenuation (the float at +0x104).
        void (*setPlayerLightParameters)(Object *light, float range, float linearAttenuation);

        // SkeletalAppearance2::setDesiredVelocity: copies the vector into the animation locomotion velocity at appearance + 0xcc: the walk
        // animation follows the movement speed.  Default: logs UNIMPLEMENTED.
        void (*setAppearanceDesiredVelocity)(Object *object, const Vector &velocity);

        // ---- terrain ------------------------------------------------------------------------------------------------------------------------------------
        // the width of the terrain map (float).  Returns false when no terrain exists.  Default: false (the world edge clamp is skipped).
        bool (*getTerrainMapWidth)(float &width);
        // TerrainObject::getHeightAt(position, height, normal) for the slope speed factor.  Default: false.
        bool (*getTerrainHeightAndNormal)(const Vector &position, float &height, Vector &normal);
        // the floor of the object's CollisionProperty: the object is on a collision floor (building / bridge).  Default: false.
        bool (*objectIsOnFloor)(Object *object);

        // ---- user interface output --------------------------------------------------------------------------------------------------------------------
        // prose formatting of a CuiStringIds entry (%TU = target name) followed by CuiSystemMessageManager::sendFakeSystemMessage.
        // which: 0 (the previous target was lost), 1 (a new target was acquired).  Default: logs UNIMPLEMENTED.
        void (*targetMessage)(int which, const Unicode::String &targetName);
        // once per second the player's CreatureObject (dynamic_cast with RTTI) refreshes its UI observers.
        void (*periodicPlayerUpdate)(Object *player);
        // refresh of the look-at target flags from the target's object template.  Default: nothing.
        void (*refreshLookAtFlags)(Object *player);
        // dispatch of a command queue result message (type 1, 3, 4, 5) (the UI command feedback).
        void (*commandFeedback)(int type, const void *message);
        // the owner of an applied server transform is told (CollisionProperty -> vtable +0x20) so that the collision world follows.
        void (*serverTransformApplied)(Object *object);
    };

    Hooks &hooks();
    void resetHooks();
}

#endif
