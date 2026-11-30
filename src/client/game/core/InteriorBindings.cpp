// InteriorBindings.cpp -- see InteriorBindings.h.  The bodies of getCellEnvironment / getCellFloor were SetupClientGame's; they were moved
// here so that a test can run the production bindings.
#include "InteriorBindings.h"

#include "CellObject.h"
#include "CellProperty.h"
#include "CollisionMesh.h"
#include "CreatureBuildingExternals.h"
#include "Floor.h"
#include "FloorMesh.h"
#include "FloorTri.h"
#include "InteriorEnvironmentBlock.h"
#include "InteriorEnvironmentBlockManager.h"
#include "Object.h"
#include "PortalProperty.h"
#include "PortalPropertyTemplate.h"
#include "RenderWorld.h"

namespace
{
    // RenderWorld::addCellNotifications: Object::addNotification, called by the CellObject constructor
    void renderWorldAddCellNotification(Object &cell) { RenderWorld::addCellNotifications(cell); }

    // CellObject::endBaselines: the environment block of the cell, InteriorEnvironmentBlockManager::getEnvironmentBlock with the block
    // accessors (the manager is installed by SetupClientObject)
    bool getCellEnvironment(const char *layoutShortName, const char *cellName, CellEnvironment &out)
    {
        if (!InteriorEnvironmentBlockManager::isInstalled())
            return false;
        const InteriorEnvironmentBlock *const block = InteriorEnvironmentBlockManager::getEnvironmentBlock(layoutShortName, cellName);
        if (!block)
            return false;
        out.texture = block->getEnvironmentTexture();
        out.fogEnabled = block->getFogEnabled();
        out.fogColor = block->getFogColor();
        out.fogDensity = block->getFogDensity();
        return true;
    }

    // CellObject::endBaselines: the floor of the cell (CellProperty::getFloor, Floor +0x14 = its FloorMesh): the vertex list, the
    // corner index list and per triangle (vtable +0x44 count, getFloorTri) the corners (+0), the edge types (+0x28) and the int triple at +0x4c
    // which is the FloorTri portal id triple of the floor library (CellFloorTriangle calls it "neighbor"; the edge test of reads exactly those two fields)
    bool getCellFloor(CellObject &cell, CellFloorSource &out)
    {
        CellProperty *const cellProperty = cell.getCellProperty();
        const Floor *const floor = cellProperty ? static_cast<const Floor *>(cellProperty->getFloor()) : nullptr;
        const FloorMesh *const mesh = floor ? floor->getFloorMesh() : nullptr;                                       // +0x14
        if (!mesh)
            return false;
        mesh->getVertexList(out.vertices);
        mesh->getIndexList(out.indices);
        const int triangleCount = mesh->getTriCount();
        out.triangles.reserve(static_cast<size_t>(triangleCount));
        for (int t = 0; t < triangleCount; ++t)
        {
            const FloorTri &tri = mesh->getFloorTri(t);
            CellFloorTriangle triangle;
            for (int k = 0; k < 3; ++k)
            {
                triangle.corner[k] = tri.getCornerIndex(k);
                triangle.edgeType[k] = static_cast<int>(tri.getEdgeType(k));   // the raw +0x28 value whenever the portal id is -1 (the only case reads it)
                triangle.neighbor[k] = tri.getPortalId(k);                      // +0x4c
            }
            out.triangles.push_back(triangle);
        }
        out.valid = true;
        return true;
    }
}

void InteriorBindings::install()
{
    CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
    hooks.renderWorldAddCellNotification = &renderWorldAddCellNotification;
    hooks.getCellEnvironment = &getCellEnvironment;
    hooks.getCellFloor = &getCellFloor;
}

// the branch of an object outside the world cell: the environment block of (pob short name, cell name) -> getSurfaceType
const char *InteriorBindings::getInteriorSurfaceType(const Object &object)
{
    const CellProperty *const cell = object.getParentCell();
    if (!cell || !cell->getPortalProperty() || !InteriorEnvironmentBlockManager::isInstalled())                      // (the original tests none of these: cell +0x20 is set for a building cell)
        return nullptr;
    const char *const shortName = cell->getPortalProperty()->getPortalPropertyTemplate().getShortName().getString();
    const InteriorEnvironmentBlock *const block = InteriorEnvironmentBlockManager::getEnvironmentBlock(shortName, cell->getCellName());
    return block ? block->getSurfaceType() : nullptr;
}
