// FloorManager.cpp -- see FloorManager.h.
#include "FloorManager.h"

#include "DataResourceList.h"
#include "Fatal.h"
#include "Floor.h"
#include "FloorMesh.h"

namespace
{
    FloorManager::ObjectFactory s_pathGraphFactory = nullptr;
    FloorManager::ObjectWriter s_pathGraphWriter = nullptr;
    FloorManager::ObjectRenderer s_pathGraphRenderer = nullptr;
    bool (*s_serverSideQuery)() = nullptr;
}

void FloorManager::setPathGraphFactory(ObjectFactory factory) { s_pathGraphFactory = factory; }
FloorManager::ObjectFactory FloorManager::getPathGraphFactory() { return s_pathGraphFactory; }
void FloorManager::setPathGraphWriter(ObjectWriter writer) { s_pathGraphWriter = writer; }
FloorManager::ObjectWriter FloorManager::getPathGraphWriter() { return s_pathGraphWriter; }
void FloorManager::setPathGraphRenderer(ObjectRenderer renderer) { s_pathGraphRenderer = renderer; }
FloorManager::ObjectRenderer FloorManager::getPathGraphRenderer() { return s_pathGraphRenderer; }

void FloorManager::setServerSideQuery(bool (*query)()) { s_serverSideQuery = query; }
bool FloorManager::isServerSide() { return s_serverSideQuery ? s_serverSideQuery() : false; }   // CollisionWorld::isServerSide

Floor *FloorManager::createFloor(const char *floorMeshFilename, const Object *owner, const Appearance *appearance, bool objectFloor)
{
    const FloorMesh *mesh = DataResourceList<FloorMesh>::fetch(floorMeshFilename);
    if (!mesh)
    {
        Warning("Could not find floor mesh %s", floorMeshFilename);
        return nullptr;
    }
    Floor *floor = new Floor(mesh, owner, appearance, objectFloor);
    mesh->releaseReference();
    return floor;
}
