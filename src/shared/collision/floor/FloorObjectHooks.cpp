// FloorObjectHooks.cpp -- see FloorObjectHooks.h.
#include "FloorObjectHooks.h"

#include "DataResourceList.h"
#include "Floor.h"
#include "FloorLocator.h"
#include "FloorManager.h"
#include "BaseClass.h"
#include "FloorMesh.h"
#include "ObjectExternals.h"

namespace
{
    bool s_installed = false;
    ObjectExternals::Hooks s_previous;

    // the loaded floor mesh with one more reference, or NULL when the file cannot be loaded
    const FloorMesh *fetchFloorMesh(const char *name)
    {
        return DataResourceList<FloorMesh>::fetch(name);
    }

    // the DataResource release of the mesh (vtable slot 2 of the part at +0x18)
    void releaseFloorMesh(const FloorMesh *floorMesh)
    {
        if (floorMesh)
            floorMesh->releaseReference();
    }

    // FloorManager::getPathGraphFactory: without a factory the PGRF form of a portal layout is skipped; with one the factory builds the graph from the iff
    bool createPathGraph(Iff &iff, BaseClass *&pathGraph)
    {
        const FloorManager::ObjectFactory factory = FloorManager::getPathGraphFactory();
        if (!factory)
            return false;
        pathGraph = factory(iff);
        return true;
    }

    // the deleting destructor (vtable slot 0) of the path graph
    void destroyPathGraph(BaseClass *pathGraph) { delete pathGraph; }

    // FloorManager::createFloor(name, owner, NULL, false)
    void *createFloor(const char *name, Object *owner)
    {
        return FloorManager::createFloor(name, owner, nullptr, false);
    }

    // the deleting destructor (vtable slot 0)
    void destroyFloor(void *floor)
    {
        delete static_cast<Floor *>(floor);
    }

    // the closest location on the floor and its position in the floor's space
    bool dropTestFloor(void *floor, const Vector &position, Vector &outPoint)
    {
        FloorLocator locator;
        const bool found = static_cast<const Floor *>(floor)->findClosestLocation(position, locator);
        outPoint = locator.getPosition_p();
        return found;
    }
}

void FloorObjectHooks::install()
{
    ObjectExternals::Hooks &hooks = ObjectExternals::hooks();
    if (!s_installed)
        s_previous = hooks;
    hooks.floorMeshFetch = &fetchFloorMesh;
    hooks.floorMeshRelease = &releaseFloorMesh;
    hooks.floorCreate = &createFloor;
    hooks.floorDestroy = &destroyFloor;
    hooks.floorDropTest = &dropTestFloor;
    hooks.createPathGraph = &createPathGraph;
    hooks.destroyPathGraph = &destroyPathGraph;
    s_installed = true;
}

void FloorObjectHooks::remove()
{
    if (!s_installed)
        return;
    ObjectExternals::Hooks &hooks = ObjectExternals::hooks();
    hooks.floorMeshFetch = s_previous.floorMeshFetch;
    hooks.floorMeshRelease = s_previous.floorMeshRelease;
    hooks.floorCreate = s_previous.floorCreate;
    hooks.floorDestroy = s_previous.floorDestroy;
    hooks.floorDropTest = s_previous.floorDropTest;
    hooks.createPathGraph = s_previous.createPathGraph;
    hooks.destroyPathGraph = s_previous.destroyPathGraph;
    s_installed = false;
}

bool FloorObjectHooks::isInstalled() { return s_installed; }
