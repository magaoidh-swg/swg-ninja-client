// SwgCuiCoreBindings.h -- binds the SwgCuiCoreHost seams (and the hooks of the neighbouring screen hosts that are about the same originals) to Game and the
// managers.  The executable calls install() once, after the managers' hosts are set up and before CuiManager::install.  Some hooks are bound by other libraries
// (a hook nobody bound is reported by SwgCuiCoreHost as UNIMPLEMENTED when the original path reaches it):
//   resetInventoryState (CuiInventoryState) by CuiWidgets3dBindings; setActionManagerSceneType (CuiActionManager), mfdStatusUpdate (the status update of each panel slot), getSpecialLoadingTable (CuiLayer's loader extension),
//   the settings / preferences hooks (CuiSettings, CuiPreferences) and the game input map (Game::getGameInputMap) by GroundHudBindings.
// Bound here: the avatar creation helper, the IME indicator (CuiIMEManager) and the HUD cursor (UIManager);
// stopSounds (Audio::stopSound over the never written SoundId of the creation music); chatLogGameStart, which uses the production ChatLogManager::Host the screen hosts install (src/client/cuiGame/hosts/ChatPrefsHooks.cpp);
// the input scheme hook (GroundScene::resetGroundInputScheme) and InputScheme's Game::getPlayerPath hook.
// Game::hooks.disconnectFromCluster (the scene cleanup timer) is set here too.  Also bound here when the neighbour left it open: SwgCuiHudServices::getSettingsPath to SwgCuiHudFactory::getSettingsPath, and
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
