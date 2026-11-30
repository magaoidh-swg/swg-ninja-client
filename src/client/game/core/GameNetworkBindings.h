// GameNetworkBindings.h -- makes the GameNetwork the client transport: installs the network layer in the order of the original, binds the GameNetwork
// seams (GameNetworkExternals) and the GameNetwork::send seams of the neighbouring packages, and routes the object stream to GroundSceneMessages through MessageDispatch.
//
#ifndef SWG_CLIENT_GAME_CORE_GAMENETWORKBINDINGS_H
#define SWG_CLIENT_GAME_CORE_GAMENETWORKBINDINGS_H

class ConfigFile;
class GroundSceneMessages;

namespace GameNetworkBindings
{
    // idempotent.  `config` must outlive the call (its values are copied; the station id is read when GameNetwork is constructed)
    void install(const ConfigFile &config);
    bool isInstalled();

    // the object stream store of the current connection server session (the receiver of GameMessageRouter); NULL before install
    GroundSceneMessages *world();

    // GameNetwork::startScene, first half (GameNetworkExternals::Hooks::leaveGroundScene).  When the game's scene is a GroundScene it is closed in the
    // IoWinManager (IoWin::close) and DELETED ON THE SPOT (the deleting destructor, vtable slot 0 with 1): its world, terrain, player, cameras, music and input
    // maps go with it, so the scene that CmdStartScene creates next (a planet change: a shuttle, a ticket) finds nothing of the old planet and the old scene's destructor
    // cannot run afterwards on the new scene's terrain / world.  The object stream store of the session is replaced (GameMessageRouter::resetWorld): its records belong to
    // the scene that is gone.  False (and nothing done) when the scene is not a GroundScene.  The application's hook calls this and then forgets its own scene pointer.
    bool leaveGroundScene();

    // diagnostics: the real time the last leaveGroundScene took, in total and for the object stream store reset (the destructor's phases are
    // GroundScene::getLastTeardownStatistics); also written to the log
    double getLastLeaveMilliseconds();
    double getLastResetWorldMilliseconds();
}

#endif
