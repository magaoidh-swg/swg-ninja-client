// StructureOutlineNotifications.cpp -- see StructureOutlineNotifications.h.
#include "StructureOutlineNotifications.h"

#include "ClientBattlefieldMarkerOutlineObject.h"
#include "ClientPathObject.h"
#include "ClientStructureFootprintObject.h"
#include "DebugFlags.h"
#include "InstallTimer.h"
#include "Object.h"
#include "ObjectList.h"
#include "Rectangle2d.h"

// ---------------------------------------------------------------------------------------------------------------------------------------
// the shared behaviour

void StructureOutlineNotification::addToWorld(Object &object) const
{
    getObjectList().addObject(&object);
    resetBoundary(object);
}

void StructureOutlineNotification::removeFromWorld(Object &object) const
{
    getObjectList().removeObject(&object);
}

bool StructureOutlineNotification::positionChanged(Object &object, bool, const Vector &) const
{
    resetBoundary(object);
    return true;
}

bool StructureOutlineNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    resetBoundary(object);
    return true;
}

// every listed object whose +-128 m square (around its world position) overlaps the changed terrain extent resets its boundary.
// The conditions are compared in the order of the machine code: px - 128 <= x1, x0 <= px + 128, pz - 128 <= y1, y0 <= pz + 128.  The x87 branches
// (test ah,0x41 / je, test ah,0x41 / je, test ah,5 / jnp, test ah,0x41 / jp) let an unordered (NaN) compare PASS the first three tests and FAIL the last one;
// the expressions below keep that.
void StructureOutlineNotification::terrainChangedImpl(const StructureOutlineNotification &notification, const Rectangle2d &extent, int &numberOfTerrainChanged,
                                                      int &numberOfBoundaryResets)
{
    ++numberOfTerrainChanged;

    ObjectList &list = notification.getObjectList();
    for (int i = 0; i < list.getNumberOfObjects(); ++i)
    {
        Object *const object = list.getObject(i);
        const Transform &transform = object->getTransform_o2w();
        const float px = transform.getPosition_p().x;
        const float pz = transform.getPosition_p().z;
        const float zMax = pz + 128.0f;
        if (!(px - 128.0f > extent.x1) && !(extent.x0 > px + 128.0f) && !(extent.y1 < pz - 128.0f) && extent.y0 <= zMax)
        {
            ++numberOfBoundaryResets;
            notification.resetBoundary(*object);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the three instances

namespace
{
    void emptyReport() {}   // the DEBUG_REPORT_PRINT routines of the release client

    // path object
    ObjectList &pathList() { static ObjectList s_list(0); return s_list; }
    int s_pathTerrainChanged = 0;
    int s_pathBoundaryResets = 0;
    bool s_pathDebugReport = false;

    // battlefield marker outline
    ObjectList &outlineList() { static ObjectList s_list(0); return s_list; }
    int s_outlineTerrainChanged = 0;
    int s_outlineBoundaryResets = 0;
    bool s_outlineDebugReport = false;

    // structure footprint
    ObjectList &footprintList() { static ObjectList s_list(0); return s_list; }
    int s_footprintTerrainChanged = 0;
    int s_footprintBoundaryResets = 0;
    bool s_footprintDebugReport = false;
}

// ---- ClientPathObjectNotification
void ClientPathObjectNotification::install()
{
    InstallTimer const installTimer("ClientPathObjectNotification::install");
    DebugFlags::registerFlag(s_pathDebugReport, "ClientGame", "reportClientPathObjectNotification", &emptyReport, 0);
}
ClientPathObjectNotification &ClientPathObjectNotification::getInstance()
{
    static ClientPathObjectNotification s_instance;
    return s_instance;
}
void ClientPathObjectNotification::terrainChanged(const Rectangle2d &extent)
{
    terrainChangedImpl(getInstance(), extent, s_pathTerrainChanged, s_pathBoundaryResets);
}
int ClientPathObjectNotification::getNumberOfTerrainChanged() { return s_pathTerrainChanged; }
int ClientPathObjectNotification::getNumberOfBoundaryResets() { return s_pathBoundaryResets; }
const ObjectList &ClientPathObjectNotification::getListedObjects() { return pathList(); }
ObjectList &ClientPathObjectNotification::getObjectList() const { return pathList(); }
void ClientPathObjectNotification::resetBoundary(Object &object) const { static_cast<ClientPathObject &>(object).resetBoundary(); }

// ---- ClientBattlefieldMarkerOutlineObjectNotification
void ClientBattlefieldMarkerOutlineObjectNotification::install()
{
    InstallTimer const installTimer("ClientBattlefieldMarkerOutlineObjectNotification::install");
    DebugFlags::registerFlag(s_outlineDebugReport, "ClientGame", "reportClientBattlefieldMarkerOutlineObjectNotification", &emptyReport, 0);
}
ClientBattlefieldMarkerOutlineObjectNotification &ClientBattlefieldMarkerOutlineObjectNotification::getInstance()
{
    static ClientBattlefieldMarkerOutlineObjectNotification s_instance;
    return s_instance;
}
void ClientBattlefieldMarkerOutlineObjectNotification::terrainChanged(const Rectangle2d &extent)
{
    terrainChangedImpl(getInstance(), extent, s_outlineTerrainChanged, s_outlineBoundaryResets);
}
int ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfTerrainChanged() { return s_outlineTerrainChanged; }
int ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfBoundaryResets() { return s_outlineBoundaryResets; }
const ObjectList &ClientBattlefieldMarkerOutlineObjectNotification::getListedObjects() { return outlineList(); }
ObjectList &ClientBattlefieldMarkerOutlineObjectNotification::getObjectList() const { return outlineList(); }
void ClientBattlefieldMarkerOutlineObjectNotification::resetBoundary(Object &object) const
{
    static_cast<ClientBattlefieldMarkerOutlineObject &>(object).resetBoundary();
}

// ---- ClientStructureFootprintObjectNotification
void ClientStructureFootprintObjectNotification::install()
{
    InstallTimer const installTimer("ClientStructureFootprintObjectNotification::install");
    DebugFlags::registerFlag(s_footprintDebugReport, "ClientGame", "reportClientStructureFootprintObjectNotification", &emptyReport, 0);
}
ClientStructureFootprintObjectNotification &ClientStructureFootprintObjectNotification::getInstance()
{
    static ClientStructureFootprintObjectNotification s_instance;
    return s_instance;
}
void ClientStructureFootprintObjectNotification::terrainChanged(const Rectangle2d &extent)
{
    terrainChangedImpl(getInstance(), extent, s_footprintTerrainChanged, s_footprintBoundaryResets);
}
int ClientStructureFootprintObjectNotification::getNumberOfTerrainChanged() { return s_footprintTerrainChanged; }
int ClientStructureFootprintObjectNotification::getNumberOfBoundaryResets() { return s_footprintBoundaryResets; }
const ObjectList &ClientStructureFootprintObjectNotification::getListedObjects() { return footprintList(); }
ObjectList &ClientStructureFootprintObjectNotification::getObjectList() const { return footprintList(); }
void ClientStructureFootprintObjectNotification::resetBoundary(Object &object) const
{
    static_cast<ClientStructureFootprintObject &>(object).resetBoundary();
}
