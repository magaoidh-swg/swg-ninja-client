// Portal.h -- one doorway between two cells: the runtime side of a PortalPropertyTemplateCellPortal (geometry, closed state, the portal on the other side).
//
#ifndef SWG_SHARED_OBJECT_PORTAL_H
#define SWG_SHARED_OBJECT_PORTAL_H

#include "AxialBox.h"
#include "DoorInfo.h"
#include "IndexedTriangleList.h"
#include "Transform.h"
#include "Vector.h"

#include <vector>

class Appearance;
class AppearanceTemplate;
class CellProperty;
class Object;
class PortalPropertyTemplateCellPortal;
class Sphere;
namespace DPVS { class Object; }

class Portal
{
public:
    typedef std::vector<Vector> VertexList;
    typedef DPVS::Object *(*CreateDpvsPortalHookFunction)(Portal *owner);
    typedef void (*DestroyDpvsPortalHookFunction)(DPVS::Object *dpvsPortal);
    typedef void (*ClosedStateChangedHookFunction)(Portal &portal);
    // the door of a portal is a DoorObject (sharedCollision, which links sharedObject): the two hooks are the seams for constructing and placing the
    // DoorObject (given the DoorInfo read out of the door style table) and for the door's setNeighbor (vtable +0x80)
    typedef Object *(*CreateDoorHookFunction)(Portal &portal, const DoorInfo &info);
    typedef void (*DoorSetNeighborHookFunction)(Object *door, Object *neighborDoor);

    // reads datatables/appearance/door_style.iff (when it exists) into the door style table; a table loaded before is deleted first.  Registers the exit
    // chain entry "Portal::remove".  Called by PortalProperty::setCreateCellObjectHookFunctions
    static void loadDoorStyleTable();
    static void removeDoorStyleTable();
    static bool hasDoorStyleTable();
    // the appearance templates (columns 1 .. 3 of the row of the door style, fetched and preloaded) are appended to `preloaded`; released by
    // PortalPropertyTemplateCellPortal::garbageCollect.  A style missing from the table fetches nothing
    static void preloadDoorStyle(const char *doorStyle, std::vector<const AppearanceTemplate *> &preloaded);
    // the door style table row of a style (test support and the DoorInfo): row 0 when the style is not in the table, false without a table
    static bool getDoorInfo(const char *doorStyle, const IndexedTriangleList *portalGeometry, DoorInfo &info);

    static void setHookFunctions(CreateDpvsPortalHookFunction createDpvsPortalHookFunction, DestroyDpvsPortalHookFunction destroyDpvsPortalHookFunction,
                                 ClosedStateChangedHookFunction closedStateChangedHookFunction, bool createDoors);
    static void setDoorHookFunctions(CreateDoorHookFunction createDoor, DoorSetNeighborHookFunction setDoorNeighbor);

    Portal(const PortalPropertyTemplateCellPortal &portalTemplate, CellProperty *parentCell, Object *relativeTo);
    ~Portal();

    const IndexedTriangleList &getGeometry() const;
    bool isGeometryWindingOrderClockwise() const;
    bool testPenetration(const Vector &begin, const Vector &end, float &t) const;
    bool testOverlap(const Sphere &sphere) const;
    bool isDisabled() const;
    bool isPassable() const;
    bool isClosed() const { return m_closed; }
    void setClosed(bool closed);
    Portal *getNeighbor() { return m_neighbor; }
    const Portal *getNeighbor() const { return m_neighbor; }
    Transform getDoorTransform() const;
    CellProperty *getParentCell() const { return m_parentCell; }
    AxialBox getLocalBox() const;
    void getLocalVerts(VertexList &vertices) const;
    DPVS::Object *getDpvsObject() { return m_dpvsPortal; }
    void setAppearance(Appearance *appearance);
    Object *getDoorObject() { return m_door; }
    Object *getRelativeToObject() const { return m_relativeToObject; }   // +4
    const PortalPropertyTemplateCellPortal &getTemplate() const { return m_template; }

    void setNeighbor(Portal *neighbor);

private:
    Portal();
    void createDoor();
    Portal(const Portal &);
    Portal &operator=(const Portal &);

    const PortalPropertyTemplateCellPortal &m_template;   // +0
    Object *m_relativeToObject;                           // +4
    bool m_closed;                                        // +8
    Portal *m_neighbor;                                   // +0xc
    CellProperty *m_parentCell;                           // +0x10
    DPVS::Object *m_dpvsPortal;                           // +0x14
    Object *m_door;                                       // +0x18
    Appearance *m_appearance;                             // +0x1c
};

#endif
