// snapshot_unit_test -- behaviour of the clientGame WorldSnapshot (src/client/game/snapshot) with hand derived expectations, on synthetic snapshots and buildout tables,
// driven through the recording engine (tests/snapshot/SnapshotTestSupport.h).  The expectations describe the behaviour of the original:
//   * load: a scene that is loaded already is only reset; every root node of the .ws goes into the sphere tree; the preload stops after one second
//   * buildout: ids are -30000 * (area row + 1) + n over the rows whose template exists, a CCLT row is a cell of the current SBOT building, an object in cell k is a
//     child of the k-th cell, objects outside a cell are moved by the area offset (x1, z1)
//   * createObject: already exists / orphaned at the origin / pob crc / close to the origin refusals, the order of the creation sequence, cells have no children
//   * update: the query sphere has radius 1, new nodes are created, nodes that leave are only deleted when their distance^2 reaches radius^2 + 128 (the distance is
//     never computed by update itself), budgets, the cells that are visible get the contents of their node
//   * removeObject / isClientCached / loadIfClientCached / detailLevelChanged / unload / install / remove
// Each scenario loads its own scene name: the original never forgets the name of the scene it loaded last, so loading it again only resets.
#include "ConfigFile.h"
#include "CrcString.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "DebugFlags.h"
#include "Fatal.h"
#include "IffSource.h"
#include "IffWriter.h"
#include "LocalMachineOptionManager.h"
#include "MemoryBlockManager.h"
#include "NetworkId.h"
#include "PerThreadData.h"
#include "SetupSharedUtility.h"
#include "SnapshotTestSupport.h"
#include "TestSupport.h"
#include "Transform.h"
#include "WorldSnapshot.h"
#include "WorldSnapshotReaderWriter.h"

#include <algorithm>
#include <cmath>
#include <exception>

#undef CHECK
#define CHECK(cond) do { if (cond) ++g_pass; else { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

using namespace snaptest;
using namespace iffw;
typedef WorldSnapshotReaderWriter::Node Node;

namespace
{
    LayeredProvider *g_provider = nullptr;
    int g_sceneCounter = 0;

    struct NodeSpec
    {
        int id, containedBy;
        const char *templateName;
        int cellIndex;
        float x, y, z, radius;
        uint32_t portalCrc;
    };

    uint32_t crcOf(const char *name) { return CrcString::rawCrc(name); }

    // writes a .ws file with these nodes (parents have to come before their children) and returns the scene name
    std::string putSnapshot(const std::vector<NodeSpec> &nodes, const char *sceneName = nullptr)
    {
        const std::string scene = sceneName ? sceneName : "scene" + std::to_string(++g_sceneCounter);
        WorldSnapshotReaderWriter source;
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const NodeSpec &n = nodes[i];
            Transform t;
            t.setPosition_p(n.x, n.y, n.z);
            source.addObject(n.id, n.containedBy, ConstCharCrcString(n.templateName, crcOf(n.templateName)), n.cellIndex, t, n.radius, n.portalCrc);
        }
        IffWriter writer;
        source.save(writer);
        g_provider->files["snapshot/" + scene + ".ws"] = std::string(writer.data().begin(), writer.data().end());
        return scene;
    }

    void addTemplates(RecordingEngine &e, const std::vector<NodeSpec> &nodes)
    {
        for (size_t i = 0; i < nodes.size(); ++i)
            if (!e.templateByName(nodes[i].templateName))
                e.addTemplate(nodes[i].templateName, crcOf(nodes[i].templateName));
    }

    void resetSnapshot(RecordingEngine &e)
    {
        WorldSnapshot::setEngine(&e);
        WorldSnapshot::unload();
        WorldSnapshot::setLimits(16.0f, 1000, 1000);
        WorldSnapshot::setEnvironment(false, false, true);
        WorldSnapshot::resetCounters();
        WorldSnapshot::setDetailLevelBias(0.0f);
        e.preload = true;
    }

    int countLog(const RecordingEngine &e, const char *prefix)
    {
        int n = 0;
        for (size_t i = 0; i < e.log.size(); ++i)
            if (e.log[i].compare(0, std::strlen(prefix), prefix) == 0)
                ++n;
        return n;
    }

    size_t logIndex(const RecordingEngine &e, const std::string &line)
    {
        const std::vector<std::string>::const_iterator i = std::find(e.log.begin(), e.log.end(), line);
        return i == e.log.end() ? static_cast<size_t>(-1) : static_cast<size_t>(i - e.log.begin());
    }
    bool logContains(const RecordingEngine &e, const std::string &line) { return logIndex(e, line) != static_cast<size_t>(-1); }

    const Node *nodeOf(int id) { return WorldSnapshot::getReader().find(id); }
    Vector pos(float x, float y, float z) { return Vector(x, y, z); }
    bool inLoaded(const Node *n)
    {
        const WorldSnapshot::NodeList &l = WorldSnapshot::getLoadedList();
        return std::find(l.begin(), l.end(), n) != l.end();
    }
    const CellProperty *asCell(const FakeCell &c) { return reinterpret_cast<const CellProperty *>(&c); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
static void testInstall()
{
    std::printf("-- install / remove\n");
    ConfigFile cfg;
    CHECK(cfg.loadString("[ClientGame/WorldSnapshot]\nupdateDistance=2\nmaximumNumberOfCreatesPerFrame=7\nmaximumNumberOfDeletesPerFrame=9\n"
                         "[ClientGame]\nworldSnapshotIgnorePobChanges=1\npreloadWorldSnapshot=0\n", ".", "unit"));
    WorldSnapshot::install(&cfg);
    CHECK(WorldSnapshot::isInstalled());
    CHECK(WorldSnapshot::getUpdateDistanceSquared() == 4.0f && WorldSnapshot::getMaximumNumberOfCreatesPerFrame() == 7 && WorldSnapshot::getMaximumNumberOfDeletesPerFrame() == 9);
    CHECK(WorldSnapshot::getIgnorePobChangesSwitch() && !WorldSnapshot::getPreloadWorldSnapshotSwitch());
    const char *flags[] = { "logWorldSnapshotCreates", "reportWorldSnapshotCreates", "vtuneWorldSnapshotCreates", "debugReport", "logUpdate", "preloadSomeAssetsLogs" };
    for (size_t i = 0; i < sizeof(flags) / sizeof(flags[0]); ++i)
        CHECK(DebugFlags::findFlag("ClientGame/WorldSnapshot", flags[i]) != nullptr);
    WorldSnapshot::remove();
    for (size_t i = 0; i < sizeof(flags) / sizeof(flags[0]); ++i)
        CHECK(DebugFlags::findFlag("ClientGame/WorldSnapshot", flags[i]) == nullptr);
    CHECK(!WorldSnapshot::isInstalled());

    // without a config the defaults of the original apply (4 m, 1000 / 1000)
    WorldSnapshot::install(nullptr);
    WorldSnapshot::setEnvironment(false, false, true);
    CHECK(WorldSnapshot::getUpdateDistanceSquared() == 16.0f && WorldSnapshot::getMaximumNumberOfCreatesPerFrame() == 7 /* unchanged by a null config */);
    WorldSnapshot::setLimits(16.0f, 1000, 1000);
    CHECK(WorldSnapshot::getMaximumNumberOfCreatesPerFrame() == 1000 && WorldSnapshot::getMaximumNumberOfDeletesPerFrame() == 1000);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
static void testLoadAndPreload()
{
    std::printf("-- load / preload\n");
    RecordingEngine e;
    const std::vector<NodeSpec> nodes = {
        { 1, 0, "object/tree/a.iff", 0, 100.0f, 0.0f, 100.0f, 10.0f, 0 },
        { 2, 0, "object/tree/b.iff", 0, 300.0f, 0.0f, 100.0f, 10.0f, 0 },
        { 3, 0, "object/tree/a.iff", 0, 500.0f, 0.0f, 100.0f, 10.0f, 0 },
        { 4, 0, "object/rock/c.iff", 0, 700.0f, 0.0f, 100.0f, 10.0f, 0 },
    };
    addTemplates(e, nodes);
    resetSnapshot(e);

    // the preload of load(): the three distinct templates, in the order of the template name list
    const std::string s1 = putSnapshot(nodes);
    WorldSnapshot::load(s1.c_str());
    CHECK(WorldSnapshot::getReader().getNumberOfNodes() == 4);
    CHECK(WorldSnapshot::getReader().getNumberOfObjectTemplateNames() == 3);
    CHECK(WorldSnapshot::getSceneName() == s1);
    CHECK(WorldSnapshot::getSphereTree().getObjectCount() == 4);
    for (int i = 0; i < 4; ++i)
        CHECK(WorldSnapshot::getReader().getNode(i)->getSpatialSubdivisionHandle() != nullptr);
    CHECK(WorldSnapshot::getNumberOfPreloadedTemplates() == 3);
    CHECK(WorldSnapshot::getLoadingPercent() == 100 && WorldSnapshot::donePreloading());
    CHECK(logContains(e, "fetch object/tree/a.iff -> 1") && logContains(e, "preload object/tree/a.iff"));
    CHECK(logIndex(e, "preload object/tree/a.iff") < logIndex(e, "preload object/tree/b.iff") && logIndex(e, "preload object/tree/b.iff") < logIndex(e, "preload object/rock/c.iff"));
    CHECK(WorldSnapshot::getLoadedList().empty());

    // the same scene again (other case): only reset; nothing is read, preloaded or re-added
    e.log.clear();
    std::string upper = s1;
    for (size_t i = 0; i < upper.size(); ++i)
        upper[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(upper[i])));
    const Node *const firstNode = WorldSnapshot::getReader().getNode(0);
    WorldSnapshot::load(upper.c_str());
    CHECK(WorldSnapshot::getReader().getNumberOfNodes() == 4 && WorldSnapshot::getReader().getNode(0) == firstNode && WorldSnapshot::getNumberOfPreloadedTemplates() == 3);
    CHECK(e.log.empty() && WorldSnapshot::getSceneName() == s1);

    // unload releases the preloaded templates and takes every node out of the tree
    WorldSnapshot::unload();
    CHECK(countLog(e, "release ") == 3);
    CHECK(WorldSnapshot::getNumberOfPreloadedTemplates() == 0 && WorldSnapshot::getReader().getNumberOfNodes() == 0 && WorldSnapshot::getSphereTree().getObjectCount() == 0);

    // a scene that does not exist: no nodes, the preload is a no-op that is done
    WorldSnapshot::load("no_such_scene");
    CHECK(WorldSnapshot::getReader().getNumberOfNodes() == 0 && WorldSnapshot::donePreloading() && WorldSnapshot::getLoadingPercent() == 100);

    // the stopwatch: the first check reads 0.0 s (preload one template), the second 1.0 s, which is not below one second: the loop stops
    const std::string s2 = putSnapshot(nodes);
    e.log.clear();
    e.splitSequence = { 0.0f, 1.0f };
    e.splitIndex = 0;
    WorldSnapshot::load(s2.c_str());
    CHECK(WorldSnapshot::getNumberOfPreloadedTemplates() == 1);
    CHECK(WorldSnapshot::getLoadingPercent() == 33 && !WorldSnapshot::donePreloading());
    e.splitSequence.clear();
    e.splitTime = 0.0f;
    WorldSnapshot::preloadSomeAssets();
    CHECK(WorldSnapshot::getNumberOfPreloadedTemplates() == 3 && WorldSnapshot::getLoadingPercent() == 100 && WorldSnapshot::donePreloading());

    // a template that does not load is counted as preloaded work but not kept
    e.templateByName("object/tree/b.iff")->loadable = false;
    const std::string s3 = putSnapshot(nodes);
    WorldSnapshot::load(s3.c_str());
    CHECK(WorldSnapshot::getNumberOfPreloadedTemplates() == 2 && WorldSnapshot::donePreloading());
    e.templateByName("object/tree/b.iff")->loadable = true;

    // preloadWorldSnapshot off: nothing is preloaded, the progress reads 100 % and done
    e.preload = false;
    e.log.clear();
    const std::string s4 = putSnapshot(nodes);
    WorldSnapshot::load(s4.c_str());
    CHECK(WorldSnapshot::getNumberOfPreloadedTemplates() == 0 && WorldSnapshot::getLoadingPercent() == 100 && WorldSnapshot::donePreloading());
    CHECK(countLog(e, "fetch ") == 0);
    WorldSnapshot::unload();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
static void putDataTable(const char *name, const std::vector<std::string> &cols, const std::vector<int> &types, const std::string &rows, int rowCount)
{
    std::string colsP;
    le32(colsP, static_cast<uint32_t>(cols.size()));
    for (size_t i = 0; i < cols.size(); ++i)
        cstr(colsP, cols[i]);
    std::string typeP;
    for (size_t i = 0; i < types.size(); ++i)
        le32(typeP, static_cast<uint32_t>(types[i]));
    std::string rowsP;
    le32(rowsP, static_cast<uint32_t>(rowCount));
    rowsP += rows;
    g_provider->files[name] = form("DTII", form("0000", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
}

static void testBuildout()
{
    std::printf("-- buildout tables\n");
    RecordingEngine e;
    const uint32_t buildingCrc = 0x1001, cellCrc = 0x1002, staticCrc = 0x1003;
    e.addTemplate("object/building/test_b.iff", buildingCrc, 0x53424f54);
    e.addTemplate("object/cell/shared_cell.iff", cellCrc, 0x43434c54);
    e.addTemplate("object/static/test_s.iff", staticCrc);
    e.addTemplate("object/static/in_ws.iff", 0);
    resetSnapshot(e);

    // a snapshot with one tree, an areas table with four areas (the second file is missing, the third name is empty), the buildouts of the first and the last
    putSnapshot({ { 7, 0, "object/static/in_ws.iff", 0, 50.0f, 0.0f, 60.0f, 5.0f, 0 } }, "bscene");
    {
        std::string rows;
        auto row = [&](const char *area, float x1, float z1) { cstr(rows, area); lef(rows, x1); lef(rows, z1); };
        row("a", 100.0f, 200.0f);
        row("gone", 5.0f, 6.0f);
        row("", 7.0f, 8.0f);
        row("c", 1000.0f, 2000.0f);
        putDataTable("datatables/buildout/areas_bscene.iff", { "area", "x1", "z1" }, { 2, 1, 1 }, rows, 4);
    }
    const std::vector<std::string> cols = { "shared_template_crc", "cell_index", "px", "py", "pz", "qw", "qx", "qy", "qz", "radius", "portal_layout_crc" };
    const std::vector<int> types = { 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0 };
    auto row = [&](std::string &rows, uint32_t crc, int cell, float px, float py, float pz, float radius, uint32_t portalCrc) {
        le32(rows, crc); le32(rows, static_cast<uint32_t>(cell));
        lef(rows, px); lef(rows, py); lef(rows, pz);
        lef(rows, 1.0f); lef(rows, 0.0f); lef(rows, 0.0f); lef(rows, 0.0f);
        lef(rows, radius); le32(rows, portalCrc);
    };
    {
        std::string rows;
        row(rows, buildingCrc, 0, 10.0f, 5.0f, 20.0f, 50.0f, 0xAAAA);   // -29999  the building
        row(rows, cellCrc, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0);               // -29998  cell 1
        row(rows, cellCrc, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0);               // -29997  cell 2
        row(rows, staticCrc, 1, 1.0f, 2.0f, 3.0f, 2.0f, 0);             // -29996  in cell 1
        row(rows, staticCrc, 2, 4.0f, 5.0f, 6.0f, 2.0f, 0);             // -29995  in cell 2
        row(rows, staticCrc, 0, 30.0f, 0.0f, 40.0f, 3.0f, 0);           // -29994  outside
        row(rows, 0x9999, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0);                //         unknown template: skipped, takes no id
        row(rows, staticCrc, 1, 7.0f, 8.0f, 9.0f, 2.0f, 0);             // -29993  in cell 1
        putDataTable("datatables/buildout/bscene/a.iff", cols, types, rows, 8);
    }
    {
        std::string rows;
        row(rows, staticCrc, 0, 1.0f, 2.0f, 3.0f, 4.0f, 0);             // area row 3: base -120000
        putDataTable("datatables/buildout/bscene/c.iff", cols, types, rows, 1);
    }

    WorldSnapshot::load("bscene");
    WorldSnapshotReaderWriter &r = WorldSnapshot::getReader();
    CHECK(r.getNumberOfNodes() == 4);              // the snapshot tree, the building, the object outside, the object of area c
    CHECK(r.getTotalNumberOfNodes() == 9);         // + 2 cells + 3 objects in cells
    const Node *tree = nodeOf(7), *building = nodeOf(-29999), *cell1 = nodeOf(-29998), *cell2 = nodeOf(-29997), *o1 = nodeOf(-29996), *o2 = nodeOf(-29995),
               *outside = nodeOf(-29994), *o3 = nodeOf(-29993), *far = nodeOf(-119999);
    CHECK(tree && building && cell1 && cell2 && o1 && o2 && outside && o3 && far);
    if (tree && building && cell1 && cell2 && o1 && o2 && outside && o3 && far)
    {
        CHECK(nodeOf(-29992) == nullptr && nodeOf(-59999) == nullptr && nodeOf(-89999) == nullptr);
        CHECK(building->getContainedByNetworkIdInt() == 0 && building->getPortalLayoutCrc() == 0xAAAA && building->getCellIndex() == 0 && building->getRadius() == 50.0f);
        CHECK(building->getTransform_p().getPosition_p().x == 110.0f && building->getTransform_p().getPosition_p().y == 5.0f && building->getTransform_p().getPosition_p().z == 220.0f);
        CHECK(cell1->getContainedByNetworkIdInt() == -29999 && cell2->getContainedByNetworkIdInt() == -29999 && cell1->getParent() == building && cell2->getParent() == building);
        CHECK(cell1->getPortalLayoutCrc() == 0 && cell1->getCellIndex() == 0);
        CHECK(o1->getContainedByNetworkIdInt() == -29998 && o1->getCellIndex() == 1 && o1->getParent() == cell1);
        CHECK(o2->getContainedByNetworkIdInt() == -29997 && o2->getCellIndex() == 2 && o2->getParent() == cell2);
        CHECK(o3->getContainedByNetworkIdInt() == -29998 && o3->getParent() == cell1);
        CHECK(o1->getTransform_p().getPosition_p().x == 1.0f && o1->getTransform_p().getPosition_p().y == 2.0f && o1->getTransform_p().getPosition_p().z == 3.0f);   // no area offset in cells
        CHECK(outside->getContainedByNetworkIdInt() == 0 && outside->getTransform_p().getPosition_p().x == 130.0f && outside->getTransform_p().getPosition_p().z == 240.0f);
        CHECK(far->getTransform_p().getPosition_p().x == 1001.0f && far->getTransform_p().getPosition_p().y == 2.0f && far->getTransform_p().getPosition_p().z == 2003.0f);
        CHECK(std::strcmp(r.getObjectTemplateName(building->getObjectTemplateNameIndex()), "object/building/test_b.iff") == 0);
        // the identity rotation of (w, x, y, z) = (1, 0, 0, 0)
        CHECK(building->getTransform_p().matrix[0][0] == 1.0f && building->getTransform_p().matrix[1][1] == 1.0f && building->getTransform_p().matrix[2][2] == 1.0f);
        // every ROOT node is in the sphere tree (the children are not)
        CHECK(WorldSnapshot::getSphereTree().getObjectCount() == 4);
        CHECK(building->getSpatialSubdivisionHandle() && !cell1->getSpatialSubdivisionHandle() && !o1->getSpatialSubdivisionHandle());
    }
    CHECK(logContains(e, "lookUp 00001001 -> object/building/test_b.iff"));
    WorldSnapshot::unload();

    // a cell index beyond the cells of the building is fatal
    {
        std::string rows;
        row(rows, buildingCrc, 0, 10.0f, 5.0f, 20.0f, 50.0f, 0xAAAA);
        row(rows, staticCrc, 1, 1.0f, 2.0f, 3.0f, 2.0f, 0);
        putDataTable("datatables/buildout/bad/a.iff", cols, types, rows, 2);
        putSnapshot({}, "bscene2");
        std::string areas;
        cstr(areas, "a"); lef(areas, 0.0f); lef(areas, 0.0f);
        putDataTable("datatables/buildout/areas_bscene2.iff", { "area", "x1", "z1" }, { 2, 1, 1 }, areas, 1);
        g_provider->files["datatables/buildout/bscene2/a.iff"] = g_provider->files["datatables/buildout/bad/a.iff"];
        bool fatal = false;
        try { WorldSnapshot::load("bscene2"); } catch (const std::exception &x) { fatal = std::string(x.what()).find("buildout cell index out of range") != std::string::npos; }
        CHECK(fatal);
        WorldSnapshot::unload();
    }

    // the buildout is read only when the .ws loaded
    {
        std::string areas;
        cstr(areas, "a"); lef(areas, 0.0f); lef(areas, 0.0f);
        putDataTable("datatables/buildout/areas_nows.iff", { "area", "x1", "z1" }, { 2, 1, 1 }, areas, 1);
        g_provider->files["datatables/buildout/nows/a.iff"] = g_provider->files["datatables/buildout/bscene/a.iff"];
        WorldSnapshot::load("nows");
        CHECK(WorldSnapshot::getReader().getNumberOfNodes() == 0);
        WorldSnapshot::unload();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
static void testCreateObject()
{
    std::printf("-- createObject\n");
    RecordingEngine e;
    const std::vector<NodeSpec> nodes = {
        { 11, 0, "object/static/ok.iff", 0, 100.0f, 0.0f, 100.0f, 10.0f, 0 },                // a normal object
        { 12, 0, "object/static/origin.iff", 0, 0.0f, 0.0f, 0.0f, 10.0f, 0 },               // at the origin
        { 13, 0, "object/static/near.iff", 0, 6.0f, 0.0f, 8.0f, 10.0f, 0 },                 // 36 + 64 = 100: not below 100
        { 14, 0, "object/static/near2.iff", 0, 6.0f, 0.0f, 7.9f, 10.0f, 0 },                // inside 10 m of the origin
        { 15, 0, "object/building/pob.iff", 0, 200.0f, 0.0f, 200.0f, 30.0f, 0xCAFE },       // a building: pob crc 0xCAFE
        { 16, 15, "object/cell/c.iff", 1, 0.0f, 0.0f, 0.0f, 0.0f, 0 },                      // its cell
        { 17, 16, "object/static/inside.iff", 1, 1.0f, 0.0f, 1.0f, 1.0f, 0 },               // an object in the cell
        { 18, 0, "object/building/pob2.iff", 0, 250.0f, 0.0f, 250.0f, 30.0f, 0xBEEF },      // a building whose pob changed
        { 19, 0, "object/static/missing.iff", 0, 300.0f, 0.0f, 300.0f, 1.0f, 0 },           // a template that does not load
        { 20, 15, "object/static/inside.iff", 0, 1.0f, 0.0f, 2.0f, 1.0f, 0 },               // a second child of the building that is no cell
    };
    addTemplates(e, nodes);
    FakeTemplate &pob = *e.templateByName("object/building/pob.iff");
    pob.hasPortal = true; pob.portalLayoutFile = "appearance/pob.pob"; pob.extractOk = true; pob.portalCrc = 0xCAFE; pob.tag = 0x53424f54;
    FakeTemplate &pob2 = *e.templateByName("object/building/pob2.iff");
    pob2.hasPortal = true; pob2.portalLayoutFile = "appearance/pob2.pob"; pob2.extractOk = true; pob2.portalCrc = 0xBEE0; pob2.tag = 0x53424f54;
    e.templateByName("object/cell/c.iff")->isCell = true;
    e.templateByName("object/static/missing.iff")->loadable = false;
    resetSnapshot(e);
    e.preload = false;
    const std::string scene = putSnapshot(nodes);
    WorldSnapshot::load(scene.c_str());
    e.log.clear();
    WorldSnapshot::CreateErrorCode result = WorldSnapshot::CEC_tooCloseToOrigin;

    // a normal object: the whole sequence, in order
    Object *o = WorldSnapshot::createObject(nodeOf(11), result);
    CHECK(o != nullptr);
    {
        const char *expected[] = { "find 11 -> none", "fetch object/static/ok.iff -> 1", "pobFile object/static/ok.iff", "extract  -> none", "createObject object/static/ok.iff -> #0",
                                   "setClientCached #0", "release object/static/ok.iff", "setTransform #0 100.000 0.000 100.000", "setNetworkId #0 11", "createDefaultController #0",
                                   "addObjectNotifications #0", "beginBaselines #0", "setContainedBy #0 0", "hasPortal #0 -> 0", "dynamicCast #0 -> 0", "portalCrossing #0", "endBaselines #0" };
        const size_t n = sizeof(expected) / sizeof(expected[0]);
        CHECK(e.log.size() == n);
        for (size_t i = 0; i < e.log.size() && i < n; ++i)
            if (e.log[i] != expected[i])
            {
                CHECK(e.log[i] == expected[i]);
                std::printf("   line %zu: got [%s] expected [%s]\n", i, e.log[i].c_str(), expected[i]);
            }
    }
    CHECK(e.world.count(11) == 1 && e.all[0]->clientCached);

    // the same node again: it exists, nothing else happens
    e.log.clear();
    CHECK(WorldSnapshot::createObject(nodeOf(11), result) == nullptr && result == WorldSnapshot::CEC_objectAlreadyExists);
    CHECK(e.log.size() == 1);

    // the origin refusals (top level nodes only)
    CHECK(WorldSnapshot::createObject(nodeOf(12), result) == nullptr && result == WorldSnapshot::CEC_orphanedAtOrigin);
    CHECK(WorldSnapshot::createObject(nodeOf(13), result) != nullptr);
    CHECK(WorldSnapshot::createObject(nodeOf(14), result) == nullptr && result == WorldSnapshot::CEC_tooCloseToOrigin);

    // a template that does not load (the original dereferences the null; this implementation refuses and leaves the code alone)
    result = WorldSnapshot::CEC_orphanedAtOrigin;
    CHECK(WorldSnapshot::createObject(nodeOf(19), result) == nullptr && result == WorldSnapshot::CEC_orphanedAtOrigin);

    // pob crc mismatch: refused, the template is released and no object is made.  The check is skipped only for single player together with ignorePobChanges.
    e.log.clear();
    CHECK(WorldSnapshot::createObject(nodeOf(18), result) == nullptr && result == WorldSnapshot::CEC_mismatchedPobCrc);
    CHECK(logContains(e, "release object/building/pob2.iff") && countLog(e, "createObject") == 0);
    e.singlePlayer = true;
    CHECK(WorldSnapshot::createObject(nodeOf(18), result) == nullptr && result == WorldSnapshot::CEC_mismatchedPobCrc);
    e.singlePlayer = false; e.ignorePob = true;
    CHECK(WorldSnapshot::createObject(nodeOf(18), result) == nullptr && result == WorldSnapshot::CEC_mismatchedPobCrc);
    e.singlePlayer = true;
    e.log.clear();
    CHECK(WorldSnapshot::createObject(nodeOf(18), result) != nullptr && countLog(e, "extract") == 0);
    e.singlePlayer = e.ignorePob = false;

    // a building: its children (the cell, the plain object) are created inside the baselines, the cell has no children and no portal crossing notification
    e.log.clear();
    Object *b = WorldSnapshot::createObject(nodeOf(15), result);
    CHECK(b != nullptr);
    CHECK(e.world.count(15) == 1 && e.world.count(16) == 1 && e.world.count(20) == 1 && e.world.count(17) == 0);   // the object in the cell waits for the cell to become visible
    if (e.world.count(15) && e.world.count(16) && e.world.count(20))
    {
        const std::string bs = std::to_string(e.world[15]->serial);
        const size_t beginB = logIndex(e, "beginBaselines #" + bs);
        const size_t endB = logIndex(e, "endBaselines #" + bs);
        const size_t createCell = logIndex(e, "createObject object/cell/c.iff -> #" + std::to_string(e.world[16]->serial));
        const size_t createPlain = logIndex(e, "createObject object/static/inside.iff -> #" + std::to_string(e.world[20]->serial));
        CHECK(beginB < createCell && createCell < createPlain && createPlain < endB);
        CHECK(countLog(e, "portalCrossing") == 1);          // only the plain child: neither the building (portal property) nor the cell get the notification
        CHECK(e.world[16]->cellIndex == 1 && e.world[16]->containedBy == 15 && e.world[20]->containedBy == 15);
        CHECK(logIndex(e, "dynamicCast #" + std::to_string(e.world[16]->serial) + " -> 1") != static_cast<size_t>(-1));
        // the cell ends its baselines right after its number is set: no children loop
        CHECK(logIndex(e, "endBaselines #" + std::to_string(e.world[16]->serial)) == logIndex(e, "cellSet #" + std::to_string(e.world[16]->serial) + " 1") + 1);
    }
    WorldSnapshot::unload();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
static void testUpdate()
{
    std::printf("-- update\n");
    RecordingEngine e;
    const std::vector<NodeSpec> nodes = {
        { 21, 0, "object/static/a.iff", 0, 100.0f, 0.0f, 100.0f, 10.0f, 0 },
        { 22, 0, "object/static/b.iff", 0, 500.0f, 0.0f, 500.0f, 10.0f, 0 },
        { 23, 0, "object/static/c.iff", 0, 100.0f, 0.0f, 110.0f, 4.0f, 0 },
        { 24, 0, "object/static/d.iff", 0, 100.0f, 0.0f, 100.0f, 6.0f, 0 },
        { 25, 0, "object/static/f.iff", 0, 900.0f, 0.0f, 100.0f, 0.2f, 0 },   // a radius below 0.5 counts as 0.5 in the tree
    };
    addTemplates(e, nodes);
    resetSnapshot(e);
    e.preload = false;
    const std::string scene = putSnapshot(nodes);
    WorldSnapshot::load(scene.c_str());
    CHECK(WorldSnapshot::getSphereTree().getObjectCount() == 5);
    const CellProperty *worldCell = e.getWorldCellProperty();
    FakeCell otherFake = { nullptr, nullptr };
    const CellProperty *otherCell = asCell(otherFake);

    // at (100, 0, 100): a and d (distance 0) are inside the radius 1 query; c is 10 m away with radius 4 (10 is not below 5), b and f are far
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(WorldSnapshot::getQueryList().size() == 2);
    CHECK(e.world.count(21) == 1 && e.world.count(24) == 1 && e.world.count(22) == 0 && e.world.count(23) == 0);
    CHECK(WorldSnapshot::getLoadedList().size() == 2 && WorldSnapshot::getPendingCreateList().size() == 2 && WorldSnapshot::getPendingDeleteList().empty());
    CHECK(nodeOf(21)->isInWorld() && nodeOf(24)->isInWorld() && !nodeOf(22)->isInWorld());
    CHECK(e.world[21]->inWorld && WorldSnapshot::getCounters().created == 2);

    // the pending create list still holds the two nodes just made, which keeps the gate open for one more pass that finds nothing to do
    e.log.clear();
    WorldSnapshot::update(worldCell, pos(101.0f, 0.0f, 100.0f));
    CHECK(!e.log.empty() && WorldSnapshot::getPendingCreateList().empty() && WorldSnapshot::getCounters().created == 2);
    // now the gate closes: same cell and less than updateDistance (4 m) away from the last position
    e.log.clear();
    WorldSnapshot::update(worldCell, pos(101.5f, 0.0f, 100.0f));
    CHECK(e.log.empty());
    WorldSnapshot::update(worldCell, pos(104.9f, 0.0f, 100.0f));      // 3.9 m
    CHECK(e.log.empty());
    // a different cell opens it
    WorldSnapshot::update(otherCell, pos(101.5f, 0.0f, 100.0f));
    CHECK(!e.log.empty());
    e.log.clear();
    WorldSnapshot::update(otherCell, pos(101.5f, 0.0f, 100.0f));
    CHECK(e.log.empty());
    // exactly 4 m (16 < 16 is false) opens it
    WorldSnapshot::update(otherCell, pos(105.5f, 0.0f, 100.0f));
    CHECK(!e.log.empty());

    // the radius of f (0.2) counts as 0.5 in the tree: a point 1.4 m away is inside (1.4 < 0.5 + 1), which the radius 0.2 would refuse
    WorldSnapshot::update(worldCell, pos(901.4f, 0.0f, 100.0f));
    CHECK(e.world.count(25) == 1);
    nodeOf(25)->computeDistanceSquaredTo(pos(0.0f, 0.0f, 0.0f));
    WorldSnapshot::update(worldCell, pos(1500.0f, 0.0f, 100.0f));      // (nothing is in range there; the stale f is deleted because its distance is big)
    CHECK(e.world.count(25) == 0);
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(e.world.count(21) == 1 && e.world.count(24) == 1 && e.world.count(25) == 0);

    // walk to b: a and d leave the query but stay loaded, because their distance was never computed (0 < radius^2 + 128)
    e.log.clear();
    WorldSnapshot::update(worldCell, pos(500.0f, 0.0f, 500.0f));
    CHECK(e.world.count(22) == 1 && e.world.count(21) == 1 && e.world.count(24) == 1);
    CHECK(WorldSnapshot::getPendingDeleteList().size() == 2 && WorldSnapshot::getLoadedList().size() == 3 && WorldSnapshot::getCounters().deleted == 1);   // (1: f above)
    WorldSnapshot::update(worldCell, pos(500.0f, 0.0f, 500.0f));      // the pending delete list keeps the gate open: same result
    CHECK(e.world.count(21) == 1 && WorldSnapshot::getPendingDeleteList().size() == 2);

    // when the distance has been computed (Node::computeDistanceSquaredTo, which update does not call), both go
    nodeOf(21)->computeDistanceSquaredTo(pos(500.0f, 0.0f, 500.0f));
    nodeOf(24)->computeDistanceSquaredTo(pos(500.0f, 0.0f, 500.0f));
    e.log.clear();
    WorldSnapshot::update(worldCell, pos(500.0f, 0.0f, 500.0f));
    CHECK(e.world.count(21) == 0 && e.world.count(24) == 0 && e.world.count(22) == 1);
    CHECK(countLog(e, "removeFromWorld") == 2 && countLog(e, "destroy") == 2);
    CHECK(!nodeOf(21)->isInWorld() && !nodeOf(24)->isInWorld() && WorldSnapshot::getLoadedList().size() == 1 && inLoaded(nodeOf(22)));
    CHECK(WorldSnapshot::getCounters().deleted == 3);

    // back to a: the nodes are created again
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(e.world.count(21) == 1 && e.world.count(24) == 1 && e.world.count(22) == 1);

    // b leaves: its distance (squared distance - radius^2) is 96 for a point 14 m from it, below radius^2 + 128 = 228: it stays; 525 is above: it goes
    nodeOf(22)->computeDistanceSquaredTo(pos(500.0f, 0.0f, 514.0f));
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.5f));
    CHECK(e.world.count(22) == 1 && inLoaded(nodeOf(22)));
    nodeOf(22)->computeDistanceSquaredTo(pos(500.0f, 0.0f, 525.0f));
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 101.0f));
    CHECK(e.world.count(22) == 0 && !inLoaded(nodeOf(22)));

    // an object that holds server objects (not client cached only) is kept, but its node leaves the loaded list
    WorldSnapshot::update(worldCell, pos(500.0f, 0.0f, 500.0f));
    CHECK(e.world.count(22) == 1);
    e.world[22]->cachedOnly = false;
    nodeOf(22)->computeDistanceSquaredTo(pos(0.0f, 0.0f, 0.0f));
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(e.world.count(22) == 1 && !e.world[22]->destroyed && !inLoaded(nodeOf(22)) && e.world[22]->inWorld);
    WorldSnapshot::unload();
}

static void testBudgets()
{
    std::printf("-- update budgets\n");
    RecordingEngine e;
    std::vector<NodeSpec> nodes;
    for (int i = 0; i < 5; ++i)
        nodes.push_back({ 41 + i, 0, "object/static/many.iff", 0, 100.0f, 0.0f, 100.0f, 5.0f, 0 });
    addTemplates(e, nodes);
    resetSnapshot(e);
    e.preload = false;
    const std::string scene = putSnapshot(nodes);
    WorldSnapshot::load(scene.c_str());
    WorldSnapshot::setLimits(16.0f, 2, 2);
    const CellProperty *worldCell = e.getWorldCellProperty();
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(WorldSnapshot::getPendingCreateList().size() == 5 && e.world.size() == 2);
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(WorldSnapshot::getPendingCreateList().size() == 3 && e.world.size() == 4);
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(WorldSnapshot::getPendingCreateList().size() == 1 && e.world.size() == 5);
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(WorldSnapshot::getPendingCreateList().empty() && e.world.size() == 5 && WorldSnapshot::getCounters().created == 5);
    // every node was made once
    std::set<int> ids;
    for (std::map<int, FakeObject *>::iterator i = e.world.begin(); i != e.world.end(); ++i)
        ids.insert(i->second->serial);
    CHECK(ids.size() == 5 && e.all.size() == 5);

    // deletes: all five are far now and have a computed distance; two go per update
    for (int i = 0; i < 5; ++i)
        nodeOf(41 + i)->computeDistanceSquaredTo(pos(900.0f, 0.0f, 900.0f));
    const size_t loadedBefore = WorldSnapshot::getLoadedList().size();
    WorldSnapshot::update(worldCell, pos(900.0f, 0.0f, 900.0f));
    CHECK(loadedBefore == 5 && WorldSnapshot::getLoadedList().size() == 3 && e.world.size() == 3);
    WorldSnapshot::update(worldCell, pos(900.0f, 0.0f, 900.0f));
    CHECK(WorldSnapshot::getLoadedList().size() == 1 && e.world.size() == 1);
    WorldSnapshot::update(worldCell, pos(900.0f, 0.0f, 900.0f));
    CHECK(WorldSnapshot::getLoadedList().empty() && e.world.empty() && WorldSnapshot::getCounters().deleted == 5);
    // a zero budget does nothing
    WorldSnapshot::setLimits(16.0f, 0, 0);
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(e.world.empty());
    // a negative budget is no budget (the original compares it as an unsigned value)
    WorldSnapshot::setLimits(16.0f, -1, -1);
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 101.0f));
    CHECK(e.world.size() == 5);
    WorldSnapshot::unload();
}

static void testCells()
{
    std::printf("-- visible cells\n");
    RecordingEngine e;
    const std::vector<NodeSpec> nodes = {
        { 31, 0, "object/building/b.iff", 0, 200.0f, 0.0f, 200.0f, 30.0f, 0xB0B },
        { 32, 31, "object/cell/c.iff", 1, 0.0f, 0.0f, 0.0f, 0.0f, 0 },
        { 33, 31, "object/cell/c.iff", 2, 0.0f, 0.0f, 0.0f, 0.0f, 0 },
        { 34, 32, "object/static/o.iff", 1, 1.0f, 0.0f, 1.0f, 1.0f, 0 },
        { 35, 33, "object/static/o.iff", 2, 2.0f, 0.0f, 2.0f, 1.0f, 0 },
        { 36, 32, "object/static/p.iff", 1, 3.0f, 0.0f, 3.0f, 1.0f, 0 },
    };
    addTemplates(e, nodes);
    FakeTemplate &b = *e.templateByName("object/building/b.iff");
    b.hasPortal = true; b.portalLayoutFile = "appearance/b.pob"; b.extractOk = true; b.portalCrc = 0xB0B; b.tag = 0x53424f54;
    e.templateByName("object/cell/c.iff")->isCell = true;
    resetSnapshot(e);
    e.preload = false;
    const std::string scene = putSnapshot(nodes);
    WorldSnapshot::load(scene.c_str());
    const CellProperty *worldCell = e.getWorldCellProperty();

    WorldSnapshot::update(worldCell, pos(200.0f, 0.0f, 200.0f));
    CHECK(e.world.count(31) == 1 && e.world.count(32) == 1 && e.world.count(33) == 1 && e.world.count(34) == 0 && e.world.count(35) == 0);
    CHECK(WorldSnapshot::getLoadedList().size() == 1 && inLoaded(nodeOf(31)));   // only the root went through addObjectToWorld
    CHECK(e.world[31]->inWorld && !e.world[32]->inWorld);

    // a visible cell whose object is not in the world yet is skipped; the world cell and a null entry as well
    FakeCell cell1 = { nullptr, e.world[32] }, cell2 = { nullptr, e.world[33] };
    e.visibleCells.clear();
    e.visibleCells.push_back(nullptr);
    e.visibleCells.push_back(e.getWorldCellProperty());
    e.visibleCells.push_back(asCell(cell1));
    WorldSnapshot::update(worldCell, pos(205.0f, 0.0f, 200.0f));
    CHECK(e.world.count(34) == 0 && !nodeOf(32)->isInWorld());

    // the cell object is in the world: the contents of its node are made, once
    e.world[32]->inWorld = true;
    WorldSnapshot::update(worldCell, pos(210.0f, 0.0f, 200.0f));
    CHECK(e.world.count(34) == 1 && e.world.count(36) == 1 && e.world.count(35) == 0);
    CHECK(nodeOf(32)->isInWorld() && !nodeOf(33)->isInWorld());
    CHECK(WorldSnapshot::getLoadedList().size() == 3 && inLoaded(nodeOf(34)) && inLoaded(nodeOf(36)));
    CHECK(e.world[34]->inWorld && e.world[34]->cellIndex == -1);
    const size_t made = e.all.size();
    WorldSnapshot::update(worldCell, pos(215.0f, 0.0f, 200.0f));
    CHECK(e.all.size() == made);
    // the second cell, listed twice
    e.world[33]->inWorld = true;
    e.visibleCells.push_back(asCell(cell2));
    e.visibleCells.push_back(asCell(cell2));
    WorldSnapshot::update(worldCell, pos(220.0f, 0.0f, 200.0f));
    CHECK(e.world.count(35) == 1 && e.all.size() == made + 1);
    WorldSnapshot::unload();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
static void testRemoveAndLoadIf()
{
    std::printf("-- removeObject / isClientCached / loadIfClientCached / unload\n");
    RecordingEngine e;
    const std::vector<NodeSpec> nodes = {
        { 51, 0, "object/static/a.iff", 0, 100.0f, 0.0f, 100.0f, 10.0f, 0 },
        { 52, 0, "object/building/b.iff", 0, 300.0f, 0.0f, 300.0f, 30.0f, 0 },
        { 53, 52, "object/cell/c.iff", 1, 0.0f, 0.0f, 0.0f, 0.0f, 0 },
        { 54, 53, "object/static/o.iff", 1, 1.0f, 0.0f, 1.0f, 1.0f, 0 },
        { -77, 0, "object/static/a.iff", 0, 700.0f, 0.0f, 700.0f, 10.0f, 0 },
    };
    addTemplates(e, nodes);
    e.templateByName("object/building/b.iff")->hasPortal = true;
    e.templateByName("object/cell/c.iff")->isCell = true;
    resetSnapshot(e);
    e.preload = false;
    const std::string scene = putSnapshot(nodes);
    WorldSnapshot::load(scene.c_str());
    const CellProperty *worldCell = e.getWorldCellProperty();

    CHECK(WorldSnapshot::isClientCached(51) && WorldSnapshot::isClientCached(54) && WorldSnapshot::isClientCached(-77) && !WorldSnapshot::isClientCached(55));

    // loadIfClientCached: any node of a tree makes its root; ids above INT_MAX are ignored; a second call finds the object
    WorldSnapshot::loadIfClientCached(NetworkId(static_cast<int64_t>(0x80000000LL)));
    CHECK(e.all.empty());
    WorldSnapshot::loadIfClientCached(NetworkId(static_cast<int64_t>(999)));
    CHECK(e.all.empty());
    WorldSnapshot::loadIfClientCached(NetworkId(static_cast<int64_t>(54)));
    CHECK(e.world.count(52) == 1 && e.world.count(53) == 1 && e.world.count(54) == 0);
    CHECK(WorldSnapshot::getLoadedList().size() == 1 && inLoaded(nodeOf(52)) && nodeOf(52)->isInWorld() && e.world[52]->inWorld);
    const size_t made = e.all.size();
    WorldSnapshot::loadIfClientCached(NetworkId(static_cast<int64_t>(52)));
    CHECK(e.all.size() == made && WorldSnapshot::getLoadedList().size() == 1);
    WorldSnapshot::loadIfClientCached(NetworkId(static_cast<int64_t>(-77)));
    CHECK(e.world.count(-77) == 1);

    // removeObject: the node leaves the tree and the id map; the object is the caller's business
    WorldSnapshot::update(worldCell, pos(100.0f, 0.0f, 100.0f));
    CHECK(e.world.count(51) == 1);
    const int treeObjects = WorldSnapshot::getSphereTree().getObjectCount();
    const Node *a = nodeOf(51);
    WorldSnapshot::removeObject(51);
    CHECK(WorldSnapshot::getSphereTree().getObjectCount() == treeObjects - 1 && a->isDeleted() && a->getSpatialSubdivisionHandle() == nullptr);
    CHECK(nodeOf(51) == nullptr && !WorldSnapshot::isClientCached(51) && e.world.count(51) == 1);
    WorldSnapshot::removeObject(51);      // again: nothing
    WorldSnapshot::removeObject(12345);   // unknown: nothing
    CHECK(WorldSnapshot::getSphereTree().getObjectCount() == treeObjects - 1);
    // a node of a tree: removeNode marks it deleted (it has no handle)
    WorldSnapshot::removeObject(54);
    CHECK(!WorldSnapshot::isClientCached(54));

    // unload empties everything
    WorldSnapshot::unload();
    CHECK(WorldSnapshot::getLoadedList().empty() && WorldSnapshot::getPendingCreateList().empty() && WorldSnapshot::getPendingDeleteList().empty());
    CHECK(WorldSnapshot::getReader().getNumberOfNodes() == 0 && WorldSnapshot::getSphereTree().getObjectCount() == 0 && !WorldSnapshot::isClientCached(52));
    // (the objects of the scene are not touched by unload)
    CHECK(e.world.count(52) == 1);
}

static void testDetailLevel()
{
    std::printf("-- detail level\n");
    RecordingEngine e;
    const std::vector<NodeSpec> nodes = {
        { 61, 0, "object/static/a.iff", 0, 100.0f, 0.0f, 100.0f, 10.0f, 0 },
        { 62, 0, "object/static/b.iff", 0, 900.0f, 0.0f, 900.0f, 10.0f, 0 },
        { 63, 0, "object/static/c.iff", 0, 100.0f, 0.0f, 600.0f, 10.0f, 0 },
    };
    addTemplates(e, nodes);
    resetSnapshot(e);
    e.preload = false;
    const std::string scene = putSnapshot(nodes);
    WorldSnapshot::load(scene.c_str());
    const CellProperty *worldCell = e.getWorldCellProperty();

    // bias 0: nothing is in range at (500, 0, 100)
    WorldSnapshot::update(worldCell, pos(500.0f, 0.0f, 100.0f));
    CHECK(e.world.empty());
    // bias 1: the radius of every node below 512 becomes 512, so a (400 m away) is inside; the tree is rebuilt by the callback of install()
    WorldSnapshot::setDetailLevelBias(1.0f);
    CHECK(WorldSnapshot::getDetailLevelBias() == 1.0f && WorldSnapshot::getSphereTree().getObjectCount() == 3);
    for (int i = 0; i < 3; ++i)
        CHECK(WorldSnapshot::getReader().getNode(i)->getSpatialSubdivisionHandle() != nullptr);
    WorldSnapshot::update(worldCell, pos(500.0f, 0.0f, 120.0f));
    CHECK(e.world.count(61) == 1 && e.world.count(63) == 0 && e.world.count(62) == 0);   // c is 480 m away on z and 400 on x: 625 > 513
    WorldSnapshot::setDetailLevelBias(0.0f);
    CHECK(WorldSnapshot::getSphereTree().getObjectCount() == 3);

    // a quirk of the original that is kept: the tree is rebuilt from getNode(k) for k < number of nodes that were in it, not from the nodes that were in it
    WorldSnapshot::removeObject(61);                 // node 0 leaves the tree (it stays in the reader list, deleted)
    CHECK(WorldSnapshot::getSphereTree().getObjectCount() == 2);
    WorldSnapshot::setDetailLevelBias(0.5f);         // saved: nodes 1 and 2 (two); re-added: getNode(0) and getNode(1)
    CHECK(WorldSnapshot::getSphereTree().getObjectCount() == 2);
    CHECK(WorldSnapshot::getReader().getNode(0)->getSpatialSubdivisionHandle() != nullptr);   // the deleted node is back in the tree
    CHECK(WorldSnapshot::getReader().getNode(1)->getSpatialSubdivisionHandle() != nullptr);
    CHECK(WorldSnapshot::getReader().getNode(2)->getSpatialSubdivisionHandle() == nullptr);   // and the last one fell out
    WorldSnapshot::setDetailLevelBias(0.0f);
    WorldSnapshot::unload();
    WorldSnapshot::setDetailLevelBias(0.0f);     // with no nodes the callback returns at once
}

static void testCompare()
{
    std::printf("-- sort predicates\n");
    RecordingEngine e;
    const std::vector<NodeSpec> nodes = { { 71, 0, "object/static/a.iff", 0, 100.0f, 0.0f, 100.0f, 0.0f, 0 }, { 72, 0, "object/static/a.iff", 0, 100.0f, 0.0f, 100.0f, 0.0f, 0 } };
    addTemplates(e, nodes);
    resetSnapshot(e);
    e.preload = false;
    const std::string scene = putSnapshot(nodes);
    WorldSnapshot::load(scene.c_str());
    const Node *a = nodeOf(71), *b = nodeOf(72);
    a->computeDistanceSquaredTo(pos(100.0f, 0.0f, 105.0f));   // 25
    b->computeDistanceSquaredTo(pos(100.0f, 0.0f, 107.0f));   // 49
    CHECK(a->getDistanceSquaredTo() == 25.0f && b->getDistanceSquaredTo() == 49.0f);
    CHECK(WorldSnapshot::compareNodesForCreate(a, b) && !WorldSnapshot::compareNodesForCreate(b, a) && !WorldSnapshot::compareNodesForCreate(a, a));
    CHECK(!WorldSnapshot::compareNodesForDelete(a, b) && WorldSnapshot::compareNodesForDelete(b, a) && !WorldSnapshot::compareNodesForDelete(a, a));
    WorldSnapshot::unload();
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    MemoryBlockManager::install(false);
    PersistentCrcString::install();
    SetupSharedUtility::install();
    LayeredProvider provider;
    g_provider = &provider;
    IffSource::setProvider(&provider);
    LocalMachineOptionManager::install();
    WorldSnapshotReaderWriter::Node::install();

    testInstall();
    testLoadAndPreload();
    testBuildout();
    testCreateObject();
    testUpdate();
    testBudgets();
    testCells();
    testRemoveAndLoadIf();
    testDetailLevel();
    testCompare();

    WorldSnapshot::setEngine(nullptr);
    std::printf("snapshot_unit_test: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
