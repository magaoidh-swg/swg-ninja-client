// SpaceCombatInstall.cpp -- see SpaceCombatInstall.h.
#include "SpaceCombatInstall.h"

#include "ShipObjectEffectsBackend.h"

#include "ClientDataFile.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientWorld.h"
#include "Countermeasure.h"
#include "Missile.h"
#include "RenderWorld.h"
#include "ShipObject.h"
#include "ShipObjectDestruction.h"
#include "ShipObjectExternals.h"
#include "ShipDebrisSplit.h"
#include "ShipProjectile.h"
#include "SpaceDeath.h"
#include "SpaceManagersExternals.h"
#include "TangibleObject.h"

#include <vector>

namespace
{
    bool s_installed = false;

    // operator new 0x120 + Missile::Missile
    Missile *createMissile(const SpaceManagersExternals::MissileCreateParams &p)
    {
        return new Missile(p.missileId, p.missileTypeId, p.targetObject, p.source, p.sourceLocation, p.targetLocation, p.impactTime, p.speed, p.missileAppearance,
                           p.trailAppearance, p.fireEffect, p.hitEffect, p.countermeasureEffect, p.foundLauncher, p.targetComponent);
    }

    void missileAddNotificationsAndAddToWorld(Missile &missile)
    {
        RenderWorld::addObjectNotifications(missile);
        missile.addNotification(ClientWorld::getIntangibleNotification());
        missile.addToWorld();                                               // vtable +8
    }

    void missileHitTarget(Missile &missile) { missile.hitTarget(); }
    void missileMissTarget(Missile &missile) { missile.missTarget(); }
    void missileCountermeasured(Missile &missile, Countermeasure *countermeasure) { missile.countermeasure(countermeasure); }
    void missileCountermeasuredWithoutTarget(Missile &missile) { missile.countermeasure(); }
    Object *missileGetTargetObject(const Missile &missile) { return missile.getTargetObject(); }

    // operator new 0xb0 + Countermeasure::Countermeasure
    Countermeasure *createCountermeasure(const Vector &position_w, const Vector &direction_w, const AppearanceTemplate *appearance, float speed, float maxScatterAngle)
    {
        return new Countermeasure(position_w, direction_w, appearance, speed, maxScatterAngle);
    }
    void countermeasureAddToWorld(Countermeasure &countermeasure) { countermeasure.addToWorld(); }   // vtable +8
    void deleteCountermeasure(Countermeasure *countermeasure) { delete countermeasure; }             // vtable 0 with 1

    // ProjectileManager createProjectile (the part after ProjectileData::createMissHitData)
    void createShipProjectile(const SpaceManagersExternals::ShipProjectileSpec &spec)
    {
        if (!spec.appearance)
        {
            // Projectile::Projectile creates the appearance of the template without a test
            ClientObjectExternals::unimplemented("ShipProjectile: a projectile type without an appearance (the original dereferences NULL); no projectile is created");
            return;
        }
        ShipProjectile *const projectile = new ShipProjectile(spec.appearance, spec.missHitEffects);
        projectile->setExpirationTime(spec.expirationTime);
        projectile->setTransform_o2p(spec.transform_p);                    // the inline copy + positionAndRotationChanged (vtable +0x58)
        projectile->setSpeed(spec.speed);
        projectile->setOwnerShip(spec.ownerShip);
        projectile->setTravelDistance(spec.travelDistance);                // speed * expirationTime, computed by the caller
        projectile->setWeaponIndex(spec.weaponIndex);
        projectile->addToWorld();                                          // vtable +8
    }
}

namespace
{
    // the ClientDataFile calls of ShipObject (left them as ShipObjectExternals seams): the original calls ClientObject::getClientData and
    // the ClientDataFile member directly at each site (destruction effect, destruction sequence test, breakpoints, the
    // component / damage / glow / on-off updates of ShipObject and ShipObjectAttachments)
    const ClientDataFile *clientDataOf(const ClientObject &object) { return object.getClientData(); }

    bool hasClientDataFile(const ClientObject &object) { return clientDataOf(object) != 0; }
    void clientDataFileApply(TangibleObject &object)
    {
        if (const ClientDataFile *const data = clientDataOf(object))
            data->apply(&object);
    }
    void clientDataFileApplyDamage(TangibleObject &object, bool onOff, float oldDamageLevel, float newDamageLevel)
    {
        if (const ClientDataFile *const data = clientDataOf(object))
            data->applyDamage(&object, onOff, oldDamageLevel, newDamageLevel);
    }
    void clientDataFileApplyOnOff(TangibleObject &object, bool onOff)
    {
        if (const ClientDataFile *const data = clientDataOf(object))
            data->applyOnOff(&object, onOff);
    }
    void clientDataFileApplyGlows(TangibleObject &object, bool flag)
    {
        if (const ClientDataFile *const data = clientDataOf(object))
            data->applyGlows(object, flag);
    }
    bool clientDataFileProcessBreakpoints(const ClientObject &object, float severity, std::vector<Plane> &planes)
    {
        const ClientDataFile *const data = clientDataOf(object);
        return data != 0 && data->processBreakpoints(object, severity, planes);
    }
    void clientDataFilePlayDestructionEffect(ClientObject &object)
    {
        if (const ClientDataFile *const data = clientDataOf(object))
            data->playDestructionEffect(object);
    }
    bool clientDataFileHasDestructionSequence(const ClientObject &object)
    {
        const ClientDataFile *const data = clientDataOf(object);
        return data != 0 && data->getDestructionSequence() != 0;
    }
}

void SpaceCombatInstall::bindShipObjectClientDataFile()
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    h.hasClientDataFile = &hasClientDataFile;
    h.clientDataFileApply = &clientDataFileApply;
    h.clientDataFileApplyDamage = &clientDataFileApplyDamage;
    h.clientDataFileApplyOnOff = &clientDataFileApplyOnOff;
    h.clientDataFileApplyGlows = &clientDataFileApplyGlows;
    h.clientDataFileProcessBreakpoints = &clientDataFileProcessBreakpoints;
    h.clientDataFilePlayDestructionEffect = &clientDataFilePlayDestructionEffect;
    h.clientDataFileHasDestructionSequence = &clientDataFileHasDestructionSequence;
}

namespace
{
    // operator new 0xf0 + ShipObjectDestruction::ShipObjectDestruction(ship, severity).  The object puts itself into the world
    // and onto the alter list and deletes itself (AlterResult::cms_kill) after its finale; keeps no pointer to it.
    bool startDestructionSequence(ShipObject &ship, float severity)
    {
        new ShipObjectDestruction(ship, severity);
        return true;
    }
}

// the destruction of a ship (ShipObject splits into DynamicDebrisObject pieces; the original calls these directly)
// the timed destruction sequence of a ship whose client data file has one (the capital ships, ShipObjectDestruction)
void SpaceCombatInstall::bindShipObjectDestruction()
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    h.splitObjectIntoDebris = &ShipDebrisSplit::splitShipComponent;
    h.startDestructionSequence = &startDestructionSequence;
}

void SpaceCombatInstall::bindSpaceManagersExternals()
{
    SpaceManagersExternals::Hooks &h = SpaceManagersExternals::hooks();
    h.createMissile = &createMissile;
    h.missileAddNotificationsAndAddToWorld = &missileAddNotificationsAndAddToWorld;
    h.missileHitTarget = &missileHitTarget;
    h.missileMissTarget = &missileMissTarget;
    h.missileCountermeasured = &missileCountermeasured;
    h.missileGetTargetObject = &missileGetTargetObject;
    h.missileCountermeasuredWithoutTarget = &missileCountermeasuredWithoutTarget;
    h.createCountermeasure = &createCountermeasure;
    h.countermeasureAddToWorld = &countermeasureAddToWorld;
    h.deleteCountermeasure = &deleteCountermeasure;
    h.createShipProjectile = &createShipProjectile;
}

void SpaceCombatInstall::install()
{
    ShipProjectile::install();
    SpaceDeath::install();
    bindSpaceManagersExternals();
    bindShipObjectClientDataFile();
    bindShipObjectDestruction();
    ShipObjectEffectsBackend::install();                                   // the effect making half of ShipObjectEffects
    s_installed = true;
}

bool SpaceCombatInstall::isInstalled() { return s_installed; }
