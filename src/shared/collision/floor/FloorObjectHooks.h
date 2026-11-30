// FloorObjectHooks.h -- RECONSTRUCTION GLUE: binds the floor seams of sharedObject (ObjectExternals: AppearanceTemplate, CellProperty, PortalPropertyTemplate,
// PortalProperty) to this library.  The original sharedObject calls the floor classes directly:
//   FloorMeshList::fetch (normalised name, the loaded map, Iff + tag binding + load: DataResourceList<FloorMesh>::fetch here)  FloorMesh release (vtable
//   slot 2 of the DataResource part) FloorManager::createFloor(name, owner, NULL, false)  Floor deleting destructor (vtable slot 0)
//   Floor::findClosestLocation(position, FloorLocator &) followed by FloorLocator::getPosition_p (PortalProperty::findContainingCellObject)
// install replaces the UNIMPLEMENTED defaults of those five hooks; remove restores them.  FloorMesh::install (the 'FLOR' DataResourceList binding) is
// part of CollisionWorld::install in the original; the caller runs it.
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOOROBJECTHOOKS_H
#define SWG_SHARED_COLLISION_FLOOR_FLOOROBJECTHOOKS_H

namespace FloorObjectHooks
{
    void install();
    void remove();
    bool isInstalled();
}

#endif
