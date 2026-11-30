// SwgCuiStructureHost.cpp -- see SwgCuiStructureHost.h.
#include "SwgCuiStructureHost.h"

#include <cstdio>

namespace SwgCuiStructureHost
{
    namespace
    {
        Services s_services;
        std::set<std::string> s_reports;
    }

    Services &services() { return s_services; }

    void reset()
    {
        s_services = Services();
        s_reports.clear();
    }

    void reportUnimplemented(const char *what)
    {
        if (s_reports.insert(what ? what : "").second)
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
    }

    const std::set<std::string> &unimplementedReports() { return s_reports; }
    void clearUnimplementedReports() { s_reports.clear(); }

    StructurePlacementCamera *getPlacementCamera()
    {
        if (s_services.getPlacementCamera)
            return s_services.getPlacementCamera();
        reportUnimplemented("SwgCuiStructureHost::getPlacementCamera (GroundScene::getCamera with index 6; SwgCuiStructureBindings::install is not installed)");
        return nullptr;
    }

    bool getCurrentCameraIndex(int &index)
    {
        if (s_services.getCurrentCameraIndex)
            return s_services.getCurrentCameraIndex(index);
        reportUnimplemented("SwgCuiStructureHost::getCurrentCameraIndex (GroundScene::getCurrentCameraIndex)");
        return false;
    }

    void setCurrentCamera(int index)
    {
        if (s_services.setCurrentCamera)
            s_services.setCurrentCamera(index);
        else
        {
            (void)index;
            reportUnimplemented("SwgCuiStructureHost::setCurrentCamera (GroundScene::setCurrentCamera)");
        }
    }

    bool isSinglePlayer()
    {
        if (s_services.isSinglePlayer)
            return s_services.isSinglePlayer();
        reportUnimplemented("SwgCuiStructureHost::isSinglePlayer");
        return false;
    }

    void initializePortalSinglePlayer(Object &object)
    {
        if (s_services.initializePortalSinglePlayer)
            s_services.initializePortalSinglePlayer(object);
        else
            reportUnimplemented("SwgCuiStructureHost::initializePortalSinglePlayer (PortalProperty::clientSinglePlayerInitializeFirstTimeObject)");
    }

    CuiWorkspace *getGameWorkspace()
    {
        if (s_services.getGameWorkspace)
            return s_services.getGameWorkspace();
        reportUnimplemented("SwgCuiStructureHost::getGameWorkspace (CuiWorkspace::getGameWorkspace: SwgCuiStructureBindings::install is not installed)");
        return nullptr;
    }
}

namespace SwgCuiStructureHost
{
    bool treeFileExists(const char *fileName)
    {
        if (s_services.treeFileExists)
            return s_services.treeFileExists(fileName);
        reportUnimplemented("SwgCuiStructureHost::treeFileExists (TreeFile::exists: the application binds its search tree, CuiRuntime does)");
        return false;
    }
}
