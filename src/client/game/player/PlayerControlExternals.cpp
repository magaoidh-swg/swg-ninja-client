// PlayerControlExternals.cpp -- default implementations of the player control seams (see PlayerControlExternals.h).  Every default that stands for behaviour
// logs "UNIMPLEMENTED: ..." once and returns the most conservative result.
#include "PlayerControlExternals.h"

#include "ClientObject.h"
#include "CreatureObject.h"
#include "ObjectExternals.h"
#include "PlayerObject.h"

namespace
{
    using ObjectExternals::unimplemented;

    bool defaultGameCursorVisible() { return false; }
    bool defaultGroundSceneCameraSteersPlayer() { return false; }
    void defaultGetCursorPosition(int &x, int &y)
    {
        x = 0;
        y = 0;
    }
    void defaultGetScreenSize(uint32_t &width, uint32_t &height)
    {
        width = 0;
        height = 0;
    }
    bool defaultInventoryOverloadFlag() { return PlayerObject::getHasAdminCommand(); }   // written by the command list callbacks of PlayerObject::setPlayerSpecificCallbacks
    int defaultInventoryOverloadMargin() { return 2; }      // ConfigClientGame disableMovementInventoryOverload default

    Object *defaultGetShipOfObject(Object *) { return 0; }   // no ShipObject exists in this build: nobody sits in a ship
    Object *defaultGetShipOfPlayer() { return 0; }
    Object *defaultFindShipSeatObject(Object *, int)
    {
        unimplemented("PlayerCreatureController::realAlter: ship seat object lookup: ShipObject / turrets are not reconstructed");
        return 0;
    }
    void defaultDispatchSeatMessage(int, Object *, Object *)
    {
        unimplemented("PlayerCreatureController::realAlter: ship seat input messages: ShipObject / turrets are not reconstructed");
    }
    Object *defaultGetGameCamera() { return 0; }

    Object *defaultCreatePlayerLight()
    {
        unimplemented("PlayerCreatureController: the player light (Light constructor, operator new 0x128): not created");
        return 0;
    }
    void defaultDestroyPlayerLight(Object *, bool) {}
    void defaultSetPlayerLightParameters(Object *, float, float) {}

    void defaultSetAppearanceDesiredVelocity(Object *, const Vector &)
    {
        unimplemented("PlayerCreatureController::realAlter: appearance desired velocity: the walk animation does not follow the speed");
    }
    bool defaultGetTerrainMapWidth(float &)
    {
        unimplemented("PlayerCreatureController::realAlter: TerrainObject map width: the player is not kept inside the world edge");
        return false;
    }
    bool defaultGetTerrainHeightAndNormal(const Vector &, float &, Vector &)
    {
        unimplemented("PlayerCreatureController::getSlopeSpeedFactor: TerrainObject::getHeightAt: the slope speed factor is 1.0");
        return false;
    }
    bool defaultObjectIsOnFloor(Object *) { return false; }

    void defaultTargetMessage(int, const Unicode::String &)
    {
        unimplemented("PlayerCreatureController::setTarget: target lost / acquired chat message (prose, CuiSystemMessageManager)");
    }
    void defaultPeriodicPlayerUpdate(Object *)
    {
        unimplemented("PlayerCreatureController::periodicCheck: the once per second call is PlayerMusicManager::checkStatus (the nearby musicians: Musician / ParticleSystem are not reconstructed); it does not refresh the HUD (radar, coordinates and status update from their own mediator updates)");
    }
    // when the player's look-at flags (CreatureObject +0x5c0) are not the default 0x70 and the look-at target is a ship (ClientObject vtable
    // 0x78 asShipObject), a component the ship cannot target any more (ShipObject +0x728 map bit 3) moves the flags to the next targetable one
    // For every other target (all of the ground game) the original does nothing; a ship target needs ShipObject, which this build does not
    // have in the player library: that case is reported.
    void defaultRefreshLookAtFlags(Object *player)
    {
        CreatureObject *const creature = player ? dynamic_cast<CreatureObject *>(player) : 0;
        if (!creature || creature->getLookAtTargetFlags() == 0x70)
            return;
        Object *const target = creature->getLookAtTarget().getObject();
        ClientObject *const clientTarget = target ? target->asClientObject() : 0;            // vtable +0x44
        if (clientTarget && clientTarget->asShipObject())
            unimplemented("PlayerCreatureController::realAlter: look-at target flag refresh for a ship target: the ship component target flags are not reconstructed");
    }
    void defaultCommandFeedback(int, const void *)
    {
        unimplemented("PlayerCreatureController: command queue result feedback to the UI");
    }
    void defaultServerTransformApplied(Object *) {}

    PlayerControlExternals::Hooks makeDefaults()
    {
        PlayerControlExternals::Hooks h;
        h.gameCursorVisible = &defaultGameCursorVisible;
        h.groundSceneCameraSteersPlayer = &defaultGroundSceneCameraSteersPlayer;
        h.getCursorPosition = &defaultGetCursorPosition;
        h.getScreenSize = &defaultGetScreenSize;
        h.inventoryOverloadFlag = &defaultInventoryOverloadFlag;
        h.inventoryOverloadMargin = &defaultInventoryOverloadMargin;
        h.getShipOfObject = &defaultGetShipOfObject;
        h.getShipOfPlayer = &defaultGetShipOfPlayer;
        h.findShipSeatObject = &defaultFindShipSeatObject;
        h.dispatchSeatMessage = &defaultDispatchSeatMessage;
        h.getGameCamera = &defaultGetGameCamera;
        h.createPlayerLight = &defaultCreatePlayerLight;
        h.destroyPlayerLight = &defaultDestroyPlayerLight;
        h.setPlayerLightParameters = &defaultSetPlayerLightParameters;
        h.setAppearanceDesiredVelocity = &defaultSetAppearanceDesiredVelocity;
        h.getTerrainMapWidth = &defaultGetTerrainMapWidth;
        h.getTerrainHeightAndNormal = &defaultGetTerrainHeightAndNormal;
        h.objectIsOnFloor = &defaultObjectIsOnFloor;
        h.targetMessage = &defaultTargetMessage;
        h.periodicPlayerUpdate = &defaultPeriodicPlayerUpdate;
        h.refreshLookAtFlags = &defaultRefreshLookAtFlags;
        h.commandFeedback = &defaultCommandFeedback;
        h.serverTransformApplied = &defaultServerTransformApplied;
        return h;
    }

    PlayerControlExternals::Hooks &storage()
    {
        static PlayerControlExternals::Hooks s_hooks = makeDefaults();
        return s_hooks;
    }
}

namespace PlayerControlExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { storage() = makeDefaults(); }
}
