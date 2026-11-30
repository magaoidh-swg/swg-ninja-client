// SpaceManagersExternals.cpp -- default (conservative, logging) implementations of the seams declared in SpaceManagersExternals.h.
#include "SpaceManagersExternals.h"

#include "ClientObjectExternals.h"
#include "ContainedByProperty.h"
#include "ContainerInterface.h"
#include "Game.h"
#include "GameNetwork.h"
#include "Object.h"
#include "PortalPropertyTemplate.h"
#include "PortalPropertyTemplateList.h"
#include "ShipMessages.h"

namespace
{
    using SpaceManagersExternals::unimplemented;

    Object *d_getPlayer() { return Game::getPlayer(); }
    CreatureObject *d_getPlayerCreature() { return Game::getPlayerCreature(); }
    bool d_getPlayerPath(std::string &, std::string &, Unicode::String &, NetworkId &)
    {
        unimplemented("Game::getPlayerPath: there is no logged in player, ShipWeaponGroupManager keeps no profile file");
        return false;
    }
    bool d_getPreloadWorldSnapshot()
    {
        unimplemented("ConfigClientGame::getPreloadWorldSnapshot: SpacePreloadedAssetManager preloads nothing");
        return false;
    }
    // ContainerInterface::getTopmostContainer(object, false) (the function is a member of ContainerInterface now; this package uses the plain walk, the
    // "stop at a cell" variant -- second argument true -- is not used by it)
    Object *d_getTopmostContainer(Object &object) { return ContainerInterface::getTopmostContainer(&object, false); }
    uint32_t d_getServerSyncStampLong() { return GameNetwork::isInstalled() ? GameNetwork::getServerSyncStampLong() : 0; }
    // GameNetwork::send(CreateProjectileMessage(0, weaponIndex, projectileIndex, slot, transform_p, syncStampLong), true)
    void d_sendCreateProjectile(int weaponIndex, int projectileIndex, int lookAtTargetSlot, const Transform &transform_p, uint32_t syncStampLong)
    {
        if (!GameNetwork::isInstalled())
        {
            unimplemented("GameNetwork::send(CreateProjectileMessage): GameNetwork is not installed, the message is not sent");
            return;
        }
        const CreateProjectileMessage message(0, weaponIndex, projectileIndex, lookAtTargetSlot, transform_p, syncStampLong);
        GameNetwork::send(message, true);
    }

    void d_shipControllerRespondToCollision(ShipObject &, const Vector &, const Vector &, const Vector &)
    {
        unimplemented("ShipController::respondToCollision");
    }

    // case 2: PortalPropertyTemplateList::fetch, then PortalPropertyTemplate::preloadAssets when a template came back
    const void *d_fetchPortalPropertyTemplate(const CrcString &name)
    {
        const PortalPropertyTemplate *const portalPropertyTemplate = PortalPropertyTemplateList::fetch(name);
        if (portalPropertyTemplate)
            portalPropertyTemplate->preloadAssets();
        return portalPropertyTemplate;
    }
    // case 2: PortalPropertyTemplate::release
    void d_releasePortalPropertyTemplate(const void *portalPropertyTemplate)
    {
        if (portalPropertyTemplate)
            static_cast<const PortalPropertyTemplate *>(portalPropertyTemplate)->release();
    }

    Missile *d_createMissile(const SpaceManagersExternals::MissileCreateParams &)
    {
        unimplemented("Missile: no missile object is created");
        return 0;
    }
    void d_missileAddNotificationsAndAddToWorld(Missile &) { unimplemented("Missile world registration (addToWorld)"); }
    void d_missileHitTarget(Missile &) { unimplemented("Missile::hitTarget"); }
    void d_missileMissTarget(Missile &) { unimplemented("Missile::missTarget"); }
    void d_missileCountermeasured(Missile &, Countermeasure *) { unimplemented("Missile::countermeasure"); }
    Object *d_missileGetTargetObject(const Missile &) { unimplemented("Missile::getTargetObject"); return 0; }
    void d_missileCountermeasuredWithoutTarget(Missile &missile);   // below storage()
    Countermeasure *d_createCountermeasure(const Vector &, const Vector &, const AppearanceTemplate *, float, float)
    {
        unimplemented("Countermeasure: no countermeasure object is created");
        return 0;
    }
    void d_countermeasureAddToWorld(Countermeasure &) { unimplemented("Countermeasure::addToWorld"); }
    void d_deleteCountermeasure(Countermeasure *) { unimplemented("Countermeasure destructor"); }

    void d_createShipProjectile(const SpaceManagersExternals::ShipProjectileSpec &)
    {
        unimplemented("ShipProjectile: no projectile object is created");
    }

    void setDefaults(SpaceManagersExternals::Hooks &h)
    {
        h.getPlayer = &d_getPlayer;
        h.getPlayerCreature = &d_getPlayerCreature;
        h.getPlayerPath = &d_getPlayerPath;
        h.getPreloadWorldSnapshot = &d_getPreloadWorldSnapshot;
        h.getTopmostContainer = &d_getTopmostContainer;
        h.getServerSyncStampLong = &d_getServerSyncStampLong;
        h.sendCreateProjectile = &d_sendCreateProjectile;
        h.shipControllerRespondToCollision = &d_shipControllerRespondToCollision;
        h.fetchPortalPropertyTemplate = &d_fetchPortalPropertyTemplate;
        h.releasePortalPropertyTemplate = &d_releasePortalPropertyTemplate;
        h.createMissile = &d_createMissile;
        h.missileAddNotificationsAndAddToWorld = &d_missileAddNotificationsAndAddToWorld;
        h.missileHitTarget = &d_missileHitTarget;
        h.missileMissTarget = &d_missileMissTarget;
        h.missileCountermeasured = &d_missileCountermeasured;
        h.missileGetTargetObject = &d_missileGetTargetObject;
        h.missileCountermeasuredWithoutTarget = &d_missileCountermeasuredWithoutTarget;
        h.createCountermeasure = &d_createCountermeasure;
        h.countermeasureAddToWorld = &d_countermeasureAddToWorld;
        h.deleteCountermeasure = &d_deleteCountermeasure;
        h.createShipProjectile = &d_createShipProjectile;
    }

    SpaceManagersExternals::Hooks &storage()
    {
        static SpaceManagersExternals::Hooks s_hooks;
        static bool s_init = false;
        if (!s_init)
        {
            setDefaults(s_hooks);
            s_init = true;
        }
        return s_hooks;
    }

    // has its own seam since; an embedder that bound only missileCountermeasured gets the call it got before
    void d_missileCountermeasuredWithoutTarget(Missile &missile) { storage().missileCountermeasured(missile, 0); }
}

namespace SpaceManagersExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { setDefaults(storage()); }
    void unimplemented(const char *what) { ClientObjectExternals::unimplemented(what); }
    bool wasUnimplementedLogged(const char *what) { return ClientObjectExternals::wasUnimplementedLogged(what); }
}
