// w21_01_offline_bindings_test -- the single player hooks of the client application
//   * SinglePlayerBindings (ClientScreenHosts::installAll): SwgCuiLoginHost's startGroundScene (SwgCuiSceneSelection::loadScene -> GroundScene
//     Game::setScene) and its single player flag, which now is Game's (the login screen's "local" button stores it; the
//     GroundScene, the chat, combat and every other reader ask Game);
//   * the datapad host's offline teleport of the Locations dialog (single player branch) goes to OfflineScene::teleport
//   * nothing is installed or built when the scene file is not available (the scene file test), and nothing moves without a player.
// This test needs no game installation: the scene construction itself needs the real client and terrain and is not covered here.
#include "TestHarness.h"

#include "ClientScreenHosts.h"
#include "Game.h"
#include "OfflineScene.h"
#include "ScreenHostsInternal.h"
#include "SetupClientGame.h"
#include "SwgCuiDatapadHost.h"
#include "SwgCuiLoginHost.h"
#include "TreeFile.h"
#include "Vector.h"

#include <cstdio>

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SwgCuiLoginHost::Services &h = SwgCuiLoginHost::services();

    std::printf("-- before the binding: the scene selection's hook is not installed\n");
    CHECK(!h.startGroundScene);
    CHECK(!ScreenHostsInternal::isSinglePlayerBindingsInstalled());

    std::printf("-- installSinglePlayerBindings binds the scene hook and points the single player flag at Game\n");
    h.getSinglePlayer = []() { return true; };          // what the application bound before (its own copy of the flag)
    h.setSinglePlayer = [](bool) {};
    ScreenHostsInternal::installSinglePlayerBindings();
    CHECK(ScreenHostsInternal::isSinglePlayerBindingsInstalled());
    CHECK(static_cast<bool>(h.startGroundScene));
    Game::setSinglePlayer(false);
    CHECK(!h.getSinglePlayer());
    h.setSinglePlayer(true);                              // the "local" button
    CHECK(Game::getSinglePlayer());
    CHECK(h.getSinglePlayer());
    Game::setSinglePlayer(false);
    CHECK(!h.getSinglePlayer());

    std::printf("-- without a TreeFile the single player scene is not built and Game is not installed\n");
    CHECK(SetupClientGame::getFiles() == nullptr);
    OfflineScene::setFiles(nullptr);
    CHECK(OfflineScene::getFiles() == nullptr);
    CHECK(!OfflineScene::canStartScene("terrain/naboo.trn"));
    CHECK(!h.startGroundScene("terrain/naboo.trn", "object/creature/player/shared_human_male.iff"));
    CHECK(!Game::isInstalled());
    CHECK(Game::getScene() == nullptr);
    CHECK(!OfflineScene::startScene("terrain/naboo.trn", "object/creature/player/shared_human_male.iff", nullptr));
    CHECK(Game::getScene() == nullptr);

    std::printf("-- a TreeFile without the scene file: still nothing (the scene selection's file test)\n");
    TreeFile empty;
    OfflineScene::setFiles(&empty);
    CHECK(OfflineScene::getFiles() == &empty);
    CHECK(!OfflineScene::canStartScene("terrain/naboo.trn"));
    CHECK(!ScreenHostsInternal::startSinglePlayerScene("terrain/naboo.trn", "object/creature/player/shared_human_male.iff"));
    CHECK(!Game::isInstalled());
    CHECK(Game::getScene() == nullptr);

    std::printf("-- the datapad host's offline teleport is OfflineScene::teleport: without a player nothing happens\n");
    ScreenHostsInternal::installDatapadHost();
    CHECK(ScreenHostsInternal::isDatapadHostInstalled());
    CHECK(!SwgCuiDatapadHost::get().teleportOffline("terrain/naboo.trn", "camera/x.iff", true, Vector(1.0f, 2.0f, 3.0f)));
    const OfflineScene::TeleportReport &t = OfflineScene::getLastTeleport();
    CHECK(!t.sceneReplaced && !t.terrainMissing && !t.cameraPathLoaded && !t.cameraPathFailed && !t.transformSent);
    CHECK(!OfflineScene::teleport("terrain/naboo.trn", std::string(), false, Vector(0.0f, 0.0f, 0.0f)));
    ScreenHostsInternal::removeDatapadHost();

    std::printf("-- removeSinglePlayerBindings unbinds the scene hook\n");
    ScreenHostsInternal::removeSinglePlayerBindings();
    CHECK(!h.startGroundScene);
    CHECK(!ScreenHostsInternal::isSinglePlayerBindingsInstalled());
    OfflineScene::setFiles(nullptr);

    std::printf("w21_01_offline_bindings_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
