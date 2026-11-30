// SwgCuiStructureHost.h -- the neighbours of the structure placement window and the permission list window that live in other libraries: the ground scene (its seventh
// camera is the StructurePlacementCamera, the current camera index, the single player flag), the game workspace the window manager puts the permission list into, and
// the first time initialisation of the portal property of a locally created structure (no library binds that service).
//
// Every service has a default that logs UNIMPLEMENTED once and answers neutrally; the application (or a test) fills in the services.  SwgCuiStructureBindings (a separate
// library, swg_client_swgcui_structure_bindings) fills in the ones that the reconstructed Game / GroundScene can answer.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUISTRUCTUREHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUISTRUCTUREHOST_H

#include <functional>
#include <set>
#include <string>

class CuiWorkspace;
class Object;
class StructurePlacementCamera;

namespace SwgCuiStructureHost
{
    // GroundScene camera index of the StructurePlacementCamera (the seventh camera)
    const int c_placementCameraIndex = 6;

    struct Services
    {
        // Game::getScene as a GroundScene -> getCamera(6) as StructurePlacementCamera; null when there is no ground scene or the scene has no such camera
        std::function<StructurePlacementCamera *()> getPlacementCamera;
        // GroundScene::getCurrentCameraIndex; false without a ground scene
        std::function<bool(int &index)> getCurrentCameraIndex;
        // GroundScene::setCurrentCamera
        std::function<void(int index)> setCurrentCamera;
        // the single player flag (Game::getSinglePlayer)
        std::function<bool()> isSinglePlayer;
        // PortalProperty::clientSinglePlayerInitializeFirstTimeObject of the object's portal property, when it has one
        std::function<void(Object &object)> initializePortalSinglePlayer;
        // the game workspace (CuiWorkspace::getGameWorkspace): the placement UI; the permission list when no window manager workspace (+0x28) is given
        std::function<CuiWorkspace *()> getGameWorkspace;
        // TreeFile::exists(fileName): does the file exist in the search tree (the portal layout of a building template)
        std::function<bool(const char *fileName)> treeFileExists;
    };

    Services &services();                                     // process-wide
    void reset();                                             // all services off, the UNIMPLEMENTED log cleared
    void reportUnimplemented(const char *what);               // logs "UNIMPLEMENTED: <what>" once per distinct text
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();

    // the wrappers every class of this library goes through (service, else the UNIMPLEMENTED log and the neutral answer)
    StructurePlacementCamera *getPlacementCamera();
    bool getCurrentCameraIndex(int &index);
    void setCurrentCamera(int index);
    bool isSinglePlayer();
    void initializePortalSinglePlayer(Object &object);
    CuiWorkspace *getGameWorkspace();
    bool treeFileExists(const char *fileName);
}

#endif
