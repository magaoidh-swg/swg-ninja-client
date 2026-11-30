// SpaceHudHost.cpp -- see SpaceHudHost.h.  The default host: every method reports itself UNIMPLEMENTED once and answers neutrally.
#include "SpaceHudHost.h"

#include "UIString.h"

#include <cstdio>
#include <map>

namespace
{
    std::set<std::string> s_reports;
    SpaceHud::Host s_defaultHost;
    SpaceHud::Host *s_currentHost = nullptr;

    void u(const char *what) { SpaceHud::unimplemented(what); }
}

SpaceHud::Host &SpaceHud::host() { return s_currentHost ? *s_currentHost : s_defaultHost; }
void SpaceHud::setHost(Host *host) { s_currentHost = host; }

void SpaceHud::unimplemented(const char *what)
{
    if (s_reports.insert(what).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
}

const std::set<std::string> &SpaceHud::unimplementedReports() { return s_reports; }
void SpaceHud::clearUnimplementedReports() { s_reports.clear(); }

using SpaceHud::ObjectHandle;

// ---- Game ------------------------------------------------------------------------------------------------------------------------------------------------------
ObjectHandle SpaceHud::Host::getPlayer() { u("SpaceHud::Host::getPlayer (Game::getPlayer)"); return nullptr; }
ObjectHandle SpaceHud::Host::getPlayerCreature() { u("SpaceHud::Host::getPlayerCreature (Game::getPlayerCreature)"); return nullptr; }
ObjectHandle SpaceHud::Host::getPlayerContainingShip() { u("SpaceHud::Host::getPlayerContainingShip (Game)"); return nullptr; }
ObjectHandle SpaceHud::Host::getPlayerPilotedShip() { u("SpaceHud::Host::getPlayerPilotedShip (Game)"); return nullptr; }
bool SpaceHud::Host::isSinglePlayer() { u("SpaceHud::Host::isSinglePlayer (Game)"); return false; }
bool SpaceHud::Host::isFreeCameraActive() { u("SpaceHud::Host::isFreeCameraActive (Game)"); return false; }
float SpaceHud::Host::getElapsedTime() { u("SpaceHud::Host::getElapsedTime (Game)"); return 0.0f; }
int SpaceHud::Host::getTimeMs() { u("SpaceHud::Host::getTimeMs (Clock::timeMs)"); return 0; }
bool SpaceHud::Host::getCockpitCameraLockTarget(bool &locked) { u("SpaceHud::Host::getCockpitCameraLockTarget (CockpitCamera)"); locked = false; return false; }
void SpaceHud::Host::setCockpitCameraLockTarget(bool) { u("SpaceHud::Host::setCockpitCameraLockTarget (CockpitCamera)"); }
void SpaceHud::Host::getNebulaCameraHue(float argb[4]) { u("SpaceHud::Host::getNebulaCameraHue (NebulaManagerClient)"); argb[0] = argb[1] = argb[2] = argb[3] = 0.0f; }

// ---- objects ---------------------------------------------------------------------------------------------------------------------------------------------------
ObjectHandle SpaceHud::Host::findObject(const NetworkId &) { u("SpaceHud::Host::findObject (CachedNetworkId::getObject)"); return nullptr; }
NetworkId SpaceHud::Host::getNetworkId(ObjectHandle) { u("SpaceHud::Host::getNetworkId (Object)"); return NetworkId::cms_invalid; }
ObjectHandle SpaceHud::Host::asShip(ObjectHandle) { u("SpaceHud::Host::asShip (ClientObject::asShipObject +0x74)"); return nullptr; }
ObjectHandle SpaceHud::Host::asTangible(ObjectHandle) { u("SpaceHud::Host::asTangible (ClientObject::asTangibleObject +0x6c)"); return nullptr; }
ObjectHandle SpaceHud::Host::asCreature(ObjectHandle) { u("SpaceHud::Host::asCreature (ClientObject::asCreatureObject +0x5c)"); return nullptr; }
ObjectHandle SpaceHud::Host::getContainingShip(ObjectHandle) { u("SpaceHud::Host::getContainingShip (ShipObject)"); return nullptr; }
UIString SpaceHud::Host::getLocalizedName(ObjectHandle) { u("SpaceHud::Host::getLocalizedName (ClientObject)"); return UIString(); }
UIString SpaceHud::Host::getObjectName(ObjectHandle) { u("SpaceHud::Host::getObjectName (ClientObject)"); return UIString(); }
bool SpaceHud::Host::getPosition_w(ObjectHandle, float position[3]) { u("SpaceHud::Host::getPosition_w (Object::getTransform_o2w)"); position[0] = position[1] = position[2] = 0.0f; return false; }
uint32_t SpaceHud::Host::getCondition(ObjectHandle) { u("SpaceHud::Host::getCondition (TangibleObject +0x38c)"); return 0; }
bool SpaceHud::Host::isPlayerCharacter(ObjectHandle) { u("SpaceHud::Host::isPlayerCharacter (TangibleObject::isPlayer)"); return false; }
void SpaceHud::Host::getConColor(ObjectHandle, UIColor &) { u("SpaceHud::Host::getConColor (CuiCombatManager)"); }

// ---- the creature ----------------------------------------------------------------------------------------------------------------------------------------------
int SpaceHud::Host::getShipStation(ObjectHandle) { u("SpaceHud::Host::getShipStation (CreatureObject)"); return 0; }
int SpaceHud::Host::getLookAtTargetSlot(ObjectHandle) { u("SpaceHud::Host::getLookAtTargetSlot (CreatureObject)"); return kNumSlots; }
NetworkId SpaceHud::Host::getLookAtTarget(ObjectHandle) { u("SpaceHud::Host::getLookAtTarget (CreatureObject +0x598)"); return NetworkId::cms_invalid; }
void SpaceHud::Host::setLookAtTarget(ObjectHandle, const NetworkId &) { u("SpaceHud::Host::setLookAtTarget (CreatureObject)"); }

// ---- the ship --------------------------------------------------------------------------------------------------------------------------------------------------
uint32_t SpaceHud::Host::getChassisType(ObjectHandle) { u("SpaceHud::Host::getChassisType (ShipObject)"); return 0; }
bool SpaceHud::Host::isSlotInstalled(ObjectHandle, int) { u("SpaceHud::Host::isSlotInstalled (ShipObject)"); return false; }
uint32_t SpaceHud::Host::getComponentCrc(ObjectHandle, int) { u("SpaceHud::Host::getComponentCrc (ShipObject)"); return 0; }
bool SpaceHud::Host::isComponentDemolished(ObjectHandle, int) { u("SpaceHud::Host::isComponentDemolished (ShipObject)"); return false; }
float SpaceHud::Host::getComponentEfficiencyGeneral(ObjectHandle, int) { u("SpaceHud::Host::getComponentEfficiencyGeneral (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getComponentHitpointsCurrent(ObjectHandle, int) { u("SpaceHud::Host::getComponentHitpointsCurrent (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getComponentHitpointsMaximum(ObjectHandle, int) { u("SpaceHud::Host::getComponentHitpointsMaximum (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getComponentArmorHitpointsCurrent(ObjectHandle, int) { u("SpaceHud::Host::getComponentArmorHitpointsCurrent (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getComponentArmorHitpointsMaximum(ObjectHandle, int) { u("SpaceHud::Host::getComponentArmorHitpointsMaximum (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getChassisSpeedMaximumModifier(ObjectHandle) { u("SpaceHud::Host::getChassisSpeedMaximumModifier (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getEngineSpeedMaximum(ObjectHandle) { u("SpaceHud::Host::getEngineSpeedMaximum (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getCurrentSpeed(ObjectHandle) { u("SpaceHud::Host::getCurrentSpeed (ShipObject)"); return 0.0f; }
bool SpaceHud::Host::getThrottlePosition(ObjectHandle, float &throttle) { u("SpaceHud::Host::getThrottlePosition (PlayerShipController)"); throttle = 0.0f; return false; }
float SpaceHud::Host::getCapacitorEnergyCurrent(ObjectHandle) { u("SpaceHud::Host::getCapacitorEnergyCurrent (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getCapacitorEnergyMaximum(ObjectHandle) { u("SpaceHud::Host::getCapacitorEnergyMaximum (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getBoosterEnergyCurrent(ObjectHandle) { u("SpaceHud::Host::getBoosterEnergyCurrent (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getBoosterEnergyMaximum(ObjectHandle) { u("SpaceHud::Host::getBoosterEnergyMaximum (ShipObject)"); return 0.0f; }
bool SpaceHud::Host::isBoosterActive(ObjectHandle) { u("SpaceHud::Host::isBoosterActive (ShipObject)"); return false; }
void SpaceHud::Host::clientSetComponentActive(ObjectHandle, int, bool) { u("SpaceHud::Host::clientSetComponentActive (ShipObject)"); }
int SpaceHud::Host::getWeaponAmmoCurrent(ObjectHandle, int) { u("SpaceHud::Host::getWeaponAmmoCurrent (ShipObject)"); return 0; }
int SpaceHud::Host::getWeaponAmmoMaximum(ObjectHandle, int) { u("SpaceHud::Host::getWeaponAmmoMaximum (ShipObject)"); return 0; }
void SpaceHud::Host::getWeaponRefireTimeRemaining(ObjectHandle, int, float &remaining, float &total) { u("SpaceHud::Host::getWeaponRefireTimeRemaining (ShipObject)"); remaining = total = 0.0f; }
bool SpaceHud::Host::hasMissileTargetAcquisition(ObjectHandle) { u("SpaceHud::Host::hasMissileTargetAcquisition (ShipObject)"); return false; }
float SpaceHud::Host::getTimeUntilMissileTargetAcquisition(ObjectHandle) { u("SpaceHud::Host::getTimeUntilMissileTargetAcquisition (ShipObject)"); return 0.0f; }
std::vector<ObjectHandle> SpaceHud::Host::getShipsTargetingPlayer() { u("SpaceHud::Host::getShipsTargetingPlayer (ShipObject)"); return std::vector<ObjectHandle>(); }
float SpaceHud::Host::getShieldHitpointsFrontCurrent(ObjectHandle) { u("SpaceHud::Host::getShieldHitpointsFrontCurrent (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getShieldHitpointsFrontMaximum(ObjectHandle) { u("SpaceHud::Host::getShieldHitpointsFrontMaximum (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getShieldHitpointsBackCurrent(ObjectHandle) { u("SpaceHud::Host::getShieldHitpointsBackCurrent (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getShieldHitpointsBackMaximum(ObjectHandle) { u("SpaceHud::Host::getShieldHitpointsBackMaximum (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getCurrentChassisHitPoints(ObjectHandle) { u("SpaceHud::Host::getCurrentChassisHitPoints (ShipObject)"); return 0.0f; }
float SpaceHud::Host::getMaximumChassisHitPoints(ObjectHandle) { u("SpaceHud::Host::getMaximumChassisHitPoints (ShipObject)"); return 0.0f; }
bool SpaceHud::Host::isValidTargetableSlot(ObjectHandle, int) { u("SpaceHud::Host::isValidTargetableSlot (ShipObject)"); return false; }
bool SpaceHud::Host::isPobShip(ObjectHandle) { u("SpaceHud::Host::isPobShip (ShipObject)"); return false; }
bool SpaceHud::Host::isPlayerControlledShip(ObjectHandle) { u("SpaceHud::Host::isPlayerControlledShip (ShipObject)"); return false; }
ObjectHandle SpaceHud::Host::getPilot(ObjectHandle) { u("SpaceHud::Host::getPilot (ShipObject)"); return nullptr; }
std::string SpaceHud::Host::getSpaceMobileType(ObjectHandle) { u("SpaceHud::Host::getSpaceMobileType (ShipObject)"); return std::string(); }
std::string SpaceHud::Host::getSpaceDifficulty(ObjectHandle) { u("SpaceHud::Host::getSpaceDifficulty (ShipObject)"); return std::string(); }
std::string SpaceHud::Host::getSpaceFaction(ObjectHandle) { u("SpaceHud::Host::getSpaceFaction (ShipObject)"); return std::string(); }
bool SpaceHud::Host::isAmmoConsuming(uint32_t) { u("SpaceHud::Host::isAmmoConsuming (ShipComponentWeaponManager)"); return false; }
bool SpaceHud::Host::isMissile(uint32_t) { u("SpaceHud::Host::isMissile (ShipComponentWeaponManager)"); return false; }
bool SpaceHud::Host::isCountermeasure(uint32_t) { u("SpaceHud::Host::isCountermeasure (ShipComponentWeaponManager)"); return false; }
std::string SpaceHud::Host::getSlotName(int) { u("SpaceHud::Host::getSlotName (ShipChassisSlotType::getNameFromType)"); return std::string(); }
ObjectHandle SpaceHud::Host::closestCapShip(ObjectHandle) { u("SpaceHud::Host::closestCapShip (ClientShipTargeting)"); return nullptr; }
void SpaceHud::Host::engageAutopilotFullyLevel(ObjectHandle) { u("SpaceHud::Host::engageAutopilotFullyLevel (PlayerShipController)"); }
bool SpaceHud::Host::isShipDamageLocalHit(const ShipDamageMessage &) { u("SpaceHud::Host::isShipDamageLocalHit (ShipDamageMessage +0x18)"); return false; }

// ---- the command queue, chat and system messages ---------------------------------------------------------------------------------------------------------------
void SpaceHud::Host::enqueueCommand(const std::string &, const NetworkId &, const UIString &) { u("SpaceHud::Host::enqueueCommand (ClientCommandQueue): nothing is sent"); }
void SpaceHud::Host::sendSystemMessage(const UIString &) { u("SpaceHud::Host::sendSystemMessage (CuiSystemMessageManager)"); }
void SpaceHud::Host::showSpatialChat(const NetworkId &, const NetworkId &, const UIString &) { u("SpaceHud::Host::showSpatialChat (MessageQueueSpatialChat + CuiSpatialChatManager)"); }
bool SpaceHud::Host::setSpaceConversation(CuiMediator &, const NetworkId &, const UIString &, int) { u("SpaceHud::Host::setSpaceConversation (SwgCuiSpaceConversation)"); return false; }
bool SpaceHud::Host::setShipComponentDetail(CuiMediator &, ObjectHandle) { u("SpaceHud::Host::setShipComponentDetail (SwgCuiShipComponentDetail)"); return false; }

// ---- preferences and the user interface ------------------------------------------------------------------------------------------------------------------------
int SpaceHud::Host::getReticleSelect() { u("SpaceHud::Host::getReticleSelect (CuiPreferences)"); return 0; }
void SpaceHud::Host::connectReticleSelectChanged(const void *, const std::function<void()> &) { u("SpaceHud::Host::connectReticleSelectChanged (CuiPreferences / Callback)"); }
void SpaceHud::Host::disconnectReticleSelectChanged(const void *) {}
bool SpaceHud::Host::getUseSpaceDebugWindows() { u("SpaceHud::Host::getUseSpaceDebugWindows (CuiPreferences)"); return false; }
UIString SpaceHud::Host::localize(const std::string &table, const std::string &key)
{
    u("SpaceHud::Host::localize (StringId::localize): the key is shown");
    return UIUnicode::narrowToWide("@" + table + ":" + key);
}
bool SpaceHud::Host::isObjectViewer(UIWidget &) { u("SpaceHud::Host::isObjectViewer (CuiWidget3dObjectListViewer RTTI)"); return false; }
void SpaceHud::Host::setObjectViewerPaused(UIWidget &, bool) { u("SpaceHud::Host::setObjectViewerPaused (CuiWidget3dObjectListViewer)"); }
void SpaceHud::Host::setObjectViewerObject(UIWidget &, ObjectHandle, bool) { u("SpaceHud::Host::setObjectViewerObject (CuiWidget3dObjectListViewer)"); }
bool SpaceHud::Host::loadStationHudElements(std::vector<StationHudElement> &rows)
{
    u("SpaceHud::Host::loadStationHudElements (DataTableManager: datatables/space/ship_station_hud_elements.iff)");
    rows.clear();
    return false;
}

// ---- the HUD windows of other libraries ----------------------------------------------------------------------------------------------------------------------
namespace
{
    std::map<std::string, SpaceHud::HudMediatorCreator> &creators()
    {
        static std::map<std::string, SpaceHud::HudMediatorCreator> s_creators;
        return s_creators;
    }
}

void SpaceHud::registerHudMediator(const std::string &kind, const HudMediatorCreator &creator) { creators()[kind] = creator; }
void SpaceHud::unregisterHudMediator(const std::string &kind) { creators().erase(kind); }
bool SpaceHud::hasHudMediator(const std::string &kind) { return creators().count(kind) != 0; }

CuiMediator *SpaceHud::Host::createHudMediator(const char *kind, UIPage &page)
{
    const std::map<std::string, HudMediatorCreator>::const_iterator i = creators().find(kind ? kind : "");
    return i != creators().end() && i->second ? i->second(page) : nullptr;
}
