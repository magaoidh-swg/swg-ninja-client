// Portal.cpp -- see Portal.h.
#include "Portal.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Iff.h"
#include "IffSource.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "Plane.h"
#include "PortalPropertyTemplate.h"
#include "Sphere.h"
#include "TriangleTests.h"

#include <cmath>

namespace
{
    Portal::CreateDpvsPortalHookFunction s_createDpvsPortal = nullptr;
    Portal::DestroyDpvsPortalHookFunction s_destroyDpvsPortal = nullptr;
    Portal::ClosedStateChangedHookFunction s_closedStateChanged = nullptr;
    bool s_createDoors = false;
    Portal::CreateDoorHookFunction s_createDoor = nullptr;
    Portal::DoorSetNeighborHookFunction s_doorSetNeighbor = nullptr;
    DataTable *s_doorStyles = nullptr;

    const char *const cs_doorStyleTableName = "datatables/appearance/door_style.iff";

    // the columns of the door style table
    enum DoorStyleColumn
    {
        DSC_name = 0,
        DSC_frameAppearance = 1,
        DSC_doorAppearance = 2,
        DSC_doorAppearance2 = 3,
        DSC_doorFlip2 = 4,
        DSC_doorMoveX = 5,   // .. 7
        DSC_openTime = 8,
        DSC_closeTime = 9,
        DSC_spring = 10,
        DSC_smoothness = 11,
        DSC_triggerRadius = 12,
        DSC_isForceField = 13,
        DSC_openBeginEffect = 14,   // .. 17
    };

    // the first triangle (in index order, each hit has to be nearer than the previous one) that the segment enters from the front
    // side.  The plane of a triangle is the cross product of (v1 - v0) and (v0 - v2) scaled by 100; the intersection is Plane::findDirectedIntersection
    // and the hit has to lie inside the triangle.  The evaluation order and the places where the x87 code stores a float (the direction, the
    // y component of v0 - v2, the cross product, the plane) or keeps an extended register (v1 - v0, v0 - v2 in z) are those of the machine code.
    bool collideSegment(const IndexedTriangleList &list, const Vector &begin, const Vector &end, Vector &hit)
    {
        Vector currentEnd = end;
        const float dirX = static_cast<float>(static_cast<double>(end.x) - begin.x);
        const float dirY = static_cast<float>(static_cast<double>(end.y) - begin.y);
        const float dirZ = static_cast<float>(static_cast<double>(end.z) - begin.z);
        const std::vector<Vector> &vertices = list.getVertices();
        const std::vector<int32_t> &indices = list.getIndices();
        const unsigned faces = static_cast<unsigned>(indices.size() / 3);
        bool found = false;
        for (unsigned f = 0; f < faces; ++f)
        {
            const Vector &v0 = vertices[static_cast<size_t>(indices[f * 3])];
            const Vector &v1 = vertices[static_cast<size_t>(indices[f * 3 + 1])];
            const Vector &v2 = vertices[static_cast<size_t>(indices[f * 3 + 2])];
            const double ax = static_cast<double>(v1.x) - v0.x, ay = static_cast<double>(v1.y) - v0.y, az = static_cast<double>(v1.z) - v0.z;   // v1 - v0
            const float bx = static_cast<float>(static_cast<double>(v0.x) - v2.x);                                                              // v0 - v2
            const float by = static_cast<float>(static_cast<double>(v0.y) - v2.y);
            const double bz = static_cast<double>(v0.z) - v2.z;
            const float nx = static_cast<float>(by * az - bz * ay);
            const float ny = static_cast<float>(bz * ax - az * bx);
            const float nz = static_cast<float>(ay * bx - by * ax);
            const float a = static_cast<float>(static_cast<double>(nx) * 100.0);
            const float b = static_cast<float>(static_cast<double>(ny) * 100.0);
            const double cExtended = static_cast<double>(nz) * 100.0;   // the z component stays in its register for the direction test
            const float c = static_cast<float>(cExtended);
            if ((cExtended * dirZ + static_cast<double>(b) * dirY) + static_cast<double>(dirX) * a < 0.0)
            {
                const float d = static_cast<float>(-((static_cast<double>(a) * v0.x + static_cast<double>(c) * v0.z) + static_cast<double>(b) * v0.y));
                const Plane plane(Vector(a, b, c), d);
                Vector intersection;
                if (plane.findDirectedIntersection(begin, currentEnd, intersection))
                {
                    const double hx = static_cast<double>(begin.x) - intersection.x;
                    const double hy = static_cast<double>(begin.y) - intersection.y;
                    const double hz = static_cast<double>(begin.z) - intersection.z;
                    const double ex = static_cast<double>(begin.x) - currentEnd.x;
                    const double ey = static_cast<double>(begin.y) - currentEnd.y;
                    const float ez = static_cast<float>(static_cast<double>(begin.z) - currentEnd.z);
                    const double toHit = (hz * hz + hy * hy) + hx * hx;
                    const double toEnd = (static_cast<double>(ez) * ez + ex * ex) + ey * ey;
                    if (toHit < toEnd && Intersect3d::pointInTriangle(intersection, v0, v1, v2))
                    {
                        hit = intersection;
                        currentEnd = intersection;
                        found = true;
                    }
                }
            }
        }
        return found;
    }

    // the inline parent-to-local transform of (getLocalBox) and (getLocalVerts): unlike Transform::rotateTranslate_p2l the three
    // differences are not stored, they stay in x87 registers; each component is ((dz * m2c + dy * m1c) + dx * m0c), rounded once when it is stored
    Vector doorSpace(const Transform &t, const Vector &v)
    {
        const float(&m)[3][4] = t.matrix;
        const double dx = static_cast<double>(v.x) - m[0][3];
        const double dy = static_cast<double>(v.y) - m[1][3];
        const double dz = static_cast<double>(v.z) - m[2][3];
        return Vector(static_cast<float>((dz * m[2][0] + dy * m[1][0]) + dx * m[0][0]), static_cast<float>((dz * m[2][1] + dy * m[1][1]) + dx * m[0][1]),
                      static_cast<float>((dz * m[2][2] + dy * m[1][2]) + dx * m[0][2]));
    }
}

void Portal::setHookFunctions(CreateDpvsPortalHookFunction createDpvsPortalHookFunction, DestroyDpvsPortalHookFunction destroyDpvsPortalHookFunction,
                              ClosedStateChangedHookFunction closedStateChangedHookFunction, bool createDoors)
{
    s_createDpvsPortal = createDpvsPortalHookFunction;
    s_destroyDpvsPortal = destroyDpvsPortalHookFunction;
    s_closedStateChanged = closedStateChangedHookFunction;
    s_createDoors = createDoors;
}

void Portal::setDoorHookFunctions(CreateDoorHookFunction createDoor, DoorSetNeighborHookFunction setDoorNeighbor)
{
    s_createDoor = createDoor;
    s_doorSetNeighbor = setDoorNeighbor;
}

// exit chain "Portal::remove": the table is deleted through its vtable and the global cleared
void Portal::removeDoorStyleTable()
{
    delete s_doorStyles;
    s_doorStyles = nullptr;
}

bool Portal::hasDoorStyleTable() { return s_doorStyles != nullptr; }

// Iff(door_style.iff, optional); when it opens, the old table is deleted and a new one is loaded from it
void Portal::loadDoorStyleTable()
{
    {
        Iff iff;
        if (IffSource::open(cs_doorStyleTableName, iff, true))
        {
            delete s_doorStyles;
            s_doorStyles = nullptr;
            DataTable *const table = new DataTable();
            s_doorStyles = table;
            table->load(iff);
        }
    }
    ExitChain::add(&Portal::removeDoorStyleTable, "Portal::remove", 0, false);
}

// the row is the first one whose column 0 is the style name; the three appearance columns are fetched when they name something
void Portal::preloadDoorStyle(const char *doorStyle, std::vector<const AppearanceTemplate *> &preloaded)
{
    if (!s_doorStyles)
        return;
    const int row = s_doorStyles->searchColumnString(DSC_name, std::string(doorStyle));
    if (row == -1)
        return;
    for (int column = DSC_frameAppearance; column <= DSC_doorAppearance2; ++column)
    {
        const std::string &name = s_doorStyles->getStringValue(column, row);
        if (!name.empty())
        {
            const AppearanceTemplate *const appearanceTemplate = AppearanceTemplateList::fetch(name.c_str());
            appearanceTemplate->preloadAssets();   // vtable slot 3
            preloaded.push_back(appearanceTemplate);
        }
    }
}

// the record builds on its stack: the row of the style (row 0 when the style is not in the table), or the always open record of a portal without a style
bool Portal::getDoorInfo(const char *doorStyle, const IndexedTriangleList *portalGeometry, DoorInfo &info)
{
    if (!doorStyle || !*doorStyle)
    {
        info = DoorInfo();
        info.delta = Vector::zero;
        info.openTime = 0.0f;
        info.closeTime = 0.0f;
        info.spring = 0.0f;
        info.smoothness = 0.0f;
        info.triggerRadius = 0.0f;
        info.portalGeometry = portalGeometry;
        info.alwaysOpen = true;
        return true;
    }
    if (!s_doorStyles)
        return false;
    int row = s_doorStyles->searchColumnString(DSC_name, std::string(doorStyle));
    if (row == -1)
        row = 0;
    const DataTable &t = *s_doorStyles;
    info.frameAppearance = &t.getStringValue(DSC_frameAppearance, row);
    info.doorAppearance = &t.getStringValue(DSC_doorAppearance, row);
    info.doorAppearance2 = &t.getStringValue(DSC_doorAppearance2, row);
    info.doorFlip2 = t.getIntValue(DSC_doorFlip2, row) != 0;
    info.delta.x = t.getFloatValue(DSC_doorMoveX, row);
    info.delta.y = t.getFloatValue(DSC_doorMoveX + 1, row);
    info.delta.z = t.getFloatValue(DSC_doorMoveX + 2, row);
    info.openTime = t.getFloatValue(DSC_openTime, row);
    info.closeTime = t.getFloatValue(DSC_closeTime, row);
    info.spring = t.getFloatValue(DSC_spring, row);
    info.smoothness = t.getFloatValue(DSC_smoothness, row);
    info.triggerRadius = t.getFloatValue(DSC_triggerRadius, row);
    info.forceField = t.getIntValue(DSC_isForceField, row) != 0;
    info.openBeginEffect = &t.getStringValue(DSC_openBeginEffect, row);
    info.openEndEffect = &t.getStringValue(DSC_openBeginEffect + 1, row);
    info.closeBeginEffect = &t.getStringValue(DSC_openBeginEffect + 2, row);
    info.closeEndEffect = &t.getStringValue(DSC_openBeginEffect + 3, row);
    info.portalGeometry = portalGeometry;
    info.alwaysOpen = false;
    return true;
}

// a passable, enabled portal gets a door built from its door style
void Portal::createDoor()
{
    if (!isPassable() || isDisabled())
        return;
    DoorInfo info;
    if (!getDoorInfo(m_template.getDoorStyle(), m_template.getPortalGeometry(), info))
    {
        ObjectExternals::unimplemented("Portal::createDoor: the door style table datatables/appearance/door_style.iff is not loaded, the portal has no door");
        return;
    }
    if (!s_createDoor)
    {
        ObjectExternals::unimplemented("Portal::createDoor: no DoorObject factory is registered, the portal has no door");
        return;
    }
    m_door = s_createDoor(*this, info);
}

Portal::Portal(const PortalPropertyTemplateCellPortal &portalTemplate, CellProperty *parentCell, Object *relativeTo)
    : m_template(portalTemplate), m_relativeToObject(relativeTo), m_closed(false), m_neighbor(nullptr), m_parentCell(parentCell), m_dpvsPortal(nullptr),
      m_door(nullptr), m_appearance(nullptr)
{
    if (s_createDoors)
        createDoor();
}

Portal::~Portal()
{
    if (m_dpvsPortal)
    {
        m_relativeToObject->removeDpvsObject(m_dpvsPortal);
        if (s_destroyDpvsPortal)
            s_destroyDpvsPortal(m_dpvsPortal);
        m_dpvsPortal = nullptr;
    }
    m_relativeToObject = nullptr;
    m_neighbor = nullptr;
    m_parentCell = nullptr;
    m_door = nullptr;
    delete m_appearance;
}

Transform Portal::getDoorTransform() const { return m_template.getDoorTransform(true); }

const IndexedTriangleList &Portal::getGeometry() const { return *m_template.getPortalGeometry(); }

bool Portal::isGeometryWindingOrderClockwise() const { return m_template.isGeometryWindingClockwise(); }

// the portal polygon in the space of its door
AxialBox Portal::getLocalBox() const
{
    const Transform t = getDoorTransform();
    AxialBox box;
    const std::vector<Vector> &geometry = getGeometry().getVertices();
    for (size_t i = 0; i < geometry.size(); ++i)
        box.add(doorSpace(t, geometry[i]));
    return box;
}

void Portal::getLocalVerts(VertexList &vertices) const
{
    const Transform t = getDoorTransform();
    const std::vector<Vector> &geometry = getGeometry().getVertices();
    vertices.clear();
    vertices.reserve(geometry.size());
    for (size_t i = 0; i < geometry.size(); ++i)
        vertices.push_back(doorSpace(t, geometry[i]));
}

// a segment crosses the portal when it passes through the polygon from its front side (the winding decides which end is the start)
bool Portal::testPenetration(const Vector &begin, const Vector &end, float &t) const
{
    if (isDisabled())
        return false;

    Vector result;
    bool hit = false;
    if (isGeometryWindingOrderClockwise())
        hit = collideSegment(getGeometry(), begin, end, result);
    if (!hit && !isGeometryWindingOrderClockwise())
        hit = collideSegment(getGeometry(), end, begin, result);
    if (!hit)
        return false;

    // the length of the segment stays in an extended register, the distance to the hit is divided by it before the result is stored
    const double lx = static_cast<double>(begin.x) - end.x, ly = static_cast<double>(begin.y) - end.y, lz = static_cast<double>(begin.z) - end.z;
    const double lineLength = std::sqrt((lz * lz + ly * ly) + lx * lx);
    if (!(lineLength <= 0.0))
    {
        const double hx = static_cast<double>(begin.x) - result.x, hy = static_cast<double>(begin.y) - result.y, hz = static_cast<double>(begin.z) - result.z;
        t = static_cast<float>(std::sqrt((hz * hz + hy * hy) + hx * hx) / lineLength);
    }
    else
        t = 0.0f;
    return true;
}

// does the sphere touch any triangle of the portal polygon (Overlap3d::TestSpherePoly for each triangle)
bool Portal::testOverlap(const Sphere &sphere) const
{
    if (isDisabled())
        return false;
    const std::vector<Vector> &vertices = getGeometry().getVertices();
    const std::vector<int32_t> &indices = getGeometry().getIndices();
    const unsigned faces = static_cast<unsigned>(indices.size() / 3);
    for (unsigned f = 0; f < faces; ++f)
    {
        const Vector &v0 = vertices[static_cast<size_t>(indices[f * 3])];
        const Vector &v1 = vertices[static_cast<size_t>(indices[f * 3 + 1])];
        const Vector &v2 = vertices[static_cast<size_t>(indices[f * 3 + 2])];
        std::vector<Vector> poly;
        poly.push_back(v0);
        poly.push_back(v1);
        poly.push_back(v2);
        Vector normal = (v1 - v0).cross(v2 - v0);
        normal.normalize();
        if (ObjectExternals::hooks().overlapSpherePolygon(sphere, poly, v0, normal))
            return true;
    }
    return false;
}

bool Portal::isDisabled() const { return m_template.isDisabled(); }
bool Portal::isPassable() const { return m_template.isPassable(); }

void Portal::setClosed(bool closed)
{
    if (m_closed != closed)
    {
        m_closed = closed;
        if (s_closedStateChanged)
            s_closedStateChanged(*this);
    }
}

// the door of this portal learns about the neighbour's door; the first neighbour assignment creates the DPVS portal
void Portal::setNeighbor(Portal *neighbor)
{
    m_neighbor = neighbor;
    if (m_door && s_doorSetNeighbor)
        s_doorSetNeighbor(m_door, neighbor->m_door);
    if (!m_dpvsPortal && s_createDpvsPortal)
    {
        m_dpvsPortal = s_createDpvsPortal(this);
        m_relativeToObject->addDpvsObject(m_dpvsPortal);
    }
}

void Portal::setAppearance(Appearance *appearance)
{
    delete m_appearance;
    m_appearance = appearance;
}
