// FootprintWorld.cpp -- the members of Footprint (src/shared/collision/floor/Footprint.h) that need the collision world: the floating state machine, the
// registration in the world and the floor lookup after a cell change.
#include "CellProperty.h"
#include "Clock.h"
#include "CollisionProperty.h"
#include "CollisionUtils.h"
#include "CollisionWorld.h"
#include "CollisionWorldConfig.h"
#include "CollisionWorldExternals.h"
#include "Fatal.h"
#include "Floor.h"
#include "Footprint.h"
#include "Object.h"
#include "SpatialDatabase.h"

// an object that lands in the world without ground below it keeps "floating" (it is not dropped) until the terrain is there or the floating time ran out
void Footprint::checkFloating()
{
    const bool warn = CollisionWorldConfig::getReportFloating();
    m_parent->setIdle(false);
    CollisionProperty *collision = dynamic_cast<CollisionProperty *>(m_parent);
    if (collision)
        CollisionWorld::getDatabase()->updateFloorCollision(collision, true);
    forceReattachContacts();
    snapContacts();
    updateHeights();

    const unsigned id = static_cast<unsigned>(static_cast<long long>(m_parent->getOwner().getNetworkId().getValue()));
    if (!m_hasGroundHeight)
    {
        if (FootprintExternals::hooks().hasTerrain())
        {
            if (!CollisionWorldExternals::hooks().terrainCoversObject(&m_parent->getOwner()))
            {
                m_floating = false;
                return;
            }
        }
        m_floating = true;
        return;
    }

    const int now = static_cast<int>(Clock::timeMs());
    if (static_cast<double>(m_groundHeight) + 0.5 < static_cast<double>(m_addToWorldPos.y))
    {
        if (now - m_addToWorldTime <= m_floatingTime * 1000)
        {
            m_floating = true;
            return;
        }
        if (warn && m_floating)
            Warning("Floating: Object %d at (%f,%f,%f) stopped floating due to timeout - ground at %f", id, static_cast<double>(m_addToWorldPos.x),
                    static_cast<double>(m_addToWorldPos.y), static_cast<double>(m_addToWorldPos.z), static_cast<double>(m_groundHeight));
    }
    m_floating = false;
}

void Footprint::stopFloatingAndUpdateHeights()
{
    m_floating = false;
    updateHeights();
}

// also reached through the thunk, Footprint::objectWarped: put the footprint on the object's floor / ground and start the floating timer
void Footprint::addToWorld()
{
    snapToObject();
    if (isInCell() && !isAttached())
        snapToCellFloor();
    m_addToWorldTime = static_cast<int>(Clock::timeMs());
    m_addToWorldPos = getObjectPosition_p();
    checkFloating();
}

// after a cell change the footprint looks for the floors of the new cell
void Footprint::cellChanged()
{
    CellProperty *objectCell = getObjectCell();
    if (m_parent->isServerSide())
        snapToObject();
    if (objectCell == CellProperty::getWorldCellProperty())
    {
        static FloorVec floors;
        floors.clear();
        CollisionProperty *collision = dynamic_cast<CollisionProperty *>(m_parent);
        if (collision)
        {
            CollisionWorld::getDatabase()->queryFloors(collision->getQueryCapsule_w(), &floors);
            for (size_t i = 0; i < floors.size(); ++i)
                attachTo(floors[i], false);
        }
    }
    else if (m_parent->isServerSide())
        snapToCellFloor();
}

Vector Footprint::getGroundNormal_w() const
{
    return CollisionUtils::rotateToCell(getCell(), getGroundNormal_p(), CellProperty::getWorldCellProperty());
}
