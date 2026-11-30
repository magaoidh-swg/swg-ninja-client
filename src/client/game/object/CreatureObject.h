// CreatureObject.h -- a TangibleObject that lives and moves: the player, every NPC, mounts.  Carries the HAM attributes, postures, states, moods, skills, skill
// mods, movement scales, group / target / mission data, the wearable list and the appearance bookkeeping of a creature.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CREATUREOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_CREATUREOBJECT_H

#include "CreatureArchive.h"
#include "TangibleObject.h"

#include "AutoDeltaMap.h"
#include "AutoDeltaSet.h"
#include "AutoDeltaVector.h"
#include "CachedNetworkId.h"
#include "Transceiver.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

class PlayerObject;
class SlotId;
class SharedCreatureObjectTemplate;
class SkillObject;
class WeaponObject;

class CreatureObject : public TangibleObject
{
public:
    // Postures (SharedCreatureObjectTemplate::postureAlignToTerrain has 15 entries)
    enum Posture
    {
        P_upright = 0,
        P_crouched = 1,
        P_prone = 2,
        P_sneaking = 3,
        P_blocking = 4,
        P_climbing = 5,
        P_flying = 6,
        P_lyingDown = 7,
        P_sitting = 8,
        P_skillAnimating = 9,
        P_drivingVehicle = 10,
        P_ridingCreature = 11,
        P_knockedDown = 12,
        P_incapacitated = 13,
        P_dead = 14,
        P_invalid = 15
    };

    // Bit numbers of m_states (uint64)
    enum State
    {
        S_cover = 0,
        S_combat = 1,
        S_peace = 2,
        S_aiming = 3,
        S_alert = 4,
        S_berserk = 5,
        S_feignDeath = 6,
        S_combatAttitudeEvasive = 7,
        S_combatAttitudeNormal = 8,
        S_combatAttitudeAggressive = 9,
        S_tumbling = 10,
        S_rallied = 11,
        S_stunned = 12,
        S_blinded = 13,
        S_dizzy = 14,
        S_intimidated = 15,
        S_immobilized = 16,
        S_frozen = 17,
        S_swimming = 18,
        S_sittingOnChair = 19,
        S_crafting = 20,
        S_glowingJedi = 21,
        S_maskScent = 22,
        S_poisoned = 23,
        S_bleeding = 24,
        S_diseased = 25,
        S_onFire = 26,
        S_ridingMount = 27,
        S_mountedCreature = 28,
        S_pilotingShip = 29
    };

    // the nine attributes (health, strength, constitution, action, quickness, stamina, mind, focus, willpower)
    enum { NumberOfAttributes = 9 };

    // the template gender values the constructor maps to a species letter (tail: male 'm', female 'f', other 'o')
    enum { G_male = 0, G_female = 1 };

    // MessageDispatch tags of the creature (each is the second template argument of a Transceiver<const CreatureObject &, ...>)
    struct Messages
    {
        struct LookAtTargetLost;
        struct LookAtTargetChanged;
        struct DamageTaken;
        struct IncapacityChanged;
        struct GroupInviterChanged;
        struct StatesChanged;
        struct VisualPostureChanged;
        struct ServerPostureChanged;
        struct GroupChanged;
        struct SkillsChanged;
        struct MaxAttributesChanged;
        struct SkillModsChanged;
        struct GroupMissionCriticalObjectsChanged;
        struct PlayerSetup;
        // the message tags of the default callbacks of the other variables (no listener exists in the binary for them)
        struct MoodChanged;
        struct AnimationMoodChanged;
        struct ScaleFactorChanged;
        struct RankChanged;
        struct PerformanceTypeChanged;
        struct AnimatingSkillData;
        struct AlternateAppearanceSharedObjectTemplateNameChanged;
    };

    typedef std::pair<NetworkId, NetworkId> NetworkIdPair;

    // variable callbacks: the owner calls back into the creature (the "Callbacks" of the original are CreatureObject::Callbacks::DefaultCallback<Message, T>
    // specialisations; each of them runs one of the creature's change handlers)
    struct Callbacks
    {
        struct VisualPostureChanged { void modified(CreatureObject &target, const uint8_t &oldValue, const uint8_t &value, bool isLocal) const; };
        struct ServerPostureChanged { void modified(CreatureObject &target, const uint8_t &oldValue, const uint8_t &value, bool isLocal) const; };
        struct MoodChanged { void modified(CreatureObject &target, const uint8_t &oldValue, const uint8_t &value, bool isLocal) const; };
        struct AnimationMoodChanged { void modified(CreatureObject &target, const std::string &oldValue, const std::string &value, bool isLocal) const; };
        struct LookAtTargetChanged { void modified(CreatureObject &target, const CachedNetworkId &oldValue, const CachedNetworkId &value, bool isLocal) const; };
        struct ScaleFactorChanged { void modified(CreatureObject &target, const float &oldValue, const float &value, bool isLocal) const; };
        struct StatesChanged { void modified(CreatureObject &target, const uint64_t &oldValue, const uint64_t &value, bool isLocal) const; };
        struct GroupChanged { void modified(CreatureObject &target, const CachedNetworkId &oldValue, const CachedNetworkId &value, bool isLocal) const; };
        struct GroupInviterChanged { void modified(CreatureObject &target, const NetworkIdPair &oldValue, const NetworkIdPair &value, bool isLocal) const; };
        struct PerformanceTypeChanged { void modified(CreatureObject &target, const int &oldValue, const int &value, bool isLocal) const; };
        struct RankChanged { void modified(CreatureObject &target, const uint8_t &oldValue, const uint8_t &value, bool isLocal) const; };
        struct AnimatingSkillData { void modified(CreatureObject &target, const std::string &oldValue, const std::string &value, bool isLocal) const; };
        struct AlternateAppearance { void modified(CreatureObject &target, const std::string &oldValue, const std::string &value, bool isLocal) const; };
    };

    static void install();
    static void remove();     // exit chain "CreatureObject::remove"
    static int getCreatureObjectCount();   // number of live creature objects
    // GroupManager::getGroupMembers: the creatures that report the group of `creature` (the creature alone when it has no group); the set is replaced
    static void getGroupMembers(const CreatureObject &creature, std::set<CreatureObject *> &members);

public:
    explicit CreatureObject(const SharedObjectTemplate *newTemplate);
    virtual ~CreatureObject();

    virtual CreatureObject *asCreatureObject();
    virtual const CreatureObject *asCreatureObject() const;
    virtual float alter(float time);
    virtual void containedByModified(const NetworkId &oldValue, const NetworkId &newValue, bool local);
    virtual void arrangementModified(int oldValue, int newValue, bool local);
    virtual void endBaselines();
    virtual void createDefaultController();
    virtual void addedToContainer(ClientObject &containedObject, int arrangement);
    virtual void removedFromContainer(ClientObject &containedObject);
    virtual void filterLocalizedName(Unicode::String &localizedName) const;
    virtual void doPostContainerChangeProcessing();
    virtual uint32_t getPvpFlags() const;
    virtual uint32_t getPvpFaction() const;
    virtual void conditionModified(int oldCondition, int newCondition);

    // ---- postures / states / mood / attitude
    uint8_t getVisualPosture() const { return m_visualPosture.get(); }            // reads +0x3d4 through the inline accessor
    uint8_t getServerPosture() const { return m_serverPosture.get(); }
    void setVisualPosture(uint8_t posture);                                       // visual posture only
    void setServerPosture(uint8_t posture);
    bool isDead() const { return m_visualPosture.get() == P_dead; }
    bool isIncapacitated() const { return m_visualPosture.get() == P_incapacitated; }
    uint64_t getStates() const { return m_states.get(); }
    bool hasState(uint8_t state) const;
    void setStates(uint64_t states);
    void setState(uint8_t state, bool value);
    uint8_t getMood() const;
    void setMood(uint8_t mood);
    void setMoodOverride(uint8_t mood, float time);
    void setMoodFromClient(uint8_t mood);
    void setAttitude(uint8_t attitude);
    void setSayMode(uint8_t sayMode);
    uint8_t getSayMode() const { return m_sayMode.get(); }
    const std::string &getAnimationMood() const { return m_animationMood.get(); }
    void setAnimationMood(const std::string &mood);
    const std::string &getAnimatingSkillData() const { return m_animatingSkillData.get(); }
    uint8_t getRank() const { return m_rank.get(); }
    float getScaleFactor() const { return m_scaleFactor.get(); }
    void setScaleFactor(float scale);

    // ---- attributes (HAM)
    int getAttribute(int attribute) const { return m_attributes.get(static_cast<unsigned>(attribute)); }
    int getMaxAttribute(int attribute) const { return m_maxAttributes.get(static_cast<unsigned>(attribute)); }
    int getUnmodifiedMaxAttribute(int attribute) const { return m_unmodifiedMaxAttributes.get(static_cast<unsigned>(attribute)); }
    int getAttributeWound(int attribute) const { return m_attributeWounds.get(static_cast<unsigned>(attribute)); }
    int getShockWounds() const { return m_shockWounds.get(); }
    int getGuildId() const { return m_guildId.get(); }
    int getAttributeBonus(int attribute) const { return m_attributeBonus.get(static_cast<unsigned>(attribute)); }
    void setAttributes(int attribute, int current, int maximum, int wounds);      // single player / tool use: clamps and sets the three vectors
    void getAttributeChangeTotals(int &health, int &action, int &mind) const;    // the drops of the current frame

    // ---- skills / skill mods / commands
    bool hasSkill(const SkillObject *skill) const;
    bool addSkill(const SkillObject *skill);
    bool removeSkill(const SkillObject *skill);
    int getSkillModValue(const std::string &name) const;                          // the base + bonus value, capped by the maximum skill mod
    const Archive::AutoDeltaSet<const SkillObject *, CreatureObject> &getSkills() const { return m_skills; }
    const Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject> &getSkillMods() const { return m_skillMods; }
    int getTotalSkillPoints() const;

    // ---- movement values
    float getWalkSpeed(bool ignoreMountOverride = false) const;
    float getRunSpeed(bool ignoreMountOverride = false) const;
    float getMovementScale() const;
    float getMovementPercent() const;
    float getAccelScale() const { return m_accelScale.get(); }
    float getAccelPercent() const { return m_accelPercent.get(); }
    float getTurnScale() const { return m_turnScale.get(); }
    float getSlopeModAngle() const { return m_slopeModAngle.get(); }
    float getSlopeModPercent() const { return m_slopeModPercent.get(); }
    float getWaterModPercent() const { return m_waterModPercent.get(); }
    void setMovementScale(float value);
    void setAccelScale(float value);
    void setTurnScale(float value);
    float getTurnRate(float speed, bool ignoreMountOverride = false) const;       // degrees per second scaled by the turn scale
    float getAcceleration(float speed, bool ignoreMountOverride = false) const;
    // the functions above return the unrounded extended precision value of the original (a float10); the controllers use these
    double getWalkSpeedExact(bool ignoreMountOverride = false) const;
    double getRunSpeedExact(bool ignoreMountOverride = false) const;
    double getTurnRateExact(float speed, bool ignoreMountOverride = false) const;
    double getAccelerationExact(float speed, bool ignoreMountOverride = false) const;
    float getWarpTolerance() const;
    int getSeatType() const { return m_seatType; }
    bool isSittingOnChairAnimation() const { return m_sittingOnChairAnimation; }  // byte +0x8d9 (CommandCppFuncs::logout tests it)
    void setSittingOnChairAnimation(bool sitting) { m_sittingOnChairAnimation = sitting; }   // byte +0x8d9 = 1 (CreatureController::handleMessage 0x13b)
    Object *getDefaultClothingTop() const { return m_defaultClothingTop; }        // 0x3fc (the default underwear objects)
    Object *getDefaultClothingBottom() const { return m_defaultClothingBottom; }  // +0x400
    const SharedCreatureObjectTemplate *getEffectiveCreatureTemplate() const;     // the alternate template, else the object template
    int getGender() const;
    int getSpecies() const;
    // may `object` be worn by this creature and which appearance template does it get for the species / gender (appearance table)?  Returns false when the
    // object has no appearance or the table blocks the species; `appearancePath` (when not NULL) receives the appearance template name (cleared when false)
    bool isAppearanceWearable(const Object &object, std::string *appearancePath) const;
    // the animation message callback on the resolver of the skeletal appearance; also called by the factory after the constructor
    void registerAnimationMessageCallback();
    bool getHasMount() const { return m_hasMount; }
    bool isPlayerMount() const { return m_isPlayerMount; }
    bool getUnknownFlag9a4() const { return m_unknownFlag9a4.get(); }             // owner + 0x9b0
    float getMinimumMovementSpeed(bool ignoreMountOverride = false) const;        // the smaller of walk and run speed
    float getSwimHeight() const;                                                  // template swim height times the scale factor
    float getCameraHeight() const;                                                // template camera height times the scale factor

    // ---- level / group / targets
    int getLevel() const;                                                         // the group's level for grouped creatures
    void setLevel(int level);
    const CachedNetworkId &getGroup() const { return m_group.get(); }
    const NetworkIdPair &getGroupInviter() const { return m_groupInviter.get(); }
    // the mission critical set itself (m_missionCriticalObjects +0xc = +0x700 of the creature); the first spherical space radar walks it (the object is the SECOND of a pair, +0x18)
    const std::set<NetworkIdPair> &getMissionCriticalObjects() const { return m_missionCriticalObjects.get(); }
    const CachedNetworkId &getLookAtTarget() const { return m_lookAtTarget.get(); }
    void setLookAtTarget(const CachedNetworkId &target);
    int getLookAtTargetFlags() const { return m_lookAtTargetFlags; }
    void setLookAtTargetFlags(int flags);
    // `id` is the second id of a pair of m_missionCriticalObjects (a linear walk of the set at +0x700; SpaceTargetBracketOverlay calls it)
    bool isGroupMissionCriticalObject(const NetworkId &id) const;
    const CachedNetworkId &getCurrentWeaponId() const { return m_currentWeapon.get(); }
    WeaponObject *getCurrentWeapon() const;                                       // dynamic_cast of the object of m_currentWeapon
    int getPerformanceType() const { return m_performanceType.get(); }
    int getPerformanceCounter() const { return m_performanceCounter.get(); }
    const NetworkId &getPerformanceListenTarget() const { return m_performanceListenTarget.get(); }
    const NetworkId &getMasterId() const { return m_masterId.get(); }

    // ---- related objects (slots of the equipment container)
    PlayerObject *getPlayerObject();
    const PlayerObject *getPlayerObject() const;
    // the forwards to the PlayerObject (the "ghost") that the rest of the client calls on the creature.  Without a ghost the getters answer an empty list / 0 / false.
    const std::vector<std::string> &getCommands() const;                          // the ghost's command list, else a static empty list
    bool hasCommand(const std::string &name) const;                               // a linear scan of getCommands
    typedef std::vector<std::pair<uint32_t, uint32_t> > DraftSchematicVector;
    const DraftSchematicVector &getDraftSchematics() const;                       // the ghost's draft schematic vector, else a static empty one
    void addDraftSchematic(uint32_t serverCrc, uint32_t sharedCrc);               // PlayerObject
    void addCommand(const std::string &name);
    void removeDraftSchematic(uint32_t serverCrc, uint32_t sharedCrc);
    void removeCommand(const std::string &name);
    void setExperience(const std::string &name, int amount);
    bool getExperience(const std::string &name, int &amount) const;               // without a ghost `amount` is set to 0 and the answer is false
    int getExperimentationPoints() const;                                         // the ghost's +0x3a8 variable value, else 0
    int getCraftingStage() const;                                                 // the ghost's +0x3bc, else 0
    ClientObject *getInventory() const;
    ClientObject *getDatapad() const;
    ClientObject *getBank() const;                                                // "bank"; the editBank command
    ClientObject *getObjectInSlot(const char *slotName) const;                    // ContainerInterface::getObjectInSlot by slot name
    CreatureObject *getMountedCreature() const;                                   // the mount the creature sits on; NULL when none
    CreatureObject *getRider() const;                                             // the creature riding this mount; NULL when none

    // ---- mounts / seats (the seat type is 0 none, 1 ship pilot, 2 ship droid, 3 ship operations, 4 .. 11 ship gunner n - 4)
    static int getSeatTypeForSlot(const SlotId &slot);                            // 0 for a slot that is no ship seat
    Object *getPilotedShip() const;                                               // the ship of a creature in the pilot seat; NULL otherwise
    bool computeShowMesh() const;                                                 // the show mesh flag of the skeletal appearance: false for a pilot inside a ship
    // the UpdateContainmentMessage pre-processing of GroundScene::receiveMessage: a rider whose new container is not the mount it sits on dismounts
    // first; a creature in a ship seat whose new container differs is detached from the old one
    void handleContainmentUpdate(const NetworkId &newContainer);
    void riderDismountedByContainmentUpdate(const NetworkId &oldMountId);

    // ---- wearables / appearance
    const std::vector<WearableEntry> &getWearableData() const { return m_wearableData.get(); }
    void applyWearableData();                                                     // the applyAppearanceData of every worn object
    void setAlternateAppearance(const std::string &sharedTemplateName);
    void createAppearance();
    const std::string &getAlternateAppearanceName() const { return m_alternateAppearanceName.get(); }

    // ---- rank names
    static std::string getRankString(unsigned rank);                              // datatables/.../rank table, the name column; empty when unknown
    static Unicode::String getRankName(unsigned rank);                            // the localized name of the rank, "faction_recruiter" string table

    // ---- name decoration etc. helpers
    void setPlayerSpecificCallbacks();

    // test / diagnostics access to the packages
    int getDamageTakenOfFrame(int group) const { return m_damageTakenOfFrame[group]; }

    // the "going down" timed flag (+0x980 .. +0x988): ClientCombatPlaybackManager::handleCombatAction starts it when a combat action ends with the
    // creature incapacitated / dead and skips the playback of the next actions while it runs; alter counts it down
    bool getTimedFlag() const { return m_timedFlag; }
    void setTimedFlag(bool enable);                                               // true starts it (6 s) only when it is not running; false clears it
    float getTimedFlagDuration() const { return m_timedFlagDuration; }            // +0x984
    float getTimedFlagElapsed() const { return m_timedFlagElapsed; }              // +0x988
    // public -- the single player GroundScene constructor calls it on the scene's player right after naming it
    void updateHeldItem();                                                        // the item of the right / left hold slot and its animation state

private:
    CreatureObject(const CreatureObject &);
    CreatureObject &operator=(const CreatureObject &);

    // ---- change handlers (the callbacks above call these)
    void visualPostureChanged(uint8_t oldPosture, uint8_t newPosture);
    void serverPostureChanged(uint8_t oldPosture, uint8_t newPosture);
    void moodChanged(uint8_t newMood);
    void animationMoodChanged(const std::string &newMood);
    void lookAtTargetChanged(const CachedNetworkId &oldTarget, const CachedNetworkId &newTarget);
    void scaleFactorChanged(float newScale);
    void statesChanged(uint64_t oldStates, uint64_t newStates);
    void groupChanged(const CachedNetworkId &oldGroup, const CachedNetworkId &newGroup);
    void groupInviterChanged(const NetworkIdPair &oldValue, const NetworkIdPair &newValue);
    void performanceTypeChanged(int newType);
    void animatingSkillDataChanged(const std::string &data);
    void alternateAppearanceChanged(const std::string &newName);

    void attributeSet(const unsigned int index, const int &oldValue, const int &newValue);
    void attributeWoundSet(const unsigned int index, const int &oldValue, const int &newValue);
    void skillsChanged();
    void maxAttributesChanged();
    void skillModsChanged();
    void skillModsEntryChanged(const std::string &, const std::pair<int, int> &) { skillModsChanged(); }
    void skillModsEntrySet(const std::string &, const std::pair<int, int> &, const std::pair<int, int> &) { skillModsChanged(); }
    void missionCriticalObjectsChanged();

    void updateRidingState();                                                     // m_hasMount := a mountable creature contains this one
    void updateSeatType();                                                        // m_seatType from the slots of the current arrangement
    void updateTransformModifiers();                                              // aim / head / rider spine / root transform modifiers of the skeletal appearance
    void applyShowMesh();                                                         // SkeletalAppearance2::setShowMesh (+0x64)
    void scaleRiderSaddle();                                                      // the saddle of a mount is scaled by the inverse of the scale factor
    void becomeMountable();                                                       // the mountable condition bit was set
    void mountStateSet();                                                         // MountedCreature state set: animation environment "mounted_creature" = 1
    void mountStateCleared();                                                     // MountedCreature state cleared: m_isPlayerMount = false, "mounted_creature" = 0
    void riderMounted();                                                          // this rider sits on its mount's saddle
    void riderDismounted(const NetworkId &oldContainer);                          // this rider left its mount
    void enterShipPilotSeat();
    void enterShipDroidSeat();
    void enterShipOperationsSeat();
    void enterShipGunnerSeat(int weaponIndex);
    void leaveShipPilotSeat(const NetworkId &oldContainer);
    void leaveShipOperationsSeat(const NetworkId &oldContainer);
    void leaveShipGunnerSeat(const NetworkId &oldContainer, int weaponIndex);
    void leaveShipSeatCommon(Object &oldContainerObject, bool keepIdentityRotation);
    void enterShipSeatAppearance(Object &seatContainer);                          // the seat appearance block
    void updateDefaultClothing();
    void updateDefaultClothingItem(Object *&item, const std::vector<std::string> &slotNames, const char *templateName);
    bool createWearableDataObjects();                                             // the worn object creation (false: a template crc is unknown, endBaselines stops)
    bool createWearableObject(const WearableEntry &entry);                        // one entry of that loop: false when the template crc is not in the table
    void wearableDataErased(const unsigned int index, const WearableEntry &entry);
    void wearableDataInserted(const unsigned int index, const WearableEntry &entry);
    // CreatureWearables.cpp: the visual side of the equipment
    void attachContainedObject(ClientObject &containedObject, int arrangement);   // wear / attach the contained object, OnEquipped, doPostContainerChangeProcessing
    void detachContainedObject(ClientObject &containedObject);                    // stop wearing / detach, OnUnequipped, ClientObject::removedFromContainer, doPost..
    void setAnimationEnvironmentMood(const std::string &mood);

    // the Fatal checks of the mount debug flag at the end of alter
    void checkMountConsistency();

    // ---- AutoDelta members (declaration order == constructor order == memory order)
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::VisualPostureChanged, CreatureObject> m_visualPosture;     // +0x3c8
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::ServerPostureChanged, CreatureObject> m_serverPosture;     // +0x3e0
    float m_postureRevertTimer;                                                // +0x3f8
    Object *m_defaultClothingTop;                                              // +0x3fc
    Object *m_defaultClothingBottom;                                           // +0x400
    Archive::AutoDeltaVector<int, CreatureObject> m_attributes;                // +0x404
    Archive::AutoDeltaVector<int, CreatureObject> m_maxAttributes;             // +0x43c
    Archive::AutoDeltaVector<int, CreatureObject> m_unmodifiedMaxAttributes;   // +0x474
    Archive::AutoDeltaVector<int, CreatureObject> m_attributeWounds;           // +0x4ac
    Archive::AutoDeltaVariable<int> m_shockWounds;                             // +0x4e4
    Archive::AutoDeltaVector<int, CreatureObject> m_attributeBonus;            // +0x4f8
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::MoodChanged, CreatureObject> m_mood;                       // +0x530
    Archive::AutoDeltaVariable<uint8_t> m_sayMode;                             // +0x548
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::AnimationMoodChanged, CreatureObject> m_animationMood;  // +0x558
    Archive::AutoDeltaVariableCallback<CachedNetworkId, Callbacks::LookAtTargetChanged, CreatureObject> m_lookAtTarget;   // +0x588
    int m_lookAtTargetFlags;                                                   // +0x5c0 (0x70 initially)
    Archive::AutoDeltaVariable<CachedNetworkId> m_currentWeapon;               // +0x5c8
    Archive::AutoDeltaSet<const SkillObject *, CreatureObject> m_skills;       // +0x5f8
    Archive::AutoDeltaVariable<float> m_movementScale;                         // +0x62c
    Archive::AutoDeltaVariable<float> m_movementPercent;                       // +0x640
    Archive::AutoDeltaVariable<float> m_walkSpeed;                             // +0x654
    Archive::AutoDeltaVariable<float> m_runSpeed;                              // +0x668
    Archive::AutoDeltaVariable<float> m_accelScale;                            // +0x67c
    Archive::AutoDeltaVariable<float> m_accelPercent;                          // +0x690
    Archive::AutoDeltaVariable<float> m_turnScale;                             // +0x6a4
    Archive::AutoDeltaVariable<float> m_slopeModAngle;                         // +0x6b8
    Archive::AutoDeltaVariable<float> m_slopeModPercent;                       // +0x6cc
    Archive::AutoDeltaVariable<float> m_waterModPercent;                       // +0x6e0
    Archive::AutoDeltaSet<NetworkIdPair, CreatureObject> m_missionCriticalObjects;   // +0x6f4
    Archive::AutoDeltaVariableCallback<float, Callbacks::ScaleFactorChanged, CreatureObject> m_scaleFactor;            // +0x728
    Archive::AutoDeltaVariableCallback<uint64_t, Callbacks::StatesChanged, CreatureObject> m_states;                   // +0x748
    Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject> m_skillMods;   // +0x770
    Archive::AutoDeltaVariableCallback<CachedNetworkId, Callbacks::GroupChanged, CreatureObject> m_group;              // +0x7a8
    Archive::AutoDeltaVariableCallback<NetworkIdPair, Callbacks::GroupInviterChanged, CreatureObject> m_groupInviter;  // +0x7e0
    Archive::AutoDeltaVariableCallback<int, Callbacks::PerformanceTypeChanged, CreatureObject> m_performanceType;      // +0x818
    Archive::AutoDeltaVariable<int> m_performanceCounter;                      // +0x834
    Archive::AutoDeltaVariable<NetworkId> m_performanceListenTarget;           // +0x848
    Archive::AutoDeltaVariable<int> m_guildId;                                  // +0x868
    Archive::AutoDeltaVariable<NetworkId> m_masterId;                          // +0x880
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::RankChanged, CreatureObject> m_rank;                        // +0x8a0
    int m_damageTakenOfFrame[3];                                               // +0x8b8
    int m_woundsTakenOfFrame[3];                                               // +0x8c4
    uint8_t m_savedMood;                                                       // +0x8d0
    bool m_moodOverrideActive;                                                 // +0x8d1
    float m_moodOverrideTime;                                                  // +0x8d4
    bool m_moodOverrideSetting;                                                // +0x8d8
    bool m_sittingOnChairAnimation;                                            // +0x8d9
    bool m_heldItemWatcherValid;                                               // +0x8da (the item of the hold slot maps to an animation state)
    Watcher<Object> m_heldItemWatcher;                                         // +0x8dc (the item of the hold slot)
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::AnimatingSkillData, CreatureObject> m_animatingSkillData;   // +0x8e0
    Archive::AutoDeltaVariable<int16_t> m_level;                               // +0x90c
    Archive::AutoDeltaVector<WearableEntry, CreatureObject> m_wearableData;    // +0x91c
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::AlternateAppearance, CreatureObject> m_alternateAppearanceName;   // +0x954
    bool m_timedFlag;                                                          // +0x980
    float m_timedFlagDuration;                                                 // +0x984
    float m_timedFlagElapsed;                                                  // +0x988
    bool m_playerCallbacksSet;                                                 // +0x98c
    bool m_hasMount;                                                           // +0x98d
    int m_seatType;                                                            // +0x990
    bool m_isPlayerMount;                                                      // +0x994
    Watcher<Object> m_healingIconWatcher;                                      // +0x998
    const SharedCreatureObjectTemplate *m_alternateTemplate;                   // +0x9a0
    Archive::AutoDeltaVariable<bool> m_unknownFlag9a4;                         // +0x9a4

    friend struct CreatureObjectTestAccess;   // tests/creatureVisuals: sets the mount / seat / chair members the mount package would set
    friend struct Callbacks::VisualPostureChanged;
    friend struct Callbacks::ServerPostureChanged;
    friend struct Callbacks::MoodChanged;
    friend struct Callbacks::AnimationMoodChanged;
    friend struct Callbacks::LookAtTargetChanged;
    friend struct Callbacks::ScaleFactorChanged;
    friend struct Callbacks::StatesChanged;
    friend struct Callbacks::GroupChanged;
    friend struct Callbacks::GroupInviterChanged;
    friend struct Callbacks::PerformanceTypeChanged;
    friend struct Callbacks::AnimatingSkillData;
    friend struct Callbacks::AlternateAppearance;
};

#endif
