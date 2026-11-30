// PortalPropertyTemplate.h -- the immutable description of a building interior loaded from a .pob file (FORM PRTO), with its cells, cell
// portals, lights and the shared portal geometry.
//
#ifndef SWG_SHARED_OBJECT_PORTALPROPERTYTEMPLATE_H
#define SWG_SHARED_OBJECT_PORTALPROPERTYTEMPLATE_H

#include "Colors.h"
#include "CrcStrings.h"
#include "IndexedTriangleList.h"
#include "Plane.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class AppearanceTemplate;
class BaseClass;
class Extent;
class FloorMesh;
class Iff;
class CellProperty;
class Object;
class Portal;
class PortalPropertyTemplate;

class PortalPropertyTemplateCellPortal
{
public:
    PortalPropertyTemplateCellPortal(const PortalPropertyTemplate &portalPropertyTemplate, int cellIndex, int cellPortalIndex, Iff &iff);
    ~PortalPropertyTemplateCellPortal();

    Transform getDoorTransform(bool useDoorHardpoint = true) const;
    void flipPassable() { m_passable = !m_passable; }
    void preloadAssets() const;
    void garbageCollect() const;

    bool isDisabled() const { return m_disabled; }
    bool isPassable() const { return m_passable; }
    bool isGeometryWindingClockwise() const { return m_geometryWindingClockwise; }
    const IndexedTriangleList *getPortalGeometry() const { return m_portalGeometry; }
    const char *getDoorStyle() const { return m_doorStyle.empty() ? nullptr : m_doorStyle.c_str(); }
    bool hasDoorHardpoint() const { return m_hasDoorHardpoint; }
    const Transform &getDoorHardpoint() const { return m_doorHardpoint; }
    const Plane &getPlane() const { return m_plane; }

private:
    PortalPropertyTemplateCellPortal(const PortalPropertyTemplateCellPortal &);
    PortalPropertyTemplateCellPortal &operator=(const PortalPropertyTemplateCellPortal &);

    void load(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff);
    void load_0001(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff);
    void load_0002(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff);
    void load_0003(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff);
    void load_0004(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff);
    void load_0005(const PortalPropertyTemplate &t, int cellIndex, int cellPortalIndex, Iff &iff);
    void computePlaneEquation();

    bool m_disabled;
    bool m_passable;
    bool m_geometryWindingClockwise;
    const IndexedTriangleList *m_portalGeometry;   // owned by the PortalPropertyTemplate
    std::string m_doorStyle;
    mutable std::vector<const AppearanceTemplate *> *m_preloadManager;   // +0x50; Portal::preloadDoorStyle fills it, garbageCollect releases it
    bool m_hasDoorHardpoint;
    Transform m_doorHardpoint;
    Plane m_plane;
};

struct PortalPropertyTemplateCellLight
{
    enum Type { T_ambient, T_parallel, T_point };

    Type type;                 // read as one byte
    VectorArgb diffuseColor;
    VectorArgb specularColor;
    Transform transform;
    float constantAttenuation;
    float linearAttenuation;
    float quadraticAttenuation;
};

class PortalPropertyTemplateCell
{
public:
    typedef PortalPropertyTemplateCellLight Light;
    typedef std::vector<Light> LightList;
    typedef std::vector<PortalPropertyTemplateCellPortal *> PortalPropertyTemplateCellPortalList;

    PortalPropertyTemplateCell(const PortalPropertyTemplate &portalPropertyTemplate, int cellIndex, Iff &iff);
    ~PortalPropertyTemplateCell();

    const char *getName() const { return m_hasName ? m_name.c_str() : nullptr; }
    const char *getAppearanceName() const { return m_hasAppearanceName ? m_appearanceName.c_str() : nullptr; }
    const char *getFloorName() const { return m_hasFloorName ? m_floorName.c_str() : nullptr; }
    const FloorMesh *getFloorMesh() const;
    bool canSeeParentCell() const { return m_canSeeParentCell; }
    const LightList *getLightList() const { return m_lightList.get(); }
    const Extent *getCollisionExtent() const { return m_collisionExtent.get(); }
    const PortalPropertyTemplateCellPortalList *getPortalList() const { return &m_portalList; }
    // one runtime Portal per cell portal, owned by the caller (CellProperty); the portals refer to parentCell and relativeToObject
    std::vector<Portal *> *createPortalList(CellProperty *parentCell, Object *relativeToObject) const;
    void preloadAssets() const;
    void garbageCollect() const;

private:
    PortalPropertyTemplateCell(const PortalPropertyTemplateCell &);
    PortalPropertyTemplateCell &operator=(const PortalPropertyTemplateCell &);

    void load(const PortalPropertyTemplate &t, int cellIndex, Iff &iff);
    void load_0001(const PortalPropertyTemplate &t, int cellIndex, Iff &iff);
    void load_0002(const PortalPropertyTemplate &t, int cellIndex, Iff &iff);
    void load_0003(const PortalPropertyTemplate &t, int cellIndex, Iff &iff);
    void load_0004(const PortalPropertyTemplate &t, int cellIndex, Iff &iff);
    void load_0005(const PortalPropertyTemplate &t, int cellIndex, Iff &iff);
    void readLights(Iff &iff);   // the LGHT chunk shared by versions 3..5
    void readPortals(const PortalPropertyTemplate &t, int cellIndex, int count, Iff &iff);

    // the binary stores char * (NULL = absent); the has* flags keep that distinction
    std::string m_name;            bool m_hasName;
    std::string m_appearanceName;  bool m_hasAppearanceName;
    std::string m_floorName;       bool m_hasFloorName;
    mutable const FloorMesh *m_floorMesh;
    bool m_canSeeParentCell;
    std::unique_ptr<LightList> m_lightList;
    PortalPropertyTemplateCellPortalList m_portalList;
    std::unique_ptr<Extent> m_collisionExtent;
    mutable const AppearanceTemplate *m_preloadAppearanceTemplate;
};

class PortalPropertyTemplate
{
public:
    struct PortalOwners
    {
        struct Owner { int cell; int portal; Owner() : cell(-1), portal(-1) {} };   // default-initialised by the fill
        Owner owners[2];                                                              // [0] counter-clockwise owner, [1] clockwise owner
    };

    typedef PortalPropertyTemplateCell Cell;
    typedef std::vector<Vector> VertexList;
    typedef std::vector<PortalOwners> PortalOwnersList;

    // Loads the ejection point data table when a file name is given; Fatal when already installed.
    static void install(const char *pobEjectionTransformFilename);
    static void remove();   // exit-chain callback: clears the ejection map
    static bool isInstalled();
    // reads FORM PRTO/<version>/CRC without loading the template; false when the form is not a portal layout with a CRC.
    static bool extractPortalLayoutCrc(const char *fileName, uint32_t &portalLayoutCrc);
    // the same on already opened data (the file lookup is the only difference)
    static bool extractPortalLayoutCrc(Iff &iff, uint32_t &portalLayoutCrc);

    PortalPropertyTemplate(const CrcString &name, Iff &iff);   // the original opens Iff(name) itself; here the data is passed in
    ~PortalPropertyTemplate();

    void fetch() const { ++m_referenceCount; }
    void release() const;
    void preloadAssets() const;
    void garbageCollect() const;

    const CrcString &getCrcString() const { return m_name; }
    const CrcString &getShortName() const { return m_shortName; }
    int getCrc() const { return m_crc; }
    int getNumberOfCells() const { return static_cast<int>(m_cellList.size()); }
    const std::vector<const char *> &getCellNames() const { return m_cellNameList; }
    const Cell &getCell(int cellIndex) const { return *m_cellList[static_cast<size_t>(cellIndex)]; }
    const IndexedTriangleList *getPortalGeometry(int portalIndex) const { return m_portalGeometryList[static_cast<size_t>(portalIndex)].get(); }
    // records the (cell, portal) pair as the owner for the winding, returns the geometry
    const IndexedTriangleList *getPortalGeometry(int portalIndex, int cell, int cellPortalIndex, bool clockwise) const;
    const PortalOwnersList &getPortalOwnersList() const { return m_portalOwnersList; }
    int getNumberOfPortals() const { return static_cast<int>(m_portalGeometryList.size()); }

    const char *getExteriorAppearanceName() const { return m_cellList[0]->getAppearanceName(); }
    const char *getExteriorFloorName() const { return m_cellList[0]->getFloorName(); }
    Transform getEjectionLocationTransform() const;
    const VertexList *getRadarPortalGeometry() const { return m_radarPortalGeometry.get(); }

    // The building path graph (+0x38): the PGRF form of the portal layout, built by the factory FloorManager::getPathGraphFactory returns - bound
    // through ObjectExternals::Hooks::createPathGraph.  With no factory the original skips the form (and so does this reconstruction): number of PGRF forms
    // skipped so far (test support).
    static int skippedPathGraphForms();
    // SetupSharedPathfinding::install sets here; given the template and the graph read from the file it answers the graph to keep
    typedef BaseClass *(*ExpandBuildingGraphHookFunction)(const PortalPropertyTemplate &portalPropertyTemplate, BaseClass *buildingGraph);
    static void setExpandBuildingGraphHook(ExpandBuildingGraphHookFunction hook);
    // without a hook the graph is kept as it is; with one the hook's answer is kept and the graph it was given is destroyed
    void attachBuildingPathGraph(BaseClass *pathGraph);
    const BaseClass *getBuildingPathGraph() const { return m_pathGraph; }
    BaseClass *getBuildingPathGraph() { return m_pathGraph; }

private:
    PortalPropertyTemplate(const PortalPropertyTemplate &);
    PortalPropertyTemplate &operator=(const PortalPropertyTemplate &);

    void load(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void load_0004(Iff &iff);
    void readPortalsFromChunks(Iff &iff, int numberOfPortals);   // PRTS with PRTL chunks (versions 0..3)
    void readCells(Iff &iff, int numberOfCells);                 // CELS
    void readOptionalPathGraph(Iff &iff);                        // v2..v4 (the PGRF form after CELS)
    void buildRadarPortalGeometry();

    mutable int m_referenceCount;
    PersistentCrcString m_name;
    PersistentCrcString m_shortName;
    std::vector<std::unique_ptr<IndexedTriangleList>> m_portalGeometryList;
    mutable PortalOwnersList m_portalOwnersList;
    std::vector<std::unique_ptr<Cell>> m_cellList;
    std::vector<const char *> m_cellNameList;
    int m_crc;
    std::unique_ptr<VertexList> m_radarPortalGeometry;
    BaseClass *m_pathGraph;   // +0x38
};

#endif
