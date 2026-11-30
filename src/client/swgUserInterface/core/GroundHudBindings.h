// GroundHudBindings.h -- binds the live ground HUD: everything SwgCuiHudGround, its window manager, its action
// handler, the toolbar, the radar and the status windows call through their host records, to the game.
//
// What install() does (each item names the originals):
//   * CuiActionManager and the CuiPreferences / CuiSettings / ConfigClientUserInterface start-up chain: ConfigClientUserInterface::install (the
//     start of CuiManager::install) and the CuiManagerManager steps (CuiPreferences::install, CuiSettings::install, CuiSettings::update,
//     their removal, the action manager);
//   * the SwgCuiCoreHost hooks the HUD and the key bindings use: setActionManagerSceneType, setCuiSettingsPrefix, loadCuiSettings, loadCuiPreferences,
//     getGameInputMap, getInputMapKeyBinding, mfdStatusUpdate;
//   * SwgCuiHudGround::hooks(): the window manager and the action handler (the base router) the HUD creates and owns, and the mouse move resend;
//   * SwgCuiHudServices (the player, the picking, the projection, the preferences, the target description of the status windows), SwgCuiToolbarHost (the toolbar / button bar /
//     window managers: the HUD mediators of the original's factory, the inventory
//     windows, the inventory transceivers, the preferences, the settings, the action registry) and SwgCuiGroundRadarHost (the radar's preferences, settings and actions);
//   * the CuiAction registries of the other HUD hosts (CombatHud) and the command parsers' performAction hooks, all over CuiActionManager.
// Whatever the reconstruction cannot back yet stays unset and is listed by getUnboundHooks() (and logged as UNIMPLEMENTED by the first user).
//
// The executable calls install() once, before CuiManager::install (CuiRuntime::install), after the option managers (SetupSharedUtilityServices) and ConfigFile exist.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_GROUNDHUDBINDINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_GROUNDHUDBINDINGS_H

#include <cstddef>
#include <string>
#include <vector>

class ConfigFile;
class SwgCuiHud;

namespace GroundHudBindings
{
    // Idempotent.  `clientConfig` is the client's ConfigFile (the [ClientUserInterface] / [ClientGame] keys); it must outlive the call only.
    void install(const ConfigFile &clientConfig);
    bool isInstalled();
    // The number of live action adapters (one per action object that registered ids through a host record)
    size_t getAdapterCount();
    // Frees the action adapters and unbinds nothing else; the executable calls it at shutdown.
    void shutdown();

    // The hooks of the HUD records that install() could not bind, as "Record::member" (SwgCuiHudServices, SwgCuiToolbarHost, SwgCuiGroundRadarHost, SwgCuiCoreHost HUD subset).
    std::vector<std::string> getUnboundHooks();

    // key=value lines describing the live ground HUD (hud / window manager / windows present and active, the registered actions, the hooks still unbound): what the headless
    // --cui --world-replay check reads.  "hud=none" when no HudGround exists.
    std::vector<std::string> describeHud();

    // Called once after CuiManager::install: the bindings that CuiManager::install's own set-up (the chat screens' command parsers) would otherwise replace.
    void installAfterManagers();
}

#endif
