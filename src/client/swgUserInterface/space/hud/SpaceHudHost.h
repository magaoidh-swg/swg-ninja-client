// SpaceHudHost.h -- the seam between the space HUD screens of this library (SwgCuiHudSpace, SwgCuiHudWindowManagerSpace, SwgCuiHudActionSpace, SwgCuiShipReticle
// CuiArcGuage, SwgCuiSpaceMissileCount, SwgCuiStatusSpace, CuiShipInfo / CuiShipSelfInfo / CuiShipTargetInfo) and the game: the player, his ship (ShipObject), the
// targets, the preferences, the client command queue and the 3D viewer widget.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SPACEHUDHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SPACEHUDHOST_H

#include "NetworkId.h"
#include "UIString.h"
#include "UITypes.h"

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

class CuiMediator;
class UIPage;
class UIWidget;
struct ShipDamageMessage;

namespace SpaceHud
{
    typedef void *ObjectHandle;

    // ShipChassisSlotType (sharedGame): the 112 chassis slots; 0x70 (SCST_num_types) is "no slot"
    enum
    {
        kSlotReactor = 0,
        kSlotEngine = 1,
        kSlotShield0 = 2,
        kSlotShield1 = 3,
        kSlotArmor0 = 4,
        kSlotArmor1 = 5,
        kSlotCapacitor = 6,
        kSlotBooster = 7,
        kSlotDroidInterface = 8,
        kSlotFirstWeapon = 12,
        kNumSlots = 0x70
    };

    // TangibleObject::Conditions (the bits of TangibleObject +0x38c that the space HUD reads)
    enum
    {
        kConditionDocking = 0x10000,          // SwgCuiShipReticle hides the reticle (the byte +0x38e, bit 0)
        kConditionCommable = 0x40000,         // SwgCuiStatusSpace "canCom"
        kConditionDockable = 0x80000,         // SwgCuiStatusSpace "canDock"
        kConditionEject = 0x100000,           // SwgCuiHudSpace "buttonEject" (the ship's condition >> 0x14)
        kConditionInspectable = 0x200000,     // SwgCuiStatusSpace "canInspect"
        kConditionInflightTutorial = 0x800000 // SwgCuiHudSpace "trainerButton" (the creature's or the ship's condition >> 0x17)
    };

    // one row of datatables/space/ship_station_hud_elements.iff (SwgCuiHudSpace: the columns "chassis", "station", "element", "enabled")
    struct StationHudElement
    {
        StationHudElement() : chassis(0), station(0), enabled(false) {}
        uint32_t chassis;
        int station;
        std::string element;
        bool enabled;
    };

    class Host
    {
    public:
        virtual ~Host() {}

        // ---- Game ------------------------------------------------------------------------------------------------------------------------------------
        virtual ObjectHandle getPlayer();                                   // Game::getPlayer
        virtual ObjectHandle getPlayerCreature();                           // Game::getPlayerCreature
        virtual ObjectHandle getPlayerContainingShip();                     // Game::getPlayerContainingShip
        virtual ObjectHandle getPlayerPilotedShip();                        // Game::getPlayerPilotedShip
        virtual bool isSinglePlayer();                                      // Game::getSinglePlayer
        virtual bool isFreeCameraActive();                                  // the ground scene's current camera is the free camera (3)
        virtual float getElapsedTime();                                     // Game::getElapsedTime
        virtual int getTimeMs();                                            // Clock::timeMs (the low 32 bits)
        // the camera of the scene as a CockpitCamera (dynamic_cast of Game::getCamera, RTTI): getCameraLockTarget
        // false when the camera is no CockpitCamera
        virtual bool getCockpitCameraLockTarget(bool &locked);
        virtual void setCockpitCameraLockTarget(bool locked);               // CockpitCamera::setCameraLockTarget
        // NebulaManagerClient's camera hue (VectorArgb a, r, g, b): the colour of the nebula the camera is in (alpha 0 outside)
        virtual void getNebulaCameraHue(float argb[4]);

        // ---- objects -----------------------------------------------------------------------------------------------------------------------------------
        virtual ObjectHandle findObject(const NetworkId &id);               // CachedNetworkId::getObject / NetworkIdManager::getObjectById
        virtual NetworkId getNetworkId(ObjectHandle object);                // Object::getNetworkId
        virtual ObjectHandle asShip(ObjectHandle object);                   // Object vtable +0x40 (asClientObject) -> ClientObject +0x74 (asShipObject); null when not a ship
        virtual ObjectHandle asTangible(ObjectHandle object);               // +0x40 -> +0x6c (asTangibleObject)
        virtual ObjectHandle asCreature(ObjectHandle object);               // ClientObject +0x5c (asCreatureObject)
        virtual ObjectHandle getContainingShip(ObjectHandle object);        // ShipObject::getContainingShip (a ship is its own containing ship)
        virtual UIString getLocalizedName(ObjectHandle object);             // ClientObject::getLocalizedName
        virtual UIString getObjectName(ObjectHandle object);                // ClientObject::getObjectName
        virtual bool getPosition_w(ObjectHandle object, float position[3]); // Object::getTransform_o2w translation (+0xc / +0x1c / +0x2c)
        virtual uint32_t getCondition(ObjectHandle tangible);               // TangibleObject::m_condition (+0x38c)
        virtual bool isPlayerCharacter(ObjectHandle tangible);              // TangibleObject::isPlayer
        virtual void getConColor(ObjectHandle creature, UIColor &color);    // CuiCombatManager::getConColor(creature, &color, 0)

        // ---- the creature ------------------------------------------------------------------------------------------------------------------------------
        virtual int getShipStation(ObjectHandle creature);                  // CreatureObject seat type (0 none, 1 pilot, 4 .. 11 gunner stations)
        virtual int getLookAtTargetSlot(ObjectHandle creature);
        virtual NetworkId getLookAtTarget(ObjectHandle creature);           // CreatureObject +0x598 (CachedNetworkId)
        virtual void setLookAtTarget(ObjectHandle creature, const NetworkId &target);   // CreatureObject::setLookAtTarget

        // ---- the ship (ShipObject) ---------------------------------------------------------------------------------------------------------------------
        virtual uint32_t getChassisType(ObjectHandle ship);                 // the chassis crc
        virtual bool isSlotInstalled(ObjectHandle ship, int slot);
        virtual uint32_t getComponentCrc(ObjectHandle ship, int slot);
        virtual bool isComponentDemolished(ObjectHandle ship, int slot);
        virtual float getComponentEfficiencyGeneral(ObjectHandle ship, int slot);
        virtual float getComponentHitpointsCurrent(ObjectHandle ship, int slot);
        virtual float getComponentHitpointsMaximum(ObjectHandle ship, int slot);
        virtual float getComponentArmorHitpointsCurrent(ObjectHandle ship, int slot);
        virtual float getComponentArmorHitpointsMaximum(ObjectHandle ship, int slot);
        virtual float getChassisSpeedMaximumModifier(ObjectHandle ship);
        virtual float getEngineSpeedMaximum(ObjectHandle ship);
        virtual float getCurrentSpeed(ObjectHandle ship);
        // dynamic_cast<PlayerShipController *>(ship +0x2c, the controller; RTTI) -> getThrottlePosition; false without one
        virtual bool getThrottlePosition(ObjectHandle ship, float &throttle);
        virtual float getCapacitorEnergyCurrent(ObjectHandle ship);
        virtual float getCapacitorEnergyMaximum(ObjectHandle ship);
        virtual float getBoosterEnergyCurrent(ObjectHandle ship);
        virtual float getBoosterEnergyMaximum(ObjectHandle ship);
        virtual bool isBoosterActive(ObjectHandle ship);
        virtual void clientSetComponentActive(ObjectHandle ship, int slot, bool active);
        virtual int getWeaponAmmoCurrent(ObjectHandle ship, int slot);
        virtual int getWeaponAmmoMaximum(ObjectHandle ship, int slot);
        // the time until the weapon can fire again and its refire period (both 0 for a weapon that has none)
        virtual void getWeaponRefireTimeRemaining(ObjectHandle ship, int weaponIndex, float &remaining, float &total);
        virtual bool hasMissileTargetAcquisition(ObjectHandle ship);
        virtual float getTimeUntilMissileTargetAcquisition(ObjectHandle ship);
        virtual std::vector<ObjectHandle> getShipsTargetingPlayer();        // ShipObject::getShipsTargetingPlayer (vector<ShipObject *>)
        virtual float getShieldHitpointsFrontCurrent(ObjectHandle ship);
        virtual float getShieldHitpointsFrontMaximum(ObjectHandle ship);
        virtual float getShieldHitpointsBackCurrent(ObjectHandle ship);
        virtual float getShieldHitpointsBackMaximum(ObjectHandle ship);
        virtual float getCurrentChassisHitPoints(ObjectHandle ship);
        virtual float getMaximumChassisHitPoints(ObjectHandle ship);
        virtual bool isValidTargetableSlot(ObjectHandle ship, int slot);
        virtual bool isPobShip(ObjectHandle ship);
        virtual bool isPlayerControlledShip(ObjectHandle ship);             // ShipObject::isPlayerControlled
        virtual ObjectHandle getPilot(ObjectHandle ship);                   // ShipObject::getPilot
        // the three strings the status panel shows: the mobile type (table "space/space_mobile_type"), the difficulty ("space/space_difficulty")
        // and the faction ("rebel" / "imperial")
        virtual std::string getSpaceMobileType(ObjectHandle ship);
        virtual std::string getSpaceDifficulty(ObjectHandle ship);
        virtual std::string getSpaceFaction(ObjectHandle ship);
        // ShipComponentWeaponManager (sharedGame): isAmmoConsuming, isMissile, isCountermeasure of a component crc
        virtual bool isAmmoConsuming(uint32_t componentCrc);
        virtual bool isMissile(uint32_t componentCrc);
        virtual bool isCountermeasure(uint32_t componentCrc);
        virtual std::string getSlotName(int slot);                          // ShipChassisSlotType::getNameFromType
        // ClientShipTargeting::closestCapShip (the capital ship / station nearest to the ship); null when there is none
        virtual ObjectHandle closestCapShip(ObjectHandle ship);
        virtual void engageAutopilotFullyLevel(ObjectHandle ship);          // the ship controller (+0x2c) -> PlayerShipController
        // the byte +0x18 of the ShipDamageMessage: set only by the client's own projectile hits on the player's ship
        // the network message (unpack) leaves it 0
        virtual bool isShipDamageLocalHit(const ShipDamageMessage &message);

        // ---- the command queue, chat and system messages ---------------------------------------------------------------------------------------------------
        // ClientCommandQueue::enqueueCommand: by name ("comm") or by the crc of the name ("boosterOn" / "boosterOff"), with the
        // parameter string and no sequence id
        virtual void enqueueCommand(const std::string &command, const NetworkId &target, const UIString &params);
        virtual void sendSystemMessage(const UIString &text);              // CuiSystemMessageManager::sendFakeSystemMessage(text, false)
        // the dogfight taunt: MessageQueueSpatialChat(source, listener (the player), text, volume 0xff, ...) shown locally through
        // CuiSpatialChatManager::processMessage(chat, true, false)
        virtual void showSpatialChat(const NetworkId &source, const NetworkId &listener, const UIString &text);
        // SwgCuiSpaceConversation(window, target, text, value): the window "WS_SpaceConversation" opened by the action
        virtual bool setSpaceConversation(CuiMediator &window, const NetworkId &target, const UIString &text, int value);
        // SwgCuiShipComponentDetail(window, ship): the window "WS_ShipComponentDetail" opened by the window manager (the one body
        // of the two; the production host, SpaceHudBindings, calls SwgCuiShipComponentDetail::setShip)
        virtual bool setShipComponentDetail(CuiMediator &window, ObjectHandle ship);

        // ---- preferences and the user interface -------------------------------------------------------------------------------------------------------------
        virtual int getReticleSelect();                                     // CuiPreferences::getReticleSelect
        // CuiPreferences::getReticleSelectCallback -> Callback::attachReceiver / detachReceiver: `changed` runs on every change
        virtual void connectReticleSelectChanged(const void *owner, const std::function<void()> &changed);
        virtual void disconnectReticleSelectChanged(const void *owner);
        virtual bool getUseSpaceDebugWindows();                             // CuiPreferences::getUseSpaceDebugWindows
        virtual UIString localize(const std::string &table, const std::string &key);   // StringId(table, key).localize
        // the CuiWidget3dObjectListViewer of SwgCuiStatusSpace ("ObjectViewer", type 0x0b cast to the viewer): setPaused; setObject
        // (null clears it), which for a new object first sets the viewer up (not dragable, rotate speed 1.0, camera force target, look at
        // center and auto zoom on, alter objects off, the override shader "shader/ui_membrane.sht")
        virtual bool isObjectViewer(UIWidget &widget);
        virtual void setObjectViewerPaused(UIWidget &viewer, bool paused);
        virtual void setObjectViewerObject(UIWidget &viewer, ObjectHandle object, bool setup);
        // datatables/space/ship_station_hud_elements.iff through DataTableManager (false: the table did not open)
        virtual bool loadStationHudElements(std::vector<StationHudElement> &rows);

        // ---- the HUD windows of other packages (the window manager) ------------------------------------------------------------------------------------
        // "SwgCuiSpaceRadar", "SwgCuiAllTargetsSpace", "SwgCuiSpaceFlyOutPage", "SwgCuiSpaceGroup"
        // on their page; null while the screen is not implemented (the window manager reports it once).  The default asks the registry below.
        virtual CuiMediator *createHudMediator(const char *kind, UIPage &page);
    };

    // The HUD mediators of the other packages register their constructor here (the package that owns SwgCuiSpaceRadar calls
    // registerHudMediator("SwgCuiSpaceRadar", [](UIPage &page) { return new SwgCuiSpaceRadar(page); }) at install time).
    typedef std::function<CuiMediator *(UIPage &page)> HudMediatorCreator;
    void registerHudMediator(const std::string &kind, const HudMediatorCreator &creator);
    void unregisterHudMediator(const std::string &kind);
    bool hasHudMediator(const std::string &kind);

    Host &host();
    // installs the production host (not owned); null restores the default host
    void setHost(Host *host);
    // logs "UNIMPLEMENTED: <what>" once per text (to stderr); the set is kept for the tests
    void unimplemented(const char *what);
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();
}

#endif
