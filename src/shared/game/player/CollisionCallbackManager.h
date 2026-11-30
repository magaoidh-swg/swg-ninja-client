// CollisionCallbackManager.h -- bridge between CollisionWorld and the game: per game-object-type (GOT) callback tables, an ignore list of object pairs and the
// capsule-vs-extent / capsule-vs-terrain intersect-and-reflect helpers.
//
//
// SEAMS (function tables the client binds in WorldObjectBindings::bindCollisionCallbackManager -- every use without a registered seam logs UNIMPLEMENTED and
// fails closed):
//   * CollisionWorld (src/shared/collision/world): the four register* calls above go through CollisionWorldHooks.
//   * CollisionProperty (getQueryCapsule_w, the lazy extent update that runs when byte +0xac of the hit object's property is set
//     extent->intersect(begin_l, end_l, &normal_l, &time)) and TerrainObject::getConstInstance / collide go through ObjectCollisionAccess.
#ifndef SWG_SHARED_GAME_PLAYER_COLLISIONCALLBACKMANAGER_H
#define SWG_SHARED_GAME_PLAYER_COLLISIONCALLBACKMANAGER_H

#include "Vector.h"

class Object;
#include "NetworkId.h"
#include <vector>

class CollisionCallbackManager
{
public:
    typedef bool (*CanTestCollisionDetectionOnObjectThisFrameFunction)(Object *const object);
    typedef void (*NoHitFunction)(Object *const object);
    typedef bool (*OnHitByObjectFunction)(Object *const object, Object *const wasHitByThisObject);
    typedef bool (*DoCollisionWithTerrainFunction)(Object *const object);
    typedef int (*ConvertObjectToIndexFunction)(Object *const object);

    struct Result                                                // sizeof 0x30
    {
        Vector m_pointOfCollision_p;                             // +0x00
        Vector m_deltaToMoveBack_p;                              // +0x0c
        Vector m_newReflection_p;                                // +0x18
        Vector m_normalOfSurface_p;                              // +0x24
        Result();
    };

    // --- seam to CollisionWorld ---
    struct CollisionWorldHooks
    {
        void (*registerCanTestCollisionDetectionOnObjectThisFrame)(CanTestCollisionDetectionOnObjectThisFrameFunction function);
        void (*registerNoCollisionDetectionThisFrame)(void (*function)(Object *const));
        void (*registerDoCollisionDetectionOnHit)(bool (*function)(Object *const, Object *const));
        void (*registerDoCollisionWithTerrain)(bool (*function)(Object *const));
    };
    static void setCollisionWorldHooks(const CollisionWorldHooks *hooks);       // nullptr clears

    // --- seam to CollisionProperty / TerrainObject ---
    struct QueryCapsule                                                         // Capsule: pointA, pointB, radius (7 floats)
    {
        Vector pointA;
        Vector pointB;
        float radius;
    };
    struct ObjectCollisionAccess
    {
        bool (*getQueryCapsule_w)(const Object *object, QueryCapsule &capsule);                                                    // CollisionProperty::getQueryCapsule_w
        void (*updateExtentIfNeeded)(const Object *object);                                                                        // when byte +0xac is set
        bool (*intersectExtent_l)(const Object *object, const Vector &begin_l, const Vector &end_l, Vector &normal_l, float &time); // BaseExtent::intersect
        bool (*collideTerrain)(const Vector &begin_w, const Vector &end_w, Vector &point_w, Vector &normal_w);                    // TerrainObject::collide
    };
    static void setObjectCollisionAccess(const ObjectCollisionAccess *access);  // nullptr clears

    static void install(bool debugReport = false);
    static void remove();
    static bool isInstalled();

    static void registerCanTestCollisionDetectionOnObjectThisFrame(CanTestCollisionDetectionOnObjectThisFrameFunction function);
    static void registerNoHitFunction(NoHitFunction function, int theObjectGOT);
    static void registerOnHitFunction(OnHitByObjectFunction function, int theObjectGOT, int ObjectThatWasHitByGOT);
    static void registerDoCollisionWithTerrainFunction(DoCollisionWithTerrainFunction function);
    static void registerConvertObjectToIndexFunction(ConvertObjectToIndexFunction function);

    static bool intersectAndReflect(Object *const object, Object *const wasHitByThisObject, Result &result);
    static bool intersectAndReflectWithTerrain(Object *const object, Result &result);
    static void addIgnoreIntersect(const NetworkId &networkId1, const NetworkId &networkId2);
    static void removeIgnoreIntersect(const NetworkId &networkId1, const NetworkId &networkId2);
    static int getIgnoredIntersectionCount();

    // the callbacks that install() hands to CollisionWorld (public so the reconstructed CollisionWorld and the tests can call them directly)
    static void noCollisionDetectionThisFrame(Object *const object);
    static bool collisionDetectionOnHit(Object *const object, Object *const wasHitByThisObject);
    static bool doCollisionWithTerrain(Object *const object);

    // test support: forget every registration made through the register* calls
    struct IgnoreEntry { NetworkId first; NetworkId second; int referenceCount; };
    static std::vector<IgnoreEntry> getIgnoreListForTesting();
    static void clearRegistrationsForTesting();
    static bool getDebugReport();

private:
    CollisionCallbackManager();
};

#endif
