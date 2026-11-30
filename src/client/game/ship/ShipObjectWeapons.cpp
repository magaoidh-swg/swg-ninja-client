// ShipObjectWeapons.cpp -- ShipObject: turrets, firing, target lead, missiles and the look at target.
//
#include "ShipObject.h"

#include "Appearance.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "Clock.h"
#include "Crc.h"
#include "EnvironmentMath.h"
#include "Fatal.h"
#include "Game.h"
#include "MathCommon.h"
#include "PortalProperty.h"
#include "Random.h"
#include "ShipChassis.h"
#include "ShipComponentWeaponManager.h"
#include "ShipObjectAttachments.h"
#include "ShipObjectEffects.h"
#include "ShipObjectExternals.h"
#include "ShipTurretManager.h"
#include "StringId.h"
#include "X87Precision.h"
#include "X87Instructions.h"   // the x87 idioms as ml64 routines on x64

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }

    template <class Message>
    void emitMessage(ShipObject &ship)
    {
        static MessageDispatch::Transceiver<ShipObject &, Message> *const transceiver = new MessageDispatch::Transceiver<ShipObject &, Message>;
        transceiver->emitMessage(ship);
    }

    const CachedNetworkId &invalidCachedNetworkId()
    {
        static const CachedNetworkId invalid;   // CachedNetworkId::cms_cachedInvalid
        return invalid;
    }

    CachedNetworkId &lastLookAtTargetRequest()
    {
        static CachedNetworkId request;
        return request;
    }

    uint32_t s_lastOpenWingsTimeMs = 0;   // the low 32 bits of Clock::timeMs (compare them unsigned)
    const std::string s_spaceInteractionTable("space/space_interaction");

    // the space_interaction messages of failed weapon fire (static StringIds ..)
    Unicode::String failMessage(const char *key) { return StringId(s_spaceInteractionTable, std::string(key)).localize(); }

    void sendFailMessage(const char *key)
    {
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        if (h.sendSystemMessage)
            h.sendSystemMessage(failMessage(key));
        else
            ShipObjectExternals::unimplemented("CuiSystemMessageManager::sendFakeSystemMessage");
    }

    void playNegativeSound()
    {
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        if (h.playNegativeUiSound)
            h.playNegativeUiSound();
        else
            ShipObjectExternals::unimplemented("CuiSoundManager::play(CuiSounds::negative)");
    }

    const float cs_minimumTargetLeadProjectSpeed = 0.001f;
    // 2 pi is SharedMath::PI_TIMES_2 (PI + PI evaluated by the static initialiser)

    // atan2 as the x87 fpatan instruction computes it, stored as a float: the transcendental is not affected by the precision control (CameraMath::x87Atan2
    // with register operands)
    float x87Atan2(double y, double x)
    {
        float result = 0.0f;
        result = X87::Instr::fpatanToFloat(y, x);   // fpatan itself (ml64)
        return result;
    }

    // Transform::rotateTranslate_p2l as inlines it: every component is (dz * m2i + dx * m0i) + dy * m1i in the registers; the
    // differences stay in registers except dx when `storeDx` (the second, server position copy stores it)
    Vector inlineRotateTranslate_p2l(const Transform &t, const Vector &v, bool storeDx)
    {
        const Transform::matrix_t &m = t.getMatrix();
        double dx = r(static_cast<double>(v.x) - m[0][3]);
        if (storeDx)
            dx = static_cast<float>(dx);
        const double dy = r(static_cast<double>(v.y) - m[1][3]);
        const double dz = r(static_cast<double>(v.z) - m[2][3]);
        return Vector(static_cast<float>(r(r(r(dz * m[2][0]) + r(dx * m[0][0])) + r(dy * m[1][0]))),
                      static_cast<float>(r(r(r(dz * m[2][1]) + r(dx * m[0][1])) + r(dy * m[1][1]))),
                      static_cast<float>(r(r(r(dz * m[2][2]) + r(dx * m[0][2])) + r(dy * m[1][2]))));
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// turrets

const CachedNetworkId &ShipObject::getTurretTarget(int weaponIndex) const
{
    ShipWeaponStatusMap::const_iterator const it = m_shipWeaponStatusMap.find(weaponIndex);
    if (it != m_shipWeaponStatusMap.end())
        return it->second.turretTarget;
    return invalidCachedNetworkId();
}

// a weapon slot is a turret when it is installed and the turret table of the chassis lists the weapon index
bool ShipObject::isTurret(int weaponIndex) const
{
    if (isSlotInstalled(weaponIndex + ShipChassisSlotType::SCST_weapon_first))
        return ShipTurretManager::isTurret(getChassisType(), weaponIndex);
    return false;
}

bool ShipObject::isCountermeasure(int weaponIndex) const
{
    const int slot = weaponIndex + ShipChassisSlotType::SCST_weapon_first;
    if (isSlotInstalled(slot))
        return ShipComponentWeaponManager::isCountermeasure(getComponentCrc(slot));
    return false;
}

const Object *ShipObject::getTurret(int weaponIndex) const
{
    if (!isTurret(weaponIndex))
        return 0;
    Transform hardpointTransform;
    return getShipObjectAttachments().getFirstAttachedObjectForWeapon(weaponIndex, hardpointTransform);
}

int ShipObject::getTurretCount() const
{
    int count = 0;
    for (int i = 0; i < cms_numWeaponIndices; ++i)
        if (isTurret(i))
            ++count;
    return count;
}

int ShipObject::getCountermeasureCount() const
{
    int count = 0;
    for (int i = 0; i < cms_numWeaponIndices; ++i)
        if (isCountermeasure(i))
            ++count;
    return count;
}

// the weapon is operated by a gunner station of the local player
bool ShipObject::isWeaponPlayerControlled(int weaponIndex) const
{
    ShipWeaponStatusMap::const_iterator const it = m_shipWeaponStatusMap.find(weaponIndex);
    return it != m_shipWeaponStatusMap.end() && it->second.playerControlled;
}

// points the turret of the weapon: the angles are clamped to the arc of the chassis turret table (unless the turret turns a full circle)
// remembered in the weapon status and applied to the turret object (yaw) and to the object that carries the guns (pitch)
void ShipObject::orientShipTurret(int weaponIndex, float &yaw, float &pitch)
{
    Transform hardpointTransform;
    Object *const turret = getShipObjectAttachments().getFirstAttachedObjectForWeapon(weaponIndex, hardpointTransform);
    if (!turret)
        return;

    const uint32_t chassis = getChassisType();
    const float minYaw = ShipTurretManager::getTurretMinYaw(chassis, weaponIndex);
    const float maxYaw = ShipTurretManager::getTurretMaxYaw(chassis, weaponIndex);
    const float minPitch = ShipTurretManager::getTurretMinPitch(chassis, weaponIndex);
    const float maxPitch = ShipTurretManager::getTurretMaxPitch(chassis, weaponIndex);

    if (r(r(static_cast<double>(maxYaw) - static_cast<double>(minYaw)) + 0.001) < static_cast<double>(SharedMath::PI_TIMES_2))
    {
        // compared with the minimum, then with the maximum: an unordered (NaN) angle is kept
        if (yaw < minYaw)
            yaw = minYaw;
        else if (maxYaw < yaw)
            yaw = maxYaw;
    }
    if (r(r(static_cast<double>(maxPitch) - static_cast<double>(minPitch)) + 0.001) < static_cast<double>(SharedMath::PI_TIMES_2))
    {
        // compared with the minimum, then with the maximum: an unordered (NaN) angle is kept
        if (pitch < minPitch)
            pitch = minPitch;
        else if (maxPitch < pitch)
            pitch = maxPitch;
    }

    ShipWeaponStatus &status = m_shipWeaponStatusMap[weaponIndex];
    status.turretOrientationSet = true;
    status.turretYaw = yaw;
    status.turretPitch = pitch;

    Object &muzzle = getShipTurretMuzzle(*turret);
    Transform turretTransform(hardpointTransform);
    turretTransform.yaw_l(yaw);
    if (turret == &muzzle)
    {
        turretTransform.pitch_l(pitch);
        turret->setTransform_o2p(turretTransform);
    }
    else
    {
        turret->setTransform_o2p(turretTransform);
        Transform muzzleTransform;
        if (turret->getAppearance())
            turret->getAppearance()->findHardpoint(ConstCharCrcString("turretpitch1"), muzzleTransform);
        muzzleTransform.pitch_l(pitch);
        muzzle.setTransform_o2p(muzzleTransform);
    }
}

// the yaw / pitch that points the (default oriented) turret hardpoint at a world position
bool ShipObject::getTurretYawAndPitchTo(int weaponIndex, const Vector &targetPosition_w, float &yaw, float &pitch) const
{
    if (!isTurret(weaponIndex))
        return false;
    Transform hardpointTransform;
    const Object *const weaponObject = getShipObjectAttachments().getFirstAttachedObjectForWeapon(weaponIndex, hardpointTransform);
    if (!weaponObject)
        return false;

    Transform defaultTransform_o2w;
    defaultTransform_o2w.multiply(weaponObject->getAttachedTo()->getTransform_o2w(), hardpointTransform);
    const Transform::matrix_t &m = defaultTransform_o2w.getMatrix();

    const double dx = r(static_cast<double>(targetPosition_w.x) - static_cast<double>(m[0][3]));
    const double dy = r(static_cast<double>(targetPosition_w.y) - static_cast<double>(m[1][3]));
    const double dz = r(static_cast<double>(targetPosition_w.z) - static_cast<double>(m[2][3]));
    // the object space position, the way evaluates it: every component is (m2i * dz + m1i * dy) + m0i * dx; x and the
    // vertical component are stored as floats, z stays in the register
    const float xo = static_cast<float>(r(r(r(static_cast<double>(m[2][0]) * dz) + r(static_cast<double>(m[1][0]) * dy)) + r(static_cast<double>(m[0][0]) * dx)));
    const float yo = static_cast<float>(r(r(r(static_cast<double>(m[2][1]) * dz) + r(static_cast<double>(m[1][1]) * dy)) + r(static_cast<double>(m[0][1]) * dx)));
    const double zo = r(r(r(static_cast<double>(m[2][2]) * dz) + r(static_cast<double>(m[1][2]) * dy)) + r(static_cast<double>(m[0][2]) * dx));

    // fpatan on the register operands: atan2(x, z) and atan2(-y, sqrt(z * z + x * x))
    yaw = x87Atan2(static_cast<double>(xo), zo);
    pitch = x87Atan2(-static_cast<double>(yo), r(std::sqrt(r(r(zo * zo) + r(static_cast<double>(xo) * static_cast<double>(xo))))));
    return true;
}

void ShipObject::orientShipTurret(int weaponIndex, const Vector &targetPosition_w)
{
    float yaw = 0.0f;
    float pitch = 0.0f;
    if (getTurretYawAndPitchTo(weaponIndex, targetPosition_w, yaw, pitch))
        orientShipTurret(weaponIndex, yaw, pitch);
}

// the zone map display objects of the cockpit cell (the hardpoints "display1" and "display2" of the appearance; each gets a slowly
// rotating zone map in the "cockpit" cell, the second one rotating the other way).  The zone map object (ZoneMapObject, src/client/game/spaceVisuals) is
// created through the attachZoneMapObject hook.
void ShipObject::attachDisplayObjects()
{
    PortalProperty *const portalProperty = static_cast<PortalProperty *>(getPortalProperty());
    if (!portalProperty || !getAppearance())
        return;
    static const char *const displayHardpoints[2] = {"display1", "display2"};
    float dynamicDirection = 1.0f;
    for (int i = 0; i < 2; ++i)
    {
        Transform transform_o;
        if (!getAppearance()->findHardpoint(ConstCharCrcString(displayHardpoints[i]), transform_o))
            continue;
        const std::vector<const char *> &cellNames = portalProperty->getCellNames();
        for (std::vector<const char *>::const_iterator ci = cellNames.begin(); ci != cellNames.end(); ++ci)
        {
            if (std::strncmp(*ci, "cockpit", 8) == 0 && portalProperty->getCell(*ci))
            {
                ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
                if (h.attachZoneMapObject)
                {
                    h.attachZoneMapObject(*this, *portalProperty->getCell(*ci), transform_o, dynamicDirection);
                }
                else
                {
                    ShipObjectExternals::unimplemented("ZoneMapObject cockpit display (constructor attachDisplayObjects)");
                    return;
                }
                dynamicDirection *= -1.0f;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// firing

bool ShipObject::hasAmmoForAShot(int weaponIndex) const
{
    if (-1 < weaponIndex && weaponIndex < cms_numWeaponIndices)
    {
        const int slot = weaponIndex + ShipChassisSlotType::SCST_weapon_first;
        if (getComponentCrc(slot) != 0)
        {
            if (ShipComponentWeaponManager::isAmmoConsuming(getComponentCrc(slot)))
                return 0 < getWeaponAmmoCurrent(slot);
            return true;
        }
    }
    return false;
}

// fires the weapon (all weapons for a negative index).  Returns false when nothing was fired because of the ship state or a failed
// check, true when the refire timer was not yet due or the weapon fired.
bool ShipObject::fireWeapon(int weaponIndex)
{
    if (hasCondition(C_docking))
        return false;

    Controller *const controller = getController();
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (controller && h.controllerIsPlayerShipController && h.controllerIsPlayerShipController(*controller))
    {
        if (h.playerShipControllerIsInputStateLocked && h.playerShipControllerIsInputStateLocked(*controller))
            return false;
        // a ship with wings that are not open cannot fire (except countermeasures): the open wings command is sent at most every 2 seconds
        if (!isCountermeasure(weaponIndex) && hasWings() && !hasCondition(C_wingsOpened))
        {
            const uint32_t now = static_cast<uint32_t>(Clock::timeMs());
            if (now < s_lastOpenWingsTimeMs || static_cast<uint32_t>(s_lastOpenWingsTimeMs + 2000u) < now)
            {
                s_lastOpenWingsTimeMs = now;
                static const uint32_t hash_openWings = Crc::normalizeAndCalculate("openWings");
                if (Game::getSinglePlayer())
                    setCondition(C_wingsOpened);
                else if (ClientObjectExternals::hooks().enqueueCommand)
                    ClientObjectExternals::hooks().enqueueCommand(hash_openWings, NetworkId(), Unicode::String());
                else
                    ShipObjectExternals::unimplemented("ClientCommandQueue::enqueueCommand for the openWings command");
                return false;
            }
            return false;
        }
    }

    if (weaponIndex < 0)
    {
        for (int i = 0; i < cms_numWeaponIndices; ++i)
            fireWeapon(i);
        return false;
    }
    if (99 < weaponIndex)
        return false;

    const int slot = weaponIndex + ShipChassisSlotType::SCST_weapon_first;
    const float refireRate = getWeaponActualRefireRate(slot);
    if (refireRate <= 0.0f)
        return false;

    ShipTimer &refireTimer = m_shipWeaponStatusMap[weaponIndex].refireTimer;
    if (refireTimer.getElapsedTime() < refireTimer.getExpireTime())
        return true;

    const float energyRequired = getWeaponActualEnergyPerShot(slot);
    const float energyAvailable = getCapacitorEnergyCurrent();

    // for failures only a short wait (half a second less than the refire time) is imposed
    {
        const float a = static_cast<float>(r(static_cast<double>(refireTimer.getExpireTime()) - 0.5));
        refireTimer.setElapsedTime(a <= 0.0f ? 0.0f : a);
    }

    if (isComponentDisabled(slot))
    {
        sendFailMessage("wpn_fire_fail_disabled");
        playNegativeSound();
        return false;
    }
    if (energyRequired > energyAvailable)
    {
        playNegativeSound();
        return false;
    }

    const uint32_t componentCrc = getComponentCrc(slot);
    if (ShipComponentWeaponManager::isAmmoConsuming(componentCrc) && getWeaponAmmoCurrent(slot) < 1)
    {
        sendFailMessage("wpn_fire_fail_ammo");
        playNegativeSound();
        return false;
    }

    if (ShipComponentWeaponManager::isMissile(componentCrc))
    {
        CreatureObject *const player = Game::getPlayerCreature();
        Object *const target = player ? player->getLookAtTarget().getObject() : 0;
        if (!target)
        {
            sendFailMessage("wpn_fire_fail_missile_target");
            playNegativeSound();
            return false;
        }
        if (target == this)
        {
            sendFailMessage("wpn_fire_fail_missile_self");
            playNegativeSound();
            return false;
        }
        const float range = getWeaponRange(weaponIndex);
        const Transform &mine = getTransform_o2w();
        const Transform &theirs = target->getTransform_o2w();
        // dz is stored to a float, dy / dx stay in registers; ((dx * dx + dy * dy) + dz * dz) <= range * range
        const double dz = static_cast<float>(r(static_cast<double>(theirs.getMatrix()[2][3]) - mine.getMatrix()[2][3]));
        const double dy = r(static_cast<double>(theirs.getMatrix()[1][3]) - mine.getMatrix()[1][3]);
        const double dx = r(static_cast<double>(theirs.getMatrix()[0][3]) - mine.getMatrix()[0][3]);
        const double distanceSquared = r(r(r(dx * dx) + r(dy * dy)) + r(dz * dz));
        if (distanceSquared <= r(static_cast<double>(range) * range))
        {
            if (!m_missleUpdateData[weaponIndex].acquired)
            {
                sendFailMessage("wpn_fire_fail_missile_acquire");
                playNegativeSound();
                return false;
            }
        }
        else
        {
            sendFailMessage("wpn_fire_fail_missile_range");
            playNegativeSound();
            return false;
        }
    }

    const float timeToLive = computeWeaponProjectileTimeToLive(weaponIndex);
    const float speed = getWeaponProjectileSpeed(weaponIndex);
    const int projectileIndex = getProjectileIndexForWeapon(weaponIndex);
    if (timeToLive <= 0.0f)
    {
        Warning("ShipObject weapon [%d] has invalid projectile time to live.", weaponIndex);
        return true;
    }
    refireTimer.reset();
    ShipObjectExternals::Hooks &hooks = ShipObjectExternals::hooks();
    if (hooks.createClientProjectile)
        hooks.createClientProjectile(*this, weaponIndex, projectileIndex, speed, timeToLive);   // ProjectileManager::createClientProjectile
    else
        ShipObjectExternals::unimplemented("ProjectileManager::createClientProjectile");
    return true;
}

// a component crc changed: the attachments of the slot are rebuilt, then the listeners hear about it
void ShipObject::componentCrcOnSet(const int &key, const uint32_t & /*oldValue*/, const uint32_t & /*value*/)
{
    updateComponentAttachment(key);
    emitMessage<Messages::ComponentsChanged>(*this);
}

void ShipObject::componentCrcOnInsert(const int &key, const uint32_t & /*value*/)
{
    updateComponentAttachment(key);
    emitMessage<Messages::ComponentsChanged>(*this);
}

void ShipObject::componentCrcOnErase(const int &key, const uint32_t & /*value*/)
{
    updateComponentAttachment(key);
    emitMessage<Messages::ComponentsChanged>(*this);
}

void ShipObject::onLocalProjectileFired(int weaponIndex)
{
    Transform hardpointTransform;
    Object *const weaponObject = getShipObjectAttachments().getFirstAttachedObjectForWeapon(weaponIndex, hardpointTransform);
    if (weaponObject)
    {
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        if (h.shipWeaponBarrelFired)
            h.shipWeaponBarrelFired(*weaponObject);   // recoil of the barrel dynamics of the object tree
        else
            ShipObjectExternals::unimplemented("ShipWeaponBarrelDynamics::onFired on the weapon object tree");
    }
}

void ShipObject::onRemoteProjectileFired(int weaponIndex, const Vector &endPosition_w)
{
    if (isTurret(weaponIndex))
        orientShipTurret(weaponIndex, endPosition_w);   // snap to the orientation for firing
    onLocalProjectileFired(weaponIndex);
}

void ShipObject::onWeaponHitTarget(int weaponIndex, const CachedNetworkId &target)
{
    if (isTurret(weaponIndex))
        m_shipWeaponStatusMap[weaponIndex].turretTarget = target;
}

bool ShipObject::getWeaponRefireTimeRemaining(int weaponIndex, float &remaining, float &totalExpireTime) const
{
    if (-1 < weaponIndex && weaponIndex < cms_numWeaponIndices)
    {
        ShipWeaponStatusMap::const_iterator const it = m_shipWeaponStatusMap.find(weaponIndex);
        if (it != m_shipWeaponStatusMap.end())
        {
            remaining = -(it->second.refireTimer.getElapsedTime() - it->second.refireTimer.getExpireTime());
            totalExpireTime = it->second.refireTimer.getExpireTime();
            return true;
        }
    }
    return false;
}

float ShipObject::getMaxProjectileWeaponRange() const
{
    float result = 0.0f;
    for (int i = 0; i < cms_numWeaponIndices; ++i)
    {
        const float range = getWeaponRange(i);
        result = (range <= result) ? result : range;
    }
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// intercept / lead

// the world velocity of the ship (the controller velocity, else the forward axis times the current speed)
Vector ShipObject::getShipVelocity_w() const
{
    const Controller *const controller = getController();
    if (controller)
    {
        Vector velocity(0.0f, 0.0f, 0.0f);
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        if (h.controllerGetVelocity_p && h.controllerGetVelocity_p(*controller, velocity))
            return velocity;
        ShipObjectExternals::unimplemented("ShipController::getVelocity_p");
        return velocity;
    }
    const Transform::matrix_t &m = getTransform_o2w().getMatrix();
    const float speed = getCurrentSpeed();
    return Vector(static_cast<float>(r(static_cast<double>(m[0][2]) * speed)), static_cast<float>(r(static_cast<double>(m[1][2]) * speed)),
                  static_cast<float>(r(static_cast<double>(m[2][2]) * speed)));
}

// the position of the ship after `time` seconds: the controller's predicted server transform plus velocity * time
Vector ShipObject::getInterceptPosition_w(float timeElapsed) const
{
    const Controller *const controller = getController();
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (controller && h.controllerIsShipController && h.controllerIsShipController(*controller) && 0.0f < timeElapsed)
    {
        Vector velocity(0.0f, 0.0f, 0.0f);
        Transform predicted;
        if (h.controllerGetVelocity_p && h.controllerGetVelocity_p(*controller, velocity) && h.controllerGetServerPredictedTransform_o2w &&
            h.controllerGetServerPredictedTransform_o2w(*controller, predicted))
        {
            const Vector position = predicted.getPosition_p();
            return Vector(static_cast<float>(r(static_cast<double>(position.x) + static_cast<float>(r(static_cast<double>(timeElapsed) * velocity.x)))),
                          static_cast<float>(r(static_cast<double>(position.y) + static_cast<float>(r(static_cast<double>(timeElapsed) * velocity.y)))),
                          static_cast<float>(r(static_cast<double>(position.z) + static_cast<float>(r(static_cast<double>(timeElapsed) * velocity.z)))));
        }
        ShipObjectExternals::unimplemented("ShipController::getServerPredictedTransform_o2w");
    }
    const Vector velocity = getShipVelocity_w();
    const Vector position = getTransform_o2w().getPosition_p();
    // time * velocity is stored to floats before it is added to the position
    return Vector(static_cast<float>(r(static_cast<double>(position.x) + static_cast<float>(r(static_cast<double>(timeElapsed) * velocity.x)))),
                  static_cast<float>(r(static_cast<double>(position.y) + static_cast<float>(r(static_cast<double>(timeElapsed) * velocity.y)))),
                  static_cast<float>(r(static_cast<double>(position.z) + static_cast<float>(r(static_cast<double>(timeElapsed) * velocity.z)))));
}

// where the target is: its intercept position, pushed out to the targeted component when the player targets one
Vector ShipObject::getTargetInterceptPosition_w(float frameTime, const TangibleObject &targetObject)
{
    ClientObject *const clientObject = const_cast<TangibleObject &>(targetObject).asClientObject();
    const ShipObject *const targetShip = clientObject ? clientObject->asShipObject() : 0;
    if (!targetShip)
    {
        const Transform &t = targetObject.getTransform_o2w();
        return Vector(t.getMatrix()[0][3], t.getMatrix()[1][3], t.getMatrix()[2][3]);
    }

    Vector position = targetShip->getInterceptPosition_w(frameTime);
    CreatureObject *const player = Game::getPlayerCreature();
    const CachedNetworkId &playerTarget = player ? player->getLookAtTarget() : invalidCachedNetworkId();
    const int playerTargetSlot = player ? player->getLookAtTargetFlags() : static_cast<int>(ShipChassisSlotType::SCST_num_types);
    if (targetObject.getNetworkId() == playerTarget.getNetworkId() && playerTargetSlot != ShipChassisSlotType::SCST_num_types)
    {
        Vector componentPosition_o(0.0f, 0.0f, 0.0f);
        if (targetShip->getShipObjectAttachments().getFirstComponentPosition_o(playerTargetSlot, componentPosition_o))
        {
            // every row is (z * mi2 + y * mi1) + x * mi0; the z row is stored to a float before it is added
            const Transform::matrix_t &m = targetShip->getTransform_o2w().getMatrix();
            const double cx = componentPosition_o.x, cy = componentPosition_o.y, cz = componentPosition_o.z;
            const double rowX = r(r(r(cz * m[0][2]) + r(cy * m[0][1])) + r(cx * m[0][0]));
            const double rowY = r(r(r(cz * m[1][2]) + r(cy * m[1][1])) + r(cx * m[1][0]));
            const float rowZ = static_cast<float>(r(r(r(cz * m[2][2]) + r(cy * m[2][1])) + r(cx * m[2][0])));
            position.x = static_cast<float>(r(rowX + static_cast<double>(position.x)));
            position.y = static_cast<float>(r(static_cast<double>(position.y) + rowY));
            position.z = static_cast<float>(r(static_cast<double>(position.z) + static_cast<double>(rowZ)));
        }
    }
    return position;
}

// the time of flight of a projectile at constant speed hitting a target that moves at constant velocity (the quadratic of the intercept problem)
// the quadratic is only used when the projectile speed is within 0.001 of the target speed (the original's test), else distance / projectile speed
double ShipObject::getTargetLeadTimeOfFlight(const Vector &headingTargetToPlayer, const Vector &targetHeading, float distanceToTarget, float projectileSpeed, float lookAtShipSpeed)
{
    // the original only solves the intercept quadratic when the ship speed is within 0.001 of the projectile speed (both bounds inclusive)
    if (r(static_cast<double>(projectileSpeed) - 0.001f) <= static_cast<double>(lookAtShipSpeed) && static_cast<double>(lookAtShipSpeed) <= r(static_cast<double>(0.001f) + static_cast<double>(projectileSpeed)))
    {
        const double cosGamma = r(r(r(static_cast<double>(headingTargetToPlayer.z) * targetHeading.z) + r(static_cast<double>(headingTargetToPlayer.y) * targetHeading.y)) +
                                  r(static_cast<double>(headingTargetToPlayer.x) * targetHeading.x));
        const double shipSquared = r(static_cast<double>(lookAtShipSpeed) * lookAtShipSpeed);
        const double diff = r(r(static_cast<double>(projectileSpeed) * projectileSpeed) - shipSquared);
        const float oo = static_cast<float>(r(r(1.0 / r(diff + diff)) * static_cast<double>(distanceToTarget)));
        const float neg2SCosGamma = static_cast<float>(r(r(cosGamma * static_cast<double>(lookAtShipSpeed)) * -2.0));
        const double terms = r(diff + r(r(cosGamma * cosGamma) * shipSquared));
        if (0.0 < terms)
        {
            const double root = r(std::sqrt(terms)) * 2.0;
            const float solutionA = static_cast<float>(r(r(static_cast<double>(neg2SCosGamma) - root) * static_cast<double>(oo)));
            const float solutionB = static_cast<float>(r(r(root + static_cast<double>(neg2SCosGamma)) * static_cast<double>(oo)));
            if (0.0f < solutionA || 0.0f < solutionB)
            {
                const float best = (solutionA < solutionB) ? solutionB : solutionA;
                if (best > 0.0f || best != best)
                    return best;
            }
        }
    }
    // distance / speed: the original returns the quotient on the x87 stack without storing it, so it keeps the precision of the control word
    return r(static_cast<double>(distanceToTarget) / static_cast<double>(projectileSpeed));
}

// where to aim to hit a moving target ship (the intercept position when the lead cannot be computed)
bool ShipObject::getTargetLeadPosition_w(Vector &targetPosition_w, const Object &lookAtObject) const
{
    ClientObject *const lookAtClient = const_cast<Object &>(lookAtObject).asClientObject();
    TangibleObject *const lookAtTangible = lookAtClient ? lookAtClient->asTangibleObject() : 0;
    if (&lookAtObject == this || !lookAtTangible)
        return false;

    const float frameTime = Clock::frameTime();
    ShipObject *const lookAtShip = lookAtTangible->asShipObject();
    if (lookAtShip)
    {
        const Vector velocity = lookAtShip->getShipVelocity_w();
        const float speed = velocity.approximateMagnitude();
        if (FLT_MIN < speed)
        {
            const Vector targetPosition = getTargetInterceptPosition_w(frameTime, *lookAtShip);
            const Vector myPosition = getInterceptPosition_w(frameTime);
            const double ddx = r(static_cast<double>(targetPosition.x) - myPosition.x);
            const double ddy = r(static_cast<double>(targetPosition.y) - myPosition.y);
            const double ddz = r(static_cast<double>(targetPosition.z) - myPosition.z);
            const float distance = static_cast<float>(r(std::sqrt(r(r(r(ddx * ddx) + r(ddy * ddy)) + r(ddz * ddz)))));

            int weaponIndex = -1;
            bool haveWeapon = true;
            if (getPlayerPilotedShip() == this)
            {
                ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
                if (h.getWeaponIndexFromCurrentGroup)
                    weaponIndex = h.getWeaponIndexFromCurrentGroup(0);
                else
                {
                    ShipObjectExternals::unimplemented("ShipWeaponGroupManager::getWeaponIndexFromCurrentGroup");
                    haveWeapon = false;
                }
            }
            else
            {
                CreatureObject *const player = Game::getPlayerCreature();
                const int seat = player ? player->getSeatType() : 0;
                if (player && 4 <= seat && seat <= 11)
                    weaponIndex = seat - 4;   // ShipStation::getWeaponIndexForGunnerStation
                else
                    haveWeapon = false;
            }

            if (haveWeapon && -1 < weaponIndex && weaponIndex < cms_numWeaponIndices)
            {
                const float projectileSpeed = getWeaponProjectileSpeed(weaponIndex);
                const double reach = r(static_cast<double>(computeWeaponProjectileTimeToLive(weaponIndex)) * static_cast<double>(projectileSpeed));
                if (static_cast<double>(distance) <= reach && FLT_MIN < distance)
                {
                    Vector direction = lookAtShip->getShipVelocity_w();
                    if (direction.approximateNormalize())
                    {
                        // the lead is computed for speed < -0.001 or speed > 0.001
                        // (an unordered speed passes the first test)
                        if (!(-0.001f <= projectileSpeed) || 0.001f < projectileSpeed)
                        {
                            Vector heading(static_cast<float>(r(static_cast<double>(myPosition.x) - targetPosition.x)), static_cast<float>(r(static_cast<double>(myPosition.y) - targetPosition.y)),
                                           static_cast<float>(r(static_cast<double>(myPosition.z) - targetPosition.z)));
                            if (heading.approximateNormalize())
                            {
                                const double tof = getTargetLeadTimeOfFlight(heading, direction, distance, projectileSpeed, speed);
                                // x adds the register product, the y and z products are stored to floats first
                                const double scale = r(tof * static_cast<double>(speed));
                                targetPosition_w.x = static_cast<float>(r(static_cast<double>(targetPosition.x) + r(static_cast<double>(direction.x) * scale)));
                                targetPosition_w.y = static_cast<float>(r(static_cast<double>(targetPosition.y) + static_cast<float>(r(static_cast<double>(direction.y) * scale))));
                                targetPosition_w.z = static_cast<float>(r(static_cast<double>(targetPosition.z) + static_cast<float>(r(static_cast<double>(direction.z) * scale))));
                                return true;
                            }
                        }
                    }
                }
            }
        }
    }

    targetPosition_w = getTargetInterceptPosition_w(frameTime, *lookAtTangible);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// look at target

// the pilot's request to target a ship (the player's ship tells its controller, drops the acquired missile target and takes the
// target locally right away)
void ShipObject::setPilotLookAtTarget(const NetworkId &id)
{
    if (getPlayerPilotedShip() == this && getController())
    {
        lastLookAtTargetRequest() = id;
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        if (h.controllerSetLookAtTarget)
            h.controllerSetLookAtTarget(*getController(), id);
        else
            ShipObjectExternals::unimplemented("ShipController::setLookAtTarget");
    }

    if (m_hasTargetAcquired)
    {
        m_hasTargetAcquiring = false;
        m_hasTargetAcquired = false;
        emitMessage<Messages::TargetAcquisition>(*this);
    }

    setPilotLookAtTargetSlot(ShipChassisSlotType::SCST_num_types);   // a new ship target never keeps a component target

    m_pilotLookAtTarget.set(CachedNetworkId(id));

    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    m_missileGroup = h.getCurrentWeaponGroup ? h.getCurrentWeaponGroup(1) : -1;
    m_missileSlot = -1;
    resetMissileAcquisitionTimers();
}

// LookAtTargetChanged callback
void ShipObject::Callbacks::LookAtTargetChanged::modified(ShipObject &target, const CachedNetworkId &oldValue, const CachedNetworkId &value, bool /*isLocal*/) const
{
    if (&target == getPlayerPilotedShip())
    {
        if (lastLookAtTargetRequest().getNetworkId() == value.getNetworkId())
        {
            if (value.getObject() == &target)
            {
                enableTargetAppearanceFromObjectId(&target, value, false, ShipChassisSlotType::SCST_num_types);
                enableTargetAppearanceFromObjectId(&target, oldValue, false, ShipChassisSlotType::SCST_num_types);
            }
            else
            {
                enableTargetAppearanceFromObjectId(&target, value, true, static_cast<int>(target.getPilotLookAtTargetSlot()));
                enableTargetAppearanceFromObjectId(&target, oldValue, false, ShipChassisSlotType::SCST_num_types);
            }
            emitMessage<Messages::LookAtTargetChanged>(target);
        }
    }

    // update the list of ships that target the player's ship
    ShipObject *const playerShip = getPlayerContainingShip();
    if (playerShip)
    {
        ShipVector &list = ShipObject::shipsTargetingPlayerMutable();
        if (oldValue.getNetworkId() == playerShip->getNetworkId())
            list.erase(std::remove(list.begin(), list.end(), &target), list.end());
        if (value.getNetworkId() == playerShip->getNetworkId())
            list.push_back(&target);
    }
    else
        ShipObject::shipsTargetingPlayerMutable().clear();
}

// the target blip of the ship the player's own ship targets
void ShipObject::enableTargetAppearanceFromObjectId(const TangibleObject *instigator, const CachedNetworkId &objectid, bool enabled, int targetSlot)
{
    ShipObject *const playerShip = getPlayerContainingShip();
    if (instigator && instigator == playerShip)
    {
        Object *const object = objectid.getObject();
        ClientObject *const client = object ? object->asClientObject() : 0;
        ShipObject *const ship = client ? client->asShipObject() : 0;
        if (ship)
        {
            ship->getShipObjectEffects().setTargetAppearanceSlot(targetSlot);
            ship->getShipObjectEffects().setTargetAppearanceActive(enabled);
            ship->getShipObjectEffects().setTargetAcquiredActive(false);
            ship->getShipObjectEffects().setTargetAcquiringActive(false, 0.0f);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// missiles

bool ShipObject::isMissile(int weaponIndex) const
{
    if (-1 < weaponIndex && weaponIndex < cms_numWeaponIndices)
    {
        const uint32_t crc = getComponentCrc(weaponIndex + ShipChassisSlotType::SCST_weapon_first);
        if (crc != 0)
            return ShipComponentWeaponManager::isMissile(crc);
    }
    return false;
}

// the missile type of the weapon group the local player controls (-1 for a passenger ship of the player)
int ShipObject::getCurrentMissileTypeId() const
{
    if (getPlayerPilotedShip() == this)
    {
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        if (h.getMissileTypeIdFromCurrentGroup)
            return h.getMissileTypeIdFromCurrentGroup();
        ShipObjectExternals::unimplemented("ShipWeaponGroupManager::getMissileTypeIdFromCurrentGroup");
        return -1;
    }
    if (getPlayerContainingShip() == this)
        return -1;
    return findFirstUsableMissileWeaponId();
}

int ShipObject::findFirstUsableMissileWeaponId() const
{
    for (int i = 0; i < cms_numWeaponIndices; ++i)
        if (isMissile(i))
            return getWeaponAmmoType(i + ShipChassisSlotType::SCST_weapon_first);
    return -1;
}

int ShipObject::findFirstUsableMissileWeaponIndex() const
{
    int i = 0;
    for (; i < cms_numWeaponIndices; ++i)
        if (isMissile(i))
            return i;
    return i;
}

// every missile weapon starts a new acquisition countdown
void ShipObject::resetMissileAcquisitionTimers()
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    for (int i = 0; i < cms_numWeaponIndices; ++i)
    {
        if (!isMissile(i))
            continue;
        const int missileTypeId = getWeaponAmmoType(i + ShipChassisSlotType::SCST_weapon_first);
        float expire = FLT_MAX;   // 3.4028235e+38
        if (missileTypeId != -1)
        {
            if (h.missileGetAcquisitionTime)
                expire = h.missileGetAcquisitionTime(missileTypeId);
            else
                ShipObjectExternals::unimplemented("MissileManager::getTargetAcquisitionSeconds");
        }
        m_missleUpdateData[i].missileTargetAcquisitionTimer.setExpireTime(expire);
        m_missleUpdateData[i].missileTargetAcquisitionTimer.reset();
    }
}

// the alarm of an incoming missile for the player's ship
void ShipObject::onCreateMissileMessage(const NetworkId &missileTarget)
{
    ShipObject *const playerShip = getPlayerContainingShip();
    if (playerShip && playerShip->getNetworkId() == getNetworkId() && getNetworkId() == missileTarget)
    {
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        if (h.playSound)
            h.playSound("sound/cbt_msl_alarm_incoming.snd");
        else
            ShipObjectExternals::unimplemented("Audio::playSound");
    }
}

float ShipObject::getTimeUntilMissileTargetAcquisition() const
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    int weaponIndex = 0;
    if (h.getWeaponIndexFromCurrentGroup)
        weaponIndex = h.getWeaponIndexFromCurrentGroup(1);   // 1 = GT_Missile
    else
        ShipObjectExternals::unimplemented("ShipWeaponGroupManager::getWeaponIndexFromCurrentGroup");
    if (isMissile(weaponIndex))
    {
        const ShipTimer &timer = m_missleUpdateData[weaponIndex].missileTargetAcquisitionTimer;
        return -(timer.getElapsedTime() - timer.getExpireTime());
    }
    return 0.0f;
}

// the refire timers of all 100 weapons run, and the missile acquisition is updated for each of them (only for the ship the player is in)
void ShipObject::updateMissiles(float elapsedTime)
{
    if (getPlayerContainingShip() != this)
    {
        // New code, no counterpart in the original: the timers do not run here; their pacing still takes the scheduler's count, so that the first alter in which
        // they run gets that frame as the original's code path does (on the original's code path this returns the time and changes nothing)
        bool ended = true;
        static_cast<void>(m_refireFrames.step(elapsedTime, ended));
        return;
    }
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    Object *const target = m_pilotLookAtTarget.get().getObject();

    // the weapon group manager: current missile weapon index / group
    if (getPlayerPilotedShip() == this)
    {
        if (h.getWeaponIndexFromCurrentGroup == 0 || h.getCurrentWeaponGroup == 0)
            ShipObjectExternals::unimplemented("ShipWeaponGroupManager: missile weapon group of the player's ship");
    }
    const int currentMissileIndex = h.getWeaponIndexFromCurrentGroup ? h.getWeaponIndexFromCurrentGroup(1) : -1;
    const int currentMissileGroup = h.getCurrentWeaponGroup ? h.getCurrentWeaponGroup(1) : -1;
    const int currentMissileSlot = static_cast<int>(getPilotLookAtTargetSlot());
    if (m_missileGroup != currentMissileGroup || m_missileSlot != currentMissileSlot)
    {
        resetMissileAcquisitionTimers();
        m_missileGroup = currentMissileGroup;
        m_missileSlot = currentMissileSlot;
    }

    m_hasMissiles = false;
    m_hasTargetAcquiring = false;
    m_hasTargetAcquired = false;

    const float refireTime = refireTimerTime(elapsedTime);
    for (int weaponIndex = 0; weaponIndex < cms_numWeaponIndices; ++weaponIndex)
    {
        const bool ready = advanceRefireTimer(weaponIndex, refireTime);
        updateTargetAcquisition(target, elapsedTime, weaponIndex, currentMissileIndex == weaponIndex, ready);
    }
}

// New code, no counterpart in the original: the time the refire timers get in this alter.  The original's updateMissiles adds the alter time, and fireWeapon resets a timer
// to 0 when it fires (the time past the refire time is lost), so a weapon's period is a whole number of frames and would shorten at a higher frame rate.  With
// the original's pacing emulated (HighFrameRate.h) the timers count the frames of that pacing as the DataTransform timers do (OriginalSchedulerFrames: the
// scheduler's 33 ms of every one that ended since the last alter), so the weapons fire on the original's frames; otherwise this is the alter time, as in the
// original.  The missile acquisition keeps the alter time (it is not reset by a shot).
float ShipObject::refireTimerTime(float elapsedTime)
{
    bool ended = true;
    return m_refireFrames.step(elapsedTime, ended);
}

// the refire timer of the weapon `weaponIndex` (part): ready to fire when its time reaches its expire time
bool ShipObject::advanceRefireTimer(int weaponIndex, float refireTime)
{
    ShipWeaponStatus &status = m_shipWeaponStatusMap[weaponIndex];
    const float refire = getWeaponActualRefireRate(weaponIndex + ShipChassisSlotType::SCST_weapon_first);
    // expire = refire + 0.1f (float constant, biased so the server expires first) and time += elapsed are both
    // stored as floats but compared at the precision of the x87 registers
    const double expire = r(static_cast<double>(refire) + static_cast<double>(0.1f));
    const double time = r(static_cast<double>(refireTime) + static_cast<double>(status.refireTimer.getElapsedTime()));
    status.refireTimer.setExpireTime(static_cast<float>(expire));
    status.refireTimer.setElapsedTime(static_cast<float>(time));
    return time >= expire;   // an unordered compare (a NaN) is not ready
}

bool ShipObject::stepRefireTimerForTesting(int weaponIndex, float elapsedTime)
{
    return advanceRefireTimer(weaponIndex, refireTimerTime(elapsedTime));
}

void ShipObject::resetRefireTimerForTesting(int weaponIndex)
{
    m_shipWeaponStatusMap[weaponIndex].refireTimer.reset();   // fireWeapon after a shot
}

// per weapon missile lock state: is the target inside the lock cone of the missile type and within range; the acquiring countdown runs while it is
void ShipObject::updateTargetAcquisition(const Object *target, float elapsedTime, int weaponIndex, bool isCurrentWeapon, bool isReadyToFire)
{
    if (weaponIndex < 0 && 99 < weaponIndex)   // sic: the original's range test can never be true
        return;

    ShipMissileUpdate &missile = m_missleUpdateData[weaponIndex];
    const bool hadAcquired = missile.acquired;
    const bool hadAcquiring = missile.acquiring;
    int missileTypeId = -1;
    missile.hasMissiles = false;
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();

    ClientObject *client = 0;
    TangibleObject *tangible = 0;
    bool attackable = true;
    if (target)
    {
        client = const_cast<Object *>(target)->asClientObject();
        if (client)
        {
            tangible = client->asTangibleObject();
            if (tangible)
                attackable = tangible->isAttackable();
        }
    }
    if (client)
    {
        ShipObject *const targetShip = client->asShipObject();
        if (targetShip && targetShip->isCapitalShip() && m_pilotLookAtTargetSlot.get() == ShipChassisSlotType::SCST_num_types)
            attackable = false;   // missiles can only be launched at components of capital ships, not at the ship itself
    }

    if (attackable && tangible && target && hasAmmoForAShot(weaponIndex))
    {
        missileTypeId = getWeaponAmmoType(weaponIndex + ShipChassisSlotType::SCST_weapon_first);
        if (missileTypeId != -1)
        {
            missile.hasMissiles = true;

            // for a remote ship the server transform is used for the lock test
            Transform serverTransform;
            const Controller *const controller = getController();
            const bool useServerTransform = controller && h.controllerGetServerTransform_p && h.controllerGetServerTransform_p(*controller, serverTransform);
            const Transform &myTransform = useServerTransform ? serverTransform : getTransform_o2w();

            const Controller *const targetController = const_cast<Object *>(target)->getController();
            Transform targetServerTransform;
            const bool targetHasServerTransform = targetController && h.controllerGetServerTransform_p && h.controllerGetServerTransform_p(*targetController, targetServerTransform);

            const Vector targetPos_o = inlineRotateTranslate_p2l(myTransform, getTargetInterceptPosition_w(elapsedTime, *tangible), false);
            const bool useRemoteController = m_pilotLookAtTargetSlot.get() == ShipChassisSlotType::SCST_num_types;
            const Vector targetServerPos_o = (useRemoteController && targetHasServerTransform) ? inlineRotateTranslate_p2l(myTransform, targetServerTransform.getPosition_p(), true) : targetPos_o;

            const float distanceToTarget = targetPos_o.approximateMagnitude();
            float minAngle = 6.2831855f;   // PI * 2 (0x40c90fdb)
            if (0.0f < distanceToTarget)
            {
                const float c = static_cast<float>(r(static_cast<double>(targetPos_o.z) / static_cast<double>(distanceToTarget)));   // dot(targetPos_o, unitZ) / distance
                const float angle = static_cast<float>(EnvironmentMath::retailAcos(c));
                minAngle = (angle < minAngle) ? angle : minAngle;
            }
            if (!(targetServerPos_o == targetPos_o))
            {
                const float distanceToServerTarget = targetServerPos_o.approximateMagnitude();
                if (0.0f < distanceToServerTarget)
                {
                    const float c = static_cast<float>(r(static_cast<double>(targetServerPos_o.z) / static_cast<double>(distanceToServerTarget)));
                    const float angle = static_cast<float>(EnvironmentMath::retailAcos(c));
                    minAngle = (angle < minAngle) ? angle : minAngle;
                }
            }

            float coneDegrees = 0.0f;
            if (h.missileGetAcquisitionAngleDegrees)
                coneDegrees = h.missileGetAcquisitionAngleDegrees(missileTypeId);
            else
                ShipObjectExternals::unimplemented("MissileManager::getTargetAcquisitionAngle");
            const double coneRadians = r(r(static_cast<double>(3.1415927f) * static_cast<double>(coneDegrees)) * static_cast<double>(0.0055555557f));   // float constants PI and 1/180
            missile.acquiring = !(coneRadians <= static_cast<double>(minAngle)) && !(getWeaponRange(weaponIndex) < distanceToTarget);
            if (missile.acquiring)
            {
                // an acquired lock stays acquired and its countdown is no longer advanced; otherwise time += elapsed is stored
                // as a float and the register sum is compared with the expire time
                if (!missile.acquired)
                {
                    ShipTimer &timer = missile.missileTargetAcquisitionTimer;
                    const double time = r(static_cast<double>(elapsedTime) + static_cast<double>(timer.getElapsedTime()));
                    timer.setElapsedTime(static_cast<float>(time));
                    missile.acquired = time >= static_cast<double>(timer.getExpireTime()) && isReadyToFire;
                }
            }
            else
                missile.acquired = false;
        }
    }

    if (missile.hasMissiles)
        m_hasMissiles = true;
    else
    {
        missile.acquired = false;
        missile.acquiring = false;
    }

    bool playTargetAcquiredSound = false;
    if (isCurrentWeapon)
    {
        if (missile.acquiring)
            m_hasTargetAcquiring = true;
        if (missile.acquired)
            m_hasTargetAcquired = true;

        // the acquiring / acquired indicators on the ship the pilot targets
        Object *const lookAt = m_pilotLookAtTarget.get().getObject();
        ClientObject *const lookAtClient = lookAt ? lookAt->asClientObject() : 0;
        ShipObject *const targetShip = lookAtClient ? lookAtClient->asShipObject() : 0;
        if (target && static_cast<const Object *>(this) != target && targetShip)
        {
            ShipObject *const playerShip = getPlayerPilotedShip();
            if (playerShip == this)
            {
                if (missile.acquiring != hadAcquiring)
                    targetShip->getShipObjectEffects().setTargetAcquiringActive(missile.acquiring, missile.missileTargetAcquisitionTimer.getExpireTime());
                if (missile.acquired != hadAcquired)
                    targetShip->getShipObjectEffects().setTargetAcquiredActive(missile.acquired);
            }
            else if (playerShip == targetShip)
                playTargetAcquiredSound = missile.acquired;
        }
    }

    // the acquisition state changed: the countdown starts over and the listeners (and for the targeted player ship the sound) are told
    if (missile.acquired != hadAcquired && missileTypeId != -1)
    {
        float expire = 0.0f;
        if (h.missileGetAcquisitionTime)
            expire = h.missileGetAcquisitionTime(missileTypeId);
        else
            ShipObjectExternals::unimplemented("MissileManager::getTargetAcquisitionSeconds");
        missile.missileTargetAcquisitionTimer.setExpireTime(expire);
        missile.missileTargetAcquisitionTimer.reset();
        emitMessage<Messages::TargetAcquisition>(*this);
        if (playTargetAcquiredSound)
        {
            if (h.playSound)
                h.playSound("sound/ui_all_target_enemy.snd");
            else
                ShipObjectExternals::unimplemented("Audio::playSound");
        }
    }
}
