// CollisionCallbacks.h -- registers the space ship collision responses with CollisionCallbackManager: what happens when the player's fighter touches another
// ship, a station or an asteroid (visual only, or a bounce through ShipController::respondToCollision), and the "clienteffect/space_collision.cef" flash.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_COLLISIONCALLBACKS_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_COLLISIONCALLBACKS_H

class Object;

class CollisionCallbacks
{
public:
    // game object types (SharedObjectTemplate::GameObjectType) the registrations use
    enum
    {
        GOT_none = 0,
        GOT_misc_asteroid = 0x2023,
        GOT_ship_fighter = 0x20000001,
        GOT_ship_capital = 0x20000002,
        GOT_ship_station = 0x20000003,
        GOT_ship_transport = 0x20000004,
        GOT_ship_mining_asteroid_static = 0x20000005,
        GOT_ship_mining_asteroid_dynamic = 0x20000006
    };

    static void install();
    static void setIgnoreCollision(bool value);

    // the callbacks (public for the tests; install hands them to CollisionCallbackManager)
    static bool canTestCollisionDetectionOnObjectThisFrame(Object *const object);
    static int convertObjectToIndex(Object *const object);
    static void onNoHit(Object *const object);
    static bool onHitDoVisualsOnly(Object *const object, Object *const wasHitByThisObject);
    static bool onHitDoCollisionWith(Object *const object, Object *const wasHitByThisObject);
    static bool onHitDoCollisionWithPOBShipElseDoVisualsOnly(Object *const object, Object *const wasHitByThisObject);
    static bool onDoCollisionWithTerrain(Object *const object);

    // test support
    static bool isPlayingClientEffect();
    static bool hasShipShipEffectTemplate();
    static void remove();
};

#endif
