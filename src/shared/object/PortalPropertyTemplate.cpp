// PortalPropertyTemplate.cpp -- see PortalPropertyTemplate.h.
#include "PortalPropertyTemplate.h"

#include "AppearanceTemplateList.h"
#include "AxialBox.h"
#include "CollisionIff.h"
#include "ConfigSharedObject.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "Extent.h"
#include "ExtentList.h"
#include "Fatal.h"
#include "Iff.h"
#include "MathCommon.h"
#include "IffSource.h"
#include "ObjectExternals.h"
#include "Portal.h"
#include "PortalPropertyTemplateList.h"

#include <cstdio>
#include <cstring>
#include <map>

namespace
{
    const Tag TAG_PRTO = TAG(P, R, T, O);
    const Tag TAG_PRTS = TAG(P, R, T, S);
    const Tag TAG_PRTL = TAG(P, R, T, L);
    const Tag TAG_CELS = TAG(C, E, L, S);
    const Tag TAG_CELL = TAG(C, E, L, L);
    const Tag TAG_LGHT = TAG(L, G, H, T);
    const Tag TAG_PGRF = TAG(P, G, R, F);
    const Tag TAG_CRC = TAG_STR("CRC ");
    const Tag TAG_DATA = TAG(D, A, T, A);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_0003 = TAG_STR("0003");
    const Tag TAG_0004 = TAG_STR("0004");
    const Tag TAG_0005 = TAG_STR("0005");

    // the radians-per-degree factor, initialised at startup by as PI * (1 / 180) (0.0055555557f), the
    // exact product rounded once to float.  This is 0x3c8efa36, one ulp above the float quotient PI / 180.0f (0x3c8efa35)
    const float s_piOver180 = static_cast<float>(static_cast<double>(SharedMath::PI) * static_cast<double>(1.0f / 180.0f));

    bool s_installed = false;
    std::map<PersistentCrcString, Transform> s_ejectionTransformMap;
    int s_skippedPathGraphForms = 0;
    PortalPropertyTemplate::ExpandBuildingGraphHookFunction s_expandBuildingGraphHook = nullptr;

    // Iff::read_floatTransform: 3 rows of 4 floats
    Transform readFloatTransform(Iff &iff)
    {
        Transform t;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 4; ++j)
                t.matrix[i][j] = iff.read_float();
        return t;
    }

    // Iff::read_floatVectorArgb: a, r, g, b
    VectorArgb readFloatVectorArgb(Iff &iff)
    {
        VectorArgb c;
        c.a = iff.read_float();
        c.r = iff.read_float();
        c.g = iff.read_float();
        c.b = iff.read_float();
        return c;
    }

    int getRequiredColumnNumberFromNamedTable(const char *filename, const DataTable *table, const char *columnName)
    {
        const int columnNumber = table->findColumnNumber(columnName);
        if (columnNumber < 0)
            Fatal("failed to find column name [%s] in PortalPropertyTemplate ejection transform file [%s].", columnName, filename);
        return columnNumber;
    }

    void loadEjectionPointData(const char *filename)
    {
        DataTable *const table = DataTableManager::getTable(filename, true);
        if (!table)
            Fatal("PortalPropertyTemplate ejection point data file [%s] failed to open.", filename);

        const int pobFileNameColumn = getRequiredColumnNumberFromNamedTable(filename, table, "pob_file_name");
        const int ejectXColumn = getRequiredColumnNumberFromNamedTable(filename, table, "eject_x");
        const int ejectYColumn = getRequiredColumnNumberFromNamedTable(filename, table, "eject_y");
        const int ejectZColumn = getRequiredColumnNumberFromNamedTable(filename, table, "eject_z");
        const int ejectYawColumn = getRequiredColumnNumberFromNamedTable(filename, table, "eject_facing_yaw_degrees");

        const int rowCount = table->getNumRows();
        for (int row = 0; row < rowCount; ++row)
        {
            const std::string &pobFileName = table->getStringValue(pobFileNameColumn, row);
            if (pobFileName.empty())
                Fatal("File [%s], row [%d]: POB filename is zero-length.", filename, row + 1);

            const float ejectX = table->getFloatValue(ejectXColumn, row);
            const float ejectY = table->getFloatValue(ejectYColumn, row);
            const float ejectZ = table->getFloatValue(ejectZColumn, row);
            const float yawDegrees = table->getFloatValue(ejectYawColumn, row);

            Transform ejectionTransform;
            ejectionTransform.yaw_l(s_piOver180 * yawDegrees);
            ejectionTransform.setPosition_p(Vector(ejectX, ejectY, ejectZ));

            PersistentCrcString key(pobFileName.c_str(), true);
            if (!s_ejectionTransformMap.insert(std::make_pair(key, ejectionTransform)).second)
                Fatal("Failed to insert pob filename [%s] into ejection point map, probably a duplicate name in datatable filename [%s].",
                      pobFileName.c_str(), filename);
        }

        DataTableManager::close(filename);
    }

    // IndexedTriangleList with the polygon as a triangle fan, no vertex merging (with the merge flag clear)
    IndexedTriangleList *createPortalGeometry(const std::vector<Vector> &vertices)
    {
        IndexedTriangleList *const list = new IndexedTriangleList;
        const int n = static_cast<int>(vertices.size());
        for (int i = 0; i < n; ++i)
        {
            list->getVertices().push_back(vertices[static_cast<size_t>(i)]);
        }
        for (int i = 0; i < n - 2; ++i)
        {
            list->getIndices().push_back(0);
            list->getIndices().push_back(i + 1);
            list->getIndices().push_back(i + 2);
        }
        return list;
    }

    // grows the polygon about its centroid by the configured portal scale
    void scalePortalVertices(IndexedTriangleList &list)
    {
        std::vector<Vector> &v = list.getVertices();
        const unsigned count = static_cast<unsigned>(v.size());
        const float portalScale = ConfigSharedObject::getPortalScale();
        if (count == 0 || !(1.0f < portalScale))
            return;

        float sumX = 0.0f, sumY = 0.0f, sumZ = 0.0f;
        for (unsigned i = 0; i < count; ++i)
        {
            sumX += v[i].x;
            sumY += v[i].y;
            sumZ += v[i].z;
        }
        const float oneOverCount = 1.0f / static_cast<float>(count);
        for (unsigned i = 0; i < count; ++i)
        {
            v[i].x = v[i].x - oneOverCount * sumX;
            v[i].y = v[i].y - sumY * oneOverCount;
            v[i].z = v[i].z - sumZ * oneOverCount;
            v[i].x = portalScale * v[i].x;
            v[i].y = portalScale * v[i].y;
            v[i].z = portalScale * v[i].z;
            v[i].x = oneOverCount * sumX + v[i].x;
            v[i].y = sumY * oneOverCount + v[i].y;
            v[i].z = sumZ * oneOverCount + v[i].z;
        }
    }

    std::string stripPathAndExtension(const char *name)
    {
        std::string s(name ? name : "");
        const size_t slash = s.find_last_of("/\\");
        if (slash != std::string::npos)
            s.erase(0, slash + 1);
        const size_t dot = s.find_last_of('.');
        if (dot != std::string::npos)
            s.erase(dot);
        return s;
    }
}

// ======================================================================
// PortalPropertyTemplateCellPortal
// ======================================================================

PortalPropertyTemplateCellPortal::PortalPropertyTemplateCellPortal(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff)
    : m_disabled(false), m_passable(false), m_geometryWindingClockwise(true), m_portalGeometry(nullptr), m_doorStyle(), m_preloadManager(nullptr),
      m_hasDoorHardpoint(false), m_doorHardpoint(), m_plane()
{
    m_passable = false;   // +1 starts 0; versions 1..3 overwrite it explicitly
    load(t, cellIndex, cellPortalIndex, iff);
    computePlaneEquation();
}

PortalPropertyTemplateCellPortal::~PortalPropertyTemplateCellPortal() { garbageCollect(); }

void PortalPropertyTemplateCellPortal::load(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_PRTL);
    switch (iff.getCurrentName())
    {
    case TAG_0001: load_0001(t, cellIndex, cellPortalIndex, iff); break;
    case TAG_0002: load_0002(t, cellIndex, cellPortalIndex, iff); break;
    case TAG_0003: load_0003(t, cellIndex, cellPortalIndex, iff); break;
    case TAG_0004: load_0004(t, cellIndex, cellPortalIndex, iff); break;
    case TAG_0005: load_0005(t, cellIndex, cellPortalIndex, iff); break;
    default: break;   // the retail build only formats the location and goes on
    }
    CollisionIff::exitForm(iff);
}

void PortalPropertyTemplateCellPortal::load_0001(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_0001);
    m_disabled = false;
    m_passable = true;
    const int geometryIndex = iff.read_int32();
    m_geometryWindingClockwise = iff.read_bool();
    m_portalGeometry = t.getPortalGeometry(geometryIndex, cellIndex, cellPortalIndex, m_geometryWindingClockwise);
    (void)iff.read_int32();   // target cell index
    CollisionIff::exitChunk(iff);
}

void PortalPropertyTemplateCellPortal::load_0002(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_0002);
    m_disabled = false;
    m_passable = iff.read_bool();
    const int geometryIndex = iff.read_int32();
    m_geometryWindingClockwise = iff.read_bool();
    m_portalGeometry = t.getPortalGeometry(geometryIndex, cellIndex, cellPortalIndex, m_geometryWindingClockwise);
    (void)iff.read_int32();
    CollisionIff::exitChunk(iff);
}

void PortalPropertyTemplateCellPortal::load_0003(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_0003);
    m_disabled = false;
    m_passable = iff.read_bool();
    const int geometryIndex = iff.read_int32();
    m_geometryWindingClockwise = iff.read_bool();
    m_portalGeometry = t.getPortalGeometry(geometryIndex, cellIndex, cellPortalIndex, m_geometryWindingClockwise);
    (void)iff.read_int32();
    m_doorStyle = iff.read_string();
    CollisionIff::exitChunk(iff);
}

// the disabled flag keeps its constructor value 0
void PortalPropertyTemplateCellPortal::load_0004(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_0004);
    m_passable = iff.read_bool();
    const int geometryIndex = iff.read_int32();
    m_geometryWindingClockwise = iff.read_bool();
    m_portalGeometry = t.getPortalGeometry(geometryIndex, cellIndex, cellPortalIndex, m_geometryWindingClockwise);
    (void)iff.read_int32();
    m_doorStyle = iff.read_string();
    m_hasDoorHardpoint = iff.read_bool();
    m_doorHardpoint = readFloatTransform(iff);
    CollisionIff::exitChunk(iff);
}

void PortalPropertyTemplateCellPortal::load_0005(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_0005);
    m_disabled = iff.read_bool();
    m_passable = iff.read_bool();
    const int geometryIndex = iff.read_int32();
    m_geometryWindingClockwise = iff.read_bool();
    m_portalGeometry = t.getPortalGeometry(geometryIndex, cellIndex, cellPortalIndex, m_geometryWindingClockwise);
    (void)iff.read_int32();
    m_doorStyle = iff.read_string();
    m_hasDoorHardpoint = iff.read_bool();
    m_doorHardpoint = readFloatTransform(iff);
    CollisionIff::exitChunk(iff);
}

// plane through vertices (indices 0, 1, 2) of the first triangle, winding swapped when the polygon is counter-clockwise
void PortalPropertyTemplateCellPortal::computePlaneEquation()
{
    const std::vector<Vector> &vertices = m_portalGeometry->getVertices();
    const std::vector<int32_t> &indices = m_portalGeometry->getIndices();
    const Vector &v0 = vertices[static_cast<size_t>(indices[0])];
    const Vector &v1 = vertices[static_cast<size_t>(m_geometryWindingClockwise ? indices[1] : indices[2])];
    const Vector &v2 = vertices[static_cast<size_t>(m_geometryWindingClockwise ? indices[2] : indices[1])];
    m_plane.set(v0, v1, v2);
}

Transform PortalPropertyTemplateCellPortal::getDoorTransform(bool useDoorHardpoint) const
{
    if (useDoorHardpoint && m_hasDoorHardpoint)
        return m_doorHardpoint;

    // no door hardpoint: the door faces along the portal normal, standing on the bottom centre of the portal's bounding box
    Transform doorTransform;
    const Vector normal = m_plane.getNormal();
    const Vector up(0.0f, 1.0f, 0.0f);
    const Vector right = up.cross(normal);
    doorTransform.setLocalFrameIJK_p(right, up, normal);

    if (m_portalGeometry)
    {
        AxialBox box;
        const std::vector<Vector> &vertices = m_portalGeometry->getVertices();
        for (size_t i = 0; i < vertices.size(); ++i)
            box.add(vertices[i]);
        const Vector &mn = box.getMin();
        const Vector &mx = box.getMax();
        doorTransform.setPosition_p(Vector((mx.x + mn.x) * 0.5f, mn.y, (mn.z + mx.z) * 0.5f));
    }
    return doorTransform;
}

// the preload manager is created once; when the portal has a door style it preloads it (Portal::preloadDoorStyle)
void PortalPropertyTemplateCellPortal::preloadAssets() const
{
    if (!m_preloadManager)
    {
        m_preloadManager = new std::vector<const AppearanceTemplate *>();
        if (!m_doorStyle.empty())
            Portal::preloadDoorStyle(m_doorStyle.c_str(), *m_preloadManager);
    }
}

// every preloaded appearance template is released (AppearanceTemplateList::release)
void PortalPropertyTemplateCellPortal::garbageCollect() const
{
    if (m_preloadManager)
    {
        for (size_t i = 0; i < m_preloadManager->size(); ++i)
            AppearanceTemplateList::release((*m_preloadManager)[i]);
        delete m_preloadManager;
        m_preloadManager = nullptr;
    }
}

// ======================================================================
// PortalPropertyTemplateCell
// ======================================================================

PortalPropertyTemplateCell::PortalPropertyTemplateCell(const PortalPropertyTemplate &t, int cellIndex, Iff &iff)
    : m_name(), m_hasName(false), m_appearanceName(), m_hasAppearanceName(false), m_floorName(), m_hasFloorName(false), m_floorMesh(nullptr),
      m_canSeeParentCell(false), m_lightList(), m_portalList(), m_collisionExtent(), m_preloadAppearanceTemplate(nullptr)
{
    load(t, cellIndex, iff);
}

PortalPropertyTemplateCell::~PortalPropertyTemplateCell()
{
    for (size_t i = 0; i < m_portalList.size(); ++i)
        delete m_portalList[i];
    m_portalList.clear();
    if (m_floorMesh)
    {
        ObjectExternals::hooks().floorMeshRelease(m_floorMesh);
        m_floorMesh = nullptr;
    }
    garbageCollect();
}

void PortalPropertyTemplateCell::load(const PortalPropertyTemplate &t, int cellIndex, Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_CELL);
    switch (iff.getCurrentName())
    {
    case TAG_0001: load_0001(t, cellIndex, iff); break;
    case TAG_0002: load_0002(t, cellIndex, iff); break;
    case TAG_0003: load_0003(t, cellIndex, iff); break;
    case TAG_0004: load_0004(t, cellIndex, iff); break;
    case TAG_0005: load_0005(t, cellIndex, iff); break;
    default: break;
    }
    CollisionIff::exitForm(iff);
}

void PortalPropertyTemplateCell::readPortals(const PortalPropertyTemplate &t, int cellIndex, int count, Iff &iff)
{
    m_portalList.reserve(static_cast<size_t>(count > 0 ? count : 0));
    for (int i = 0; i < count; ++i)
        m_portalList.push_back(new PortalPropertyTemplateCellPortal(t, cellIndex, i, iff));
}

// the LGHT chunk of versions 3..5: a light list exists only when the count is not zero
void PortalPropertyTemplateCell::readLights(Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_LGHT);
    const int numberOfLights = iff.read_int32();
    if (numberOfLights != 0)
    {
        m_lightList.reset(new LightList);
        m_lightList->reserve(static_cast<size_t>(numberOfLights));
        for (int j = 0; j < numberOfLights; ++j)
        {
            Light light;
            light.type = static_cast<Light::Type>(iff.read_int8());
            light.diffuseColor = readFloatVectorArgb(iff);
            light.specularColor = readFloatVectorArgb(iff);
            light.transform = readFloatTransform(iff);
            light.constantAttenuation = iff.read_float();
            light.linearAttenuation = iff.read_float();
            light.quadraticAttenuation = iff.read_float();
            light.transform.yaw_l(SharedMath::PI);   // the exporter's lights face backwards
            m_lightList->push_back(light);
        }
    }
    CollisionIff::exitChunk(iff);
}

namespace
{
    void setOldCellName(std::string &name, bool &hasName, int index)
    {
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "old_%d", index);
        name = buffer;
        hasName = true;
    }
}

// DATA { numberOfPortals, canSeeParentCell, appearanceName }, the portals, name "old_<index>"
void PortalPropertyTemplateCell::load_0001(const PortalPropertyTemplate &t, int cellIndex, Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0001);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    m_canSeeParentCell = iff.read_bool();
    m_appearanceName = iff.read_string();
    m_hasAppearanceName = true;
    CollisionIff::exitChunk(iff);
    readPortals(t, cellIndex, numberOfPortals, iff);
    CollisionIff::exitForm(iff);
    setOldCellName(m_name, m_hasName, cellIndex);
}

// adds the optional floor name
void PortalPropertyTemplateCell::load_0002(const PortalPropertyTemplate &t, int cellIndex, Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0002);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    m_canSeeParentCell = iff.read_bool();
    m_appearanceName = iff.read_string();
    m_hasAppearanceName = true;
    if (iff.read_bool())
    {
        m_floorName = iff.read_string();
        m_hasFloorName = true;
    }
    CollisionIff::exitChunk(iff);
    readPortals(t, cellIndex, numberOfPortals, iff);
    CollisionIff::exitForm(iff);
    setOldCellName(m_name, m_hasName, cellIndex);
}

// adds the LGHT chunk
void PortalPropertyTemplateCell::load_0003(const PortalPropertyTemplate &t, int cellIndex, Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0003);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    m_canSeeParentCell = iff.read_bool();
    m_appearanceName = iff.read_string();
    m_hasAppearanceName = true;
    if (iff.read_bool())
    {
        m_floorName = iff.read_string();
        m_hasFloorName = true;
    }
    CollisionIff::exitChunk(iff);
    readPortals(t, cellIndex, numberOfPortals, iff);
    readLights(iff);
    CollisionIff::exitForm(iff);
    setOldCellName(m_name, m_hasName, cellIndex);
}

// the cell carries its own name
void PortalPropertyTemplateCell::load_0004(const PortalPropertyTemplate &t, int cellIndex, Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0004);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    m_canSeeParentCell = iff.read_bool();
    m_name = iff.read_string();
    m_hasName = true;
    m_appearanceName = iff.read_string();
    m_hasAppearanceName = true;
    if (iff.read_bool())
    {
        m_floorName = iff.read_string();
        m_hasFloorName = true;
    }
    CollisionIff::exitChunk(iff);
    readPortals(t, cellIndex, numberOfPortals, iff);
    readLights(iff);
    CollisionIff::exitForm(iff);
}

// adds the collision extent form (ExtentList::create) between DATA and the portals
void PortalPropertyTemplateCell::load_0005(const PortalPropertyTemplate &t, int cellIndex, Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0005);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    m_canSeeParentCell = iff.read_bool();
    m_name = iff.read_string();
    m_hasName = true;
    m_appearanceName = iff.read_string();
    m_hasAppearanceName = true;
    if (iff.read_bool())
    {
        m_floorName = iff.read_string();
        m_hasFloorName = true;
    }
    CollisionIff::exitChunk(iff);
    m_collisionExtent.reset(ExtentList::create(iff));
    readPortals(t, cellIndex, numberOfPortals, iff);
    readLights(iff);
    CollisionIff::exitForm(iff);
}

// the floor mesh is fetched on first use (FloorMeshList)
const FloorMesh *PortalPropertyTemplateCell::getFloorMesh() const
{
    if (!m_floorMesh && m_hasFloorName)
        m_floorMesh = ObjectExternals::hooks().floorMeshFetch(m_floorName.c_str());
    return m_floorMesh;
}

std::vector<Portal *> *PortalPropertyTemplateCell::createPortalList(CellProperty *parentCell, Object *relativeToObject) const
{
    std::vector<Portal *> *const portalList = new std::vector<Portal *>;
    portalList->reserve(m_portalList.size());
    for (size_t i = 0; i < m_portalList.size(); ++i)
        portalList->push_back(new Portal(*m_portalList[i], parentCell, relativeToObject));
    return portalList;
}

// fetches the cell appearance template (also loads the floor mesh) and preloads every portal
void PortalPropertyTemplateCell::preloadAssets() const
{
    if (!m_preloadAppearanceTemplate)
    {
        if (m_hasAppearanceName)
            m_preloadAppearanceTemplate = AppearanceTemplateList::fetch(m_appearanceName.c_str());
        (void)getFloorMesh();
    }
    for (size_t i = 0; i < m_portalList.size(); ++i)
        m_portalList[i]->preloadAssets();
}

void PortalPropertyTemplateCell::garbageCollect() const
{
    if (m_preloadAppearanceTemplate)
    {
        AppearanceTemplateList::release(m_preloadAppearanceTemplate);
        m_preloadAppearanceTemplate = nullptr;
    }
    for (size_t i = 0; i < m_portalList.size(); ++i)
        m_portalList[i]->garbageCollect();
}

// ======================================================================
// PortalPropertyTemplate
// ======================================================================

void PortalPropertyTemplate::install(const char *pobEjectionTransformFilename)
{
    if (s_installed)
        Fatal("PortalPropertyTemplate already installed.");
    if (pobEjectionTransformFilename)
        loadEjectionPointData(pobEjectionTransformFilename);
    s_installed = true;
    ExitChain::add(&PortalPropertyTemplate::remove, "PortalPropertyTemplate", 0, false);
}

void PortalPropertyTemplate::remove()
{
    if (!s_installed)
        Fatal("PortalPropertyTemplateNamespace not installed.");
    s_installed = false;
    s_ejectionTransformMap.clear();
}

bool PortalPropertyTemplate::isInstalled() { return s_installed; }

int PortalPropertyTemplate::skippedPathGraphForms() { return s_skippedPathGraphForms; }

bool PortalPropertyTemplate::extractPortalLayoutCrc(Iff &iff, uint32_t &portalLayoutCrc)
{
    CollisionIff::enterForm(iff, TAG_PRTO);   // enterForm(PRTO, showErrors=true): Fatal on any other file
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        return false;   // no CRC in version 0 (the original's switch has no case: goto the failure exit)
    if (version != TAG_0001 && version != TAG_0002 && version != TAG_0003 && version != TAG_0004)
        return false;
    CollisionIff::enterForm(iff, version);
    // seekChunk(CRC, 2): look at the remaining children of the version form for a chunk called CRC
    while (!iff.atEndOfForm())
    {
        if (!iff.isCurrentForm() && iff.getCurrentName() == TAG_CRC)
        {
            iff.enterChunk(TAG_CRC);
            portalLayoutCrc = iff.read_uint32();
            iff.exitChunk();
            return true;
        }
        CollisionIff::goForward(iff);
    }
    return false;
}

bool PortalPropertyTemplate::extractPortalLayoutCrc(const char *fileName, uint32_t &portalLayoutCrc)
{
    Iff iff;
    if (!IffSource::open(fileName, iff, true))
        return false;
    return extractPortalLayoutCrc(iff, portalLayoutCrc);
}

PortalPropertyTemplate::PortalPropertyTemplate(const CrcString &name, Iff &iff)
    : m_referenceCount(0), m_name(name), m_shortName(), m_portalGeometryList(), m_portalOwnersList(), m_cellList(), m_cellNameList(), m_crc(0),
      m_radarPortalGeometry(), m_pathGraph(nullptr)
{
    const std::string shortName = stripPathAndExtension(name.getString());
    m_shortName.set(shortName.c_str(), true);
    load(iff);
    buildRadarPortalGeometry();
}

PortalPropertyTemplate::~PortalPropertyTemplate()
{
    PortalPropertyTemplateList::deregister(*this);
    if (m_pathGraph)
        ObjectExternals::hooks().destroyPathGraph(m_pathGraph);   // vtable slot 0 (deleting destructor)
    m_pathGraph = nullptr;
}

void PortalPropertyTemplate::release() const
{
    if (--m_referenceCount < 1)
        delete this;
}

void PortalPropertyTemplate::preloadAssets() const
{
    for (size_t i = 0; i < m_cellList.size(); ++i)
        m_cellList[i]->preloadAssets();
}

void PortalPropertyTemplate::garbageCollect() const
{
    for (size_t i = 0; i < m_cellList.size(); ++i)
        m_cellList[i]->garbageCollect();
}

const IndexedTriangleList *PortalPropertyTemplate::getPortalGeometry(int portalIndex, int cell, int cellPortalIndex, bool clockwise) const
{
    PortalOwners::Owner &owner = m_portalOwnersList[static_cast<size_t>(portalIndex)].owners[clockwise ? 1 : 0];
    owner.cell = cell;
    owner.portal = cellPortalIndex;
    return m_portalGeometryList[static_cast<size_t>(portalIndex)].get();
}

void PortalPropertyTemplate::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_PRTO);
    switch (iff.getCurrentName())
    {
    case TAG_0000: load_0000(iff); break;
    case TAG_0001: load_0001(iff); break;
    case TAG_0002: load_0002(iff); break;
    case TAG_0003: load_0003(iff); break;
    case TAG_0004: load_0004(iff); break;
    default: break;
    }
    CollisionIff::exitForm(iff);
}

// versions 0..3: PRTS holds one PRTL chunk per portal (count + vertices), the polygon becomes a scaled triangle fan
void PortalPropertyTemplate::readPortalsFromChunks(Iff &iff, int numberOfPortals)
{
    CollisionIff::enterForm(iff, TAG_PRTS);
    m_portalGeometryList.reserve(static_cast<size_t>(numberOfPortals > 0 ? numberOfPortals : 0));
    m_portalOwnersList.resize(static_cast<size_t>(numberOfPortals > 0 ? numberOfPortals : 0));
    for (int i = 0; i < numberOfPortals; ++i)
    {
        CollisionIff::enterChunk(iff, TAG_PRTL);
        std::vector<Vector> vertexList;
        const int numberOfVertices = iff.read_int32();
        vertexList.reserve(static_cast<size_t>(numberOfVertices > 0 ? numberOfVertices : 0));
        for (int j = 0; j < numberOfVertices; ++j)
            vertexList.push_back(CollisionIff::readFloatVector(iff));
        std::unique_ptr<IndexedTriangleList> geometry(createPortalGeometry(vertexList));
        scalePortalVertices(*geometry);
        m_portalGeometryList.push_back(std::move(geometry));
        CollisionIff::exitChunk(iff);
    }
    CollisionIff::exitForm(iff);
}

void PortalPropertyTemplate::readCells(Iff &iff, int numberOfCells)
{
    CollisionIff::enterForm(iff, TAG_CELS);
    m_cellList.reserve(static_cast<size_t>(numberOfCells > 0 ? numberOfCells : 0));
    for (int j = 0; j < numberOfCells; ++j)
    {
        m_cellList.push_back(std::unique_ptr<Cell>(new Cell(*this, j, iff)));
        if (j > 0)
        {
            const char *cellName = m_cellList.back()->getName();
            if (cellName)
                m_cellNameList.push_back(cellName);
        }
    }
    CollisionIff::exitForm(iff);
}

// the optional PGRF building path graph (v2..v4), read after CELS: with the path graph factory (FloorManager::getPathGraphFactory) the graph is built from
// the form and attached; without one the whole form is skipped (enterForm without a tag + exitForm skipping the children).
void PortalPropertyTemplate::readOptionalPathGraph(Iff &iff)
{
    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_PGRF)
    {
        BaseClass *pathGraph = nullptr;
        if (ObjectExternals::hooks().createPathGraph(iff, pathGraph))
        {
            attachBuildingPathGraph(pathGraph);
        }
        else
        {
            ++s_skippedPathGraphForms;
            CollisionIff::goForward(iff);
        }
    }
}

void PortalPropertyTemplate::setExpandBuildingGraphHook(ExpandBuildingGraphHookFunction hook) { s_expandBuildingGraphHook = hook; }

void PortalPropertyTemplate::attachBuildingPathGraph(BaseClass *pathGraph)
{
    if (!s_expandBuildingGraphHook)
    {
        if (m_pathGraph != pathGraph)
        {
            if (m_pathGraph)
                ObjectExternals::hooks().destroyPathGraph(m_pathGraph);
            m_pathGraph = pathGraph;
        }
    }
    else
    {
        if (m_pathGraph)
            ObjectExternals::hooks().destroyPathGraph(m_pathGraph);
        m_pathGraph = s_expandBuildingGraphHook(*this, pathGraph);
        if (pathGraph)
            ObjectExternals::hooks().destroyPathGraph(pathGraph);
    }
}

// DATA { portals, cells }, PRTS, CELS; no CRC
void PortalPropertyTemplate::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    const int numberOfCells = iff.read_int32();
    CollisionIff::exitChunk(iff);
    readPortalsFromChunks(iff, numberOfPortals);
    readCells(iff, numberOfCells);
    CollisionIff::exitForm(iff);
}

// adds the CRC chunk
void PortalPropertyTemplate::load_0001(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0001);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    const int numberOfCells = iff.read_int32();
    CollisionIff::exitChunk(iff);
    readPortalsFromChunks(iff, numberOfPortals);
    readCells(iff, numberOfCells);
    CollisionIff::enterChunk(iff, TAG_CRC);
    m_crc = iff.read_int32();
    CollisionIff::exitChunk(iff);
    CollisionIff::exitForm(iff);
}

// adds the optional path graph; version 2 files have their passable flags flipped
void PortalPropertyTemplate::load_0002(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0002);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    const int numberOfCells = iff.read_int32();
    CollisionIff::exitChunk(iff);
    readPortalsFromChunks(iff, numberOfPortals);
    readCells(iff, numberOfCells);
    readOptionalPathGraph(iff);
    CollisionIff::enterChunk(iff, TAG_CRC);
    m_crc = iff.read_int32();
    CollisionIff::exitChunk(iff);
    CollisionIff::exitForm(iff);

    for (size_t i = 0; i < m_cellList.size(); ++i)
    {
        const PortalPropertyTemplateCell::PortalPropertyTemplateCellPortalList *portals = m_cellList[i]->getPortalList();
        for (size_t j = 0; j < portals->size(); ++j)
            (*portals)[j]->flipPassable();
    }
}

// as version 2 without the flip
void PortalPropertyTemplate::load_0003(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0003);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    const int numberOfCells = iff.read_int32();
    CollisionIff::exitChunk(iff);
    readPortalsFromChunks(iff, numberOfPortals);
    readCells(iff, numberOfCells);
    readOptionalPathGraph(iff);
    CollisionIff::enterChunk(iff, TAG_CRC);
    m_crc = iff.read_int32();
    CollisionIff::exitChunk(iff);
    CollisionIff::exitForm(iff);
}

// the portal polygons are stored as FORM IDTL (IndexedTriangleList) instead of PRTL chunks
void PortalPropertyTemplate::load_0004(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0004);
    CollisionIff::enterChunk(iff, TAG_DATA);
    const int numberOfPortals = iff.read_int32();
    const int numberOfCells = iff.read_int32();
    CollisionIff::exitChunk(iff);

    CollisionIff::enterForm(iff, TAG_PRTS);
    m_portalGeometryList.reserve(static_cast<size_t>(numberOfPortals > 0 ? numberOfPortals : 0));
    m_portalOwnersList.resize(static_cast<size_t>(numberOfPortals > 0 ? numberOfPortals : 0));
    for (int i = 0; i < numberOfPortals; ++i)
    {
        std::unique_ptr<IndexedTriangleList> geometry(new IndexedTriangleList);
        geometry->load(iff);
        scalePortalVertices(*geometry);
        m_portalGeometryList.push_back(std::move(geometry));
    }
    CollisionIff::exitForm(iff);

    readCells(iff, numberOfCells);
    readOptionalPathGraph(iff);
    CollisionIff::enterChunk(iff, TAG_CRC);
    m_crc = iff.read_int32();
    CollisionIff::exitChunk(iff);
    CollisionIff::exitForm(iff);
}

// the data-defined ejection point of this pob, else the first door of the exterior cell moved 5m forward
Transform PortalPropertyTemplate::getEjectionLocationTransform() const
{
    const std::map<PersistentCrcString, Transform>::const_iterator it = s_ejectionTransformMap.find(m_name);
    if (it != s_ejectionTransformMap.end())
        return it->second;

    const PortalPropertyTemplateCell::PortalPropertyTemplateCellPortalList *portals = m_cellList[0]->getPortalList();
    Transform result = (*portals)[0]->getDoorTransform(false);
    result.move_l(Vector(0.0f, 0.0f, 5.0f));
    return result;
}

// the edges of every triangle of every portal that touches the exterior cell (cell 0), as line segment pairs
void PortalPropertyTemplate::buildRadarPortalGeometry()
{
    for (size_t i = 0; i < m_portalOwnersList.size(); ++i)
    {
        const PortalOwners &owners = m_portalOwnersList[i];
        if (owners.owners[0].cell != 0 && owners.owners[1].cell != 0)
            continue;
        const IndexedTriangleList *geometry = getPortalGeometry(static_cast<int>(i));
        const std::vector<Vector> &vertices = geometry->getVertices();
        const std::vector<int32_t> &indices = geometry->getIndices();
        const size_t numberOfFaces = indices.size() / 3;
        if (!m_radarPortalGeometry)
            m_radarPortalGeometry.reset(new VertexList);
        size_t index = 0;
        for (size_t face = 0; face < numberOfFaces; ++face)
        {
            const Vector &v0 = vertices[static_cast<size_t>(indices[index++])];
            const Vector &v1 = vertices[static_cast<size_t>(indices[index++])];
            const Vector &v2 = vertices[static_cast<size_t>(indices[index++])];
            m_radarPortalGeometry->push_back(v0);
            m_radarPortalGeometry->push_back(v1);
            m_radarPortalGeometry->push_back(v1);
            m_radarPortalGeometry->push_back(v2);
            m_radarPortalGeometry->push_back(v2);
            m_radarPortalGeometry->push_back(v0);
        }
    }
}
