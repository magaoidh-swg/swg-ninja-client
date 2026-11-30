// ShipObject.cpp -- ShipObject: installation, construction / destruction, the static ship id registry, pilot / gunner handling, baselines and the virtuals.
//
#include "ShipObject.h"
#include "ClientController.h"
#include "Controller.h"
#include "ShipSlotIdManager.h"
#include "SlotId.h"

#include "Appearance.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientShipObjectTemplate.h"
#include "ContainedByProperty.h"
#include "Crc.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Game.h"
#include "GameObjectTypes.h"
#include "PortalProperty.h"
#include "ShipChassis.h"
#include "ShipComponentFlags.h"
#include "ShipComponentWeaponManager.h"
#include "ShipObjectAttachments.h"
#include "ShipObjectEffects.h"
#include "ShipObjectExternals.h"
#include "ShipTurretManager.h"
#include "SharedShipObjectTemplate.h"
#include "SlottedContainer.h"
#include "X87Precision.h"

#include <algorithm>
#include <cstring>

namespace
{
    bool s_installed = false;
    bool s_logDestructionTimes = false;
    bool s_showAvoidancePathOther = false;
    bool s_showAvoidancePathSelf = false;
    bool s_exaggerateAvoidancePathSelf = true;
    bool s_exaggerateAvoidancePathOther = false;
    bool s_showOrientation = false;

    int s_numberOfInstances = 0;

    typedef std::map<uint16_t, ShipObject *> ShipIdMap;
    ShipIdMap s_shipsByShipId;                      // the node count

    ShipObject::ShipVector s_shipsTargetingPlayer;

    // the transceivers of the messages the ship emits (process wide statics of the original, constructed lazily here)
    template <class Message>
    void emitMessage(ShipObject &ship)
    {
        static MessageDispatch::Transceiver<ShipObject &, Message> *const transceiver = new MessageDispatch::Transceiver<ShipObject &, Message>;
        transceiver->emitMessage(ship);
    }

    // the customization data of an object with its own reference (NULL when the object has none)
    CustomizationData *fetchCustomizationData(Object &object)
    {
        Property *const property = object.getProperty(CustomizationDataProperty::getClassPropertyId());
        if (!property)
            return 0;
        return static_cast<CustomizationDataProperty *>(property)->getCustomizationData();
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

    // force the owner's customization onto the customization data of every non creature tangible child (wings and the like)
    void pushCustomizationToChildrenHelper(Object &object, CustomizationData &rootCustomizationData)
    {
        const int count = object.getNumberOfChildObjects();
        for (int i = 0; i < count; ++i)
        {
            Object *const childObject = object.getChildObject(i);
            ClientObject *const clientChild = childObject ? childObject->asClientObject() : 0;
            TangibleObject *const child = clientChild ? clientChild->asTangibleObject() : 0;
            if (child && !child->asCreatureObject())
            {
                CustomizationData *const childCustomizationData = fetchCustomizationData(*child);
                if (childCustomizationData)
                {
                    // a link from the child's /shared_owner directory to the owner's /shared_owner customization variable directory
                    childCustomizationData->mountRemoteCustomizationData(rootCustomizationData, "/shared_owner/", "/shared_owner");
                    childCustomizationData->release();
                }
                pushCustomizationToChildrenHelper(*child, rootCustomizationData);
            }
        }
    }

    // the sphere of the "turretpitch1" hardpoint test of getShipTurretMuzzle (ConstCharCrcString, "turretpitch1")
    const char *const cs_turretPitchHardpoint = "turretpitch1";

    const float cms_oneOverTurretInterpolateTimeSeconds = 0.5f;   // not in the 2005 code: the interpolation constants are inline in (see alter)

    // the Transform of the identity (the stack initialisation 1,0,0,0 / 0,1,0,0 / 0,0,1,0 of the original)
    Transform identityTransform() { return Transform(); }

    double r(double v) { X87::Rounder rounder; return rounder(v); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// install / remove

// the InstallTimer "ShipObject::install" only profiles and is not reproduced
void ShipObject::install()
{
    s_installed = true;
    DebugFlags::registerFlag(s_logDestructionTimes, "ClientGame/ShipObject", "logDestructionTimes");
    DebugFlags::registerFlag(s_showAvoidancePathOther, "ClientGame/ShipObject", "showAvoidancePathOther");
    DebugFlags::registerFlag(s_showAvoidancePathSelf, "ClientGame/ShipObject", "showAvoidancePathSelf");
    DebugFlags::registerFlag(s_exaggerateAvoidancePathSelf, "ClientGame/ShipObject", "exaggerateAvoidancePathSelf");
    DebugFlags::registerFlag(s_exaggerateAvoidancePathOther, "ClientGame/ShipObject", "exaggerateAvoidancePathOther");
    DebugFlags::registerFlag(s_showOrientation, "ClientGame/ShipObject", "showOrientation");
    ExitChain::add(&ShipObject::remove, "ShipObject::remove");
}

void ShipObject::remove()
{
    s_installed = false;
    DebugFlags::unregisterFlag(s_logDestructionTimes);
    DebugFlags::unregisterFlag(s_showAvoidancePathOther);
    DebugFlags::unregisterFlag(s_showAvoidancePathSelf);
    DebugFlags::unregisterFlag(s_exaggerateAvoidancePathSelf);
    DebugFlags::unregisterFlag(s_exaggerateAvoidancePathOther);
    DebugFlags::unregisterFlag(s_showOrientation);
}

int ShipObject::getNumberOfInstances() { return s_numberOfInstances; }

// ---------------------------------------------------------------------------------------------------------------------------------------
// construction / destruction

// The members are constructed in the order of the original; the three timers are pre-expired (elapsed time := expire time), the
// effects / attachments helper objects and the 100 missile update records are created, the callback owners are set and the AutoDelta variables are
// registered with the packages in the order of the original (which is the wire order).
ShipObject::ShipObject(const SharedObjectTemplate *newTemplate)
    : TangibleObject(newTemplate),
      m_pilot(0),
      m_shipId(0),
      m_slideDampener(0.0f),
      m_currentChassisHitPoints(0.0f),
      m_maximumChassisHitPoints(0.0f),
      m_chassisType(0),
      m_chassisComponentMassMaximum(0.0f),
      m_chassisComponentMassCurrent(0.0f),
      m_chassisSpeedMaximumModifier(1.0f),
      m_shipActualAccelerationRate(0.0f),
      m_shipActualDecelerationRate(0.0f),
      m_shipActualPitchAccelerationRate(0.0f),
      m_shipActualYawAccelerationRate(0.0f),
      m_shipActualRollAccelerationRate(0.0f),
      m_shipActualPitchRateMaximum(0.0f),
      m_shipActualYawRateMaximum(0.0f),
      m_shipActualRollRateMaximum(0.0f),
      m_shipActualSpeedMaximum(0.0f),
      m_componentArmorHitpointsMaximum(),
      m_componentArmorHitpointsCurrent(),
      m_componentEfficiencyGeneral(),
      m_componentEfficiencyEnergy(),
      m_componentEnergyMaintenanceRequirement(),
      m_componentMass(),
      m_componentCrc(),
      m_componentHitpointsCurrent(),
      m_componentHitpointsMaximum(),
      m_componentFlags(),
      m_oldComponentFlags(),
      m_componentNames(),
      m_componentCreators(),
      m_weaponDamageMaximum(),
      m_weaponDamageMinimum(),
      m_weaponEffectivenessShields(),
      m_weaponEffectivenessArmor(),
      m_weaponEnergyPerShot(),
      m_weaponRefireRate(),
      m_weaponEfficiencyRefireRate(),
      m_weaponAmmoCurrent(),
      m_weaponAmmoMaximum(),
      m_weaponAmmoType(),
      m_shieldHitpointsFrontCurrent(0.0f),
      m_shieldHitpointsFrontMaximum(0.0f),
      m_shieldHitpointsBackCurrent(0.0f),
      m_shieldHitpointsBackMaximum(0.0f),
      m_shieldRechargeRate(0.0f),
      m_capacitorEnergyCurrent(0.0f),
      m_capacitorEnergyMaximum(0.0f),
      m_capacitorEnergyRechargeRate(0.0f),
      m_engineAccelerationRate(0.0f),
      m_engineDecelerationRate(0.0f),
      m_enginePitchAccelerationRate(0.0f),
      m_engineYawAccelerationRate(0.0f),
      m_engineRollAccelerationRate(0.0f),
      m_enginePitchRateMaximum(0.0f),
      m_engineYawRateMaximum(0.0f),
      m_engineRollRateMaximum(0.0f),
      m_engineSpeedMaximum(0.0f),
      m_reactorEnergyGenerationRate(0.0f),
      m_boosterEnergyCurrent(0.0f),
      m_boosterEnergyMaximum(0.0f),
      m_boosterEnergyRechargeRate(0.0f),
      m_boosterEnergyConsumptionRate(0.0f),
      m_boosterAcceleration(0.0f),
      m_boosterSpeedMaximum(0.0f),
      m_droidInterfaceCommandSpeed(0.0f),
      m_installedDroidControlDevice(),
      m_pilotLookAtTarget(),
      m_pilotLookAtTargetSlot(0),
      m_targetableSlotBitfield(),
      m_wingName(),
      m_typeName(),
      m_difficulty(),
      m_faction(),
      m_guildId(0),
      m_nebulas(new IntVector),
      m_nebulaEffectReactor(0.0f),
      m_nebulaEffectEngine(0.0f),
      m_nebulaEffectShields(0.0f),
      m_nextMissileLauncher(0),
      m_shipObjectEffects(0),
      m_shipObjectAttachments(0),
      m_missleUpdateData(new ShipMissileUpdate[cms_numWeaponIndices]),
      m_hasMissiles(false),
      m_hasTargetAcquiring(false),
      m_hasTargetAcquired(false),
      m_missileGroup(-1),
      m_missileSlot(-1),
      m_shipWeaponStatusMap(),
      m_timerPostDestruction(-1.0f),
      m_shipKillableByDestructionSequence(false),
      m_lastPositionAtDestruction_w(0.0f, 0.0f, 0.0f),
      m_timerShieldHitClient(1.5f),
      m_timerShieldHitServer(0.5f),
      m_timerShieldEventServer(10.0f),
      m_refireFrames()
{
    ++s_numberOfInstances;
    // New code, no counterpart in the original: the refire timers' pacing counts the frames of the original's pacing from here, so the first alter steps as the
    // original's code path does (OriginalSchedulerFrames' first step only takes the scheduler's count; on the original's code path this changes nothing)
    {
        bool ended = true;
        static_cast<void>(m_refireFrames.step(0.0f, ended));
    }

    // pre-expire the shield effect throttles (Timer::setElapsedTime)
    m_timerShieldHitClient.setElapsedTime(1.5f);
    m_timerShieldHitServer.setElapsedTime(0.5f);
    m_timerShieldEventServer.setElapsedTime(10.0f);

    m_shipObjectEffects = new ShipObjectEffects(*this);
    m_shipObjectAttachments = new ShipObjectAttachments(*this);

    m_shipId.setSourceObject(this);
    m_pilotLookAtTarget.setSourceObject(this);
    m_pilotLookAtTargetSlot.setSourceObject(this);
    m_targetableSlotBitfield.setSourceObject(this);
    m_installedDroidControlDevice.setSourceObject(this);

    addSharedVariable(m_slideDampener);
    addSharedVariable(m_currentChassisHitPoints);
    addSharedVariable(m_maximumChassisHitPoints);
    addSharedVariable(m_chassisType);
    addSharedVariable(m_componentArmorHitpointsMaximum);
    addSharedVariable(m_componentArmorHitpointsCurrent);
    addSharedVariable(m_componentHitpointsCurrent);
    addSharedVariable(m_componentHitpointsMaximum);
    addSharedVariable(m_componentFlags);
    addSharedVariable(m_shieldHitpointsFrontMaximum);
    addSharedVariable(m_shieldHitpointsBackMaximum);

    addClientServerVariable(m_componentEfficiencyGeneral);
    addClientServerVariable(m_componentEfficiencyEnergy);
    addClientServerVariable(m_componentEnergyMaintenanceRequirement);
    addClientServerVariable(m_componentMass);
    addClientServerVariable(m_componentNames);
    addClientServerVariable(m_componentCreators);
    addClientServerVariable(m_weaponDamageMaximum);
    addClientServerVariable(m_weaponDamageMinimum);
    addClientServerVariable(m_weaponEffectivenessShields);
    addClientServerVariable(m_weaponEffectivenessArmor);
    addClientServerVariable(m_weaponEnergyPerShot);
    addClientServerVariable(m_weaponRefireRate);
    addClientServerVariable(m_weaponAmmoCurrent);
    addClientServerVariable(m_weaponAmmoMaximum);
    addClientServerVariable(m_weaponAmmoType);
    addClientServerVariable(m_chassisComponentMassMaximum);
    addClientServerVariable(m_shieldRechargeRate);
    addClientServerVariable(m_capacitorEnergyMaximum);
    addClientServerVariable(m_capacitorEnergyRechargeRate);
    addClientServerVariable(m_engineAccelerationRate);
    addClientServerVariable(m_engineDecelerationRate);
    addClientServerVariable(m_enginePitchAccelerationRate);
    addClientServerVariable(m_engineYawAccelerationRate);
    addClientServerVariable(m_engineRollAccelerationRate);
    addClientServerVariable(m_enginePitchRateMaximum);
    addClientServerVariable(m_engineYawRateMaximum);
    addClientServerVariable(m_engineRollRateMaximum);
    addClientServerVariable(m_engineSpeedMaximum);
    addClientServerVariable(m_reactorEnergyGenerationRate);
    addClientServerVariable(m_boosterEnergyMaximum);
    addClientServerVariable(m_boosterEnergyRechargeRate);
    addClientServerVariable(m_boosterEnergyConsumptionRate);
    addClientServerVariable(m_boosterAcceleration);
    addClientServerVariable(m_boosterSpeedMaximum);
    addClientServerVariable(m_droidInterfaceCommandSpeed);
    addClientServerVariable(m_installedDroidControlDevice);

    addSharedVariable_np(m_shipId);
    addSharedVariable_np(m_shipActualAccelerationRate);
    addSharedVariable_np(m_shipActualDecelerationRate);
    addSharedVariable_np(m_shipActualPitchAccelerationRate);
    addSharedVariable_np(m_shipActualYawAccelerationRate);
    addSharedVariable_np(m_shipActualRollAccelerationRate);
    addSharedVariable_np(m_shipActualPitchRateMaximum);
    addSharedVariable_np(m_shipActualYawRateMaximum);
    addSharedVariable_np(m_shipActualRollRateMaximum);
    addSharedVariable_np(m_shipActualSpeedMaximum);
    addSharedVariable_np(m_pilotLookAtTarget);
    addSharedVariable_np(m_pilotLookAtTargetSlot);
    addSharedVariable_np(m_targetableSlotBitfield);
    addSharedVariable_np(m_componentCrc);
    addSharedVariable_np(m_wingName);
    addSharedVariable_np(m_typeName);
    addSharedVariable_np(m_difficulty);
    addSharedVariable_np(m_faction);
    addSharedVariable_np(m_shieldHitpointsFrontCurrent);
    addSharedVariable_np(m_shieldHitpointsBackCurrent);
    addSharedVariable_np(m_guildId);

    addClientServerVariable_np(m_chassisComponentMassCurrent);
    addClientServerVariable_np(m_chassisSpeedMaximumModifier);
    addClientServerVariable_np(m_capacitorEnergyCurrent);
    addClientServerVariable_np(m_boosterEnergyCurrent);
    addClientServerVariable_np(m_weaponEfficiencyRefireRate);

    m_componentCrc.setOnErase(this, &ShipObject::componentCrcOnErase);
    m_componentCrc.setOnInsert(this, &ShipObject::componentCrcOnInsert);
    m_componentCrc.setOnSet(this, &ShipObject::componentCrcOnSet);

    // the debugging single player ship (Game::getSinglePlayer)
    if (Game::getSinglePlayer())
        setBaselineDefaultsForSinglePlayer();
}

// the tail, reached only in single player mode (Game::getSinglePlayer): an X-Wing with a generic engine, two disruptors, a booster
// and a generic shield
void ShipObject::setBaselineDefaultsForSinglePlayer()
{
    if (m_slideDampener.get() != 1.85f)
        m_slideDampener.set(1.85f);

    const uint32_t chassisCrc = Crc::normalizeAndCalculate("player_xwing");
    if (m_chassisType.get() != chassisCrc)
        m_chassisType.set(chassisCrc);

    static uint32_t componentCrcEngine = 0;
    static uint32_t componentCrcWeapons[2] = {0, 0};
    static uint32_t componentCrcBooster = 0;
    static uint32_t componentCrcShield = 0;
    if (!componentCrcEngine)
    {
        componentCrcEngine = Crc::normalizeAndCalculate("eng_generic");
        componentCrcWeapons[0] = Crc::normalizeAndCalculate("wpn_incom_disruptor");
        componentCrcWeapons[1] = Crc::normalizeAndCalculate("wpn_incom_disruptor");
        componentCrcBooster = Crc::normalizeAndCalculate("bst_xwing_booster_s01");
        componentCrcShield = Crc::normalizeAndCalculate("shd_generic");
    }

    m_componentCrc.set(ShipChassisSlotType::SCST_engine, componentCrcEngine);
    if (m_engineAccelerationRate.get() != 24.0f) m_engineAccelerationRate.set(24.0f);
    if (m_engineDecelerationRate.get() != 18.0f) m_engineDecelerationRate.set(18.0f);
    const float oneThirtyThreeDegrees = 2.3212879f;   // 0x40148ffb = convertDegreesToRadians(133)
    if (m_enginePitchAccelerationRate.get() != oneThirtyThreeDegrees) m_enginePitchAccelerationRate.set(oneThirtyThreeDegrees);
    if (m_engineYawAccelerationRate.get() != oneThirtyThreeDegrees) m_engineYawAccelerationRate.set(oneThirtyThreeDegrees);
    if (m_engineRollAccelerationRate.get() != oneThirtyThreeDegrees) m_engineRollAccelerationRate.set(oneThirtyThreeDegrees);
    const float seventyDegrees = 1.2217306f;          // 0x3f9c61ab = convertDegreesToRadians(70)
    if (m_enginePitchRateMaximum.get() != seventyDegrees) m_enginePitchRateMaximum.set(seventyDegrees);
    if (m_engineYawRateMaximum.get() != seventyDegrees) m_engineYawRateMaximum.set(seventyDegrees);
    if (m_engineRollRateMaximum.get() != 3.3510325f) m_engineRollRateMaximum.set(3.3510325f);   // 0x40567751 = convertDegreesToRadians(192)
    if (m_engineSpeedMaximum.get() != 50.0f) m_engineSpeedMaximum.set(50.0f);

    for (int i = 0; i < 2; ++i)
    {
        const int slot = ShipChassisSlotType::SCST_weapon_first + i;
        m_componentCrc.set(slot, componentCrcWeapons[i]);
        m_weaponDamageMaximum.set(slot, 100.0f);
        m_weaponDamageMinimum.set(slot, 20.0f);
        m_weaponEffectivenessShields.set(slot, 0.5f);
        m_weaponEffectivenessArmor.set(slot, 0.5f);
        m_weaponEnergyPerShot.set(slot, 0.0f);
        m_weaponRefireRate.set(slot, 0.5f);
    }

    m_componentCrc.set(ShipChassisSlotType::SCST_booster, componentCrcBooster);
    m_boosterEnergyCurrent.set(100.0f);
    m_boosterEnergyMaximum.set(100.0f);
    m_boosterEnergyRechargeRate.set(100.0f);
    m_boosterEnergyConsumptionRate.set(10.0f);
    m_boosterAcceleration.set(20.0f);
    m_boosterSpeedMaximum.set(30.0f);

    for (int i = 0; i < cms_numChassisSlots; ++i)
        setSlotTargetable(static_cast<ShipChassisSlotType::Type>(i));

    m_componentCrc.set(ShipChassisSlotType::SCST_shield_0, componentCrcShield);
    clientSetComponentFlags(ShipChassisSlotType::SCST_shield_0, getComponentFlags(ShipChassisSlotType::SCST_shield_0) | ShipComponentFlags::F_shieldsFront);
}

ShipObject::~ShipObject()
{
    getWatchedByList().clear();   // Object::nullWatchers: first, so watchers of this object read NULL from here on
    --s_numberOfInstances;

    if (ShipObjectExternals::hooks().shipStationRemove)
        ShipObjectExternals::hooks().shipStationRemove(*this);   // the autocomm / station registration

    if (m_shipId.get() != 0)
    {
        ShipIdMap::iterator const i = s_shipsByShipId.find(m_shipId.get());
        if (i != s_shipsByShipId.end() && i->second == this)
            s_shipsByShipId.erase(i);
    }

    for (int slot = 0; slot < cms_numChassisSlots; ++slot)
        m_shipObjectAttachments->removeComponentAttachments(slot);

    m_pilot = static_cast<CreatureObject *>(0);

    s_shipsTargetingPlayer.erase(std::remove(s_shipsTargetingPlayer.begin(), s_shipsTargetingPlayer.end(), this), s_shipsTargetingPlayer.end());

    delete m_nebulas;
    m_nebulas = 0;
    delete m_shipObjectEffects;
    m_shipObjectEffects = 0;
    delete m_shipObjectAttachments;
    m_shipObjectAttachments = 0;
    delete[] m_missleUpdateData;
    m_missleUpdateData = 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// ship id registry / containing ship

ShipObject *ShipObject::findShipByShipId(uint16_t shipId)
{
    ShipIdMap::const_iterator const i = s_shipsByShipId.find(shipId);
    if (i != s_shipsByShipId.end() && i->second && i->second->m_shipId.get() == shipId)
        return i->second;
    return 0;
}

// ShipIdChanged callback
void ShipObject::Callbacks::ShipIdChanged::modified(ShipObject &target, const uint16_t &oldValue, const uint16_t &value, bool /*isLocal*/) const
{
    ShipIdMap::iterator const i = s_shipsByShipId.find(oldValue);
    if (i != s_shipsByShipId.end() && i->second == &target)
        s_shipsByShipId.erase(i);
    if (value != 0)
        s_shipsByShipId[value] = &target;
}

void ShipObject::Callbacks::DroidPcdChanged::modified(ShipObject &target, const NetworkId & /*oldValue*/, const NetworkId & /*value*/, bool /*isLocal*/) const
{
    emitMessage<Messages::DroidPcdChanged>(target);
}

// the ship that contains the object (or the object itself when it is a ship)
ShipObject *ShipObject::getContainingShip(ClientObject &obj)
{
    for (ClientObject *client = &obj; client; client = client->getContainedBy())
    {
        ShipObject *const ship = client->asShipObject();
        if (ship)
            return ship;
    }
    return 0;
}

const ShipObject *ShipObject::getContainingShip(const ClientObject &obj)
{
    return getContainingShip(const_cast<ClientObject &>(obj));
}

// CreatureObject::getPilotedShip: only a creature in a pilot seat (seat type 1) flies the ship it is contained in
ShipObject *ShipObject::getPilotedShip(CreatureObject &creature)
{
    if (creature.getSeatType() == 1)
        return getContainingShip(static_cast<ClientObject &>(creature));
    return 0;
}

// Game::getPlayerPilotedShip / Game::getPlayerContainingShip
ShipObject *ShipObject::getPlayerPilotedShip()
{
    CreatureObject *const player = Game::getPlayerCreature();
    return player ? getPilotedShip(*player) : 0;
}

ShipObject *ShipObject::getPlayerContainingShip()
{
    CreatureObject *const player = Game::getPlayerCreature();
    return player ? getContainingShip(static_cast<ClientObject &>(*player)) : 0;
}

ShipObject::ShipVector &ShipObject::shipsTargetingPlayerMutable() { return s_shipsTargetingPlayer; }
const ShipObject::ShipVector &ShipObject::getShipsTargetingPlayer() { return s_shipsTargetingPlayer; }

// the object whose transform pitches the gun of a turret: the first child of the turret when the turret has a "turretpitch1" hardpoint
Object &ShipObject::getShipTurretMuzzle(Object &turret)
{
    Transform t;
    Appearance *const appearance = turret.getAppearance();
    if (appearance && appearance->findHardpoint(ConstCharCrcString(cs_turretPitchHardpoint), t) && turret.getNumberOfChildObjects() > 0)
    {
        Object *const child = turret.getChildObject(0);
        if (child)
            return *child;
    }
    return turret;
}

const Object &ShipObject::getShipTurretMuzzle(const Object &turret) { return getShipTurretMuzzle(const_cast<Object &>(turret)); }

// ---------------------------------------------------------------------------------------------------------------------------------------
// virtuals

ShipObject *ShipObject::asShipObject() { return this; }
const ShipObject *ShipObject::asShipObject() const { return this; }

// forwards to -- the InteriorLayoutReaderWriter of the ship's ClientShipObjectTemplate (+0x470; NULL when the template has no
// interior layout file).  ClientInteriorLayoutManager::update (the default lazy mode) reads it through slot 42 for the visible cells of a POB ship.
// The original dereferences the template unchecked; the cast only guards objects built over a non client template (unit tests).
const void *ShipObject::getInteriorLayout() const
{
    const ClientShipObjectTemplate *const shipTemplate = dynamic_cast<const ClientShipObjectTemplate *>(getObjectTemplate());
    return shipTemplate ? shipTemplate->getInteriorLayout() : 0;
}

void ShipObject::addToWorld()
{
    TangibleObject::addToWorld();
    if (ShipObjectExternals::hooks().applyInteriorLayout)
        ShipObjectExternals::hooks().applyInteriorLayout(*this);   // ClientShipObjectTemplate::applyInteriorLayout
    else
        ShipObjectExternals::unimplemented("ClientShipObjectTemplate::applyInteriorLayout");
}

void ShipObject::endBaselines()
{
    TangibleObject::endBaselines();

    CustomizationData *const data = fetchCustomizationData(*this);
    if (data)
    {
        Appearance *const appearance = getAppearance();
        if (appearance)
            appearance->setCustomizationData(data);
        data->release();
    }

    pushCustomizationToChildren();
    updateAllComponentAttachments();
    getShipObjectEffects().initialize();
    ShipObjectExternals::hooks().shipStationRegister(*this);   // AutoCommManager::registerStation: a space station's autocomm hardpoints
}

void ShipObject::pushCustomizationToChildren()
{
    CustomizationData *const data = fetchCustomizationData(*this);
    if (data)
    {
        pushCustomizationToChildrenHelper(*this, *data);
        data->release();
    }
}

// the default controller of a ship is a RemoteShipController (operator new 0x84, constructor)
void ShipObject::createDefaultController()
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (!h.createRemoteShipController)
    {
        ShipObjectExternals::unimplemented("RemoteShipController: ShipObject::createDefaultController leaves the ship without a controller");
        return;
    }
    if (Controller *const controller = h.createRemoteShipController(*this))
        setController(controller);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// pilot / gunners

void ShipObject::setPilot(CreatureObject *pilot) { m_pilot = pilot; }
const CreatureObject *ShipObject::getPilot() const { return m_pilot.getPointer(); }
CreatureObject *ShipObject::getPilot() { return m_pilot.getPointer(); }

// the creatures in the slots of the ship (a pob ship: the creatures in its cells and cell contents)
void ShipObject::findAllPassengers(std::vector<CreatureObject *> &passengers) const
{
    if (!isPobShip())
    {
        const SlottedContainer *const slotted = static_cast<const SlottedContainer *>(getSlottedContainerProperty());
        if (!slotted)
            return;
        for (ContainerConstIterator ii = slotted->begin(); ii != slotted->end(); ++ii)
        {
            Object *const object = (*ii).getObject();
            ClientObject *const client = object ? object->asClientObject() : 0;
            CreatureObject *const creature = client ? client->asCreatureObject() : 0;
            if (creature)
                passengers.push_back(creature);
        }
        return;
    }

    // a pob ship: the container of the ship holds the cells (ContainerInterface::getContainer: the first of slotted / volume / cell / portal)
    const Container *const pobContainer = static_cast<const Container *>(getContainerProperty());
    if (!pobContainer)
        return;
    for (ContainerConstIterator ii = pobContainer->begin(); ii != pobContainer->end(); ++ii)
    {
        Object *const cellObject = (*ii).getObject();
        ClientObject *const cell = cellObject ? cellObject->asClientObject() : 0;
        const Container *const cellContainer = cell ? static_cast<const Container *>(cell->getContainerProperty()) : 0;
        if (!cellContainer)
            continue;
        for (ContainerConstIterator jj = cellContainer->begin(); jj != cellContainer->end(); ++jj)
        {
            Object *const contentObject = (*jj).getObject();
            ClientObject *const content = contentObject ? contentObject->asClientObject() : 0;
            if (!content)
                continue;
            CreatureObject *const creature = content->asCreatureObject();
            if (creature)
            {
                passengers.push_back(creature);
                continue;
            }
            const SlottedContainer *const slotted = static_cast<const SlottedContainer *>(content->getSlottedContainerProperty());
            if (!slotted)
                continue;
            for (ContainerConstIterator kk = slotted->begin(); kk != slotted->end(); ++kk)
            {
                Object *const slotObject = (*kk).getObject();
                ClientObject *const slotClient = slotObject ? slotObject->asClientObject() : 0;
                CreatureObject *const slotCreature = slotClient ? slotClient->asCreatureObject() : 0;
                if (slotCreature)
                    passengers.push_back(slotCreature);
            }
        }
    }
}

// the pilot is set; when it is the player the ship collides as the player and gets a PlayerShipController
void ShipObject::onShipPilotMounted(CreatureObject *pilot)
{
    setPilot(pilot);
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (m_pilot.getPointer() && m_pilot.getPointer() == Game::getPlayerCreature())
    {
        if (h.setPlayerCollision)
            h.setPlayerCollision(*this, true);   // the byte at +0x7a of the collision property
        else
            ShipObjectExternals::unimplemented("CollisionProperty::setPlayer (0x8c property +0x7a) for the player's ship");
        if (h.createPlayerShipController)
        {
            Controller *const controller = h.createPlayerShipController(*this);   // PlayerShipController
            if (controller)
            {
                if (isInitialized())
                    if (ClientController *const clientController = dynamic_cast<ClientController *>(controller))
                        clientController->endBaselines();
                setController(controller);
            }
        }
        else
            ShipObjectExternals::unimplemented("PlayerShipController: the player's ship keeps its remote controller");
        if (h.updateWeaponGroups)
            h.updateWeaponGroups();
    }
    emitMessage<Messages::PilotMounted>(*this);
}

void ShipObject::onShipPilotDismounted()
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (m_pilot.getPointer() && m_pilot.getPointer() == Game::getPlayerCreature())
    {
        if (h.setPlayerCollision)
            h.setPlayerCollision(*this, false);
        else
            ShipObjectExternals::unimplemented("CollisionProperty::setPlayer (0x8c property +0x7a) for the player's ship");
        if (h.createRemoteShipController)
        {
            Controller *const controller = h.createRemoteShipController(*this);
            if (controller && h.controllerSetAuthoritative)
                h.controllerSetAuthoritative(*controller, false);
            if (controller)
            {
                if (isInitialized())
                    if (ClientController *const clientController = dynamic_cast<ClientController *>(controller))
                        clientController->endBaselines();
                setController(controller);
            }
        }
        else
            ShipObjectExternals::unimplemented("RemoteShipController: the dismounted ship keeps its player controller");
    }
    setPilot(0);
    emitMessage<Messages::PilotDismounted>(*this);
}

void ShipObject::onShipGunnerMounted(const CreatureObject &gunner, int newWeaponIndex)
{
    if (&gunner == Game::getPlayerCreature())
    {
        m_shipWeaponStatusMap[newWeaponIndex].playerControlled = true;
        updateComponentAttachment(newWeaponIndex + ShipChassisSlotType::SCST_weapon_first);
        if (ShipObjectExternals::hooks().updateWeaponGroups)
            ShipObjectExternals::hooks().updateWeaponGroups();
    }
    emitMessage<Messages::GunnerMounted>(*this);
}

void ShipObject::onShipGunnerDismounted(const CreatureObject &gunner, int oldWeaponIndex)
{
    if (&gunner == Game::getPlayerCreature())
    {
        m_shipWeaponStatusMap[oldWeaponIndex].playerControlled = false;
        updateComponentAttachment(oldWeaponIndex + ShipChassisSlotType::SCST_weapon_first);
    }
    emitMessage<Messages::GunnerDismounted>(*this);
}

void ShipObject::onEnterByHyperspace()
{
    Controller *const controller = getController();
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (controller && h.controllerIsRemoteShipController && h.controllerIsRemoteShipController(*controller))
    {
        if (h.controllerEnterByHyperspace)
            h.controllerEnterByHyperspace(*controller);
    }
}

void ShipObject::onLeaveByHyperspace()
{
    Controller *const controller = getController();
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if (controller && h.controllerIsRemoteShipController && h.controllerIsRemoteShipController(*controller))
    {
        if (h.controllerLeaveByHyperspace)
            h.controllerLeaveByHyperspace(*controller);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// small queries

// game object types 0x20000002 / 0x20000003 (ship_capital, ship_station)
bool ShipObject::isCapitalShip() const
{
    const int gameObjectType = getGameObjectType();
    return gameObjectType == GameObjectTypes::GOT_ship_capital || gameObjectType == GameObjectTypes::GOT_ship_station;
}

bool ShipObject::isPobShip() const { return getPortalProperty() != 0; }

// a pob ship, or a ship with a slot other than the pilot and droid slots
bool ShipObject::isMultiPassenger() const
{
    if (isPobShip())
        return true;
    const SlottedContainer *const slotted = static_cast<const SlottedContainer *>(getSlottedContainerProperty());
    if (slotted)
    {
        std::vector<SlotId> slots;
        slotted->getSlotIdList(slots);
        for (std::vector<SlotId>::const_iterator i = slots.begin(); i != slots.end(); ++i)
        {
            if (*i != ShipSlotIdManager::getShipPilotSlotId() && *i != ShipSlotIdManager::getShipDroidSlotId())
                return true;
        }
    }
    return false;
}

// the flags of the shared ship template
bool ShipObject::hasWings() const
{
    const SharedShipObjectTemplate *const t = dynamic_cast<const SharedShipObjectTemplate *>(getObjectTemplate());
    return t ? t->getHasWings() : false;
}

bool ShipObject::isPlayerControlled() const
{
    const SharedShipObjectTemplate *const t = dynamic_cast<const SharedShipObjectTemplate *>(getObjectTemplate());
    return t ? t->getPlayerControlled() : false;
}

// the speed the controller reports (0 without a controller)
float ShipObject::getCurrentSpeed() const
{
    const Controller *const controller = getController();
    if (controller && ShipObjectExternals::hooks().controllerGetCurrentSpeed)
        return ShipObjectExternals::hooks().controllerGetCurrentSpeed(*controller);
    if (controller)
        ShipObjectExternals::unimplemented("ShipController::getCurrentSpeed (controller vtable +0x30)");
    return 0.0f;
}

void ShipObject::setChassisSpeedMaximumModifier(float modifier)
{
    if (modifier != m_chassisSpeedMaximumModifier.get())
        m_chassisSpeedMaximumModifier.set(modifier);
}

void ShipObject::clientSetChassisHitPoints(float cur, float max)
{
    if (max != m_maximumChassisHitPoints.get())
        m_maximumChassisHitPoints.set(max);
    if (cur != m_currentChassisHitPoints.get())
        m_currentChassisHitPoints.set(cur);
}

ShipObject::ShipLaunchable ShipObject::getShipLaunchable() const
{
    if (!isSlotInstalled(ShipChassisSlotType::SCST_reactor))
        return SL_noReactor;
    if (isComponentDisabled(ShipChassisSlotType::SCST_reactor))
        return SL_reactorDisabled;
    if (isComponentDemolished(ShipChassisSlotType::SCST_reactor))
        return SL_reactorDemolished;
    if (!isSlotInstalled(ShipChassisSlotType::SCST_engine))
        return SL_noEngine;
    if (isComponentDisabled(ShipChassisSlotType::SCST_engine))
        return SL_engineDisabled;
    if (isComponentDemolished(ShipChassisSlotType::SCST_engine))
        return SL_engineDemolished;
    if (getOverallHealth() < 1.0f)
        return SL_damaged;
    return SL_pristine;
}

// a ship the player flies changes to the docking / destruction camera when condition bit 16 changes
void ShipObject::conditionModified(int oldCondition, int newCondition)
{
    TangibleObject::conditionModified(oldCondition, newCondition);
    if (newCondition == oldCondition)
        return;
    if (m_pilot.getPointer() != Game::getPlayer() || !Game::hasScene())
        return;

    const bool docking = hasCondition(C_docking);
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    if ((static_cast<unsigned>(oldCondition) & C_docking) == 0)
    {
        if (!docking)
            return;
    }
    else if (!docking)
    {
        // back to the previous camera: cockpit (seat 1 or 3), turret (seats 4 .. 11) or the free chase camera
        int camera = 2;
        if (m_pilot.getPointer())
        {
            const int seat = m_pilot.getPointer()->getSeatType();
            if (seat == 1 || seat == 3)
                camera = 0;
            else if (3 < seat && seat < 12)
            {
                if (h.setCurrentCamera)
                    h.setCurrentCamera(1);
                else
                    ShipObjectExternals::unimplemented("GroundScene::setCurrentCamera");
                return;
            }
        }
        if (h.setCurrentCamera)
            h.setCurrentCamera(camera);
        else
            ShipObjectExternals::unimplemented("GroundScene::setCurrentCamera");
        return;
    }

    // docking started: the fly by camera watches the ship
    if (h.setCurrentCamera)
        h.setCurrentCamera(4);
    else
        ShipObjectExternals::unimplemented("GroundScene::setCurrentCamera");
    if (h.flyByCameraSetShip)
        h.flyByCameraSetShip(*this);
    else
        ShipObjectExternals::unimplemented("FlyByCamera::setShip");
}
