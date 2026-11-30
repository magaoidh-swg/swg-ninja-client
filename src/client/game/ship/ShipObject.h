// ShipObject.h -- the client side space ship: a TangibleObject that carries the ship chassis state, every installed component (crc, flags, hit points,
// efficiency, mass, name), the weapon / shield / capacitor / engine / reactor / booster / droid interface attributes, the pilot, the look at target and the
// per weapon turret / refire / missile bookkeeping.  The components are attached to the ship as child objects through ShipObjectAttachments, the effects
// through ShipObjectEffects, and a destroyed ship / component is split into DynamicDebrisObject pieces.
//
#ifndef SWG_CLIENT_GAME_SHIP_SHIPOBJECT_H
#define SWG_CLIENT_GAME_SHIP_SHIPOBJECT_H

#include "CreatureArchive.h"
#include "HighFrameRate.h"
#include "CreatureObject.h"
#include "ShipBitArray.h"
#include "ShipChassisSlotType.h"
#include "ShipTimer.h"
#include "ShipWeaponStatus.h"
#include "TangibleObject.h"

#include "AutoDeltaMap.h"
#include "AutoDeltaPackedMap.h"
#include "AutoDeltaVariableCallback.h"
#include "CachedNetworkId.h"
#include "Plane.h"
#include "Transceiver.h"
#include "Vector.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ClientDataFile;
class DynamicDebrisObject;
class SharedShipObjectTemplate;
class ShipComponentData;
class ShipObjectAttachments;
class ShipObjectEffects;

class ShipObject : public TangibleObject
{
public:
    // the 100 element weapon arrays / loops of the binary (ShipChassisSlotType::cms_numWeaponIndices) and the chassis slot count (SCST_num_types)
    enum
    {
        cms_numWeaponIndices = 100,
        cms_numChassisSlots = 0x70
    };

    // The TangibleObject condition bits a ship reads (setCondition, conditionModified).  Bit 14 is the field TangibleObject calls
    // C_hiddenChild: fireWeapon and alter treat it as "wings open".  startShipDestructionSequence sets C_destroying; conditionModified
    // follows bit 16 for the camera.
    enum ShipCondition
    {
        C_wingsOpened = 1 << 14,
        C_docking = 1 << 16,
        C_destroying = 1 << 17
    };

    // message tags
    struct Messages
    {
        struct ComponentsChanged { using Payload = ShipObject; };
        struct TargetAcquisition { using Payload = ShipObject; };
        struct LookAtTargetChanged { using Payload = ShipObject; };
        struct LookAtTargetSlotChanged { using Payload = int; };
        struct TargetableSlotBitfieldChanged { using Payload = bool; };
        struct PilotMounted { using Payload = ShipObject; };
        struct PilotDismounted { using Payload = ShipObject; };
        struct GunnerMounted { using Payload = ShipObject; };
        struct GunnerDismounted { using Payload = ShipObject; };
        struct DroidPcdChanged { using Payload = ShipObject; };
        struct ShipIdChanged { using Payload = ShipObject; };
    };

    // the answers of getShipLaunchable, worst first
    enum ShipLaunchable
    {
        SL_noReactor, SL_reactorDisabled, SL_reactorDemolished,
        SL_noEngine, SL_engineDisabled, SL_engineDemolished,
        SL_damaged, SL_pristine
    };

    using ObjectWatcher = Watcher<Object>;
    using WatcherVector = std::vector<ObjectWatcher>;
    using ShipVector = std::vector<ShipObject *>;
    using IntVector = std::vector<int>;
    using PlaneVector = std::vector<Plane>;
    using DestructionDebrisList = std::vector<Object *>;
    using ShipWeaponStatusMap = std::map<int, ShipWeaponStatus>;

    // install, remove (exit chain "ShipObject::remove"), the instance counter
    static void install();
    static void remove();
    static int getNumberOfInstances();

    explicit ShipObject(SharedObjectTemplate const *objectTemplate);
    ~ShipObject() override;

    // ======== statics ========
    static ShipObject *findShipByShipId(uint16_t shipId);
    static ShipObject *getContainingShip(ClientObject &occupant);
    static ShipObject const *getContainingShip(ClientObject const &occupant);
    static Object &getShipTurretMuzzle(Object &turretObject);
    static Object const &getShipTurretMuzzle(Object const &turretObject);
    // the ships that have the player as their look at target (Callbacks::LookAtTargetChanged edits it)
    static ShipVector &shipsTargetingPlayerMutable();
    static ShipVector const &getShipsTargetingPlayer();
    static void enableTargetAppearanceFromObjectId(TangibleObject const *source, CachedNetworkId const &targetId, bool enable, int slot);
    static Vector getTargetInterceptPosition_w(float frameTime, TangibleObject const &targetObject);
    // the result is returned on the x87 stack (the fallback quotient is never stored, so it keeps the precision of the control word)
    static double getTargetLeadTimeOfFlight(Vector const &headingTargetToPlayer, Vector const &targetHeading, float distanceToTarget, float projectileSpeed, float lookAtShipSpeed);
    static void generateDebrisSplittingPlanes(Object const &source, int maxRandomPlanes, float severity, PlaneVector &planesOut);
    // Game::getPlayerPilotedShip, Game::getPlayerContainingShip, CreatureObject::getPilotedShip (seat type 1, then
    // getContainingShip)
    static ShipObject *getPlayerPilotedShip();
    static ShipObject *getPlayerContainingShip();
    static ShipObject *getPilotedShip(CreatureObject &occupant);

    // ======== Object / ClientObject / TangibleObject overrides ========
    float alter(float elapsedTime) override;
    void addToWorld() override;
    void endBaselines() override;
    void createDefaultController() override;
    ShipObject *asShipObject() override;
    ShipObject const *asShipObject() const override;
    void const *getInteriorLayout() const override;
    void conditionModified(int oldCondition, int newCondition) override;

    // ======== turrets ========
    bool getTurretYawAndPitchTo(int weaponIndex, Vector const &targetPosition_w, float &yawOut, float &pitchOut) const;
    void orientShipTurret(int weaponIndex, float &yawInOut, float &pitchInOut);
    void orientShipTurret(int weaponIndex, Vector const &targetPosition_w);
    CachedNetworkId const &getTurretTarget(int weaponIndex) const;
    bool isTurret(int weaponIndex) const;
    int getTurretCount() const;
    bool isCountermeasure(int weaponIndex) const;                                 // the component crc of the weapon's slot
    bool isWeaponPlayerControlled(int weaponIndex) const;
    int getCurrentMissileTypeId() const;
    int getCountermeasureCount() const;
    Object const *getTurret(int weaponIndex) const;
    void attachDisplayObjects();

    // ======== pilot and passengers ========
    void setPilot(CreatureObject *newPilot);
    CreatureObject const *getPilot() const;
    CreatureObject *getPilot();
    void findAllPassengers(std::vector<CreatureObject *> &passengers) const;
    void onShipPilotMounted(CreatureObject *newPilot);
    void onShipPilotDismounted();
    void onShipGunnerMounted(CreatureObject const &gunner, int newWeaponIndex);
    void onShipGunnerDismounted(CreatureObject const &gunner, int oldWeaponIndex);
    void onEnterByHyperspace();
    void onLeaveByHyperspace();
    bool isPlayerControlled() const;
    bool isPobShip() const;
    bool isMultiPassenger() const;
    bool isCapitalShip() const;

    // ======== motion and state ========
    float getCurrentSpeed() const;                                           // the speed the controller reports
    float getSlideDampener() const;
    bool hasWings() const;
    bool wingsOpened() const;
    ShipLaunchable getShipLaunchable() const;

    // ======== weapons ========
    bool fireWeapon(int weaponIndex);
    void onLocalProjectileFired(int weaponIndex);
    void onRemoteProjectileFired(int weaponIndex, Vector const &endPosition_w);
    void onWeaponHitTarget(int weaponIndex, CachedNetworkId const &target);
    bool hasAmmoForAShot(int weaponIndex) const;
    float getWeaponProjectileSpeed(int weaponIndex) const;                        // the weapon's chassis slot
    int getProjectileIndexForWeapon(int weaponIndex) const;
    float getWeaponRange(int weaponIndex) const;
    float computeWeaponProjectileTimeToLive(int weaponIndex) const;
    float getMaxProjectileWeaponRange() const;
    void setNextMissileLauncher(int launcher) { m_nextMissileLauncher = launcher; }
    int getNextMissileLauncher() const { return m_nextMissileLauncher; }
    bool getWeaponRefireTimeRemaining(int weaponIndex, float &remaining, float &totalExpireTime) const;

    // ======== target lead ========
    bool getTargetLeadPosition_w(Vector &targetPosition_w, Object const &lookAtObject) const;
    Vector getInterceptPosition_w(float timeElapsed) const;
    Vector getShipVelocity_w() const;

    // ======== missiles ========
    bool hasMissiles() const;
    bool hasMissileTargetAcquisition() const;
    bool isMissileTargetAcquiring() const;
    float getTimeUntilMissileTargetAcquisition() const;
    bool isMissile(int weaponIndex) const;
    int findFirstUsableMissileWeaponId() const;                              // for the controlling station
    int findFirstUsableMissileWeaponIndex() const;
    void resetMissileAcquisitionTimers();
    void onCreateMissileMessage(NetworkId const &missileTargetId);
    void updateTargetAcquisition(Object const *target, float elapsedTime, int weaponIndex, bool isCurrentWeapon, bool isReadyToFire);

    // the componentized flight model: the "actual" values the server computes and replicates
    float getShipActualAccelerationRate() const;
    float getShipActualDecelerationRate() const;
    float getShipActualPitchAccelerationRate() const;
    float getShipActualYawAccelerationRate() const;
    float getShipActualRollAccelerationRate() const;
    float getShipActualPitchRateMaximum() const;
    float getShipActualYawRateMaximum() const;
    float getShipActualRollRateMaximum() const;
    float getShipActualSpeedMaximum() const;
    float getShipTotalComponentEnergyRequirement() const;

    // ======== chassis ========
    uint32_t getChassisType() const;
    float getChassisComponentMassMaximum() const;
    float getChassisComponentMassCurrent() const;
    float getChassisSpeedMaximumModifier() const;
    void setChassisSpeedMaximumModifier(float modifier);
    float getCurrentChassisHitPoints() const;
    float getMaximumChassisHitPoints() const;
    float getOverallHealth() const;
    float getShieldHealth() const;
    float getArmorHealth() const;
    float getOverallHealthWithShieldsAndArmor() const;
    ShipComponentData *createShipComponentData(int slot) const;

    // ======== the state of a chassis slot ========
    bool isSlotInstalled(int slot) const;
    bool isComponentDisabled(int slot) const;
    bool isComponentLowPower(int slot) const;
    bool isComponentActive(int slot) const;
    bool isComponentDemolished(int slot) const;
    bool isComponentFunctional(int slot) const;
    bool isBoosterActive() const;

    // ======== every component kind (by chassis slot) ========
    float getComponentArmorHitpointsMaximum(int slot) const;
    float getComponentArmorHitpointsCurrent(int slot) const;
    float getComponentEfficiencyGeneral(int slot) const;
    float getComponentEfficiencyEnergy(int slot) const;
    float getComponentEnergyMaintenanceRequirement(int slot) const;
    float getComponentMass(int slot) const;
    uint32_t getComponentCrc(int slot) const;
    float getComponentHitpointsCurrent(int slot) const;
    float getComponentHitpointsMaximum(int slot) const;
    int getComponentFlags(int slot) const;
    Unicode::String getComponentName(int slot) const;
    float computeActualComponentEfficiencyGeneral(int slot) const;

    // ======== weapon components (by chassis slot) ========
    float getWeaponDamageMaximum(int slot) const;
    float getWeaponDamageMinimum(int slot) const;
    float getWeaponEffectivenessShields(int slot) const;
    float getWeaponEffectivenessArmor(int slot) const;
    float getWeaponEnergyPerShot(int slot) const;
    float getWeaponActualEnergyPerShot(int slot) const;
    float getWeaponRefireRate(int slot) const;
    float getWeaponEfficiencyRefireRate(int slot) const;
    float getWeaponActualRefireRate(int slot) const;
    int getWeaponAmmoCurrent(int slot) const;
    int getWeaponAmmoMaximum(int slot) const;
    int getWeaponAmmoType(int slot) const;

    // shields, capacitor, engine, reactor, booster, droid interface (0x20 apart)
    float getShieldHitpointsFrontCurrent() const, getShieldHitpointsFrontMaximum() const;
    float getShieldHitpointsBackCurrent() const, getShieldHitpointsBackMaximum() const;
    float getShieldRechargeRate() const;
    float getCapacitorEnergyCurrent() const, getCapacitorEnergyMaximum() const, getCapacitorEnergyRechargeRate() const;
    float getEngineAccelerationRate() const, getEngineDecelerationRate() const;
    float getEnginePitchAccelerationRate() const, getEngineYawAccelerationRate() const, getEngineRollAccelerationRate() const;
    float getEnginePitchRateMaximum() const, getEngineYawRateMaximum() const, getEngineRollRateMaximum() const;
    float getEngineSpeedMaximum() const;
    float getReactorEnergyGenerationRate() const;
    float getBoosterEnergyCurrent() const, getBoosterEnergyMaximum() const;
    float getBoosterEnergyRechargeRate() const, getBoosterEnergyConsumptionRate() const;
    float getBoosterAcceleration() const, getBoosterSpeedMaximum() const;
    float getDroidInterfaceCommandSpeed() const;
    NetworkId const &getInstalledDroidControlDevice() const;

    // ======== client side setters ========
    void clientSetComponentCrc(int slot, uint32_t crc);                      // a zero crc erases the entry
    bool clientSetComponentFlags(int slot, int newFlags);
    bool clientSetComponentDisabled(int slot, bool disabled);
    bool clientSetComponentLowPower(int slot, bool lowPower);
    bool clientSetComponentActive(int slot, bool active);
    bool clientSetComponentHitPoints(int slot, float current, float maximum);
    bool clientSetComponentArmorHitPoints(int slot, float current, float maximum);
    void clientSetChassisHitPoints(float current, float maximum);
    void clientSetChassisComponentMassMaximum(float mass);
    void clientSetChassisComponentMassCurrent(float mass);
    void clientPurgeComponent(int slot);
    bool clientInstallComponentFromData(int slot, ShipComponentData &source);
    bool clientPseudoInstallComponent(int slot, uint32_t crc);
    ShipComponentData *clientCreateShipComponentData(int slot) const;

    // ======== look at target and targetable slots ========
    CachedNetworkId const &getPilotLookAtTarget() const;
    void setPilotLookAtTarget(NetworkId const &targetId);
    ShipChassisSlotType::Type getPilotLookAtTargetSlot() const;
    void setPilotLookAtTargetSlot(ShipChassisSlotType::Type targetSlot);
    ShipChassisSlotType::Type getPreviousValidTargetableSlot(ShipChassisSlotType::Type currentlyTargetedSlotType) const;
    ShipChassisSlotType::Type getNextValidTargetableSlot(ShipChassisSlotType::Type currentlyTargetedSlotType) const;
    void setSlotTargetable(ShipChassisSlotType::Type slot);
    void clearSlotTargetable(ShipChassisSlotType::Type slot);
    bool getSlotTargetable(ShipChassisSlotType::Type slot) const;
    bool isValidTargetableSlot(ShipChassisSlotType::Type slot) const;
    void updateTargetedSlot();

    // ======== destruction ========
    void handleComponentDestruction(int slot, float severity, bool removeComponentCrc = true);
    void startShipDestructionSequence(float severity);
    void handleFinalShipDestruction(float severity, DestructionDebrisList *debrisOut = nullptr);
    void handleFinalShipDestruction(float severity, PlaneVector const &planes, DestructionDebrisList *debrisOut = nullptr);
    void hideShipPostDestruction();
    bool isShipKillableByDestructionSequence() const;
    void setShipKillableByDestructionSequence(bool killable);
    void splitShipComponent(Object &object, int maxRandomPlanes, float severity, DestructionDebrisList *debrisOut = nullptr) const;
    void splitShipComponent(Object &object, PlaneVector const &planes, DestructionDebrisList *debrisOut = nullptr) const;

    // shield hit effect throttles
    bool isTimerShieldHitClientExpired() const;
    bool isTimerShieldHitServerExpired() const;
    bool isTimerShieldEventServerExpired() const;
    void resetTimerShieldHitClient();
    void resetTimerShieldHitServer();
    void resetTimerShieldEventServer();

    // helper objects (effects, attachments)
    ShipObjectEffects &getShipObjectEffects();
    ShipObjectEffects const &getShipObjectEffects() const;
    ShipObjectAttachments &getShipObjectAttachments();
    ShipObjectAttachments const &getShipObjectAttachments() const;
    IntVector const &getNebulas() const;
    float getNebulaEffectEngine() const;

    // ======== replicated strings ========
    std::string const &getWingName() const;
    std::string const &getTypeName() const;
    std::string const &getDifficulty() const;
    std::string const &getFaction() const;
    int getGuildId() const;

    // the AutoDelta packages, for tests and diagnostics
    Archive::AutoDeltaByteStream const *getPackageForTesting(uint8_t which) const { return getPackage(which); }

    // Test support: the refire timer step of updateMissiles for the weapon `weaponIndex` exactly as it runs it (refireTimerTime, then the expire time and
    // the time of the timer), without the missile acquisition; answers whether the weapon is ready to fire.  fireWeapon fires a ready weapon and resets its
    // timer to 0 (resetRefireTimerForTesting: that reset)
    bool stepRefireTimerForTesting(int weaponIndex, float elapsedTime);
    void resetRefireTimerForTesting(int weaponIndex);

protected:
    // The change callbacks of the replicated variables (DefaultCallback<Message, T> in the binary: each one runs a single handler).  As nested classes
    // they reach the private members directly.
    struct Callbacks
    {
        struct LookAtTargetChanged
        {
            void modified(ShipObject &ship, CachedNetworkId const &before, CachedNetworkId const &after, bool local) const;
        };
        struct LookAtTargetSlotChanged
        {
            void modified(ShipObject &ship, int const &before, int const &after, bool local) const;
        };
        struct TargetableSlotBitfieldChanged
        {
            void modified(ShipObject &ship, ShipBitArray const &before, ShipBitArray const &after, bool local) const;
        };
        struct DroidPcdChanged
        {
            void modified(ShipObject &ship, NetworkId const &before, NetworkId const &after, bool local) const;
        };
        struct ShipIdChanged
        {
            void modified(ShipObject &ship, uint16_t const &before, uint16_t const &after, bool local) const;
        };
    };

    // the component crc map's hooks: set, insert, erase
    void componentCrcOnSet(int const &slot, uint32_t const &before, uint32_t const &after);
    void componentCrcOnInsert(int const &slot, uint32_t const &crc);
    void componentCrcOnErase(int const &slot, uint32_t const &crc);

private:
    ShipObject(ShipObject const &) = delete;
    ShipObject &operator=(ShipObject const &) = delete;

    void updateAllComponentAttachments();
    void updateComponentAttachment(int slot);
    void updateComponentStatesForSlot(int slot, float elapsedTime);
    void updateComponentStates(float elapsedTime);
    void updateNebulas(float elapsedTime);
    void updateMissiles(float elapsedTime);
    // the time the refire timers of this alter get (adds the alter time; new code paces it, see m_refireFrames); the refire timer of one weapon (part
    float refireTimerTime(float elapsedTime);
    bool advanceRefireTimer(int weaponIndex, float refireTime);
    void pushCustomizationToChildren();
    void resetAfterDestruction();
    void setBaselineDefaultsForSinglePlayer();             // the Game::getSinglePlayer tail of the constructor

    friend class ShipObjectDataSource;

    // the replicated member kinds
    template <typename T> using Delta = Archive::AutoDeltaVariable<T>;
    template <typename T, typename Callback> using DeltaWithCallback = Archive::AutoDeltaVariableCallback<T, Callback, ShipObject>;
    template <typename T> using SlotMap = Archive::AutoDeltaPackedMap<int, T>;
    using FloatMap = SlotMap<float>;
    using IntMap = SlotMap<int>;

    Watcher<CreatureObject> m_pilot;                                         // +0x3c8
    DeltaWithCallback<uint16_t, Callbacks::ShipIdChanged> m_shipId;          // +0x3d0  shared_np
    Delta<float> m_slideDampener;                                            // +0x3e8  shared
    Delta<float> m_currentChassisHitPoints;                                  // +0x3fc  shared
    Delta<float> m_maximumChassisHitPoints;                                  // +0x410  shared
    Delta<uint32_t> m_chassisType;                                           // +0x424  shared
    Delta<float> m_chassisComponentMassMaximum;                              // +0x438  client_server
    Delta<float> m_chassisComponentMassCurrent;                              // +0x44c  client_server_np
    Delta<float> m_chassisSpeedMaximumModifier;                              // +0x460  client_server_np
    Delta<float> m_shipActualAccelerationRate;                               // +0x474  shared_np, 9 floats 0x14 apart
    Delta<float> m_shipActualDecelerationRate;
    Delta<float> m_shipActualPitchAccelerationRate;
    Delta<float> m_shipActualYawAccelerationRate;
    Delta<float> m_shipActualRollAccelerationRate;
    Delta<float> m_shipActualPitchRateMaximum;
    Delta<float> m_shipActualYawRateMaximum;
    Delta<float> m_shipActualRollRateMaximum;
    Delta<float> m_shipActualSpeedMaximum;                                   // +0x514
    FloatMap m_componentArmorHitpointsMaximum;                               // +0x528  shared
    FloatMap m_componentArmorHitpointsCurrent;                               // +0x560  shared
    FloatMap m_componentEfficiencyGeneral;                                   // +0x598  client_server
    FloatMap m_componentEfficiencyEnergy;                                    // +0x5d0  client_server
    FloatMap m_componentEnergyMaintenanceRequirement;                        // +0x608  client_server
    FloatMap m_componentMass;                                                // +0x640  client_server
    Archive::AutoDeltaMap<int, uint32_t, ShipObject> m_componentCrc;         // +0x678  shared_np
    FloatMap m_componentHitpointsCurrent;                                    // +0x6ac  shared
    FloatMap m_componentHitpointsMaximum;                                    // +0x6e4  shared
    IntMap m_componentFlags;                                                 // +0x71c  shared
    std::map<int, int> m_oldComponentFlags;                                  // +0x754
    SlotMap<Unicode::String> m_componentNames;                               // +0x760  client_server
    SlotMap<NetworkId> m_componentCreators;                                  // +0x798  client_server
    FloatMap m_weaponDamageMaximum;                                          // +0x7d0  client_server ...
    FloatMap m_weaponDamageMinimum;
    FloatMap m_weaponEffectivenessShields;
    FloatMap m_weaponEffectivenessArmor;
    FloatMap m_weaponEnergyPerShot;
    FloatMap m_weaponRefireRate;                                             // +0x8e8
    FloatMap m_weaponEfficiencyRefireRate;                                   // +0x920  client_server_np
    IntMap m_weaponAmmoCurrent;                                              // +0x958  client_server ...
    IntMap m_weaponAmmoMaximum;
    SlotMap<uint32_t> m_weaponAmmoType;                                      // +0x9c8
    Delta<float> m_shieldHitpointsFrontCurrent;                              // +0xa00  shared_np
    Delta<float> m_shieldHitpointsFrontMaximum;                              // +0xa14  shared
    Delta<float> m_shieldHitpointsBackCurrent;                               // +0xa28  shared_np
    Delta<float> m_shieldHitpointsBackMaximum;                               // +0xa3c  shared
    Delta<float> m_shieldRechargeRate;                                       // +0xa50  client_server
    Delta<float> m_capacitorEnergyCurrent;                                   // +0xa64  client_server_np
    Delta<float> m_capacitorEnergyMaximum;                                   // +0xa78  client_server ...
    Delta<float> m_capacitorEnergyRechargeRate;
    Delta<float> m_engineAccelerationRate;                                   // +0xaa0, 9 floats 0x14 apart
    Delta<float> m_engineDecelerationRate;
    Delta<float> m_enginePitchAccelerationRate;
    Delta<float> m_engineYawAccelerationRate;
    Delta<float> m_engineRollAccelerationRate;
    Delta<float> m_enginePitchRateMaximum;
    Delta<float> m_engineYawRateMaximum;
    Delta<float> m_engineRollRateMaximum;
    Delta<float> m_engineSpeedMaximum;                                       // +0xb40
    Delta<float> m_reactorEnergyGenerationRate;                              // +0xb54
    Delta<float> m_boosterEnergyCurrent;                                     // +0xb68  client_server_np
    Delta<float> m_boosterEnergyMaximum;                                     // +0xb7c  client_server ...
    Delta<float> m_boosterEnergyRechargeRate;
    Delta<float> m_boosterEnergyConsumptionRate;
    Delta<float> m_boosterAcceleration;
    Delta<float> m_boosterSpeedMaximum;                                      // +0xbcc
    Delta<float> m_droidInterfaceCommandSpeed;                               // +0xbe0
    DeltaWithCallback<NetworkId, Callbacks::DroidPcdChanged> m_installedDroidControlDevice;           // +0xbf8
    DeltaWithCallback<CachedNetworkId, Callbacks::LookAtTargetChanged> m_pilotLookAtTarget;           // +0xc20  shared_np
    DeltaWithCallback<int, Callbacks::LookAtTargetSlotChanged> m_pilotLookAtTargetSlot;               // +0xc58  shared_np
    DeltaWithCallback<ShipBitArray, Callbacks::TargetableSlotBitfieldChanged> m_targetableSlotBitfield;   // +0xc74  shared_np
    Delta<std::string> m_wingName;                                           // +0xca8  shared_np
    Delta<std::string> m_typeName;                                           // +0xccc
    Delta<std::string> m_difficulty;                                         // +0xcf0
    Delta<std::string> m_faction;                                            // +0xd14
    Delta<int> m_guildId;                                                    // +0xd38  shared_np

    // client only state
    IntVector *m_nebulas;                                                    // +0xd4c
    float m_nebulaEffectReactor, m_nebulaEffectEngine, m_nebulaEffectShields;   // +0xd50 / +0xd54 / +0xd58
    int m_nextMissileLauncher;                                               // +0xd5c
    ShipObjectEffects *m_shipObjectEffects;                                  // +0xd60
    ShipObjectAttachments *m_shipObjectAttachments;                          // +0xd64
    ShipMissileUpdate *m_missleUpdateData;                                   // +0xd68
    bool m_hasMissiles, m_hasTargetAcquiring, m_hasTargetAcquired;           // +0xd6c / +0xd6d / +0xd6e
    int m_missileGroup, m_missileSlot;                                       // +0xd70 / +0xd74
    ShipWeaponStatusMap m_shipWeaponStatusMap;                               // +0xd78
    ShipTimer m_timerPostDestruction;                                        // +0xd84
    bool m_shipKillableByDestructionSequence;                                // +0xd8c
    Vector m_lastPositionAtDestruction_w;                                    // +0xd90
    ShipTimer m_timerShieldHitClient, m_timerShieldHitServer, m_timerShieldEventServer;   // +0xd9c / +0xda4 / +0xdac
    // New code, no counterpart in the original: the weapons' refire timers count the frames of the original's 30 frames a second pacing (see refireTimerTime)
    OriginalSchedulerFrames m_refireFrames;
};

// ---- the inline accessors -------------------------------------------------------------------------------------------------------------------------

inline float ShipObject::getSlideDampener() const { return m_slideDampener.get(); }
inline bool ShipObject::wingsOpened() const { return hasCondition(C_wingsOpened); }

inline bool ShipObject::hasMissiles() const { return m_hasMissiles; }
inline bool ShipObject::hasMissileTargetAcquisition() const { return m_hasTargetAcquired; }
inline bool ShipObject::isMissileTargetAcquiring() const { return m_hasTargetAcquiring; }

inline float ShipObject::getShipActualAccelerationRate() const { return m_shipActualAccelerationRate.get(); }
inline float ShipObject::getShipActualDecelerationRate() const { return m_shipActualDecelerationRate.get(); }
inline float ShipObject::getShipActualPitchAccelerationRate() const { return m_shipActualPitchAccelerationRate.get(); }
inline float ShipObject::getShipActualYawAccelerationRate() const { return m_shipActualYawAccelerationRate.get(); }
inline float ShipObject::getShipActualRollAccelerationRate() const { return m_shipActualRollAccelerationRate.get(); }
inline float ShipObject::getShipActualPitchRateMaximum() const { return m_shipActualPitchRateMaximum.get(); }
inline float ShipObject::getShipActualYawRateMaximum() const { return m_shipActualYawRateMaximum.get(); }
inline float ShipObject::getShipActualRollRateMaximum() const { return m_shipActualRollRateMaximum.get(); }
inline float ShipObject::getShipActualSpeedMaximum() const { return m_shipActualSpeedMaximum.get(); }

inline uint32_t ShipObject::getChassisType() const { return m_chassisType.get(); }
inline float ShipObject::getChassisComponentMassMaximum() const { return m_chassisComponentMassMaximum.get(); }
inline float ShipObject::getChassisComponentMassCurrent() const { return m_chassisComponentMassCurrent.get(); }
inline float ShipObject::getChassisSpeedMaximumModifier() const { return m_chassisSpeedMaximumModifier.get(); }
inline float ShipObject::getCurrentChassisHitPoints() const { return m_currentChassisHitPoints.get(); }
inline float ShipObject::getMaximumChassisHitPoints() const { return m_maximumChassisHitPoints.get(); }

// installed, neither disabled nor demolished
inline bool ShipObject::isComponentFunctional(int slot) const
{
    if (!isSlotInstalled(slot))
        return false;
    return !isComponentDisabled(slot) && !isComponentDemolished(slot);
}

inline bool ShipObject::isBoosterActive() const { return isComponentActive(ShipChassisSlotType::SCST_booster); }
inline NetworkId const &ShipObject::getInstalledDroidControlDevice() const { return m_installedDroidControlDevice.get(); }

inline CachedNetworkId const &ShipObject::getPilotLookAtTarget() const { return m_pilotLookAtTarget.get(); }
inline ShipChassisSlotType::Type ShipObject::getPilotLookAtTargetSlot() const
{
    return static_cast<ShipChassisSlotType::Type>(m_pilotLookAtTargetSlot.get());
}

inline bool ShipObject::isShipKillableByDestructionSequence() const { return m_shipKillableByDestructionSequence; }
inline void ShipObject::setShipKillableByDestructionSequence(bool killable) { m_shipKillableByDestructionSequence = killable; }

inline bool ShipObject::isTimerShieldHitClientExpired() const { return m_timerShieldHitClient.isExpired(); }
inline bool ShipObject::isTimerShieldHitServerExpired() const { return m_timerShieldHitServer.isExpired(); }
inline bool ShipObject::isTimerShieldEventServerExpired() const { return m_timerShieldEventServer.isExpired(); }
inline void ShipObject::resetTimerShieldHitClient() { m_timerShieldHitClient.setElapsedTime(0.0f); }
inline void ShipObject::resetTimerShieldHitServer() { m_timerShieldHitServer.setElapsedTime(0.0f); }
inline void ShipObject::resetTimerShieldEventServer() { m_timerShieldEventServer.setElapsedTime(0.0f); }

inline ShipObjectEffects &ShipObject::getShipObjectEffects() { return *m_shipObjectEffects; }
inline ShipObjectEffects const &ShipObject::getShipObjectEffects() const { return *m_shipObjectEffects; }
inline ShipObjectAttachments &ShipObject::getShipObjectAttachments() { return *m_shipObjectAttachments; }
inline ShipObjectAttachments const &ShipObject::getShipObjectAttachments() const { return *m_shipObjectAttachments; }
inline ShipObject::IntVector const &ShipObject::getNebulas() const { return *m_nebulas; }
inline float ShipObject::getNebulaEffectEngine() const { return m_nebulaEffectEngine; }

inline std::string const &ShipObject::getWingName() const { return m_wingName.get(); }
inline std::string const &ShipObject::getTypeName() const { return m_typeName.get(); }
inline std::string const &ShipObject::getDifficulty() const { return m_difficulty.get(); }
inline std::string const &ShipObject::getFaction() const { return m_faction.get(); }
inline int ShipObject::getGuildId() const { return m_guildId.get(); }

// the layout facts that do not depend on the STL implementation
SWG_ORIGINAL_LAYOUT(sizeof(ShipMissileUpdate) == 0xc, "missile update element");
SWG_ORIGINAL_LAYOUT(sizeof(ShipTimer) == 8, "Timer is {expire, time}");

// Adapter: the ShipObject accessors as a ShipComponentDataSource (the client component data classes read a ship through it).
// readDataFromShip of the original is handed the ShipObject itself; the ShipComponentData of this code base takes the interface instead.
#include "ShipComponentDataSource.h"

class ShipObjectDataSource : public ShipComponentDataSource
{
public:
    explicit ShipObjectDataSource(ShipObject const &source) : m_ship(source) {}

    float getComponentArmorHitpointsMaximum(int s) const override { return m_ship.getComponentArmorHitpointsMaximum(s); }
    float getComponentArmorHitpointsCurrent(int s) const override { return m_ship.getComponentArmorHitpointsCurrent(s); }
    float getComponentEfficiencyGeneral(int s) const override { return m_ship.getComponentEfficiencyGeneral(s); }
    float getComponentEfficiencyEnergy(int s) const override { return m_ship.getComponentEfficiencyEnergy(s); }
    float getComponentEnergyMaintenanceRequirement(int s) const override { return m_ship.getComponentEnergyMaintenanceRequirement(s); }
    float getComponentMass(int s) const override { return m_ship.getComponentMass(s); }
    float getComponentHitpointsCurrent(int s) const override { return m_ship.getComponentHitpointsCurrent(s); }
    float getComponentHitpointsMaximum(int s) const override { return m_ship.getComponentHitpointsMaximum(s); }
    int getComponentFlags(int s) const override { return m_ship.getComponentFlags(s); }
    Unicode::String getComponentName(int s) const override { return m_ship.getComponentName(s); }
    float getShieldHitpointsFrontCurrent() const override { return m_ship.getShieldHitpointsFrontCurrent(); }
    float getShieldHitpointsFrontMaximum() const override { return m_ship.getShieldHitpointsFrontMaximum(); }
    float getShieldHitpointsBackCurrent() const override { return m_ship.getShieldHitpointsBackCurrent(); }
    float getShieldHitpointsBackMaximum() const override { return m_ship.getShieldHitpointsBackMaximum(); }
    float getShieldRechargeRate() const override { return m_ship.getShieldRechargeRate(); }
    float getCapacitorEnergyCurrent() const override { return m_ship.getCapacitorEnergyCurrent(); }
    float getCapacitorEnergyMaximum() const override { return m_ship.getCapacitorEnergyMaximum(); }
    float getCapacitorEnergyRechargeRate() const override { return m_ship.getCapacitorEnergyRechargeRate(); }
    float getEngineAccelerationRate() const override { return m_ship.getEngineAccelerationRate(); }
    float getEngineDecelerationRate() const override { return m_ship.getEngineDecelerationRate(); }
    float getEnginePitchAccelerationRate() const override { return m_ship.getEnginePitchAccelerationRate(); }
    float getEngineYawAccelerationRate() const override { return m_ship.getEngineYawAccelerationRate(); }
    float getEngineRollAccelerationRate() const override { return m_ship.getEngineRollAccelerationRate(); }
    float getEnginePitchRateMaximum() const override { return m_ship.getEnginePitchRateMaximum(); }
    float getEngineYawRateMaximum() const override { return m_ship.getEngineYawRateMaximum(); }
    float getEngineRollRateMaximum() const override { return m_ship.getEngineRollRateMaximum(); }
    float getEngineSpeedMaximum() const override { return m_ship.getEngineSpeedMaximum(); }
    float getReactorEnergyGenerationRate() const override { return m_ship.getReactorEnergyGenerationRate(); }
    float getBoosterEnergyCurrent() const override { return m_ship.getBoosterEnergyCurrent(); }
    float getBoosterEnergyMaximum() const override { return m_ship.getBoosterEnergyMaximum(); }
    float getBoosterEnergyRechargeRate() const override { return m_ship.getBoosterEnergyRechargeRate(); }
    float getBoosterEnergyConsumptionRate() const override { return m_ship.getBoosterEnergyConsumptionRate(); }
    float getBoosterAcceleration() const override { return m_ship.getBoosterAcceleration(); }
    float getBoosterSpeedMaximum() const override { return m_ship.getBoosterSpeedMaximum(); }
    float getDroidInterfaceCommandSpeed() const override { return m_ship.getDroidInterfaceCommandSpeed(); }
    float getWeaponDamageMaximum(int s) const override { return m_ship.getWeaponDamageMaximum(s); }
    float getWeaponDamageMinimum(int s) const override { return m_ship.getWeaponDamageMinimum(s); }
    float getWeaponEffectivenessShields(int s) const override { return m_ship.getWeaponEffectivenessShields(s); }
    float getWeaponEffectivenessArmor(int s) const override { return m_ship.getWeaponEffectivenessArmor(s); }
    float getWeaponEnergyPerShot(int s) const override { return m_ship.getWeaponEnergyPerShot(s); }
    float getWeaponRefireRate(int s) const override { return m_ship.getWeaponRefireRate(s); }
    int getWeaponAmmoCurrent(int s) const override { return m_ship.getWeaponAmmoCurrent(s); }
    int getWeaponAmmoMaximum(int s) const override { return m_ship.getWeaponAmmoMaximum(s); }
    unsigned int getWeaponAmmoType(int s) const override { return static_cast<unsigned int>(m_ship.getWeaponAmmoType(s)); }

private:
    ShipObject const &m_ship;
};

#endif
