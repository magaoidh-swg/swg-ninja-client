// SwgCuiStructureBindings.cpp -- see SwgCuiStructureBindings.h.
#include "SwgCuiStructureBindings.h"

#include "CuiWorkspace.h"
#include "Game.h"
#include "GroundScene.h"
#include "StructurePlacementCamera.h"
#include "SwgCuiStructureHost.h"

namespace
{
    GroundScene *groundScene() { return dynamic_cast<GroundScene *>(Game::getScene()); }
}

void SwgCuiStructureBindings::install()
{
    SwgCuiStructureHost::Services &services = SwgCuiStructureHost::services();

    if (!services.getPlacementCamera)
        services.getPlacementCamera = []() -> StructurePlacementCamera *
        {
            GroundScene *const scene = groundScene();
            return scene ? dynamic_cast<StructurePlacementCamera *>(scene->getCamera(SwgCuiStructureHost::c_placementCameraIndex)) : nullptr;
        };

    if (!services.getCurrentCameraIndex)
        services.getCurrentCameraIndex = [](int &index) -> bool
        {
            GroundScene *const scene = groundScene();
            if (!scene)
                return false;
            index = scene->getCurrentCameraIndex();
            return true;
        };

    if (!services.setCurrentCamera)
        services.setCurrentCamera = [](int index)
        {
            if (GroundScene *const scene = groundScene())
                scene->setCurrentCamera(index);
        };

    // The game workspace (SwgCuiHud sets it).  Used by the placement UI, and for the permission list only when the message
    // does not come from a HUD window manager: the window manager offers it with its own workspace (+0x28) through SwgCuiToolbarHost::handleWorkspaceMessage first.
    if (!services.getGameWorkspace)
        services.getGameWorkspace = []() -> CuiWorkspace * { return CuiWorkspace::getGameWorkspace(); };

    if (!services.isSinglePlayer)
        services.isSinglePlayer = []() { return Game::getSinglePlayer(); };
}
