// BuildingObject.cpp -- see BuildingObject.h.
#include "BuildingObject.h"

#include "CellProperty.h"
#include "ClientObjectExternals.h"
#include "CollisionWorld.h"
#include "CreatureBuildingExternals.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "ObjectExternals.h"
#include "PortalProperty.h"
#include "RemoteCreatureController.h"
#include "SharedBuildingObjectTemplate.h"

#include <vector>

BuildingObject::BuildingObject(const SharedObjectTemplate *newTemplate) : TangibleObject(newTemplate)
{
    // the terrain modification layer of the template (getTerrainModificationFileName)
    if (const SharedBuildingObjectTemplate *const buildingTemplate = dynamic_cast<const SharedBuildingObjectTemplate *>(newTemplate))
    {
        const std::string &layerFileName = buildingTemplate->getTerrainModificationFileName();
        if (!layerFileName.empty())
        {
            if (TerrainLayerBase *const layer = CreatureBuildingExternals::hooks().findTerrainLayer(layerFileName.c_str()))
                setLayer(layer);
            else
                Warning("Layer %s not found", layerFileName.c_str());                                              // string
        }
    }
    if (const ObjectNotification *const notification = CreatureBuildingExternals::hooks().getBuildingNotification())
        addNotification(*notification);
}

BuildingObject::~BuildingObject()
{
    if (isInWorld())
        BuildingObject::removeFromWorld();
}

void BuildingObject::addToWorld()
{
    TangibleObject::addToWorld();
    CreatureBuildingExternals::hooks().buildingAddInteriorLayout(*this);
}

// the creatures that stand in the cells of the building are moved into the world cell with their world transform before the building goes away
// their remote controller learns the new transform as a teleport
void BuildingObject::removeFromWorld()
{
    PortalProperty *const portalProperty = static_cast<PortalProperty *>(getPortalProperty());
    if (portalProperty)
    {
        std::vector<Object *> creatures;
        const int cellCount = portalProperty->getNumberOfCells();
        for (int i = 0; i < cellCount; ++i)
        {
            CellProperty *const cell = portalProperty->getCell(i);
            if (!cell)
                continue;
            Object *const cellObject = &cell->getOwner();            // *(cell + 4)
            const int attachedCount = cellObject->getNumberOfAttachedObjects();
            for (int j = 0; j < attachedCount; ++j)
            {
                Object *const object = cellObject->getAttachedObject(j);
                if (object && object->isInWorld() && !object->isChildObject())
                {
                    ClientObject *const clientObject = object->asClientObject();  // vtable +0x44
                    if (clientObject && !clientObject->isClientCached())
                        if (CreatureObject *const creature = clientObject->asCreatureObject())   // vtable +0x60
                            creatures.push_back(creature);
                }
            }
        }

        while (!creatures.empty())
        {
            Object *const creature = creatures.back();
            creatures.pop_back();

            const Transform world = creature->getTransform_o2w();            // 12 floats copied
            creature->setParentCell(CellProperty::getWorldCellProperty());   // vtable +0x34
            CellProperty::setPortalTransitionsEnabled(false);
            creature->setTransform_o2p(world);                               // the copy into +0x50 and vtable +0x58 with the old position
            CellProperty::setPortalTransitionsEnabled(true);
            CollisionWorld::objectWarped(creature);                          // a collision property that is in the world is told that it was warped
            if (RemoteCreatureController *const controller = dynamic_cast<RemoteCreatureController *>(creature->getController()))
                controller->teleport(world);
        }
    }
    TangibleObject::removeFromWorld();
}

// Returns the InteriorLayoutReaderWriter the client building template keeps at +0x448.
const void *BuildingObject::getInteriorLayout() const
{
    return CreatureBuildingExternals::hooks().buildingGetInteriorLayout(*this);
}
