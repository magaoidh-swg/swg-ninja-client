// SwgCuiStructureBindings.h -- the SwgCuiStructureHost services that the reconstructed Game / GroundScene can answer (Game::getScene, GroundScene::getCamera,
// getCurrentCameraIndex, setCurrentCamera, Game::getSinglePlayer) and the game workspace (CuiWorkspace::getGameWorkspace: the placement window and the permission list).
// The tree file lookup is the application's (CuiRuntime); the portal property first time initialisation (single player only) stays UNIMPLEMENTED.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUISTRUCTUREBINDINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUISTRUCTUREBINDINGS_H

namespace SwgCuiStructureBindings
{
    // fills in the services that are empty; idempotent
    void install();
}

#endif
