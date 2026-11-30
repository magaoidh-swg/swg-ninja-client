// CellObject.cpp -- see CellObject.h.
#include "CellObject.h"

#include "CellProperty.h"
#include "ClientObjectExternals.h"
#include "ContainedByProperty.h"
#include "CreatureBuildingExternals.h"
#include "Fatal.h"
#include "ObjectExternals.h"
#include "PortalProperty.h"
#include "PortalPropertyTemplate.h"
#include "Portal.h"

#include <cstring>

namespace
{
    CreatureBuildingExternals::Hooks &hooks() { return CreatureBuildingExternals::hooks(); }

    // the light helper: translates a portal template light into the description the Light class is built from.
    //   template type 0 (ambient)  -> Light type 0, diffuse colour only
    //   template type 1 (parallel) -> Light type 1, diffuse, specular colour, transform
    //   template type 2 (point)    -> Light type 3, diffuse, specular colour, transform, attenuation
    // any other type makes the helper return NULL (the original falls through every comparison)
    bool describeLight(const PortalPropertyTemplateCellLight &light, CellLightDescription &out)
    {
        std::memset(out.diffuse, 0, sizeof(out.diffuse));
        std::memset(out.specular, 0, sizeof(out.specular));
        out.transform = Transform::identity;
        out.hasTransform = false;
        out.hasAttenuation = false;
        out.attenuation[0] = out.attenuation[1] = out.attenuation[2] = 0.0f;
        out.specularOnly = false;
        out.diffuseOnly = false;
        out.diffuse[0] = light.diffuseColor.a;
        out.diffuse[1] = light.diffuseColor.r;
        out.diffuse[2] = light.diffuseColor.g;
        out.diffuse[3] = light.diffuseColor.b;

        switch (light.type)
        {
        case PortalPropertyTemplateCellLight::T_ambient:
            out.lightType = 0;
            return true;
        case PortalPropertyTemplateCellLight::T_parallel:
        case PortalPropertyTemplateCellLight::T_point:
            out.lightType = light.type == PortalPropertyTemplateCellLight::T_parallel ? 1 : 3;
            out.specular[0] = light.specularColor.a;
            out.specular[1] = light.specularColor.r;
            out.specular[2] = light.specularColor.g;
            out.specular[3] = light.specularColor.b;
            out.transform = light.transform;
            out.hasTransform = true;
            if (light.type == PortalPropertyTemplateCellLight::T_point)
            {
                out.hasAttenuation = true;
                out.attenuation[0] = light.constantAttenuation;
                out.attenuation[1] = light.linearAttenuation;
                out.attenuation[2] = light.quadraticAttenuation;
            }
            return true;
        default:
            return false;
        }
    }
}

// IndexedTriangleList::addIndexedTriangleList(vertices, count, indices, indexCount) with the default (non merging) list
void CellObject::appendTriangles(IndexedTriangleList &list, const Vector *vertices, size_t vertexCount, const int *indices, size_t indexCount)
{
    // not merging: every vertex is appended and remembered by its new position
    std::vector<unsigned> map;
    map.reserve(vertexCount);
    for (size_t i = 0; i < vertexCount; ++i)
    {
        map.push_back(static_cast<unsigned>(list.getVertices().size()));
        list.getVertices().push_back(vertices[i]);
    }
    for (size_t k = 0; k < indexCount; ++k)
    {
        const int index = indices[k];
        if (index < 0 || static_cast<size_t>(index) >= vertexCount)
        {
            Fatal("CellObject::appendTriangles: vertex index %d out of range (%d vertices)", index, static_cast<int>(vertexCount));
            return;
        }
        list.getIndices().push_back(static_cast<int32_t>(map[static_cast<size_t>(index)]));
    }
}

CellObject::CellObject(const SharedObjectTemplate *newTemplate)
    : ClientObject(newTemplate, ClientObjectExternals::hooks().getIntangibleNotification()),
      m_cellNumber(-1),                                                                          // value +0x294 and last value +0x298 are -1
      m_isPublic(true),                                                                          // +0x29c
      m_floorTriangles(0),
      m_floorFreeEdges(0),
      m_exitPortalEdges(0)
{
    addSharedVariable(m_cellNumber);
    setDebugName("PortalProperty cell object");            // string
    hooks().renderWorldAddCellNotification(*this);         // addNotification
    addProperty(*new CellProperty(*this));                 // operator new(0x64)
}

CellObject::~CellObject()
{
    getWatchedByList().clear();
    delete m_floorTriangles;         // operator delete
    m_floorTriangles = 0;
    delete m_floorFreeEdges;         // vector storage + operator delete
    m_floorFreeEdges = 0;
    delete m_exitPortalEdges;        // the original leaks this block
    m_exitPortalEdges = 0;
}

// inline: `if (cell != m_cellNumber) m_cellNumber.set(cell)` (AutoDeltaVariable<int> virtual slot 7)
void CellObject::setCell(int cellIndex)
{
    if (cellIndex != m_cellNumber.get())
        m_cellNumber.set(cellIndex);
}

void CellObject::endBaselines()
{
    ClientObject::endBaselines();

    // the building this cell lives in
    const ContainedByProperty *const containedBy = getContainedByProperty();   // vtable slot 9 (+0x24)
    NetworkId containerId;
    Object *container = 0;
    if (containedBy)
    {
        containerId = containedBy->getContainedByNetworkId();
        container = containedBy->getContainedBy();
    }
    if (!container)
    {
        const std::string cellText = getNetworkId().getValueString();
        const std::string containerText = containerId.getValueString();
        Fatal("CellObject container is NULL, cell=%s, container=%s", cellText.c_str(), containerText.c_str());
        return;
    }

    PortalProperty *const portalProperty = static_cast<PortalProperty *>(container->getPortalProperty());
    if (!portalProperty)
    {
        Fatal("CellObject's container's portal property is NULL");
        return;
    }

    portalProperty->setCell(m_cellNumber.get(), *this, true);

    // one white debug light per cell (a Light of type 0 coloured VectorArgb::solidWhite, attached to the cell)
    if (hooks().cellDebugLight())
    {
        CellLightDescription debugLight;
        std::memset(&debugLight, 0, sizeof(debugLight));
        debugLight.lightType = 0;
        debugLight.diffuse[0] = debugLight.diffuse[1] = debugLight.diffuse[2] = debugLight.diffuse[3] = 1.0f;   // VectorArgb::solidWhite
        debugLight.transform = Transform::identity;
        if (Object *const light = hooks().createCellLight(debugLight))
            light->attachToObject_p(this, true);
    }

    createLights();
    buildFloorData();
    buildExitPortalEdges();
    applyEnvironment();
}

// the light part: the cell's light list of the portal layout template
void CellObject::createLights()
{
    CellProperty *const cellProperty = getCellProperty();
    if (!cellProperty || !cellProperty->getPortalProperty())
        return;
    const PortalPropertyTemplate &layout = cellProperty->getPortalProperty()->getPortalPropertyTemplate();
    const PortalPropertyTemplateCell &cellTemplate = layout.getCell(m_cellNumber.get());
    const PortalPropertyTemplateCell::LightList *const lights = cellTemplate.getLightList();
    if (!lights)
        return;

    for (PortalPropertyTemplateCell::LightList::const_iterator i = lights->begin(); i != lights->end(); ++i)
    {
        CellLightDescription description;
        if (!describeLight(*i, description))
            continue;

        // a light with a (non black) specular colour becomes two lights: the first one has its specular part disabled (flag byte +0x11d = 0), the second one
        // has a black diffuse colour and its diffuse part disabled (flag byte +0x11c = 0)
        const bool hasSpecular = i->specularColor.r != 0.0f || i->specularColor.g != 0.0f || i->specularColor.b != 0.0f;   // piVar8[6..8]
        description.diffuseOnly = true;   // +0x11d = 0 on every first light, also for lights without a specular colour
        if (Object *const light = hooks().createCellLight(description))
            light->attachToObject_p(this, true);

        if (hasSpecular)
        {
            CellLightDescription companion = description;
            companion.diffuseOnly = false;
            companion.specularOnly = true;
            companion.diffuse[0] = 1.0f;   // VectorArgb::solidBlack (a = 1, r = g = b = 0)
            companion.diffuse[1] = companion.diffuse[2] = companion.diffuse[3] = 0.0f;
            if (Object *const light = hooks().createCellLight(companion))
                light->attachToObject_p(this, true);
        }
    }
}

// the floor part: the triangle list and the list of unconnected floor edges of the cell's floor mesh
void CellObject::buildFloorData()
{
    CellProperty *const cellProperty = getCellProperty();
    if (!cellProperty || !cellProperty->getFloor())
        return;

    CellFloorSource floor;
    if (!hooks().getCellFloor(*this, floor) || !floor.valid)
        return;

    // the vertices and the vertex index list of the floor mesh, merged into a fresh IndexedTriangleList
    m_floorTriangles = new IndexedTriangleList;   // operator new(0x10)
    appendTriangles(*m_floorTriangles, floor.vertices.empty() ? 0 : &floor.vertices[0], floor.vertices.size(),
                    floor.indices.empty() ? 0 : &floor.indices[0], floor.indices.size());

    // the edges that no other triangle shares and that are not ordinary edges (edge type != 1), as vertex pairs
    m_floorFreeEdges = new std::vector<Vector>;   // operator new(0xc)
    for (size_t t = 0; t < floor.triangles.size(); ++t)
    {
        const CellFloorTriangle &triangle = floor.triangles[t];
        for (int k = 0; k < 3; ++k)
        {
            if (triangle.neighbor[k] == -1 && triangle.edgeType[k] != 1)
            {
                m_floorFreeEdges->push_back(floor.vertices[static_cast<size_t>(triangle.corner[k])]);
                m_floorFreeEdges->push_back(floor.vertices[static_cast<size_t>(triangle.corner[(k + 1) % 3])]);
            }
        }
    }
}

// the portal part: every triangle edge of every portal of this cell that leads out to the world cell
void CellObject::buildExitPortalEdges()
{
    CellProperty *const cellProperty = getCellProperty();
    if (!cellProperty)
        return;

    const CellProperty *const worldCell = CellProperty::getWorldCellProperty();
    const int portalObjectCount = cellProperty->getNumberOfPortalObjects();
    for (int p = 0; p < portalObjectCount; ++p)
    {
        const CellProperty::PortalObjectEntry &entry = cellProperty->getPortalObject(p);
        if (!entry.portalList)
            continue;
        for (size_t q = 0; q < entry.portalList->size(); ++q)
        {
            const Portal *const portal = (*entry.portalList)[q];
            if (!portal || !portal->getNeighbor() || portal->getNeighbor()->getParentCell() != worldCell)
                continue;

            const IndexedTriangleList &geometry = portal->getGeometry();
            const std::vector<Vector> &vertices = geometry.getVertices();
            const std::vector<int32_t> &indices = geometry.getIndices();
            const size_t triangleCount = indices.size() / 3;
            if (!m_exitPortalEdges)
                m_exitPortalEdges = new std::vector<Vector>;   // operator new(0xc)
            for (size_t t = 0; t < triangleCount; ++t)
            {
                const Vector &v0 = vertices[static_cast<size_t>(indices[t * 3])];
                const Vector &v1 = vertices[static_cast<size_t>(indices[t * 3 + 1])];
                const Vector &v2 = vertices[static_cast<size_t>(indices[t * 3 + 2])];
                m_exitPortalEdges->push_back(v0);
                m_exitPortalEdges->push_back(v1);
                m_exitPortalEdges->push_back(v1);
                m_exitPortalEdges->push_back(v2);
                m_exitPortalEdges->push_back(v2);
                m_exitPortalEdges->push_back(v0);
            }
        }
    }
}

// the environment part: environment texture and fog from the environment table
void CellObject::applyEnvironment()
{
    CellProperty *const cellProperty = getCellProperty();
    if (!cellProperty || !cellProperty->getPortalProperty())
        return;

    const char *const layoutShortName = cellProperty->getPortalProperty()->getPortalPropertyTemplate().getShortName().getString();
    CellEnvironment environment;
    if (!hooks().getCellEnvironment(layoutShortName, cellProperty->getCellName(), environment))
        return;

    cellProperty->setEnvironmentTexture(environment.texture);
    cellProperty->setFogEnabled(environment.fogEnabled);
    cellProperty->setFogColor(PackedArgb(environment.fogColor));
    cellProperty->setFogDensity(environment.fogDensity);
}
