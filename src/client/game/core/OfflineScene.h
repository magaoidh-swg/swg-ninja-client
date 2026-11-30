// OfflineScene.h -- the single player ("offline") scene changes of the client: the scene the scene selection screen / the avatar creation starts and the teleport of the
// Locations dialog while no server is connected.
//
#ifndef SWG_CLIENT_GAME_CORE_OFFLINESCENE_H
#define SWG_CLIENT_GAME_CORE_OFFLINESCENE_H

#include <string>

class Object;
class TreeFile;
class Vector;

namespace OfflineScene
{
    // the files the scene is built from: SetupClientGame::installFileAccess's (the original opens them through the global TreeFile); tests may set their own
    void setFiles(const TreeFile *files);
    const TreeFile *getFiles();

    // the tail of SwgCuiSceneSelection::loadScene.  False (nothing done, logged) without files or when the terrain file does not exist (the original checks the file before).
    // `creature` may be NULL (the scene creates the player from `templateName`), else the scene owns it from here on.
    bool startScene(const std::string &terrainFile, const std::string &templateName, Object *creature);
    // the precondition of startScene: files are there and the terrain file exists in them (the test of the scene selection, TreeFile::exists)
    bool canStartScene(const std::string &terrainFile);

    // the single player branch of SwgCuiLocations::OnButtonPressed from the terrain file on (the caller formats "terrain/%s.trn", checks the selection and the player and puts the loading
    // page up).  `cameraPathChanged` is the dialog's comparison of `cameraPathName` with the name it kept (the dialog keeps the new one).  True: the dialog closes.
    bool teleport(const std::string &terrainFile, const std::string &cameraPathName, bool cameraPathChanged, const Vector &position);

    // what the last teleport did (tests and the offline probe of the world replay read it)
    struct TeleportReport
    {
        TeleportReport() : sceneReplaced(false), terrainMissing(false), cameraPathLoaded(false), cameraPathFailed(false), transformSent(false) {}
        bool sceneReplaced;      // the terrain differed: a new single player scene was built
        bool terrainMissing;     // the terrain file did not exist (Warning, the dialog stays)
        bool cameraPathLoaded;   // the portal camera loaded the location's camera path
        bool cameraPathFailed;   // the path changed but there was no ground scene / no portal camera (the dialog stays)
        bool transformSent;      // the DataTransform went to the player's controller
    };
    const TeleportReport &getLastTeleport();
}

#endif
