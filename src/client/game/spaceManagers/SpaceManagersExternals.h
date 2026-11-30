// SpaceManagersExternals.h -- the seams between the space combat managers (this package) and the neighbouring packages that are NOT part of it.
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACEMANAGERSEXTERNALS_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACEMANAGERSEXTERNALS_H

#include "NetworkId.h"
#include "Transform.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <string>

class AppearanceTemplate;
class ClientEffectTemplate;
class Countermeasure;
class CrcString;
class Missile;
class CreatureObject;
class Object;
class ShipObject;

namespace SpaceManagersExternals
{
    // The constructor arguments of Missile (operator new 0x120) as MissileManager::addMissile passes them.
    struct MissileCreateParams
    {
        int missileId;
        int missileTypeId;
        Object *targetObject;                    // may be NULL
        NetworkId source;
        Transform sourceLocation;                // the client launcher transform (hardpoint) or the source object's world transform
        Vector targetLocation;
        int impactTime;
        float speed;
        const AppearanceTemplate *missileAppearance;
        const AppearanceTemplate *trailAppearance;
        const ClientEffectTemplate *fireEffect;
        const ClientEffectTemplate *hitEffect;
        const ClientEffectTemplate *countermeasureEffect;
        bool foundLauncher;
        int targetComponent;
    };

    // The constructor arguments of ShipProjectile (alloc, constructor) and the setters ProjectileManager createProjectile applies.
    // missHitEffects order: other, metal, stone, acid, ice, molten, obsidian, shield, shield shell, friendly fire.
    struct ShipProjectileSpec
    {
        enum { NUM_MISS_HIT_EFFECTS = 10 };
        const AppearanceTemplate *appearance;
        const ClientEffectTemplate *missHitEffects[NUM_MISS_HIT_EFFECTS];
        ShipObject *ownerShip;                   // may be NULL (server projectile of a non ship object)
        int weaponIndex;
        Transform transform_p;                   // Object::setTransform_o2p (the previous position is passed to positionAndRotationChanged)
        float speed;                             // setSpeed (velocity = K * speed)
        float expirationTime;
        float travelDistance;                    // speed * expirationTime
    };

    struct Hooks
    {
        // ---- game state ---------------------------------------------------------------------------------------------------------------------------
        // Game::getPlayer / Game::getPlayerCreature.  Default: Game (the player of the current NetworkScene).
        Object *(*getPlayer)();
        CreatureObject *(*getPlayerCreature)();
        // Game::getPlayerPath: the login id, cluster name, character name and id of the logged in player; false when there is none.
        bool (*getPlayerPath)(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id);
        // ConfigClientGame::getPreloadWorldSnapshot (SpacePreloadedAssetManager::install does nothing without it)
        bool (*getPreloadWorldSnapshot)();
        // ContainerInterface::getTopmostContainer(object, false).  Default: the real walk up the ContainedByProperty chain (SpaceManagersExternals.cpp).
        Object *(*getTopmostContainer)(Object &object);
        // GameNetwork::getServerSyncStampLong
        uint32_t (*getServerSyncStampLong)();
        // GameNetwork::send(CreateProjectileMessage, reliable): the message is built by ProjectileManager::createClientProjectile with
        // CreateProjectileMessage(0, weaponIndex, projectileIndex, lookAtTargetSlot, transform_p, syncStampLong).
        void (*sendCreateProjectile)(int weaponIndex, int projectileIndex, int lookAtTargetSlot, const Transform &transform_p, uint32_t syncStampLong);

        // ---- collision ---------------------------------------------------------------------------------------------------------------------------
        // ShipController::respondToCollision(deltaToMoveBack_p, newReflection_p, normalOfSurface_p) on the controller of the ship
        void (*shipControllerRespondToCollision)(ShipObject &ship, const Vector &deltaToMoveBack_p, const Vector &newReflection_p, const Vector &normalOfSurface_p);

        // ---- portal property templates (SpacePreloadedAssetManager asset type 2) -----------------------------------------------------------------
        // PortalPropertyTemplateList::fetch(CrcString const &) followed by PortalPropertyTemplate::preloadAssets; release.
        // Default: the real sharedObject PortalPropertyTemplateList / PortalPropertyTemplate.
        const void *(*fetchPortalPropertyTemplate)(const CrcString &name);
        void (*releasePortalPropertyTemplate)(const void *portalPropertyTemplate);

        // ---- missiles / countermeasures (clientGame Missile and Countermeasure: not part of this package) ---------------------------------------
        Missile *(*createMissile)(const MissileCreateParams &params);                        // operator new 0x120; the caller then adds the notifications and addToWorld
        void (*missileAddNotificationsAndAddToWorld)(Missile &missile);                      // RenderWorld::addObjectNotifications, IntangibleNotification, vtable +8
        void (*missileHitTarget)(Missile &missile);
        void (*missileMissTarget)(Missile &missile);
        void (*missileCountermeasured)(Missile &missile, Countermeasure *countermeasure);    // the missile has a target: the last countermeasure launched, or NULL
        Object *(*missileGetTargetObject)(const Missile &missile);
        // the missile has no target object (MissileManager).  Default: missileCountermeasured(missile, NULL)
        void (*missileCountermeasuredWithoutTarget)(Missile &missile);
        // Countermeasure(position_w, direction_w, appearance, speed, maxScatterAngle) (operator new 0xb0); the object registers itself with
        // MissileManager::addCountermeasure and removes itself in its destructor (MissileManager::removeCountermeasure)
        Countermeasure *(*createCountermeasure)(const Vector &position_w, const Vector &direction_w, const AppearanceTemplate *appearance, float speed, float maxScatterAngle);
        void (*countermeasureAddToWorld)(Countermeasure &countermeasure);                    // vtable +8
        void (*deleteCountermeasure)(Countermeasure *countermeasure);                        // the deleting destructor, vtable slot 0 with 1 (the oldest one when more than 50 exist)

        // ---- projectiles --------------------------------------------------------------------------------------------------------------------------
        void (*createShipProjectile)(const ShipProjectileSpec &spec);

        // ---- asteroids ----------------------------------------------------------------------------------------------------------------------------
        // The collision query the radial rocks use (BoxExtent + BaseExtent::intersect) is the real BoxExtent; nothing to hook.
        // Audio of the rock field: Audio::playSound / stopSound are used directly.
    };

    Hooks &hooks();
    void resetHooks();

    // logs "UNIMPLEMENTED: <what>" once per distinct text
    void unimplemented(const char *what);
    bool wasUnimplementedLogged(const char *what);
}

#endif
