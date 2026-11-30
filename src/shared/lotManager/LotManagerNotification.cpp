// LotManagerNotification.cpp -- see LotManagerNotification.h.
#include "LotManagerNotification.h"

#include "LotManager.h"
#include "Object.h"
#include "World.h"

LotManagerNotification::LotManagerNotification() : ObjectNotification() {}

LotManagerNotification::~LotManagerNotification() {}

void LotManagerNotification::removeFromWorld(Object &object) const
{
    if (LotManager *const lotManager = World::getLotManager())
        lotManager->removeStructureFootprintEntry(object);
}

bool LotManagerNotification::positionChanged(Object &object, bool, const Vector &) const
{
    rotationChanged(object, false);
    return true;
}

void LotManagerNotification::rotationChanged(Object &object, bool) const
{
    if (object.isInWorld())
    {
        removeFromWorld(object);
        addToWorld(object);
    }
}

bool LotManagerNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    rotationChanged(object, false);
    return true;
}

void LotManagerNotification::addToWorld(Object &object, const StructureFootprint &structureFootprint) const
{
    const Transform &o2w = object.getTransform_o2w();
    const Vector k = o2w.getLocalFrameK_p();   // the x and z parts of the frame's k axis (matrix[0][2] and matrix[2][2])

    RotationType rotationType = RT_0;
    if (k.x > 0.95)   // double constants 0.95 / -0.95
        rotationType = RT_90;
    else if (k.z < -0.95)
        rotationType = RT_180;
    else if (k.x < -0.95)
        rotationType = RT_270;

    const LotManager::TerrainQueries *const terrain = LotManager::getTerrainQueries();   // TerrainObject::getConstInstance
    if (!terrain)
    {
        LotManager::reportTerrainQueriesUnbound("LotManagerNotification::addToWorld: no TerrainQueries bound (TerrainObject); "
                                                "the structure footprint is not entered into the LotManager");
        return;
    }
    const Vector createLocation = o2w.getPosition_p();
    const int x = terrain->calculateChunkX(createLocation);
    const int z = terrain->calculateChunkZ(createLocation);

    if (LotManager *const lotManager = World::getLotManager())
        lotManager->addStructureFootprintEntry(object, structureFootprint, x, z, rotationType);
}
