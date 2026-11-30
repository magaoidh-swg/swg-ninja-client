// CreatureObject.cpp -- see CreatureObject.h.  Work that belongs to the
// neighbouring libraries (skeletal appearance / animation state, mounts and ships, user interface, sound, wearable appearance variants) goes through the
// CreatureBuildingExternals / ClientObjectExternals hooks; the few parts without a hook call ObjectExternals::unimplemented(), which logs "UNIMPLEMENTED: ..." once per distinct text
// and never reports success for work it did not do.
#include "CreatureObject.h"

#include "AlterResult.h"
#include "AnimationEnvironment.h"
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "CellProperty.h"
#include "CollisionProperty.h"
#include "ConfigSharedGame.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ObjectTemplateList.h"
#include "StringId.h"
#include "ClientObjectExternals.h"
#include "ContainedByProperty.h"
#include "CreatureBuildingExternals.h"
#include "CreatureController.h"
#include "ExitChain.h"
#include "FastAlters.h"
#include "Footprint.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "ObjectExternals.h"
#include "NetworkIdManager.h"
#include "PlayerObject.h"
#include "Random.h"
#include "RemoteCreatureController.h"
#include "SharedCreatureObjectTemplate.h"
#include "SkeletalAppearance2.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "TangibleCustomization.h"
#include "VehicleHoverDynamics.h"
#include "CustomizationData.h"
#include "CreatureMountExternals.h"
#include "SharedWeaponObjectTemplate.h"
#include "WearableAppearanceMap.h"
#include "TransformAnimationResolver.h"
#include "WeaponObject.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <set>

namespace
{
    CreatureBuildingExternals::Hooks &creatureBuildingHooks() { return CreatureBuildingExternals::hooks(); }
    ClientObjectExternals::Hooks &clientObjectHooks() { return ClientObjectExternals::hooks(); }
    using ObjectExternals::unimplemented;

    // Returns the hover dynamics of a mounted vehicle: the saddle object of the mount (SaddleManager::getSaddleObjectFromMount) and the checked cast of the saddle's dynamics (object +0x30) from
    // Dynamics to VehicleHoverDynamics.  The result is NULL when the vehicle has no saddle or other dynamics
    // (the speeds, the turn rate and the acceleration of a ridden vehicle come from there)
    const VehicleHoverDynamics *hoverDynamicsOf(const CreatureObject &vehicle)
    {
        Object *const saddle = CreatureMountExternals::hooks().getSaddleObject(const_cast<CreatureObject &>(vehicle));
        return saddle ? dynamic_cast<const VehicleHoverDynamics *>(saddle->getDynamics()) : 0;
    }

    // debug flags (plain variables): "ClientGame/Posture" disableCreaturePostureRevert
    // "ClientGame" logAnimationMoodChanges, showHealingObject, doMountSanityChecking
    bool s_disableCreaturePostureRevert = false;
    bool s_logAnimationMoodChanges = false;
    bool s_showHealingObject = false;
    bool s_doMountSanityChecking = false;

    int s_creatureCount = 0;
    CachedNetworkId s_localPlayerLookAtTarget;     // the look-at target of the local player
    bool s_installed = false;

    SlotId s_holdRightSlot;                         // "hold_r"
    SlotId s_holdLeftSlot;                          // "hp_hold_l"
    SlotId s_riderSlot;                             // "rider"
    const char *const s_defaultAnimationMood = "neutral";

    // the group membership registry: group id -> the creatures that currently report that group
    typedef std::map<NetworkId, std::set<const CreatureObject *> > GroupMembership;
    GroupMembership &groupMembership() { static GroupMembership *const m = new GroupMembership; return *m; }

    // creature, oldGroup, newGroup
    void updateGroupMembership(const CreatureObject *creature, const NetworkId &oldGroup, const NetworkId &newGroup)
    {
        GroupMembership &membership = groupMembership();
        if (oldGroup.isValid())
        {
            GroupMembership::iterator i = membership.find(oldGroup);
            if (i != membership.end())
            {
                i->second.erase(creature);
                if (i->second.empty())
                    membership.erase(i);
            }
        }
        if (newGroup.isValid())
            membership[newGroup].insert(creature);
    }

    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::LookAtTargetLost> LookAtTargetLostTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::LookAtTargetChanged> LookAtTargetChangedTransceiver;
    typedef MessageDispatch::Transceiver<CreatureObject &, CreatureObject::Messages::DamageTaken> DamageTakenTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::GroupInviterChanged> GroupInviterChangedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::StatesChanged> StatesChangedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::VisualPostureChanged> VisualPostureChangedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::ServerPostureChanged> ServerPostureChangedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::GroupChanged> GroupChangedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::SkillsChanged> SkillsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::MaxAttributesChanged> MaxAttributesChangedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::SkillModsChanged> SkillModsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::GroupMissionCriticalObjectsChanged> MissionCriticalTransceiver;

    // the process wide transceivers (static objects of the original); an emit reaches the listeners of the same type
    template <class T> T &once() { static T *const t = new T; return *t; }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// install

// debug flags and the three slot ids
void CreatureObject::install()
{
    s_holdRightSlot = SlotIdManager::findSlotId(std::string("hold_r"));
    s_holdLeftSlot = SlotIdManager::findSlotId(std::string("hp_hold_l"));
    s_riderSlot = SlotIdManager::findSlotId(std::string("rider"));
    s_disableCreaturePostureRevert = false;
    s_logAnimationMoodChanges = false;
    s_showHealingObject = false;
    s_doMountSanityChecking = false;
    s_installed = true;
    ExitChain::add(&CreatureObject::remove, "CreatureObject::remove");
}

void CreatureObject::remove() { s_installed = false; }

int CreatureObject::getCreatureObjectCount() { return s_creatureCount; }

// ---------------------------------------------------------------------------------------------------------------------------------------
// construction

CreatureObject::CreatureObject(const SharedObjectTemplate *newTemplate)
    : TangibleObject(newTemplate),
      m_visualPosture(0),
      m_serverPosture(0),
      m_postureRevertTimer(5.0f),                          // 0x40a00000
      m_defaultClothingTop(0),
      m_defaultClothingBottom(0),
      m_attributes(NumberOfAttributes),
      m_maxAttributes(NumberOfAttributes),
      m_unmodifiedMaxAttributes(NumberOfAttributes),
      m_attributeWounds(NumberOfAttributes),
      m_shockWounds(0),
      m_attributeBonus(NumberOfAttributes),
      m_mood(0),
      m_sayMode(0),
      m_animationMood(std::string(s_defaultAnimationMood)),
      m_lookAtTarget(),
      m_lookAtTargetFlags(0x70),
      m_currentWeapon(),
      m_skills(),
      m_movementScale(1.0f),
      m_movementPercent(1.0f),
      m_walkSpeed(0.0f),
      m_runSpeed(0.0f),
      m_accelScale(1.0f),
      m_accelPercent(1.0f),
      m_turnScale(1.0f),
      m_slopeModAngle(0.0f),
      m_slopeModPercent(0.0f),
      m_waterModPercent(0.0f),
      m_missionCriticalObjects(),
      m_scaleFactor(1.0f),
      m_states(0),
      m_skillMods(),
      m_group(),
      m_groupInviter(NetworkIdPair(NetworkId(), NetworkId())),
      m_performanceType(0),
      m_performanceCounter(0),
      m_performanceListenTarget(),
      m_guildId(0),
      m_masterId(),
      m_rank(0),
      m_savedMood(0),
      m_moodOverrideActive(false),
      m_moodOverrideTime(0.0f),
      m_moodOverrideSetting(false),
      m_sittingOnChairAnimation(false),
      m_heldItemWatcherValid(false),
      m_heldItemWatcher(),
      m_animatingSkillData(),
      m_level(0),
      m_wearableData(),
      m_alternateAppearanceName(),
      m_timedFlag(false),
      m_timedFlagDuration(0.0f),
      m_timedFlagElapsed(0.0f),
      m_playerCallbacksSet(false),
      m_hasMount(false),
      m_seatType(0),
      m_isPlayerMount(false),
      m_healingIconWatcher(),
      m_alternateTemplate(0),
      m_unknownFlag9a4(false)
{
    m_damageTakenOfFrame[0] = m_damageTakenOfFrame[1] = m_damageTakenOfFrame[2] = 0;
    m_woundsTakenOfFrame[0] = m_woundsTakenOfFrame[1] = m_woundsTakenOfFrame[2] = 0;

    // the speeds and slope values come from the creature template (SharedCreatureObjectTemplate::getSpeed ...)
    const SharedCreatureObjectTemplate *const creatureTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(newTemplate);
    if (creatureTemplate)
    {
        m_walkSpeed.set(creatureTemplate->getSpeed(1));                                                              // +0x654
        m_runSpeed.set(creatureTemplate->getSpeed(0));                                                               // +0x668
        m_slopeModAngle.set(static_cast<float>(creatureTemplate->getSlopeModAngle() * 3.1415927 * 0.0055555557));   // degrees to radians (* pi / 180)
        m_slopeModPercent.set(creatureTemplate->getSlopeModPercent());
        m_waterModPercent.set(creatureTemplate->getWaterModPercent());
    }
    ++s_creatureCount;

    if (clientObjectHooks().getSinglePlayer())
    {
        for (int i = 0; i < NumberOfAttributes; ++i)
        {
            const int r1 = Random::random();
            const int current = static_cast<short>(r1 % 201 + (i + 2) * 50);
            const int r2 = Random::random();
            const int maximum = static_cast<short>(static_cast<short>(r2 % 201) + (20 - static_cast<short>(i)) * 40);
            const int wounds = static_cast<short>(static_cast<short>(i) * 40);
            setAttributes(i, current, maximum, wounds);
            m_unmodifiedMaxAttributes.set(static_cast<unsigned>(i), m_maxAttributes.get(static_cast<unsigned>(i)));
        }
    }

    // the owner objects of the variable callbacks (+0x3dc, +0x3f4, +0x544, +0x580, +0x740, +0x76c, +0x7dc, +0x830, +0x8b4, +0x908, +0x97c)
    m_visualPosture.setSourceObject(this);
    m_serverPosture.setSourceObject(this);
    m_mood.setSourceObject(this);
    m_animationMood.setSourceObject(this);
    m_scaleFactor.setSourceObject(this);
    m_states.setSourceObject(this);
    m_group.setSourceObject(this);
    m_performanceType.setSourceObject(this);
    m_rank.setSourceObject(this);
    m_animatingSkillData.setSourceObject(this);
    m_alternateAppearanceName.setSourceObject(this);

    // the container callbacks: the attribute set callbacks (+0x438, +0x4e0) and the mission critical object change (+0x71c)
    m_attributes.setOnSet(this, &CreatureObject::attributeSet);
    m_attributeWounds.setOnSet(this, &CreatureObject::attributeWoundSet);
    m_missionCriticalObjects.setOnChanged(this, &CreatureObject::missionCriticalObjectsChanged);

    // package registration (the order is the wire order)
    addClientServerVariable(m_unmodifiedMaxAttributes);   // 0x474
    addClientServerVariable(m_skills);                    // 0x5f8
    addClientServerVariable_np(m_accelPercent);           // 0x690
    addClientServerVariable_np(m_accelScale);             // 0x67c
    addClientServerVariable_np(m_attributeBonus);         // 0x4f8
    addClientServerVariable_np(m_skillMods);              // 0x770
    addClientServerVariable_np(m_movementPercent);        // 0x640
    addClientServerVariable_np(m_movementScale);          // 0x62c
    addClientServerVariable_np(m_performanceListenTarget);   // 0x848
    addClientServerVariable_np(m_runSpeed);               // 0x668
    addClientServerVariable_np(m_slopeModAngle);          // 0x6b8
    addClientServerVariable_np(m_slopeModPercent);        // 0x6cc
    addClientServerVariable_np(m_turnScale);              // 0x6a4
    addClientServerVariable_np(m_walkSpeed);              // 0x654
    addClientServerVariable_np(m_waterModPercent);        // 0x6e0
    addClientServerVariable_np(m_missionCriticalObjects); // 0x6f4
    addSharedVariable(m_serverPosture);                   // 0x3e0
    addSharedVariable(m_rank);                            // 0x8a0
    addSharedVariable(m_masterId);                        // 0x880
    addSharedVariable(m_scaleFactor);                     // 0x728
    addSharedVariable(m_shockWounds);                     // 0x4e4
    addSharedVariable(m_states);                          // 0x748
    addSharedVariable(m_attributeWounds);                 // 0x4ac
    addSharedVariable_np(m_level);                        // 0x90c
    addSharedVariable_np(m_animatingSkillData);           // 0x8e0
    addSharedVariable_np(m_animationMood);                // 0x558
    addSharedVariable_np(m_currentWeapon);                // 0x5c8
    addSharedVariable_np(m_group);                        // 0x7a8
    addSharedVariable_np(m_groupInviter);                 // 0x7e0
    addSharedVariable_np(m_guildId);                      // 0x868
    addSharedVariable_np(m_lookAtTarget);                 // 0x588
    addSharedVariable_np(m_mood);                         // 0x530
    addSharedVariable_np(m_performanceCounter);           // 0x834
    addSharedVariable_np(m_performanceType);              // 0x818
    addSharedVariable_np(m_attributes);                   // 0x404
    addSharedVariable_np(m_maxAttributes);                // 0x43c
    addSharedVariable_np(m_wearableData);                 // 0x91c
    addSharedVariable_np(m_alternateAppearanceName);      // 0x954
    addSharedVariable_np(m_unknownFlag9a4);               // 0x9a4

    // the species letter of the animation state ('m' male, 'f' female, 'o' other; tail) and the default clothing / mood of the skeletal appearance
    if (SkeletalAppearance2 *const skeletal = getAppearance() ? static_cast<SkeletalAppearance2 *>(getAppearance()->asSkeletalAppearance2()) : 0)   // RTTI cast
    {
        const int gender = getGender();
        const char letter[2] = {gender == 0 ? 'm' : (gender == 1 ? 'f' : 'o'), '\0'};
        skeletal->getAnimationEnvironment().getString(AnimationEnvironmentNames::gender()).set(letter, true);
    }
    updateDefaultClothing();
    setAnimationEnvironmentMood("neutral");
    setAnimationMood("neutral");                          // the mood is already "neutral"

    if (GameObjectTypes::isTypeOf(getGameObjectType(), GameObjectTypes::GOT_vehicle))   // creatures with customization data (hover vehicles): sets the vehicle customization variables
    {
        if (CustomizationData *const data = TangibleCustomization::fetchCustomizationData(*this))
        {
            if (const SharedCreatureObjectTemplate *const vehicleTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(getObjectTemplate()))
            {
                // the arguments are pushed right to left: accelMax <- getAccelerationMax(0), accelMin <- getAccelerationMax(1), turnRateMax <- getTurnRate(0)
                // turnRateMin <- getTurnRate(1), speedMax <- getSpeed(0)
                VehicleHoverDynamics::setInitialParams(data, vehicleTemplate->getSpeed(0), vehicleTemplate->getTurnRate(1), vehicleTemplate->getTurnRate(0),
                                                       vehicleTemplate->getAccelerationMax(1), vehicleTemplate->getAccelerationMax(0));
            }
            data->release();
        }
    }
}

CreatureObject::~CreatureObject()
{
    --s_creatureCount;
    m_alternateTemplate = 0;                              // the original releases it here (the template library owns the reference)
    updateGroupMembership(this, m_group.get().getNetworkId(), NetworkId());   // this, &group, &invalid
    if (isInWorld())
        TangibleObject::removeFromWorld();
    delete m_defaultClothingTop;                          // virtual delete
    m_defaultClothingTop = 0;
    delete m_defaultClothingBottom;
    m_defaultClothingBottom = 0;
    if (Object *const icon = m_healingIconWatcher.getPointer())
    {
        m_healingIconWatcher = static_cast<Object *>(0);
        delete icon;
    }
}

CreatureObject *CreatureObject::asCreatureObject() { return this; }
const CreatureObject *CreatureObject::asCreatureObject() const { return this; }

// operator new(0xc4) + RemoteCreatureController constructor
void CreatureObject::createDefaultController() { setController(new RemoteCreatureController(this)); }

// ---------------------------------------------------------------------------------------------------------------------------------------
// variable callbacks

void CreatureObject::Callbacks::VisualPostureChanged::modified(CreatureObject &target, const uint8_t &oldValue, const uint8_t &value, bool) const
{
    target.visualPostureChanged(oldValue, value);
}

void CreatureObject::Callbacks::ServerPostureChanged::modified(CreatureObject &target, const uint8_t &oldValue, const uint8_t &value, bool) const
{
    target.serverPostureChanged(oldValue, value);
}

void CreatureObject::Callbacks::MoodChanged::modified(CreatureObject &target, const uint8_t &, const uint8_t &value, bool) const { target.moodChanged(value); }

void CreatureObject::Callbacks::AnimationMoodChanged::modified(CreatureObject &target, const std::string &, const std::string &value, bool) const
{
    target.animationMoodChanged(value);
}

void CreatureObject::Callbacks::LookAtTargetChanged::modified(CreatureObject &target, const CachedNetworkId &oldValue, const CachedNetworkId &value, bool) const
{
    target.lookAtTargetChanged(oldValue, value);
}

void CreatureObject::Callbacks::ScaleFactorChanged::modified(CreatureObject &target, const float &, const float &value, bool) const { target.scaleFactorChanged(value); }

void CreatureObject::Callbacks::StatesChanged::modified(CreatureObject &target, const uint64_t &oldValue, const uint64_t &value, bool) const
{
    target.statesChanged(oldValue, value);
}

void CreatureObject::Callbacks::GroupChanged::modified(CreatureObject &target, const CachedNetworkId &oldValue, const CachedNetworkId &value, bool) const
{
    target.groupChanged(oldValue, value);
}

void CreatureObject::Callbacks::GroupInviterChanged::modified(CreatureObject &target, const NetworkIdPair &oldValue, const NetworkIdPair &value, bool) const
{
    target.groupInviterChanged(oldValue, value);
}

void CreatureObject::Callbacks::PerformanceTypeChanged::modified(CreatureObject &target, const int &, const int &value, bool) const { target.performanceTypeChanged(value); }

void CreatureObject::Callbacks::RankChanged::modified(CreatureObject &, const uint8_t &, const uint8_t &, bool) const {}   // nothing happens on a rank change

void CreatureObject::Callbacks::AnimatingSkillData::modified(CreatureObject &target, const std::string &, const std::string &value, bool) const
{
    target.animatingSkillDataChanged(value);
}

void CreatureObject::Callbacks::AlternateAppearance::modified(CreatureObject &target, const std::string &, const std::string &value, bool) const
{
    target.alternateAppearanceChanged(value);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// postures / states / moods

// the visual posture changed
void CreatureObject::visualPostureChanged(uint8_t oldPosture, uint8_t newPosture)
{
    if (newPosture == P_dead || oldPosture == P_dead)
        setLocalizedNameDirty();                           // the corpse name decoration
    if (oldPosture == P_incapacitated || oldPosture == P_dead)
    {
        if (newPosture != P_dead && newPosture != P_incapacitated)
            setTimedFlag(false);   // this, false: leaving the incapacitated / dead postures clears the timed flag
    }
    once<VisualPostureChangedTransceiver>().emitMessage(*this);
    if (m_visualPosture.get() == m_serverPosture.get())
        m_postureRevertTimer = 5.0f;
}

// true starts the timed flag (duration 6.0 = 0x40c00000, elapsed 0) unless it is already set; false clears it (the duration and the elapsed time stay)
void CreatureObject::setTimedFlag(bool enable)
{
    if (!enable)
    {
        m_timedFlag = false;
        return;
    }
    if (m_timedFlag)
        return;
    m_timedFlag = true;
    m_timedFlagDuration = 6.0f;
    m_timedFlagElapsed = 0.0f;
}

// the server posture changed (server driven), restart the revert timer and tell the listeners
void CreatureObject::serverPostureChanged(uint8_t oldPosture, uint8_t newPosture)
{
    if (newPosture != oldPosture)
    {
        m_postureRevertTimer = 5.0f;
        once<ServerPostureChangedTransceiver>().emitMessage(*this);
    }
}

// sets the visual posture (and the collision flag that depends on it)
void CreatureObject::setVisualPosture(uint8_t posture)
{
    const uint8_t old = m_visualPosture.get();
    if (old == posture)
        return;

    // leaving dead / incapacitated for another posture is ignored while ConfigClientGame::getEnablePostIncapDeathPostureChangeLockoutPeriod
    // is set
    if ((old == P_dead || old == P_incapacitated) && posture != P_dead && posture != P_incapacitated && creatureBuildingHooks().postIncapDeathPostureChangeLockout())
        return;

    if (old == P_sitting && m_sittingOnChairAnimation)
    {
        // the chair animation ends (GamePlaybackScript::standFromChair)
        creatureBuildingHooks().standFromChair(*this);
        m_sittingOnChairAnimation = false;
    }
    else if (this == clientObjectHooks().getPlayer())
    {
        // the player gets a system message for the transitions of the upright / crouched / prone family: StringId::localize of the static ids
        // ("shared", "player_stand"), ("shared", "player_kneel"), ("shared", "player_prone")
        // then CuiSystemMessageManager::sendFakeSystemMessage(text, false).  Upright coming from skill animating (9) sends nothing.
        const char *text = 0;
        if (posture == P_upright && old != 9)
            text = "player_stand";
        else if (posture == P_crouched)
            text = "player_kneel";
        else if (posture == P_prone)
            text = "player_prone";
        if (text)
            creatureBuildingHooks().sendPostureMessage(StringId("shared", text));
    }

    if (posture == P_dead)
        creatureBuildingHooks().detachSounds(*this, 0.0f);   // Audio::detachSound(this, 0.0): the sounds attached to the creature stop

    m_visualPosture.set(posture);   // the variable's callback runs

    // tail: the collision property (+0x8c) byte +0x7e is cleared for the dead / incapacitated postures (14 / 13), set otherwise
    if (CollisionProperty *const collision = getCollisionProperty())
        collision->setCollidable(posture != P_dead && posture != P_incapacitated);
}

// setServerPosture
void CreatureObject::setServerPosture(uint8_t posture)
{
    if (!clientObjectHooks().getSinglePlayer())
    {
        Object *const player = clientObjectHooks().getPlayer();
        if (player == this && getController())
        {
            // the player's own posture goes through the controller as a command to the server
            CreatureController::requestPosture(posture);
            return;
        }
    }
    else
    {
        if (posture != P_sitting)
            setState(S_sittingOnChair, false);
        setVisualPosture(posture);
        m_serverPosture.set(posture);
    }
}

bool CreatureObject::hasState(uint8_t state) const
{
    // __allshl(1, movsx state): a count of 64 or more (every byte value from 64 up, the negative ones included) gives 0
    const uint64_t bit = state < 64 ? static_cast<uint64_t>(1) << state : 0;
    return (m_states.get() & bit) != 0;
}

void CreatureObject::setStates(uint64_t states)
{
    if (states != m_states.get())
        m_states.set(states);
}

void CreatureObject::setState(uint8_t state, bool value)
{
    const uint64_t bit = state < 64 ? static_cast<uint64_t>(1) << state : 0;   // __allshl: 0 for counts of 64 and more
    if (value)
        setStates(m_states.get() | bit);
    else
        setStates(m_states.get() & ~bit);
}

// the states changed; MountedCreature (bit 28) toggles the mount appearance
void CreatureObject::statesChanged(uint64_t oldStates, uint64_t newStates)
{
    once<StatesChangedTransceiver>().emitMessage(*this);
    const bool mountedNow = (newStates & 0x10000000u) != 0;
    const bool mountedBefore = (oldStates & 0x10000000u) != 0;
    if (mountedNow != mountedBefore)
    {
        if (mountedNow)
            mountStateSet();
        else
            mountStateCleared();
    }
}

void CreatureObject::setAttitude(uint8_t attitude)
{
    if (attitude != S_combatAttitudeEvasive && attitude != S_combatAttitudeNormal && attitude != S_combatAttitudeAggressive)
    {
        Warning("setAttitude bad attitude %d", static_cast<int>(static_cast<signed char>(attitude)));
        return;
    }
    if (!clientObjectHooks().getSinglePlayer())
    {
        if (clientObjectHooks().getPlayer() == this && getController())
        {
            CreatureController::requestAttitude(static_cast<int8_t>(attitude));
            return;
        }
    }
    setState(S_combatAttitudeEvasive, false);
    setState(S_combatAttitudeNormal, false);
    setState(S_combatAttitudeAggressive, false);
    setState(attitude, true);
}

uint8_t CreatureObject::getMood() const { return m_moodOverrideActive ? m_savedMood : m_mood.get(); }

void CreatureObject::setMood(uint8_t mood) { m_mood.set(mood); }

void CreatureObject::setMoodOverride(uint8_t mood, float time)
{
    if (!m_moodOverrideActive)
        m_savedMood = m_mood.get();
    m_moodOverrideTime = time;
    m_moodOverrideActive = true;
    m_moodOverrideSetting = true;
    setMood(mood);
    m_moodOverrideSetting = false;
}

void CreatureObject::setMoodFromClient(uint8_t mood)
{
    if (!clientObjectHooks().getSinglePlayer())
    {
        if (clientObjectHooks().getPlayer() == this && getController())
        {
            CreatureController::requestMood(mood);
            return;
        }
    }
    setMood(mood);
}

// the mood changed -> the animation mood (name looked up in the mood table)
void CreatureObject::moodChanged(uint8_t newMood)
{
    if (!m_moodOverrideSetting)
    {
        m_moodOverrideActive = false;
        m_moodOverrideTime = 0.0f;
        m_savedMood = 0;
    }
    // the animation mood name of the mood id (datatables/mood/mood.iff); falls back to the neutral mood when the lookup fails
    std::string name;
    if (!creatureBuildingHooks().getMoodAnimationName(newMood, name) && (newMood == 0 || !creatureBuildingHooks().getMoodAnimationName(0, name)))
        return;   // the lookup failed twice: the animation mood stays
    setAnimationMood(name);
}

void CreatureObject::setAnimationMood(const std::string &mood)
{
    if (mood != m_animationMood.get())
        m_animationMood.set(mood);
}

// the skeletal appearance learns the mood
void CreatureObject::animationMoodChanged(const std::string &mood)
{
    setAnimationEnvironmentMood(mood);
}

// animatingSkillDataChanged: CreatureWearables.cpp

void CreatureObject::setSayMode(uint8_t sayMode)
{
    // WarningStrictFatal("sayMode out of range") for values above 255 cannot happen with a byte argument
    m_sayMode.set(sayMode);
}

// the scale factor changed -> uniform scale and customization
void CreatureObject::scaleFactorChanged(float newScale)
{
    setScale(Vector(newScale, newScale, newScale));
    if (SkeletalAppearance2 *const skeletal = getAppearance() ? static_cast<SkeletalAppearance2 *>(getAppearance()->asSkeletalAppearance2()) : 0)
    {
        skeletal->getAnimationResolver().recreateAnimationControllers(false);   // the animations pick up the new scale
        registerAnimationMessageCallback();
    }
    scaleRiderSaddle();   // scales the saddle object of the mount by the inverse scale
}

void CreatureObject::setScaleFactor(float scale)
{
    if (scale <= 0.001f)
        scale = 1.0f;
    if (scale != m_scaleFactor.get())
        m_scaleFactor.set(scale);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// attributes

void CreatureObject::setAttributes(int attribute, int current, int maximum, int wounds)
{
    int clampedMax = std::max(maximum, 0);
    int clampedWounds = std::max(wounds, 0);
    clampedWounds = std::min(clampedWounds, clampedMax);
    int clampedCurrent = std::max(current, 0);
    clampedCurrent = std::min(clampedCurrent, clampedMax - clampedWounds);

    m_attributes.set(static_cast<unsigned>(attribute), clampedCurrent);
    m_maxAttributes.set(static_cast<unsigned>(attribute), clampedMax);
    m_attributeWounds.set(static_cast<unsigned>(attribute), clampedWounds);
    if (m_shockWounds.get() != 0)
        m_shockWounds.set(0);
}

// the drops of the current attributes are accumulated for the damage display (health 0, action 3, mind 6)
void CreatureObject::attributeSet(const unsigned int index, const int &oldValue, const int &newValue)
{
    if (newValue <= oldValue)
    {
        const int drop = oldValue - newValue;
        if (index == 0)
            m_damageTakenOfFrame[0] += drop;
        else if (index == 3)
            m_damageTakenOfFrame[1] += drop;
        else if (index == 6)
            m_damageTakenOfFrame[2] += drop;
    }
}

// wounds only ever increase the display value
void CreatureObject::attributeWoundSet(const unsigned int index, const int &oldValue, const int &newValue)
{
    if (newValue - oldValue >= 0)
        m_woundsTakenOfFrame[index / 3] += newValue - oldValue;
}

void CreatureObject::getAttributeChangeTotals(int &health, int &action, int &mind) const
{
    health = m_damageTakenOfFrame[0];
    action = m_damageTakenOfFrame[1];
    mind = m_damageTakenOfFrame[2];
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// skills / skill mods

bool CreatureObject::hasSkill(const SkillObject *skill) const { return m_skills.get().find(skill) != m_skills.get().end(); }

bool CreatureObject::addSkill(const SkillObject *skill)
{
    if (hasSkill(skill))
        return false;
    m_skills.insert(skill);
    if (skill)
    {
        // every command the skill provides is added to the player
        const std::vector<std::string> &commands = skill->getCommandsProvided();
        for (size_t i = 0; i < commands.size(); ++i)
            addCommand(commands[i]);
    }
    return true;
}

bool CreatureObject::removeSkill(const SkillObject *skill)
{
    if (!hasSkill(skill))
        return false;
    m_skills.erase(skill);
    if (skill)
    {
        const std::vector<std::string> &commands = skill->getCommandsProvided();
        for (size_t i = 0; i < commands.size(); ++i)
            removeCommand(commands[i]);
    }
    return true;
}

// the value of a skill mod (base + bonus), capped by the maximum skill mod
int CreatureObject::getSkillModValue(const std::string &name) const
{
    int value = 0;
    Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject>::const_iterator i = m_skillMods.find(name);
    if (i != m_skillMods.end())
        value = i->second.first;   // +0x1c of the map node (the first of the pair)
    const int maximum = ConfigSharedGame::getMaxCreatureSkillModBonus();
    return value > maximum ? maximum : value;
}

int CreatureObject::getTotalSkillPoints() const
{
    int total = 0;
    for (std::set<const SkillObject *>::const_iterator i = m_skills.get().begin(); i != m_skills.get().end(); ++i)
        if (*i)
            total += (*i)->getPointsRequired();
    return total;
}

void CreatureObject::skillsChanged() { once<SkillsChangedTransceiver>().emitMessage(*this); }
void CreatureObject::maxAttributesChanged() { once<MaxAttributesChangedTransceiver>().emitMessage(*this); }
void CreatureObject::skillModsChanged() { once<SkillModsChangedTransceiver>().emitMessage(*this); }
void CreatureObject::missionCriticalObjectsChanged() { once<MissionCriticalTransceiver>().emitMessage(*this); }

// walks the set (+0x700) from its leftmost node to the header and compares each node's second id (+0x18 / +0x1c) with `id`
bool CreatureObject::isGroupMissionCriticalObject(const NetworkId &id) const
{
    for (Archive::AutoDeltaSet<NetworkIdPair, CreatureObject>::const_iterator i = m_missionCriticalObjects.begin(); i != m_missionCriticalObjects.end(); ++i)
        if (i->second == id)
            return true;
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// movement values

float CreatureObject::getMovementScale() const
{
    if (hasState(S_mountedCreature) && m_isPlayerMount)
        if (CreatureObject *const player = clientObjectHooks().getPlayer() ? clientObjectHooks().getPlayer()->asClientObject()->asCreatureObject() : 0)
            return player->getMovementScale();
    return m_movementScale.get();
}

float CreatureObject::getMovementPercent() const
{
    if (hasState(S_mountedCreature) && m_isPlayerMount)
        if (CreatureObject *const player = clientObjectHooks().getPlayer() ? clientObjectHooks().getPlayer()->asClientObject()->asCreatureObject() : 0)
            return player->getMovementPercent();
    return m_movementPercent.get();
}

// returns the extended precision product, scale * percent * speed
double CreatureObject::getRunSpeedExact(bool ignoreMountOverride) const
{
    float speed = m_runSpeed.get();
    if (!ignoreMountOverride && hasState(S_mountedCreature))
    {
        if (GameObjectTypes::isTypeOf(getGameObjectType(), GameObjectTypes::GOT_vehicle))
        {
            if (const VehicleHoverDynamics *const hover = hoverDynamicsOf(*this))
                speed = hover->getSpeedMax();   // +0xc: the maximum speed of the hover dynamics
        }
        else if (m_isPlayerMount)
            if (CreatureObject *const player = clientObjectHooks().getPlayer() ? clientObjectHooks().getPlayer()->asClientObject()->asCreatureObject() : 0)
                speed = player->m_runSpeed.get();
    }
    return static_cast<double>(getMovementScale()) * static_cast<double>(getMovementPercent()) * static_cast<double>(speed);
}

float CreatureObject::getRunSpeed(bool ignoreMountOverride) const { return static_cast<float>(getRunSpeedExact(ignoreMountOverride)); }

double CreatureObject::getWalkSpeedExact(bool ignoreMountOverride) const
{
    float speed = m_walkSpeed.get();
    if (!ignoreMountOverride && hasState(S_mountedCreature))
    {
        if (GameObjectTypes::isTypeOf(getGameObjectType(), GameObjectTypes::GOT_vehicle))
        {
            if (const VehicleHoverDynamics *const hover = hoverDynamicsOf(*this))
                speed = static_cast<float>(static_cast<double>(hover->getSpeedMax()) * 0.5);   // the maximum speed of the hover dynamics times 0.5 (stored to the float local)
        }
        else if (m_isPlayerMount)
            if (CreatureObject *const player = clientObjectHooks().getPlayer() ? clientObjectHooks().getPlayer()->asClientObject()->asCreatureObject() : 0)
                if (player->getMountedCreature() == this)   // the player rides this mount
                    speed = player->m_walkSpeed.get();
    }
    return static_cast<double>(getMovementScale()) * static_cast<double>(getMovementPercent()) * static_cast<double>(speed);
}

float CreatureObject::getWalkSpeed(bool ignoreMountOverride) const { return static_cast<float>(getWalkSpeedExact(ignoreMountOverride)); }

float CreatureObject::getMinimumMovementSpeed(bool ignoreMountOverride) const
{
    const float walk = getWalkSpeed(ignoreMountOverride);
    const float run = getRunSpeed(ignoreMountOverride);
    return walk <= run ? walk : run;
}

double CreatureObject::getTurnRateExact(float speed, bool ignoreMountOverride) const
{
    const SharedCreatureObjectTemplate *const t = dynamic_cast<const SharedCreatureObjectTemplate *>(getObjectTemplate());
    if (hasState(S_mountedCreature) && !ignoreMountOverride && GameObjectTypes::isTypeOf(getGameObjectType(), GameObjectTypes::GOT_vehicle))
        if (const VehicleHoverDynamics *const hover = hoverDynamicsOf(*this))
            return hover->getTurnRateForSpeedDegreesExact(speed) * static_cast<double>(m_turnScale.get());   // the turn rate of the hover dynamics at this speed times the turn scale (+0x6b0)
    if (!t)
        return 0.0;
    const double scale = static_cast<double>(m_turnScale.get());
    if (static_cast<double>(speed) <= getWalkSpeedExact(false))
        return static_cast<double>(t->getTurnRateMax(1)) * scale;
    return static_cast<double>(t->getTurnRateMax(0)) * scale;
}

float CreatureObject::getTurnRate(float speed, bool ignoreMountOverride) const { return static_cast<float>(getTurnRateExact(speed, ignoreMountOverride)); }

double CreatureObject::getAccelerationExact(float speed, bool ignoreMountOverride) const
{
    const SharedCreatureObjectTemplate *const t = dynamic_cast<const SharedCreatureObjectTemplate *>(getObjectTemplate());
    if (hasState(S_mountedCreature) && !ignoreMountOverride && GameObjectTypes::isTypeOf(getGameObjectType(), GameObjectTypes::GOT_vehicle))
        if (const VehicleHoverDynamics *const hover = hoverDynamicsOf(*this))
            return hover->getAccelForSpeedExact(speed) * static_cast<double>(m_accelPercent.get());   // the acceleration of the hover dynamics at this speed times the acceleration percent (+0x69c); no acceleration scale
    if (!t)
        return 0.0;
    const double percent = static_cast<double>(m_accelPercent.get());
    const double scale = static_cast<double>(m_accelScale.get());
    if (static_cast<double>(speed) <= getWalkSpeedExact(false))
        return static_cast<double>(t->getAccelerationMax(1)) * percent * scale;
    return static_cast<double>(t->getAccelerationMax(0)) * percent * scale;
}

float CreatureObject::getAcceleration(float speed, bool ignoreMountOverride) const { return static_cast<float>(getAccelerationExact(speed, ignoreMountOverride)); }

// the warp tolerance of the creature template
float CreatureObject::getWarpTolerance() const
{
    const SharedCreatureObjectTemplate *const t = dynamic_cast<const SharedCreatureObjectTemplate *>(getObjectTemplate());
    return t ? t->getWarpTolerance() : 0.0f;
}

void CreatureObject::setMovementScale(float value) { if (value != m_movementScale.get()) m_movementScale.set(value); }
void CreatureObject::setAccelScale(float value) { if (value != m_accelScale.get()) m_accelScale.set(value); }
void CreatureObject::setTurnScale(float value) { if (value != m_turnScale.get()) m_turnScale.set(value); }

float CreatureObject::getSwimHeight() const
{
    const SharedCreatureObjectTemplate *const t = dynamic_cast<const SharedCreatureObjectTemplate *>(getObjectTemplate());
    return t ? static_cast<float>(static_cast<double>(t->getSwimHeight()) * static_cast<double>(m_scaleFactor.get())) : 0.0f;
}

float CreatureObject::getCameraHeight() const
{
    const SharedCreatureObjectTemplate *const t = dynamic_cast<const SharedCreatureObjectTemplate *>(getObjectTemplate());
    return t ? static_cast<float>(static_cast<double>(t->getCameraHeight()) * static_cast<double>(m_scaleFactor.get())) : 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// level / group / targets

// the level of the group for grouped creatures
int CreatureObject::getLevel() const
{
    if (Object *const groupObject = m_group.get().getObject())
    {
        int groupLevel = 0;
        if (creatureBuildingHooks().getGroupLevel(*groupObject, groupLevel))   // *(short *)(group + 0x328)
            return groupLevel;
    }
    return m_level.get();
}

void CreatureObject::setLevel(int level)
{
    const int16_t value = static_cast<int16_t>(level);
    if (value != m_level.get())
        m_level.set(value);
}

void CreatureObject::setLookAtTarget(const CachedNetworkId &target)
{
    if (clientObjectHooks().getPlayer() == this)
    {
        s_localPlayerLookAtTarget = target;   // assignment
        if (CreatureController *const controller = dynamic_cast<CreatureController *>(getController()))
            controller->setLookAtTarget(target);
    }
    m_lookAtTarget.set(target);
    setLookAtTargetFlags(0x70);
    // in the original the ship the player pilots learns the target; that call is not made here
}

void CreatureObject::setLookAtTargetFlags(int flags)
{
    m_lookAtTargetFlags = flags;
    // x2: the target indicator of the user interface is refreshed (UNIMPLEMENTED), and the player's ship target display
}

// the look at target changed
void CreatureObject::lookAtTargetChanged(const CachedNetworkId &oldTarget, const CachedNetworkId &newTarget)
{
    // the local player's global look-at target is the one to follow: when the creature's new target differs, retarget
    (void)oldTarget;
    if (newTarget.getNetworkId() != s_localPlayerLookAtTarget.getNetworkId())
    {
        setLookAtTarget(s_localPlayerLookAtTarget);
        return;
    }
    once<LookAtTargetChangedTransceiver>().emitMessage(*this);
}

// the group changed.  The registry entry is updated for every creature; GroupChanged (the group window refreshes on it) is emitted only when the creature is the
// local player (Game::getPlayer == this) and the group id really changed (the CachedNetworkId != test).
void CreatureObject::groupChanged(const CachedNetworkId &oldGroup, const CachedNetworkId &newGroup)
{
    updateGroupMembership(this, oldGroup.getNetworkId(), newGroup.getNetworkId());
    if (clientObjectHooks().getPlayer() == this && oldGroup.getNetworkId() != newGroup.getNetworkId())
        once<GroupChangedTransceiver>().emitMessage(*this);
}

void CreatureObject::groupInviterChanged(const NetworkIdPair &oldValue, const NetworkIdPair &newValue)
{
    (void)oldValue;
    (void)newValue;
    creatureBuildingHooks().groupInviterChanged(*this);                           // GroupManager (the invitation window / auto rejection), then the message
    once<GroupInviterChangedTransceiver>().emitMessage(*this);
}

void CreatureObject::performanceTypeChanged(int newType)
{
    if (newType > 0)
        creatureBuildingHooks().startPerformance(*this);   // PlayerMusicManager::startPerformance
    else if (newType == 0)
        creatureBuildingHooks().stopPerformance(*this);    // PlayerMusicManager::stopPerformance
}

// the registry entry of the group (the creatures were registered by groupChanged); without a group the creature alone
void CreatureObject::getGroupMembers(const CreatureObject &creature, std::set<CreatureObject *> &members)
{
    members.clear();
    const NetworkId &group = creature.m_group.get().getNetworkId();
    if (!group.isValid())
    {
        members.insert(const_cast<CreatureObject *>(&creature));
        return;
    }
    const GroupMembership &membership = groupMembership();
    const GroupMembership::const_iterator found = membership.find(group);
    if (found != membership.end())
        for (std::set<const CreatureObject *>::const_iterator i = found->second.begin(); i != found->second.end(); ++i)
            members.insert(const_cast<CreatureObject *>(*i));   // the registry only holds creatures that registered themselves (non-const objects)
}

void CreatureObject::alternateAppearanceChanged(const std::string &newName)
{
    if (newName != m_alternateAppearanceName.get() || true)
        setAlternateAppearance(newName);
}

WeaponObject *CreatureObject::getCurrentWeapon() const
{
    return dynamic_cast<WeaponObject *>(m_currentWeapon.get().getObject());
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// related objects

ClientObject *CreatureObject::getObjectInSlot(const char *slotName) const
{
    if (!slotName)
        return 0;
    // improvement ([ClientImprovements] fastAlters): CreatureObject::alter asks for the "ghost" slot of every creature every frame
    // (getPlayerObject); the slot id of the name comes from SlotIdManager's small cache instead of a normalised copy, its crc and a binary search (the same id)
    SlotId slot;
    if (FastAlters::isOnHere())
    {
        slot = SlotIdManager::findSlotIdCached(slotName);
        if (FastAlters::isVerifying())
            FastAlters::noteVerify(slot == SlotIdManager::findSlotId(std::string(slotName)), "CreatureObject::getObjectInSlot: the slot id of the name");
    }
    else
        slot = SlotIdManager::findSlotId(std::string(slotName));
    if (slot == SlotId::invalid)
    {
        Warning("invalid slot %s", slotName);
        return 0;
    }
    SlottedContainer *const container = static_cast<SlottedContainer *>(const_cast<CreatureObject *>(this)->getSlottedContainerProperty());
    if (!container)
        return 0;
    Container::ContainerErrorCode error = Container::CEC_Success;
    CachedNetworkId item(container->getObjectInSlot(slot, error));
    Object *const object = item.getObject();
    return object ? object->asClientObject() : 0;
}

// the "ghost" slot, dynamic_cast ClientObject -> PlayerObject
PlayerObject *CreatureObject::getPlayerObject()
{
    return dynamic_cast<PlayerObject *>(getObjectInSlot("ghost"));
}

const PlayerObject *CreatureObject::getPlayerObject() const
{
    return dynamic_cast<const PlayerObject *>(getObjectInSlot("ghost"));
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the forwards to the PlayerObject.  Each one fetches the ghost first and does nothing without one.

// the function-local static empty list is what a creature without a ghost answers
const std::vector<std::string> &CreatureObject::getCommands() const
{
    static const std::vector<std::string> s_noCommands;
    const PlayerObject *const ghost = getPlayerObject();
    return ghost ? ghost->getCommands() : s_noCommands;
}

// the unrolled scan (four entries per loop) of getCommands for an exactly equal name
bool CreatureObject::hasCommand(const std::string &name) const
{
    const std::vector<std::string> &commands = getCommands();
    return std::find(commands.begin(), commands.end(), name) != commands.end();
}

// returns the static empty vector when the creature has no player object
const CreatureObject::DraftSchematicVector &CreatureObject::getDraftSchematics() const
{
    static const DraftSchematicVector s_noSchematics;
    const PlayerObject *const ghost = getPlayerObject();
    return ghost ? ghost->getDraftSchematics() : s_noSchematics;
}

void CreatureObject::addDraftSchematic(uint32_t serverCrc, uint32_t sharedCrc)
{
    if (PlayerObject *const ghost = getPlayerObject())
        ghost->addDraftSchematic(serverCrc, sharedCrc);
}
void CreatureObject::addCommand(const std::string &name)
{
    if (PlayerObject *const ghost = getPlayerObject())
        ghost->addCommand(name);
}
void CreatureObject::removeDraftSchematic(uint32_t serverCrc, uint32_t sharedCrc)
{
    if (PlayerObject *const ghost = getPlayerObject())
        ghost->removeDraftSchematic(serverCrc, sharedCrc);
}
void CreatureObject::removeCommand(const std::string &name)
{
    if (PlayerObject *const ghost = getPlayerObject())
        ghost->removeCommand(name);
}
void CreatureObject::setExperience(const std::string &name, int amount)
{
    if (PlayerObject *const ghost = getPlayerObject())
        ghost->setExperience(name, amount);
}
bool CreatureObject::getExperience(const std::string &name, int &amount) const
{
    const PlayerObject *const ghost = getPlayerObject();
    if (ghost)
        return ghost->getExperience(name, amount);
    amount = 0;
    return false;
}
int CreatureObject::getExperimentationPoints() const
{
    const PlayerObject *const ghost = getPlayerObject();
    return ghost ? ghost->getExperimentationPoints() : 0;
}
int CreatureObject::getCraftingStage() const
{
    const PlayerObject *const ghost = getPlayerObject();
    return ghost ? ghost->getCraftingStage() : 0;
}

ClientObject *CreatureObject::getInventory() const { return getObjectInSlot("inventory"); }
ClientObject *CreatureObject::getDatapad() const { return getObjectInSlot("datapad"); }
ClientObject *CreatureObject::getBank() const { return getObjectInSlot("bank"); }             // the slot name pointer is "bank"

// the mount creature that contains this creature (only mountable creatures count)
CreatureObject *CreatureObject::getMountedCreature() const
{
    const ContainedByProperty *const containedBy = getContainedByProperty();
    Object *const container = containedBy ? containedBy->getContainedBy() : 0;
    ClientObject *const clientObject = container ? container->asClientObject() : 0;
    CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : 0;
    return (creature && (creature->getCondition() & 0x1000) != 0) ? creature : 0;
}

CreatureObject *CreatureObject::getRider() const
{
    if (!hasState(S_mountedCreature))
        return 0;
    SlottedContainer *const container = static_cast<SlottedContainer *>(const_cast<CreatureObject *>(this)->getSlottedContainerProperty());
    if (!container)
        return 0;
    Container::ContainerErrorCode error = Container::CEC_Success;
    CachedNetworkId item(container->getObjectInSlot(s_riderSlot, error));
    Object *const object = item.getObject();
    if (!object || error != Container::CEC_Success)
        return 0;
    ClientObject *const clientObject = object->asClientObject();
    return clientObject ? clientObject->asCreatureObject() : 0;
}

void CreatureObject::updateRidingState() { m_hasMount = getMountedCreature() != 0; }

// ---------------------------------------------------------------------------------------------------------------------------------------
// wearables / appearance

// applies the stored appearance data (customization) to every worn object
void CreatureObject::applyWearableData()
{
    const std::vector<WearableEntry> entries = m_wearableData.get();   // a copy: applying can change the list
    for (size_t i = 0; i < entries.size(); ++i)
    {
        Object *const object = NetworkIdManager::getObjectById(entries[i].networkId);
        ClientObject *const clientObject = object ? object->asClientObject() : 0;
        TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : 0;
        if (tangible)
            tangible->setAppearanceData(entries[i].appearanceData);
    }
}

// switches to the alternate appearance shared template (or back to the normal one for an empty name)
void CreatureObject::setAlternateAppearance(const std::string &sharedTemplateName)
{
    if (sharedTemplateName.empty())
    {
        m_alternateTemplate = 0;
    }
    else
    {
        const ObjectTemplate *const found = ObjectTemplateList::fetch(sharedTemplateName.c_str());
        m_alternateTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(found);
        if (found && !m_alternateTemplate)
        {
            const std::string id = getNetworkId().getValueString();
            Warning("invalid: object id=[%s] specified a non SharedCreatureObjectTemplate-derived shared object template [%s], resetting to constructor object template.",
                    id.c_str(), sharedTemplateName.c_str());
        }
    }
    createAppearance();
}

// creates the appearance from the effective template (the alternate one when set)
void CreatureObject::createAppearance()
{
    const SharedObjectTemplate *const effective = m_alternateTemplate ? static_cast<const SharedObjectTemplate *>(m_alternateTemplate) : dynamic_cast<const SharedObjectTemplate *>(getObjectTemplate());
    if (!effective)
    {
        const std::string id = getNetworkId().getValueString();
        Warning("createAppearance(): object id=[%s]: effective shared object template is NULL.", id.c_str());
        return;
    }
    const std::string &appearanceName = effective->getAppearanceFilename();
    if (appearanceName.empty())
    {
        const std::string id = getNetworkId().getValueString();
        Warning("CreatureObject::createAppearance(): object id=[%s]: no appearance template name found, keeping existing appearance.", id.c_str());
        return;
    }
    if (const Appearance *const current = getAppearance())
        if (const AppearanceTemplate *const currentTemplate = current->getAppearanceTemplate())
            if (appearanceName == currentTemplate->getName())
                return;   // the same appearance template is already used

    setAppearanceByName(appearanceName.c_str());
    setAnimationEnvironmentMood(m_animationMood.get());
    delete m_defaultClothingTop;                    // the old default clothing is rebuilt below
    m_defaultClothingTop = 0;
    delete m_defaultClothingBottom;
    m_defaultClothingBottom = 0;
    updateDefaultClothing();
    registerAnimationMessageCallback();
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// virtuals

// called from alter for the local player
void CreatureObject::setPlayerSpecificCallbacks()
{
    m_skillMods.setOnErase(this, &CreatureObject::skillModsEntryChanged);      // +0x798
    m_skillMods.setOnInsert(this, &CreatureObject::skillModsEntryChanged);     // +0x79c
    m_skillMods.setOnSet(this, &CreatureObject::skillModsEntrySet);            // +0x7a0
    m_skills.setOnChanged(this, &CreatureObject::skillsChanged);               // +0x620
    m_maxAttributes.setOnChanged(this, &CreatureObject::maxAttributesChanged); // +0x464
    m_lookAtTarget.setSourceObject(this);                                      // +0x5bc
    m_groupInviter.setSourceObject(this);                                      // +0x814

    if (clientObjectHooks().getSinglePlayer() && clientObjectHooks().getPlayer() == this)
    {
        // single player startup: a PlayerObject from "object/player/shared_player.iff" set up from the template slot arrangement, and the starter skills
        // combat_marksman_novice, combat_rangedspecialize_pistol and combat_general (commands)
        unimplemented("CreatureObject::setPlayerSpecificCallbacks: single player startup (shared_player.iff PlayerObject, starter skills)");
    }

    if (!getPlayerObject())
        Warning("CreatureObject::setPlayerSpecificCallbacks could not find PlayerObject for player!");
    else
        getPlayerObject()->setPlayerSpecificCallbacks();

    once<MessageDispatch::Transceiver<const CreatureObject &, CreatureObject::Messages::PlayerSetup> >().emitMessage(*this);
    s_localPlayerLookAtTarget = m_lookAtTarget.get();
}

// CreatureMount.cpp

void CreatureObject::containedByModified(const NetworkId &oldValue, const NetworkId &newValue, bool local)
{
    const bool wasMounted = m_hasMount;
    const int oldSeatType = m_seatType;
    TangibleObject::containedByModified(oldValue, newValue, local);
    updateRidingState();
    updateSeatType();
    updateTransformModifiers();
    const bool isMounted = m_hasMount;
    const int newSeatType = m_seatType;
    if (!wasMounted)
    {
        if (isMounted)
            riderMounted();
    }
    else if (!isMounted)
        riderDismounted(oldValue);
    if (oldSeatType != newSeatType)
    {
        if (oldSeatType == 1)
            leaveShipPilotSeat(oldValue);
        else if (oldSeatType == 3)
            leaveShipOperationsSeat(oldValue);
        else if (oldSeatType == 2)
        {
            // leaving the droid seat does nothing (an empty function)
        }
        else if (oldSeatType > 3 && oldSeatType < 12)
            leaveShipGunnerSeat(oldValue, oldSeatType - 4);
        setLookAtTarget(CachedNetworkId());                    // this, &cms_invalid
    }
    applyShowMesh();                                           // skeletal appearance +0x64
}

void CreatureObject::arrangementModified(int oldValue, int newValue, bool local)
{
    const int oldSeatType = m_seatType;
    TangibleObject::arrangementModified(oldValue, newValue, local);
    updateSeatType();
    updateTransformModifiers();
    const int newSeatType = m_seatType;
    if (oldSeatType != newSeatType)
    {
        if (newSeatType == 1)
            enterShipPilotSeat();
        else if (newSeatType == 2)
            enterShipDroidSeat();
        else if (newSeatType == 3)
            enterShipOperationsSeat();
        else if (newSeatType > 3 && newSeatType < 12)
        {
            if (oldSeatType > 3 && oldSeatType < 12)
            {
                // moving between gunner seats of one container: the old seat is left towards the container (getContainedByProperty)
                if (const ContainedByProperty *const containedBy = getContainedByProperty())
                    leaveShipGunnerSeat(containedBy->getContainedByNetworkId(), oldSeatType - 4);
            }
            enterShipGunnerSeat(newSeatType - 4);
        }
        setLookAtTarget(CachedNetworkId());                    // this, &cms_invalid
    }
    applyShowMesh();                                           // skeletal appearance +0x64
}

void CreatureObject::addedToContainer(ClientObject &containedObject, int arrangement)
{
    bool attach = true;
    if ((getCondition() & 0x1000) != 0)
    {
        // a mount maps the appearance of the contained object by the mount's appearance (WearableAppearanceMap); a forbidden wearable is not attached
        if (containedObject.getAppearance() && getAppearance())
        {
            const char *const sourceName = containedObject.getAppearance()->getAppearanceTemplateName();
            const char *const wearerName = getAppearance()->getAppearanceTemplateName();
            if (sourceName && wearerName)
            {
                const TemporaryCrcString source(sourceName, false);
                const TemporaryCrcString wearer(wearerName, false);
                const WearableAppearanceMap::MapResult result = WearableAppearanceMap::getMapResultForWearableAndWearer(source, wearer);
                if (result.hasMapping())
                {
                    if (result.isWearableForbidden())
                        attach = false;
                    else if (const CrcString *const mapped = result.getMappedWearableAppearanceName())
                    {
                        if (source != *mapped)
                            containedObject.setAppearanceByName(mapped->getString());
                    }
                }
            }
        }
    }
    else
    {
        // the contained object takes the appearance of the wearer's species / gender when the appearance table has one
        std::string appearancePath;
        if (isAppearanceWearable(containedObject, &appearancePath))
            if (Appearance *const containedAppearance = containedObject.getAppearance())
                if (const AppearanceTemplate *const containedTemplate = containedAppearance->getAppearanceTemplate())
                    if (std::strcmp(containedTemplate->getName(), appearancePath.c_str()) != 0)
                        containedObject.setAppearanceByName(appearancePath.c_str());
    }
    if (attach)
        attachContainedObject(containedObject, arrangement);           // ClientObject::addedToContainer, wear / attach, OnEquipped, slot 39
    TangibleObject::addedToContainer(containedObject, arrangement);   // the original emits it a second time
    updateDefaultClothing();
    if (clientObjectHooks().getSinglePlayer() && clientObjectHooks().getPlayer() == this)
    {
        if (WeaponObject *const weapon = dynamic_cast<WeaponObject *>(&containedObject))
        {
            const CachedNetworkId id(*weapon);
            if (id.getNetworkId() != m_currentWeapon.get().getNetworkId())
                m_currentWeapon.set(id);
        }
    }
}

void CreatureObject::removedFromContainer(ClientObject &containedObject)
{
    // the skeletal appearance lets go of the worn object, ClientObject::removedFromContainer runs and slot 39 is called; the caller then
    // runs ClientObject::removedFromContainer once more (the original really emits the removal twice)
    detachContainedObject(containedObject);
    TangibleObject::removedFromContainer(containedObject);
    updateDefaultClothing();
    if (clientObjectHooks().getSinglePlayer() && clientObjectHooks().getPlayer() == this)
    {
        if (m_currentWeapon.get().getNetworkId() == containedObject.getNetworkId() && m_currentWeapon.get().getNetworkId().isValid())
            m_currentWeapon.set(CachedNetworkId());
    }
}

// slot 38: the corpse decoration of the name
void CreatureObject::filterLocalizedName(Unicode::String &localizedName) const
{
    TangibleObject::filterLocalizedName(localizedName);
    if (m_visualPosture.get() == P_dead)
        clientObjectHooks().tangibleDecorateName(*this, "obj_n", "corpse_name_prose", localizedName);   // prose formatter: StringId("obj_n", "corpse_name_prose")
}

// slot 43: the mountable condition bit (bit 12) toggles the mount appearance
void CreatureObject::conditionModified(int oldCondition, int newCondition)
{
    TangibleObject::conditionModified(oldCondition, newCondition);
    if (((static_cast<unsigned>(oldCondition) >> 12) & 1u) != ((static_cast<unsigned>(newCondition) >> 12) & 1u))
    {
        if ((static_cast<unsigned>(newCondition) >> 12) & 1u)
            becomeMountable();
        else
        {
            const std::string id = getNetworkId().getValueString();
            Warning("Mount id=[%s],template=[%s] just became non-mountable.  Unexpected, we don't have visual support for this.", id.c_str(), getObjectTemplateName());
        }
    }
}

// slot 40: the pvp flags of the master (pets inherit them)
uint32_t CreatureObject::getPvpFlags() const
{
    if (m_masterId.get().isValid())
        if (TangibleObject *const master = dynamic_cast<TangibleObject *>(NetworkIdManager::getObjectById(m_masterId.get())))
            return master->getPvpFlags();
    return TangibleObject::getPvpFlags();
}

uint32_t CreatureObject::getPvpFaction() const
{
    if (m_masterId.get().isValid())
        if (TangibleObject *const master = dynamic_cast<TangibleObject *>(NetworkIdManager::getObjectById(m_masterId.get())))
            return master->getPvpFaction();
    return TangibleObject::getPvpFaction();
}

void CreatureObject::endBaselines()
{
    TangibleObject::endBaselines();
    if (m_seatType == 2)
        setAnimationMood("");         // the empty string
    setAnimationEnvironmentMood(m_animationMood.get());   // the skeletal appearance learns the baseline mood
    // the swim height of the footprint (getSwimHeight), then the blob shadow: a ShadowBlobObject
    // of twice the scaled collision radius of the template (SharedCreatureObjectTemplate::getCollisionRadius) is a child object when the radius is positive
    if (CollisionProperty *const collision = getCollisionProperty())
        if (Footprint *const footprint = collision->getFootprint())
            footprint->setSwimHeight(getSwimHeight());
    if (const SharedCreatureObjectTemplate *const creatureTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(getObjectTemplate()))
    {
        const float collisionRadius = creatureTemplate->getCollisionRadius();
        if (collisionRadius > 0.0f)
        {
            const double scaledRadius = static_cast<double>(m_scaleFactor.get()) * static_cast<double>(collisionRadius);   // the scale factor (+0x734) times the radius
            Object *const blob = creatureBuildingHooks().createShadowBlob(static_cast<float>(scaledRadius + scaledRadius));            // twice the scaled radius
            if (blob)                                                                                                       // (the original's operator new does not fail)
                addChildObject_o(blob);
        }
    }
    doPostContainerChangeProcessing();   // before the worn objects are created

    // the worn objects of other creatures are created from the wearable list (the player's own come with the container baselines)
    if (clientObjectHooks().getPlayer() != this)
    {
        if (!createWearableDataObjects())   // a crc that is not in the template table leaves endBaselines (nothing after it runs)
            return;
    }

    // from now on changes of the wearable list create / destroy / re-customize the worn objects (+0x948 erase, +0x94c insert, +0x944 changed)
    m_wearableData.setOnErase(this, &CreatureObject::wearableDataErased);
    m_wearableData.setOnInsert(this, &CreatureObject::wearableDataInserted);
    m_wearableData.setOnChanged(this, &CreatureObject::applyWearableData);

    // the visual posture starts as the server posture of the baseline (the callback
    // runs).  setVisualPosture is not used here: no posture lockout, no chair / corpse handling
    m_visualPosture.set(m_serverPosture.get());

    if (m_visualPosture.get() == P_sitting && hasState(S_sittingOnChair))
    {
        m_sittingOnChairAnimation = true;
        // GamePlaybackScript::sitCreatureOnChair(this, this, 0): a creature that comes into view (or
        // the player at login) already sitting on a chair has no chair object to align to, the original passes the creature itself
        creatureBuildingHooks().sitCreatureOnChair(*this, *this);
    }
    if (CreatureController *const controller = dynamic_cast<CreatureController *>(getController()))   // *(this + 0x2c), RTTI
    {
        controller->setAnimationPosture(m_visualPosture.get(), true, false);
        controller->slot15(0.0f);
    }
    scaleRiderSaddle();
    if (hasState(S_mountedCreature))
        if (CreatureObject *const rider = getRider())
            rider->riderMounted();
    applyShowMesh();                                                     // skeletal appearance +0x64
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// alter

float CreatureObject::alter(float time)
{
    if (GameObjectTypes::isTypeOf(getGameObjectType(), GameObjectTypes::GOT_vehicle))   // a vehicle shows no mesh of its own (its saddle appearance is drawn); turns it on again
        if (Appearance *const appearance = getAppearance())
            if (SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()))
                skeletal->setShowMesh(false);                    // *(skeletal + 0x64) = 0

    if (PlayerObject *const player = getPlayerObject())
        player->alterPlayer(time);

    const float result = TangibleObject::alter(time);
    if (result == AlterResult::cms_kill)
        return result;

    if ((getCondition() & 0x1000) != 0)
    {
        // mountable creature: is it the local player's mount?
        Object *const player = clientObjectHooks().getPlayer();
        const ClientObject *const playerClient = player ? player->asClientObject() : 0;
        const CreatureObject *const playerCreature = playerClient ? const_cast<ClientObject *>(playerClient)->asCreatureObject() : 0;
        m_isPlayerMount = playerCreature && playerCreature->m_hasMount && playerCreature->getMountedCreature() == this;
        if (CollisionProperty *const collision = getCollisionProperty())
            collision->setMount(m_isPlayerMount);
    }

    if (m_heldItemWatcherValid && !m_heldItemWatcher.getPointer())
        updateHeldItem();

    if (m_moodOverrideActive)
    {
        m_moodOverrideTime -= time;
        if (m_moodOverrideTime < 0.0f)
        {
            // the override ends
            const uint8_t saved = m_savedMood;
            setMood(saved);
        }
    }

    if (m_damageTakenOfFrame[0] != 0 || m_damageTakenOfFrame[1] != 0 || m_damageTakenOfFrame[2] != 0)
    {
        once<DamageTakenTransceiver>().emitMessage(*this);   // the "damage taken" message with this creature (type)
        m_damageTakenOfFrame[0] = m_damageTakenOfFrame[1] = m_damageTakenOfFrame[2] = 0;
        m_woundsTakenOfFrame[0] = m_woundsTakenOfFrame[1] = m_woundsTakenOfFrame[2] = 0;
    }
    else if (m_woundsTakenOfFrame[0] != 0 || m_woundsTakenOfFrame[1] != 0 || m_woundsTakenOfFrame[2] != 0)
    {
        // wounds without damage only matter for the local player's screen flash
        if (this == clientObjectHooks().getPlayer())
        {
            int maximum = 0;
            for (int i = 0; i < 3; ++i)
                if (m_woundsTakenOfFrame[i] > maximum)
                    maximum = m_woundsTakenOfFrame[i];
            if (maximum > 0)
                unimplemented("CreatureObject::alter: wound screen flash");
        }
        m_woundsTakenOfFrame[0] = m_woundsTakenOfFrame[1] = m_woundsTakenOfFrame[2] = 0;
    }

    Object *const localPlayer = clientObjectHooks().getPlayer();
    if (this == localPlayer)
    {
        // an unset look-at target is replaced by the first defender when it exists
        if (!m_lookAtTarget.get().getObject())
        {
            const std::vector<NetworkId> &defenders = getDefenders();
            if (!defenders.empty() && NetworkIdManager::getObjectById(defenders.front()))
                setLookAtTarget(CachedNetworkId(defenders.front()));
        }
    }

    // the collision property byte +0x80 follows hasState(combat) every alter
    if (CollisionProperty *const collision = getCollisionProperty())
        collision->setInCombat(hasState(S_combat));

    if (!clientObjectHooks().getSinglePlayer() && !s_disableCreaturePostureRevert && m_visualPosture.get() != m_serverPosture.get())
    {
        m_postureRevertTimer -= time;
        if (m_postureRevertTimer <= 0.0f)
            setVisualPosture(m_serverPosture.get());
    }

    // the look at target went away
    {
        const CachedNetworkId target = m_lookAtTarget.get();
        if (target.getNetworkId().isValid())
        {
            Object *const targetObject = target.getObject();
            if (!targetObject)
            {
                once<LookAtTargetLostTransceiver>().emitMessage(*this);
                setLookAtTarget(CachedNetworkId());
            }
            else if (!targetObject->isInWorld())
                setLookAtTarget(CachedNetworkId());
        }
    }

    if (m_timedFlag)
    {
        m_timedFlagElapsed += time;
        if (m_timedFlagElapsed >= m_timedFlagDuration)
            m_timedFlag = false;
    }

    if (!m_playerCallbacksSet)
    {
        if (this == localPlayer)
            setPlayerSpecificCallbacks();
        m_playerCallbacksSet = true;
    }

    if (!s_showHealingObject)
    {
        if (Object *const icon = m_healingIconWatcher.getPointer())
        {
            m_healingIconWatcher = static_cast<Object *>(0);
            delete icon;
        }
    }
    else
        unimplemented("CreatureObject::alter: healing icon object (showHealingObject debug flag)");

    if (s_doMountSanityChecking)
        checkMountConsistency();

    return 0.0f;   // AlterResult: alter again next frame
}

// the doMountSanityChecking block at the end
void CreatureObject::checkMountConsistency()
{
    CreatureObject *const mount = getMountedCreature();
    CreatureObject *const rider = getRider();
    if (!hasState(S_ridingMount))
    {
        if (mount)
            Fatal("mount is non-NULL");
    }
    else
    {
        if (!mount)
            Fatal("mount is NULL");
        if (mount && !mount->hasState(S_mountedCreature))
            Fatal("States::RidingMount is set and containedByObject is not a CreatureObject");
        else if (mount && mount->getRider() != this)
            Fatal("States::RidingMount is set and mount's rider is not 'this' rider");
    }
    if (!hasState(S_mountedCreature))
    {
        if (rider)
            Fatal("rider is non-NULL");
    }
    else
    {
        if (!rider)
            Fatal("rider is NULL");
        if (rider && rider->getMountedCreature() != this)
            Fatal("States::MountedCreature is set and rider's mount is not 'this' mount");
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// rank names

// the NAME column of datatables/faction/rank.iff (empty for rank 0 and for every failure; the answers are cached per rank)
std::string CreatureObject::getRankString(unsigned rank)
{
    static std::map<unsigned, std::string> *const cache = new std::map<unsigned, std::string>;
    const unsigned key = rank & 0xffu;
    std::map<unsigned, std::string>::iterator found = cache->find(key);
    if (found != cache->end())
        return found->second;

    const char *const tableName = "datatables/faction/rank.iff";
    const char *const columnName = "NAME";
    std::string name;
    if (key != 0)
    {
        DataTable *const table = DataTableManager::getTable(tableName, true);
        if (!table)
            WarningStrictFatal("CreatureObject::getRankString: data table [%s] not found", tableName);
        else if (!table->doesColumnExist(columnName))
            WarningStrictFatal("CreatureObject::getRankString: Column [%s] does not exist for data table [%s]", columnName, tableName);
        else if (table->getDataTypeForColumn(columnName).getBasicType() != DataTableColumnType::DT_String)
            WarningStrictFatal("CreatureObject::getRankString: Column [%s] for data table [%s] has invalid data type", columnName, tableName);
        else if (static_cast<int>(key) < table->getNumRows())
            name = table->getStringValue(columnName, static_cast<int>(key));
        else
            Warning("CreatureObject::getRankString: Rank [%d] does not correspond to a row in data table [%s]", static_cast<int>(key), tableName);
    }
    (*cache)[key] = name;
    return name;
}

// the localized name of a rank (the "faction_recruiter" string table entry named by the rank table); empty when the rank has no name
Unicode::String CreatureObject::getRankName(unsigned rank)
{
    Unicode::String result;
    const std::string name = getRankString(rank);
    if (!name.empty())
    {
        const StringId id("faction_recruiter", name);
        result = id.localize();
    }
    return result;
}
