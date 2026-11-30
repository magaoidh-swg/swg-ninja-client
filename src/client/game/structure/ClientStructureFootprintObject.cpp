// ClientStructureFootprintObject.cpp -- see ClientStructureFootprintObject.h.
#include "ClientStructureFootprintObject.h"

#include "InstallTimer.h"
#include "ObjectExternals.h"
#include "ObjectList.h"
#include "StructureFootprint.h"
#include "StructureOutlineNotifications.h"
#include "StructureVisualExternals.h"

#include <algorithm>

namespace
{
    // colour, width (0.025), height offset (1.0), node appearance
    StructureVisualSettings &settings()
    {
        static StructureVisualSettings s_settings = {{0.0f, 0.0f, 0.0f, 0.0f}, 0.025f, 1.0f, std::string(), std::string()};
        return s_settings;
    }
}

void ClientStructureFootprintObject::install()
{
    InstallTimer const installTimer("ClientStructureFootprintObject::install");
    StructureVisual::loadSettings("object/clientstructurefootprintobject.iff", "CSFO", false, settings());
}

const StructureVisualSettings &ClientStructureFootprintObject::getSettings() { return settings(); }

ClientStructureFootprintObject::ClientStructureFootprintObject(const StructureFootprint *structureFootprint)
    : Object(), m_objectList(new ObjectList(0)), m_ribbonObject(0)
{
    addNotification(ClientStructureFootprintObjectNotification::getInstance());
    StructureVisualExternals::hooks().renderWorldAddObjectNotifications(*this);
    if (structureFootprint)
        create(*structureFootprint);
}

ClientStructureFootprintObject::~ClientStructureFootprintObject()
{
    removeNotification(ClientStructureFootprintObjectNotification::getInstance());
    delete m_objectList;
    m_objectList = 0;
    m_ribbonObject = 0;
}

void ClientStructureFootprintObject::resetBoundary()
{
    StructureVisual::followTerrain(*this, m_ribbonObject, settings().heightOffset);
}

// an edge that is in the list already is not added again
void ClientStructureFootprintObject::addEdge(std::vector<Edge> &edges, const Edge &edge)
{
    for (size_t i = 0; i < edges.size(); ++i)
        if (edges[i] == edge)
            return;
    edges.push_back(edge);
}

// the edge x / z values are (cell - pivot) * chunk - chunk / 2 (float, as the x87 code at precision 24) truncated to whole meters
void ClientStructureFootprintObject::addBorderEdges(std::vector<Edge> &edges, const StructureFootprint &footprint, const int x, const int z, const float chunkWidth)
{
    const float half = chunkWidth * 0.5f;                 // the constant 0.5
    const int a = x - footprint.getPivotX();
    const int b = z - footprint.getPivotZ();
    const float vA = static_cast<float>(a) * chunkWidth - half;
    const float vA1 = static_cast<float>(a + 1) * chunkWidth - half;
    const float vB = static_cast<float>(b) * chunkWidth - half;
    const float vB1 = static_cast<float>(b + 1) * chunkWidth - half;

    bool top = false, bottom = false, left = false, right = false;
    footprint.getBorder(x, z, top, bottom, left, right);

    const int x0 = static_cast<int>(vA), x1 = static_cast<int>(vA1);   // truncated toward zero
    const int z0 = static_cast<int>(vB), z1 = static_cast<int>(vB1);

    if (top)
    {
        const Edge edge = {x1, z0, x0, z0};
        addEdge(edges, edge);
    }
    if (bottom)
    {
        const Edge edge = {x0, z1, x1, z1};
        addEdge(edges, edge);
    }
    if (left)
    {
        const Edge edge = {x0, z0, x0, z1};
        addEdge(edges, edge);
    }
    if (right)
    {
        const Edge edge = {x1, z1, x1, z0};
        addEdge(edges, edge);
    }
}

// When the chain breaks right after the LAST element was taken, the cursor is left at the end of the list.  The release code then keeps reading the
// slot just past the end: it is inside the vector's storage and still holds the edge taken last (the erase of the last element moves nothing, and nothing writes
// the slot again).  Its "erase" (with a negative count copies nothing, then end -= 16) drops the real last element instead, and the search for a
// continuation repeats with the same end point.  So that stale edge's start is pushed once more for every edge still in the list; this is emulated exactly.
void ClientStructureFootprintObject::chainEdges(std::vector<Edge> &edges, std::vector<Vector> &points)
{
    size_t cursor = 0;
    Edge edge = {0, 0, 0, 0};
    while (!edges.empty())
    {
        if (cursor < edges.size())
        {
            edge = edges[cursor];
            edges.erase(edges.begin() + static_cast<std::ptrdiff_t>(cursor));   // moves the tail down
        }
        else
            edges.pop_back();   // the slot past the end still holds `edge`; the copy count is negative, only the end pointer moves back

        points.push_back(Vector(static_cast<float>(edge.x0), 0.0f, static_cast<float>(edge.z0)));
        if (edges.empty())
            return;

        // the next edge starts where this one ended; without one the cursor stays (it now names the following edge, or the end of the list)
        for (size_t j = 0; j < edges.size(); ++j)
        {
            if (edges[j].x0 == edge.x1 && edges[j].z0 == edge.z1)
            {
                cursor = j;
                break;
            }
        }
    }
}

// the first half: every structure cell contributes its border edges, then the edges are chained into points
void ClientStructureFootprintObject::getOutlinePoints(const StructureFootprint &footprint, const float chunkWidth, std::vector<Vector> &points)
{
    std::vector<Edge> edges;
    for (int z = 0; z < footprint.getHeight(); ++z)
        for (int x = 0; x < footprint.getWidth(); ++x)
            if (footprint.getLotType(x, z) == LT_structure)
                addBorderEdges(edges, footprint, x, z, chunkWidth);
    chainEdges(edges, points);
}

void ClientStructureFootprintObject::create(const StructureFootprint &structureFootprint)
{
    StructureVisualExternals::Hooks &hooks = StructureVisualExternals::hooks();
    if (!hooks.terrainIsAvailable())
    {
        ObjectExternals::unimplemented("TerrainObject::getConstInstance is NULL: the footprint outline needs the lot size of the terrain");
        return;
    }

    std::vector<Vector> points;
    getOutlinePoints(structureFootprint, hooks.terrainGetChunkWidth(), points);

    for (size_t i = 0; i < points.size(); ++i)
        StructureVisual::createNode(*this, *m_objectList, settings().nodeAppearance, points[i], false, 0.0f);

    m_ribbonObject = StructureVisual::createRibbonObject(*this, points, settings(), true);
}
