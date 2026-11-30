// ShipObjectUpdate.cpp -- ShipObject: the per frame update (alter), the component attachment bookkeeping and the nebula influence.
//
#include "ShipObject.h"

#include "AlterResult.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "Fatal.h"
#include "Game.h"
#include "Nebula.h"
#include "NebulaManager.h"
#include "ShipChassis.h"
#include "ShipComponentDescriptor.h"
#include "ShipComponentFlags.h"
#include "ShipObjectAttachments.h"
#include "ShipObjectEffects.h"
#include "ShipObjectExternals.h"
#include "WingDynamics.h"
#include "X87Precision.h"

#include <algorithm>

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }

    float clamp01(float v) { return (0.0f <= v) ? (v > 1.0f ? 1.0f : v) : 0.0f; }   // `if (0 <= v) { if (1 < v) v = 1 } else v = 0`

    template <class Message>
    void emitMessage(ShipObject &ship)
    {
        static MessageDispatch::Transceiver<ShipObject &, Message> *const transceiver = new MessageDispatch::Transceiver<ShipObject &, Message>;
        transceiver->emitMessage(ship);
    }

    // Object::setActive on the object and every child object
    void setObjectAndChildrenActive(Object &object, bool active)
    {
        object.setActive(active);
        const int count = object.getNumberOfChildObjects();
        for (int i = 0; i < count; ++i)
        {
            Object *const child = object.getChildObject(i);
            if (child && child->isChildObject())
                setObjectAndChildrenActive(*child, active);
        }
    }
}

void ShipObject::updateAllComponentAttachments()
{
    for (Archive::AutoDeltaMap<int, uint32_t, ShipObject>::const_iterator it = m_componentCrc.begin(); it != m_componentCrc.end(); ++it)
        updateComponentAttachment(it->first);
}

// rebuilds the attachment objects of one slot (nothing happens before the baselines are complete)
void ShipObject::updateComponentAttachment(int chassisSlot)
{
    if (!isInitialized())
        return;

    m_shipObjectAttachments->removeComponentAttachments(chassisSlot);

    if (ShipChassisSlotType::isWeaponChassisSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot)) && getPlayerPilotedShip() == this)
    {
        if (ShipObjectExternals::hooks().resetWeaponGroupDefaultsForShip)
            ShipObjectExternals::hooks().resetWeaponGroupDefaultsForShip(getNetworkId());
        else
            ShipObjectExternals::unimplemented("ShipWeaponGroupManager::resetDefaultsForShip");
    }

    const uint32_t componentCrc = getComponentCrc(chassisSlot);
    if (componentCrc == 0)
    {
        getShipObjectEffects().resetContrails();
        m_oldComponentFlags.erase(chassisSlot);
        return;
    }

    m_oldComponentFlags[chassisSlot] = getComponentFlags(chassisSlot);

    if (ShipChassis::findShipChassisByCrc(getChassisType()) == 0)
    {
        Warning("ShipObject component attached to ship with null chassis");
        return;
    }
    if (ShipComponentDescriptor::findShipComponentDescriptorByCrc(componentCrc) == 0)
    {
        Warning("ShipObject component attachment crc [%u] not valid", componentCrc);
        return;
    }

    if (isComponentDemolished(chassisSlot))
    {
        getShipObjectEffects().resetContrails();   // a demolished component still needs contrail information on its parents
        return;
    }
    m_shipObjectAttachments->updateComponentAttachment(chassisSlot);
}

// reacts to changes of the component flags since the last frame (power effects, newly demolished / repaired components)
void ShipObject::updateComponentStatesForSlot(int chassisSlot, float /*elapsedTime*/)
{
    const int componentFlags = getComponentFlags(chassisSlot);
    const int oldFlags = m_oldComponentFlags[chassisSlot];
    const bool wasDemolished = (oldFlags & ShipComponentFlags::F_demolished) != 0;
    const bool isDemolished = (componentFlags & ShipComponentFlags::F_demolished) != 0;
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();

    if ((oldFlags & ShipComponentFlags::F_disabled) == 0)
    {
        if ((componentFlags & ShipComponentFlags::F_disabled) != 0)   // newly disabled
        {
            if (h.playDisableEffect)
                h.playDisableEffect(*this, chassisSlot);   // ShipComponentPowerEffectsManagerClient::playDisableEffect
            else
                ShipObjectExternals::unimplemented("ShipComponentPowerEffectsManagerClient::playDisableEffect");
        }
    }
    else if ((componentFlags & ShipComponentFlags::F_disabled) == 0)  // no longer disabled
    {
        if (h.playEnableEffect)
            h.playEnableEffect(*this, chassisSlot);
        else
            ShipObjectExternals::unimplemented("ShipComponentPowerEffectsManagerClient::playEnableEffect");
    }

    bool rebuild = true;
    if (!wasDemolished)
    {
        if (!isDemolished)
            rebuild = false;
        else
            handleComponentDestruction(chassisSlot, 0.0f, false);   // newly demolished
    }
    else if (isDemolished)
        rebuild = false;
    if (rebuild)
        updateComponentAttachment(chassisSlot);

    m_oldComponentFlags[chassisSlot] = componentFlags;
    m_shipObjectAttachments->updateComponentStatesForSlot(chassisSlot);
}

// every slot's flag changes, then the hit points of the ship (and of its wings) follow the chassis and the armor
void ShipObject::updateComponentStates(float elapsedTime)
{
    for (Archive::AutoDeltaMap<int, uint32_t, ShipObject>::const_iterator it = m_componentCrc.begin(); it != m_componentCrc.end();)
    {
        const int slot = it->first;
        ++it;   // (the slot update may change the crc map through the callbacks)
        updateComponentStatesForSlot(slot, elapsedTime);
    }

    const float hpMax = getMaximumChassisHitPoints();
    const float hpCurrent = getCurrentChassisHitPoints();
    const float armorMax5 = getComponentArmorHitpointsMaximum(ShipChassisSlotType::SCST_armor_1);
    const int damageMax = static_cast<int>(r(r(static_cast<double>(getComponentArmorHitpointsMaximum(ShipChassisSlotType::SCST_armor_0)) + static_cast<double>(armorMax5)) + static_cast<double>(hpMax)));
    const float armorCurrent5 = getComponentArmorHitpointsCurrent(ShipChassisSlotType::SCST_armor_1);
    const int damageCurrent = static_cast<int>(r(r(static_cast<double>(getComponentArmorHitpointsCurrent(ShipChassisSlotType::SCST_armor_0)) + static_cast<double>(armorCurrent5)) + static_cast<double>(hpCurrent)));
    setMaxHitPoints(damageMax);
    setDamageTaken(damageMax - damageCurrent);

    const int count = getNumberOfChildObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const childObject = getChildObject(i);
        ClientObject *const client = childObject ? childObject->asClientObject() : 0;
        TangibleObject *const wing = client ? client->asTangibleObject() : 0;
        if (wing && dynamic_cast<WingDynamics *>(wing->getDynamics()) != 0)
        {
            wing->setMaxHitPoints(damageMax);
            wing->setDamageTaken(damageMax - damageCurrent);
        }
    }
}

// the nebulas the ship is inside of, their combined effect on reactor / engine / shields, and the enter / exit notifications for the player's ship
void ShipObject::updateNebulas(float /*elapsedTime*/)
{
    const bool isPilotPlayer = Game::getPlayer() == m_pilot.getPointer();
    m_nebulaEffectReactor = 0.0f;
    m_nebulaEffectEngine = 0.0f;
    m_nebulaEffectShields = 0.0f;

    static IntVector oldNebulas;
    oldNebulas = *m_nebulas;
    m_nebulas->clear();

    static NebulaManager::NebulaVector nebulaVector;
    nebulaVector.clear();
    NebulaManager::getNebulasAtPosition(getTransform_o2w().getPosition_p(), nebulaVector);
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (!nebulaVector.empty())
    {
        m_nebulas->reserve(nebulaVector.size());
        for (NebulaManager::NebulaVector::const_iterator it = nebulaVector.begin(); it != nebulaVector.end(); ++it)
        {
            const Nebula *const nebula = *it;
            const int id = nebula->getId();
            m_nebulas->push_back(id);
            if (!std::binary_search(oldNebulas.begin(), oldNebulas.end(), id) && isPilotPlayer)
            {
                if (h.nebulaPlayerEnter)
                    h.nebulaPlayerEnter(id);   // NebulaManagerClient::handlePlayerEnter
                else
                    ShipObjectExternals::unimplemented("NebulaManagerClient::handlePlayerEnter");
            }
            m_nebulaEffectReactor = nebula->getEffectReactor() + m_nebulaEffectReactor;
            m_nebulaEffectEngine = nebula->getEffectEngine() + m_nebulaEffectEngine;
            m_nebulaEffectShields = nebula->getEffectShields() + m_nebulaEffectShields;
        }
        std::sort(m_nebulas->begin(), m_nebulas->end());
    }

    for (IntVector::const_iterator it = oldNebulas.begin(); it != oldNebulas.end(); ++it)
    {
        if (!std::binary_search(m_nebulas->begin(), m_nebulas->end(), *it) && isPilotPlayer)
        {
            if (h.nebulaPlayerExit)
                h.nebulaPlayerExit(*it);
            else
                ShipObjectExternals::unimplemented("NebulaManagerClient::handlePlayerExit");
        }
    }

    // [-0.5, 1] for reactor and engine, [-2, 1] for the shields
    m_nebulaEffectReactor = (-0.5f <= m_nebulaEffectReactor) ? (m_nebulaEffectReactor <= 1.0f ? m_nebulaEffectReactor : 1.0f) : -0.5f;
    m_nebulaEffectEngine = (-0.5f <= m_nebulaEffectEngine) ? (m_nebulaEffectEngine <= 1.0f ? m_nebulaEffectEngine : 1.0f) : -0.5f;
    if (m_nebulaEffectShields < -2.0f)
        m_nebulaEffectShields = -2.0f;
    else if (1.0f < m_nebulaEffectShields)
        m_nebulaEffectShields = 1.0f;
}

// after the post destruction timer: the children that the destruction left over are removed, the client data file and the customization re-applied
// and the component attachments rebuilt (a ship that respawns in place)
void ShipObject::resetAfterDestruction()
{
    for (int i = getNumberOfChildObjects() - 1; -1 < i; --i)
    {
        Object *const child = getChildObject(i);
        if (child && child != Game::getPlayer())
            child->kill();   // vtable slot 6
    }

    ClientObject *const self = this;
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (h.hasClientDataFile && h.hasClientDataFile(*self))
    {
        if (h.clientDataFileApply)
            h.clientDataFileApply(*this);
        else
            ShipObjectExternals::unimplemented("ClientDataFile::apply");
        if (getDamageLevel() != 0.0f)
        {
            if (h.clientDataFileApplyDamage)
                h.clientDataFileApplyDamage(*this, (getCondition() & C_onOff) != 0, 0.0f, getDamageLevel());
            else
                ShipObjectExternals::unimplemented("ClientDataFile::applyDamage");
        }
        if (hasCondition(C_onOff))
        {
            if (h.clientDataFileApplyOnOff)
                h.clientDataFileApplyOnOff(*this, true);
            else
                ShipObjectExternals::unimplemented("ClientDataFile::applyOnOff");
        }
    }

    pushCustomizationToChildren();
    updateAllComponentAttachments();

    // a remote controlled ship snaps to the last server transform
    Controller *const controller = getController();
    Transform serverTransform;
    if (controller && h.controllerGetServerTransform_p && h.controllerGetServerTransform_p(*controller, serverTransform))
    {
        setTransform_o2w(serverTransform);
        if (h.controllerSetShipDynamicsModelTransform)
            h.controllerSetShipDynamicsModelTransform(*controller, serverTransform);
    }
}

float ShipObject::alter(float elapsedTime)
{
    if (!isInWorld())
        return TangibleObject::alter(elapsedTime);

    // throttle timers of the shield effects
    if (m_timerShieldHitClient.getElapsedTime() < m_timerShieldHitClient.getExpireTime())
        m_timerShieldHitClient.setElapsedTime(static_cast<float>(r(static_cast<double>(elapsedTime) + static_cast<double>(m_timerShieldHitClient.getElapsedTime()))));
    if (m_timerShieldHitServer.getElapsedTime() < m_timerShieldHitServer.getExpireTime())
        m_timerShieldHitServer.setElapsedTime(static_cast<float>(r(static_cast<double>(elapsedTime) + static_cast<double>(m_timerShieldHitServer.getElapsedTime()))));
    if (m_timerShieldEventServer.getElapsedTime() < m_timerShieldEventServer.getExpireTime())
        m_timerShieldEventServer.setElapsedTime(static_cast<float>(r(static_cast<double>(elapsedTime) + static_cast<double>(m_timerShieldEventServer.getElapsedTime()))));

    if (Game::getSinglePlayer())
    {
        // the single player ship is not driven by the server: the "actual" values are the engine values (and the booster / wing modifiers)
        m_shipActualAccelerationRate.set(m_engineAccelerationRate.get());
        m_shipActualDecelerationRate.set(m_engineDecelerationRate.get());
        m_shipActualPitchAccelerationRate.set(m_enginePitchAccelerationRate.get());
        m_shipActualYawAccelerationRate.set(m_engineYawAccelerationRate.get());
        m_shipActualRollAccelerationRate.set(m_engineRollAccelerationRate.get());
        m_shipActualPitchRateMaximum.set(m_enginePitchRateMaximum.get());
        m_shipActualYawRateMaximum.set(m_engineYawRateMaximum.get());
        m_shipActualRollRateMaximum.set(m_engineRollRateMaximum.get());
        m_shipActualSpeedMaximum.set(m_engineSpeedMaximum.get());

        if (isBoosterActive())
        {
            m_shipActualAccelerationRate.set(static_cast<float>(r(static_cast<double>(getBoosterAcceleration()) + static_cast<double>(m_shipActualAccelerationRate.get()))));
            m_shipActualSpeedMaximum.set(static_cast<float>(r(static_cast<double>(getBoosterSpeedMaximum()) + static_cast<double>(m_shipActualSpeedMaximum.get()))));
        }
        if (hasWings() && hasCondition(C_wingsOpened))
        {
            const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(getChassisType());
            if (chassis)
                m_shipActualSpeedMaximum.set(static_cast<float>(r(static_cast<double>(chassis->getWingOpenSpeedFactor()) * static_cast<double>(m_shipActualSpeedMaximum.get()))));
        }
    }

    updateNebulas(elapsedTime);
    updateMissiles(elapsedTime);
    updateComponentStates(elapsedTime);

    getShipObjectEffects().updateEngineEffects(elapsedTime);
    getShipObjectEffects().updateTargetAppearance(elapsedTime);

    if (this == getPlayerPilotedShip())
    {
        getShipObjectEffects().updateFlybySounds(elapsedTime);
        if (hasWings())
            getShipObjectAttachments().recalculateAverageProjectileData();   // force a recalculation for player ships with wings
    }

    // the turrets of weapons that nobody operates turn towards their target
    for (ShipWeaponStatusMap::iterator i = m_shipWeaponStatusMap.begin(); i != m_shipWeaponStatusMap.end(); ++i)
    {
        const int weaponIndex = i->first;
        ShipWeaponStatus &status = i->second;
        if (isTurret(weaponIndex) && !status.playerControlled)
        {
            float desiredYaw = 0.0f;
            float desiredPitch = 0.0f;
            Object *const targetObject = status.turretTarget.getObject();
            if (targetObject)
            {
                const Transform &t = targetObject->getTransform_o2w();
                getTurretYawAndPitchTo(weaponIndex, Vector(t.getMatrix()[0][3], t.getMatrix()[1][3], t.getMatrix()[2][3]), desiredYaw, desiredPitch);
            }
            if (status.turretOrientationSet)
            {
                const float f = static_cast<float>(r(static_cast<double>(elapsedTime) * 0.5));
                const float blend = clamp01(f);
                // fld desired; fsub yaw; fmul blend; fadd yaw; fstp -- every operation is rounded by the precision control
                desiredYaw = static_cast<float>(r(r(r(static_cast<double>(desiredYaw) - static_cast<double>(status.turretYaw)) * static_cast<double>(blend)) + static_cast<double>(status.turretYaw)));
                desiredPitch = static_cast<float>(r(r(r(static_cast<double>(desiredPitch) - static_cast<double>(status.turretPitch)) * static_cast<double>(blend)) + static_cast<double>(status.turretPitch)));
            }
            orientShipTurret(weaponIndex, desiredYaw, desiredPitch);
        }
    }

    // after the destruction the ship stays hidden until it moved or the post destruction timer expired
    if (0.0f < m_timerPostDestruction.getExpireTime())
    {
        Vector serverPosition;
        Transform serverTransform;
        Controller *const controller = getController();
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        if (controller && h.controllerGetServerTransform_p && h.controllerGetServerTransform_p(*controller, serverTransform))
            serverPosition = serverTransform.getPosition_p();
        else
            serverPosition = getTransform_o2w().getPosition_p();
        // the differences stay in registers; the sum is (dz * dz + dy * dy) + dx * dx
        const double dx = r(static_cast<double>(serverPosition.x) - static_cast<double>(m_lastPositionAtDestruction_w.x));
        const double dy = r(static_cast<double>(serverPosition.y) - static_cast<double>(m_lastPositionAtDestruction_w.y));
        const double dz = r(static_cast<double>(serverPosition.z) - static_cast<double>(m_lastPositionAtDestruction_w.z));
        const double distanceSquared = r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));
        if (static_cast<double>(0.01f) < distanceSquared || m_timerPostDestruction.updateNoReset(elapsedTime))   // fcomp dword = 0.01f
        {
            m_timerPostDestruction.setExpireTime(-1.0f);
            setObjectAndChildrenActive(*this, true);
            resetAfterDestruction();
        }
    }

    float alterResult = 0.0f;   // AlterResult::cms_alterNextFrame
    AlterResult::incorporateAlterResult(alterResult, TangibleObject::alter(elapsedTime));
    return alterResult;
}
