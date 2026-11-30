// OfflineScene.cpp -- see OfflineScene.h.
#include "OfflineScene.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "ClientObject.h"
#include "CoreDiag.h"
#include "CreatureObject.h"
#include "DebugPortalCamera.h"
#include "Fatal.h"
#include "Game.h"
#include "GroundScene.h"
#include "Log.h"
#include "Object.h"
#include "PlayerCreatureController.h"
#include "SetupClientGame.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "TreeFile.h"
#include "Vector.h"

#include <string.h>

namespace
{
    const TreeFile *s_files = nullptr;
    bool s_filesSet = false;
    OfflineScene::TeleportReport s_lastTeleport;

    const TreeFile *files()
    {
        return s_filesSet ? s_files : SetupClientGame::getFiles();
    }

    // the terrain appearance template name of the current scene: TerrainObject::getConstInstance, its appearance (+0x28), the template (+4), getName.
    // The original reads the chain without a NULL test; without a terrain the name is empty here (it then differs from every terrain file)
    const char *currentTerrainName()
    {
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        const Appearance *const appearance = terrain ? terrain->getAppearance() : nullptr;
        const AppearanceTemplate *const appearanceTemplate = appearance ? appearance->getAppearanceTemplate() : nullptr;
        const char *const name = appearanceTemplate ? appearanceTemplate->getName() : nullptr;
        return name ? name : "";
    }

    // GameNetwork::startScene's way of leaving the scene: dynamic_cast of the game's scene, IoWin::close, the
    // deleting destructor (vtable slot 0 with 1).  ~GroundScene takes the game's scene away with it (Game::setScene(0)).
    void leaveGroundScene()
    {
        if (GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene()))
        {
            scene->close();
            delete scene;
        }
    }

    // new GroundScene (0xf4 bytes in the original) and Game::setScene
    GroundScene *buildScene(const std::string &terrainFile, const std::string &templateName, Object *creature, const TreeFile &treeFile)
    {
        GroundScene *const scene = new GroundScene(terrainFile.c_str(), templateName.c_str(), creature, treeFile);
        Game::setScene(scene);
        return scene;
    }
}

void OfflineScene::setFiles(const TreeFile *treeFile)
{
    s_files = treeFile;
    s_filesSet = treeFile != nullptr;
}

const TreeFile *OfflineScene::getFiles() { return files(); }

bool OfflineScene::canStartScene(const std::string &terrainFile)
{
    const TreeFile *const treeFile = files();
    return treeFile && treeFile->exists(terrainFile);
}

bool OfflineScene::startScene(const std::string &terrainFile, const std::string &templateName, Object *creature)
{
    const TreeFile *const treeFile = files();
    if (!treeFile)
    {
        CoreDiag::unimplementedOnce("OfflineScene::startScene: no TreeFile (SetupClientGame::installFileAccess not run); the single player scene is not built");
        return false;
    }
    // the caller refused a missing file already; this GroundScene would Fatal on it, so it is tested here again
    if (!treeFile->exists(terrainFile))
    {
        Log::write("OfflineScene: the scene file '%s' does not exist", terrainFile.c_str());
        return false;
    }
    if (creature)
    {
        // CreatureObject::setMood(1), then setMood(0) on the creature, whatever kind of object it is
        if (ClientObject *const clientObject = creature->asClientObject())
            if (CreatureObject *const creatureObject = clientObject->asCreatureObject())
            {
                creatureObject->setMood(1);
                creatureObject->setMood(0);
            }
    }
    Log::write("OfflineScene: the single player scene of %s (player template %s%s)", terrainFile.c_str(), templateName.c_str(), creature ? ", the creature handed in" : "");
    buildScene(terrainFile, templateName, creature, *treeFile);
    return true;
}

// the single player branch of the Locations dialog's teleport
bool OfflineScene::teleport(const std::string &terrainFile, const std::string &cameraPathName, bool cameraPathChanged, const Vector &position)
{
    s_lastTeleport = TeleportReport();
    Object *player = Game::getPlayer();                                                   // the caller tested it
    if (!player)
        return false;

    // another terrain -> a new single player scene with an object of the player's template
    if (_stricmp(currentTerrainName(), terrainFile.c_str()) != 0)
    {
        const TreeFile *const treeFile = files();
        if (!treeFile || !treeFile->exists(terrainFile))
        {
            Warning("The specified terrain file does not exist.");
            s_lastTeleport.terrainMissing = true;
            return false;
        }
        ClientObject *const clientObject = player->asClientObject();
        const char *const templateName = clientObject ? clientObject->getTemplateName() : nullptr;
        const std::string playerTemplate = templateName ? templateName : "";
        leaveGroundScene();
        buildScene(terrainFile, playerTemplate, nullptr, *treeFile);
        s_lastTeleport.sceneReplaced = true;
        player = Game::getPlayer();
        if (!player)
            return false;
    }

    // a new camera path: the portal camera (5) of the scene loads it
    if (cameraPathChanged)
    {
        GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
        DebugPortalCamera *const camera = scene ? dynamic_cast<DebugPortalCamera *>(scene->getCamera(GroundScene::CI_5)) : nullptr;
        if (!camera)
        {
            s_lastTeleport.cameraPathFailed = true;
            return false;
        }
        camera->loadPath(cameraPathName.c_str());                                         // its result is not read
        s_lastTeleport.cameraPathLoaded = true;
    }

    // the player's object to world transform with the location as its translation, sent through its PlayerCreatureController
    Transform transform = player->getTransform_o2w();
    transform.setPosition_p(position);
    if (PlayerCreatureController *const controller = dynamic_cast<PlayerCreatureController *>(player->getController()))
    {
        controller->sendDataTransform(transform);
        s_lastTeleport.transformSent = true;
    }
    return true;
}

const OfflineScene::TeleportReport &OfflineScene::getLastTeleport() { return s_lastTeleport; }
