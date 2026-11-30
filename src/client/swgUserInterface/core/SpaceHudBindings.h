// SpaceHudBindings.h -- binds the space HUD of this library (SpaceHud::Host: SwgCuiHudSpace, its window manager and action handler, SwgCuiShipReticle, SwgCuiSpaceMissileCount
// SwgCuiStatusSpace, CuiShipInfo) to the reconstructed game: Game, CreatureObject, TangibleObject, ShipObject, PlayerShipController, CockpitCamera, ClientShipTargeting,
// NebulaManagerClient, ShipComponentWeaponManager / ShipChassisSlotType, ClientCommandQueue, CuiSystemMessageManager, CuiSpatialChatManager, CuiCombatManager, CuiPreferences,
// StringId, CuiWidget3dObjectListViewer and the ship station HUD table.  Every method of the production host names the original function it stands for.
// GroundHudBindings::install calls install() (the executable installs the HUD bindings once, before CuiManager::install).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SPACEHUDBINDINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SPACEHUDBINDINGS_H

namespace SpaceHudBindings
{
    // idempotent: installs the production SpaceHud::Host
    void install();
    bool isInstalled();
    // restores the default host
    void remove();
}

#endif
