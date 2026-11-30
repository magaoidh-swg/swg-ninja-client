// SwgCuiCoreBindings.h -- binds the SwgCuiCoreHost seams (and the hooks of the neighbouring screen hosts that are about the same originals) to Game and the
// managers.  The executable calls install() once, after the managers' hosts are set up and before CuiManager::install; the hooks whose target class is not
// available yet stay unbound (SwgCuiCoreHost reports them as UNIMPLEMENTED when the original path reaches them):
//   not bound: resetInventoryState (CuiInventoryState), setActionManagerSceneType (CuiActionManager), mfdStatusUpdate (per panel slot), getSpecialLoadingTable (CuiLayer's loader extension), the avatar creation helper,
//   the HUD factory's settings / preferences / IME / cursor hooks (CuiSettings, CuiPreferences, CuiIMEManager, UIManager) and the game input map (Game::getGameInputMap is the ground chase camera's map; GroundScene only builds the free camera's).
// stopSounds (Audio::stopSound over the never written SoundId) is bound; chatLogGameStart uses the production ChatLogManager::Host the screen hosts install (src/client/cuiGame/hosts/ChatPrefsHooks.cpp).
// The input scheme hook (GroundScene::resetGroundInputScheme) and InputScheme's Game::getPlayerPath hook are bound here.
// Game::hooks().disconnectFromCluster (the scene cleanup timer) is set here too.  Also bound here when the neighbour left it open: SwgCuiHudServices::getSettingsPath to SwgCuiHudFactory::getSettingsPath, and
// SwgCuiLoginHost::getPlayerLoginInfo to Game::getPlayerPath.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUICOREBINDINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUICOREBINDINGS_H

#include <string>
#include <vector>

namespace SwgCuiCoreBindings
{
    void install();
    // the hooks (by the field name of SwgCuiCoreHost::Services) that install() left unbound
    std::vector<std::string> getUnboundHooks();
}

#endif
