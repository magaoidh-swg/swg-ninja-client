// SinglePlayerBindings.cpp -- the single player ("offline") hooks of the login screens.
//
// SwgCuiLoginHost::Services (src/client/swgUserInterface/login) reaches the single player code through two hooks:
//   * startGroundScene(terrainFile, avatarTemplate): the tail of SwgCuiSceneSelection::loadScene: new GroundScene,
//     Game::setScene, through OfflineScene::startScene (src/client/game/core/OfflineScene.cpp)
//   * get / setSinglePlayer: the flag.  The original screens read and write the Game global (the "local" button stores 1); the
//     application's first binding kept a copy of its own, so the GroundScene, the chat, the combat and every other reader of Game::getSinglePlayer never saw the
//     login screen's choice.  Both hooks now go to Game (Game::setSinglePlayer / getSinglePlayer).
// After the scene is set the UI steps of the network path of the application are repeated (CuiManager::raiseToTop keeps the UI above the scene window, the
// login screens and the character select backdrop go away), so the scene comes up as a network scene does.
// ClientScreenHosts::installAll binds them (after CuiRuntime's bindLoginHost, which it overrides); the datapad's offline teleport is DatapadScreenHost's.
#include "ScreenHostsInternal.h"

#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "Game.h"
#include "Log.h"
#include "OfflineScene.h"
#include "SwgCuiLoginHost.h"

namespace
{
    bool s_installed = false;

    bool startGroundScene(const std::string &terrainFile, const std::string &avatarTemplate)
    {
        // the scene file test; nothing is installed or built when it fails
        if (!OfflineScene::canStartScene(terrainFile))
        {
            Log::write("SinglePlayerBindings: the scene file '%s' is not available", terrainFile.c_str());
            return false;
        }
        // the original's Game is installed at start-up (long before the login screens); the reconstruction's application installs it with the first scene.
        // The single player flag the login screen set survives that install.
        if (!Game::isInstalled())
        {
            Game::Data data;
            data.singlePlayer = Game::getSinglePlayer();
            data.config = ScreenHostsInternal::getConfig();
            Game::install(data);
        }
        if (!OfflineScene::startScene(terrainFile, avatarTemplate, nullptr))
            return false;
        CuiManager::raiseToTop();                                                              // what the network path of the application does
        CuiMediatorFactory::deactivate("LoginScreen", true);
        CuiMediatorFactory::deactivate("Backdrop", true);
        return true;
    }
}

void ScreenHostsInternal::installSinglePlayerBindings()
{
    SwgCuiLoginHost::Services &h = SwgCuiLoginHost::services();
    h.startGroundScene = &startGroundScene;
    h.getSinglePlayer = []() { return Game::getSinglePlayer(); };
    h.setSinglePlayer = [](bool singlePlayer) { Game::setSinglePlayer(singlePlayer); };
    s_installed = true;
}

void ScreenHostsInternal::removeSinglePlayerBindings()
{
    SwgCuiLoginHost::Services &h = SwgCuiLoginHost::services();
    h.startGroundScene = nullptr;
    s_installed = false;
}

bool ScreenHostsInternal::isSinglePlayerBindingsInstalled() { return s_installed && SwgCuiLoginHost::services().startGroundScene != nullptr; }

bool ScreenHostsInternal::startSinglePlayerScene(const std::string &terrainFile, const std::string &avatarTemplate)
{
    return startGroundScene(terrainFile, avatarTemplate);
}
