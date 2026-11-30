// InteriorBindings.h -- the production bindings of the interior seams: what a client cell object
// (CellObject::endBaselines) needs from the neighbouring libraries to be seen, lit and heard from the inside.
//
//   CreatureBuildingExternals::renderWorldAddCellNotification  RenderWorld::addCellNotifications (the CellObject constructor)
//   CreatureBuildingExternals::getCellEnvironment  InteriorEnvironmentBlockManager + the block accessors
//   CreatureBuildingExternals::getCellFloor  CollisionMesh::getVertexList / getIndexList, FloorMesh::getFloorTri
//   getInteriorSurfaceType  GameAnimationMessageCallback::getSurfaceType, the branch of an object outside the world cell
// The cell lights are bound by WalkSeams::bind (ClientLights::createCellLight), the client-only interior layout objects by
// BuildingInteriorLayouts::install, the floor seams of sharedObject by FloorObjectHooks::install.  SetupClientGame::install calls InteriorBindings::install().
#ifndef SWG_CLIENT_GAME_CORE_INTERIORBINDINGS_H
#define SWG_CLIENT_GAME_CORE_INTERIORBINDINGS_H

class Object;

namespace InteriorBindings
{
    void install();   // idempotent; binds the three CreatureBuildingExternals hooks above

    // interior branch: the surface type of the environment block of (pob short name, cell name) of the cell the object stands in; NULL when the object is not
    // in a building cell or the interior environment blocks are not installed
    const char *getInteriorSurfaceType(const Object &object);
}

#endif
