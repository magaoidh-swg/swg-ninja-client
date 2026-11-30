// WorldSnapshot.cpp -- see WorldSnapshot.h.
#include "WorldSnapshot.h"

#include "ConfigFile.h"
#include "CrcString.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "FrameStutter.h"
#include "Iff.h"
#include "IffSource.h"
#include "NetworkId.h"
#include "Quaternion.h"
#include "SnapshotDiag.h"
#include "StlportSort.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string.h>

namespace
{
    typedef WorldSnapshot::Node Node;
    typedef WorldSnapshot::NodeList NodeList;

    const char *const kSection = "ClientGame/WorldSnapshot";

    WorldSnapshot::Engine *s_engine = nullptr;

    // allocated once and never destroyed: a process that ends with a loaded snapshot must not run the node destructors after the node block manager is gone
    WorldSnapshotReaderWriter *s_readerPointer = nullptr;
    WorldSnapshotSphereTree *s_treePointer = nullptr;

    std::string s_sceneName;
    NodeList s_loadedList;
    NodeList s_queryList;
    NodeList s_pendingCreateList;
    NodeList s_pendingDeleteList;
    std::vector<const ObjectTemplate *> s_preloadList;
    int s_preloadObjectTemplate = 0;
    int s_numberOfObjectTemplates = 0;
    const CellProperty *s_lastCell = nullptr;
    Vector s_lastPosition(0.0f, -10000.0f, 0.0f);             // load stores 0xc61c3c00 = -10000.0f for y
    float s_updateDistanceSquared = 16.0f;
    int s_maximumNumberOfCreatesPerFrame = 1000;
    int s_maximumNumberOfDeletesPerFrame = 1000;
    bool s_installed = false;
    bool s_singlePlayer = false;
    bool s_ignorePobChanges = false;
    bool s_preloadWorldSnapshot = true;
    bool s_stableCreateOrder = false;                         // setStableCreateOrderForTesting (test only)
    WorldSnapshot::TemplateNamesReadyHook s_templateNamesReadyHook = nullptr;   // new code, not in the original
    WorldSnapshot::Counters s_counters = { 0, 0, 0 };

    bool s_logWorldSnapshotCreates = false;
    bool s_reportWorldSnapshotCreates = false;
    bool s_vtuneWorldSnapshotCreates = false;
    bool s_debugReport = false;
    bool s_logUpdate = false;
    bool s_preloadSomeAssetsLogs = false;

    const float kCloseToOriginDistanceSquared = 100.0f;       // magnitudeSquared < 100.0
    const float kCallbackTime = 1.0f;                         // the preload loop gives up after one second

    WorldSnapshotReaderWriter &reader()
    {
        if (!s_readerPointer)
            s_readerPointer = new WorldSnapshotReaderWriter;
        return *s_readerPointer;
    }

    WorldSnapshotSphereTree &tree()
    {
        if (!s_treePointer)
            s_treePointer = new WorldSnapshotSphereTree;
        return *s_treePointer;
    }

    WorldSnapshot::Engine &engine() { return WorldSnapshot::getEngine(); }

    // empty: the debug report is compiled out of the retail build
    void debugReport() {}

    // the tail every site of the original repeats: take a node out of the sphere tree (handle->node->removeObject + the handle back to its free list)
    // and forget the handle (Node::setSpatialSubdivisionHandle(0))
    void removeFromSphereTree(const Node *node)
    {
        void *const handle = node->getSpatialSubdivisionHandle();
        if (handle)
            tree().removeObject(static_cast<SpatialSubdivisionHandle *>(handle));
        node->setSpatialSubdivisionHandle(nullptr);
    }

    void addToSphereTree(const Node *node)
    {
        node->setSpatialSubdivisionHandle(tree().addObject(node));
    }

    bool lessPointer(const Node *a, const Node *b) { return reinterpret_cast<uintptr_t>(a) < reinterpret_cast<uintptr_t>(b); }

    void sortByPointer(NodeList &list)
    {
        if (!list.empty())
            StlportSort::sort(&list[0], &list[0] + list.size(), &lessPointer);
    }

    // vector::clear
    template <class V> void clearVector(V &v) { v.clear(); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// engine
// ---------------------------------------------------------------------------------------------------------------------------------------------------
WorldSnapshot::Engine *WorldSnapshot::setEngine(Engine *newEngine)
{
    Engine *const previous = s_engine;
    s_engine = newEngine;
    return previous;
}

WorldSnapshot::Engine &WorldSnapshot::getEngine() { return s_engine ? *s_engine : getDefaultEngine(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// install / remove
// ---------------------------------------------------------------------------------------------------------------------------------------------------
void WorldSnapshot::install(const ConfigFile *config)
{
    DebugFlags::registerFlag(s_logWorldSnapshotCreates, kSection, "logWorldSnapshotCreates");
    DebugFlags::registerFlag(s_reportWorldSnapshotCreates, kSection, "reportWorldSnapshotCreates");
    DebugFlags::registerFlag(s_vtuneWorldSnapshotCreates, kSection, "vtuneWorldSnapshotCreates");
    DebugFlags::registerFlag(s_debugReport, kSection, "debugReport", &debugReport, 0);
    DebugFlags::registerFlag(s_logUpdate, kSection, "logUpdate");
    DebugFlags::registerFlag(s_preloadSomeAssetsLogs, kSection, "preloadSomeAssetsLogs");

    Node::setDetailLevelChangedFunction(&WorldSnapshot::detailLevelChanged);

    const float updateDistance = config ? config->getKeyFloat(kSection, "updateDistance", 0, 4.0f) : 4.0f;
    s_updateDistanceSquared = updateDistance * updateDistance;
    s_maximumNumberOfCreatesPerFrame = config ? config->getKeyInt(kSection, "maximumNumberOfCreatesPerFrame", 0, s_maximumNumberOfCreatesPerFrame) : s_maximumNumberOfCreatesPerFrame;
    s_maximumNumberOfDeletesPerFrame = config ? config->getKeyInt(kSection, "maximumNumberOfDeletesPerFrame", 0, s_maximumNumberOfDeletesPerFrame) : s_maximumNumberOfDeletesPerFrame;
    if (config)
    {
        s_ignorePobChanges = config->getKeyBool("ClientGame", "worldSnapshotIgnorePobChanges", 0, false);   // ConfigClientGame::install
        s_preloadWorldSnapshot = config->getKeyBool("ClientGame", "preloadWorldSnapshot", 0, true);
    }
    s_installed = true;
    ExitChain::add(&WorldSnapshot::remove, "WorldSnapshot::remove");
}

// the six flags are unregistered, then the snapshot is unloaded
void WorldSnapshot::remove()
{
    DebugFlags::unregisterFlag(s_logWorldSnapshotCreates);
    DebugFlags::unregisterFlag(s_reportWorldSnapshotCreates);
    DebugFlags::unregisterFlag(s_vtuneWorldSnapshotCreates);
    DebugFlags::unregisterFlag(s_debugReport);
    DebugFlags::unregisterFlag(s_logUpdate);
    DebugFlags::unregisterFlag(s_preloadSomeAssetsLogs);
    unload();
    s_installed = false;
}

bool WorldSnapshot::isInstalled() { return s_installed; }

// release the preloaded templates, take every root node out of the sphere tree, empty the lists and clear the reader.  (The original does NOT remove
// the objects of a loaded snapshot: the scene teardown deletes them.)
void WorldSnapshot::unload()
{
    for (size_t i = 0; i < s_preloadList.size(); ++i)
        engine().releaseTemplate(s_preloadList[i]);
    clearVector(s_preloadList);

    WorldSnapshotReaderWriter &r = reader();
    for (int i = 0; i < r.getNumberOfNodes(); ++i)
    {
        const Node *const node = r.getNode(i);
        if (node->getSpatialSubdivisionHandle())
            removeFromSphereTree(node);
    }
    // the sphere tree must be empty now: the original sums the object counts of the root's children and ignores the result (a DEBUG_FATAL)
    clearVector(s_loadedList);
    clearVector(s_pendingCreateList);
    clearVector(s_pendingDeleteList);
    r.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// load
// ---------------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
    int requireColumn(const DataTable &table, const char *column, const char *fileName)
    {
        const int index = table.findColumnNumber(column);
        // the original does not check (a missing column index of -1 reads outside the table)
        if (index < 0)
            Fatal("Unable to find column [%s] in [%s]", column, fileName);
        return index;
    }

    // one buildout area table (datatables/buildout/<scene>/<area>.iff) -> reader nodes, inner loop
    void loadBuildoutArea(WorldSnapshotReaderWriter &r, DataTable &table, const char *fileName, float areaX, float areaZ, int idBase)
    {
        const int rowCount = table.getNumRows();
        if (rowCount <= 0)
            return;
        const int sharedTemplateCrcColumn = requireColumn(table, "shared_template_crc", fileName);
        const int cellIndexColumn = requireColumn(table, "cell_index", fileName);
        const int pxColumn = requireColumn(table, "px", fileName);
        const int pyColumn = requireColumn(table, "py", fileName);
        const int pzColumn = requireColumn(table, "pz", fileName);
        const int qwColumn = requireColumn(table, "qw", fileName);
        const int qxColumn = requireColumn(table, "qx", fileName);
        const int qyColumn = requireColumn(table, "qy", fileName);
        const int qzColumn = requireColumn(table, "qz", fileName);
        const int radiusColumn = requireColumn(table, "radius", fileName);
        const int portalLayoutCrcColumn = requireColumn(table, "portal_layout_crc", fileName);

        int idCounter = idBase;
        int currentBuilding = 0;
        std::vector<int> buildingCellIds;
        for (int row = 0; row < rowCount; ++row)
        {
            const uint32_t sharedTemplateCrc = static_cast<uint32_t>(table.getIntValue(sharedTemplateCrcColumn, row));
            const int cellIndex = table.getIntValue(cellIndexColumn, row);
            const float radius = table.getFloatValue(radiusColumn, row);
            uint32_t portalLayoutCrc = 0;

            const uint32_t templateTag = WorldSnapshot::getEngine().fetchTemplateTag(sharedTemplateCrc);
            if (!templateTag)
                continue;                              // an unknown template: the row is skipped and takes no id

            ++idCounter;
            const int objectId = idCounter;
            int containedBy = 0;
            Transform transform;                       // identity
            if (templateTag == 0x43434c54)             // 'CCLT': a cell of the current building
            {
                buildingCellIds.push_back(objectId);
                containedBy = currentBuilding;
            }
            else
            {
                const float qw = table.getFloatValue(qwColumn, row);
                const float qx = table.getFloatValue(qxColumn, row);
                const float qy = table.getFloatValue(qyColumn, row);
                const float qz = table.getFloatValue(qzColumn, row);
                Quaternion(qw, qx, qy, qz).getTransform(&transform);
                if (cellIndex == 0)
                {
                    const float px = table.getFloatValue(pxColumn, row);
                    const float py = table.getFloatValue(pyColumn, row);
                    const float pz = table.getFloatValue(pzColumn, row);
                    // x87: the sum is rounded once, when it is stored as a float
                    transform.setPosition_p(static_cast<float>(static_cast<double>(px) + static_cast<double>(areaX)), py,
                                            static_cast<float>(static_cast<double>(pz) + static_cast<double>(areaZ)));
                    if (templateTag == 0x53424f54)     // 'SBOT': a building starts
                    {
                        currentBuilding = objectId;
                        buildingCellIds.clear();
                        portalLayoutCrc = static_cast<uint32_t>(table.getIntValue(portalLayoutCrcColumn, row));
                    }
                }
                else
                {
                    if (static_cast<unsigned>(buildingCellIds.size()) < static_cast<unsigned>(cellIndex))
                        Fatal("buildout cell index out of range");
                    containedBy = buildingCellIds[static_cast<size_t>(cellIndex) - 1];
                    transform.setPosition_p(table.getFloatValue(pxColumn, row), table.getFloatValue(pyColumn, row), table.getFloatValue(pzColumn, row));
                }
            }
            std::string templateName;
            WorldSnapshot::getEngine().lookUpTemplateName(sharedTemplateCrc, templateName);
            const ConstCharCrcString crcString(templateName.c_str(), sharedTemplateCrc);
            r.addObject(objectId, containedBy, crcString, cellIndex, transform, radius, portalLayoutCrc);
        }
    }
}

void WorldSnapshot::load(const char *sceneName)
{
    WorldSnapshotReaderWriter &r = reader();
    clearVector(s_loadedList);
    r.removeFromWorld();
    s_lastCell = nullptr;
    s_lastPosition = Vector(0.0f, -10000.0f, 0.0f);

    // _stricmp: the scene that is loaded already is only reset
    if (_stricmp(sceneName, s_sceneName.c_str()) == 0)
        return;

    s_sceneName.assign(sceneName);
    unload();

    if (r.load(sceneName))
    {
        char areasFileName[256];
        std::snprintf(areasFileName, sizeof(areasFileName), "datatables/buildout/areas_%s.iff", sceneName);
        Iff areasIff;
        if (IffSource::open(areasFileName, areasIff, true))
        {
            DataTable areas;
            areas.load(areasIff);
            const int areaCount = areas.getNumRows();
            int idBase = -30000;
            for (int areaRow = 0; areaRow < areaCount; ++areaRow, idBase -= 30000)
            {
                const std::string &area = areas.getStringValue("area", areaRow);
                const float areaX = areas.getFloatValue("x1", areaRow);
                const float areaZ = areas.getFloatValue("z1", areaRow);
                if (area.empty())
                    continue;
                char buildoutFileName[256];
                std::snprintf(buildoutFileName, sizeof(buildoutFileName), "datatables/buildout/%s/%s.iff", sceneName, area.c_str());
                Iff buildoutIff;
                if (!IffSource::open(buildoutFileName, buildoutIff, true))
                    continue;
                DataTable buildout;
                buildout.load(buildoutIff);
                loadBuildoutArea(r, buildout, buildoutFileName, areaX, areaZ, idBase);
            }
        }
    }

    // every root node goes into the sphere tree
    const int nodeCount = r.getNumberOfNodes();
    for (int i = 0; i < nodeCount; ++i)
        addToSphereTree(r.getNode(i));

    s_numberOfObjectTemplates = r.getNumberOfObjectTemplateNames();
    s_preloadObjectTemplate = 0;
    if (s_templateNamesReadyHook)                                         // new code, not in the original: the read-ahead of the templates
        s_templateNamesReadyHook(r);
    preloadSomeAssets();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// preload
// ---------------------------------------------------------------------------------------------------------------------------------------------------
void WorldSnapshot::preloadSomeAssets()
{
    Engine &e = engine();
    if (!e.getPreloadWorldSnapshot())
        return;
    const int64_t start = e.getCounter();                                 // PerformanceTimer::start
    WorldSnapshotReaderWriter &r = reader();
    while (s_preloadObjectTemplate < s_numberOfObjectTemplates)
    {
        if (1.0f <= e.getPreloadSplitTime(start))
            break;
        const ObjectTemplate *const objectTemplate = e.fetchTemplate(r.getObjectTemplateName(s_preloadObjectTemplate));
        if (objectTemplate)
        {
            e.preloadTemplate(objectTemplate);
            s_preloadList.push_back(objectTemplate);
        }
        ++s_preloadObjectTemplate;
    }
}

int WorldSnapshot::getLoadingPercent()
{
    if (engine().getPreloadWorldSnapshot() && s_numberOfObjectTemplates != 0)
        return (s_preloadObjectTemplate * 100) / s_numberOfObjectTemplates;
    return 100;
}

bool WorldSnapshot::donePreloading()
{
    if (engine().getPreloadWorldSnapshot() && s_preloadObjectTemplate < s_numberOfObjectTemplates)
        return false;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// object creation
// ---------------------------------------------------------------------------------------------------------------------------------------------------
Object *WorldSnapshot::createObject(const Node *node, CreateErrorCode &result)
{
    Engine &e = engine();
    WorldSnapshotReaderWriter &r = reader();

    if (e.findObject(node->getNetworkIdInt()) != nullptr)
    {
        result = CEC_objectAlreadyExists;
        return nullptr;
    }

    const Transform &transform = node->getTransform_p();
    if (node->getContainedByNetworkIdInt() == 0)
    {
        // matrix[0][3], [1][3], [2][3] compared with Vector::zero
        if (transform.matrix[0][3] == Vector::zero.x && transform.matrix[1][3] == Vector::zero.y && transform.matrix[2][3] == Vector::zero.z)
        {
            result = CEC_orphanedAtOrigin;
            return nullptr;
        }
        // (x*x + y*y) + z*z < 100 (floats: the retail x87 unit runs with a 24 bit mantissa, which rounds every operation like a float)
        const float zz = transform.matrix[2][3] * transform.matrix[2][3];
        const float yy = transform.matrix[1][3] * transform.matrix[1][3];
        const float xx = transform.matrix[0][3] * transform.matrix[0][3];
        if (xx + yy + zz < kCloseToOriginDistanceSquared)
        {
            result = CEC_tooCloseToOrigin;
            return nullptr;
        }
    }

    const ObjectTemplate *const objectTemplate = e.fetchTemplate(r.getObjectTemplateName(node->getObjectTemplateNameIndex()));
    if (!objectTemplate)
    {
        // the original dereferences the null template
        Warning("WorldSnapshot unable to load template [%s]", r.getObjectTemplateName(node->getObjectTemplateNameIndex()));
        return nullptr;
    }

    // the pob check: the layout the node was made for must be the layout the template has now (skipped for single player with worldSnapshotIgnorePobChanges)
    if (!e.getSinglePlayer() || !e.getIgnorePobChanges())
    {
        uint32_t portalLayoutCrc = 0;
        if (e.extractPortalLayoutCrc(e.getPortalLayoutFileName(objectTemplate), portalLayoutCrc) && portalLayoutCrc != node->getPortalLayoutCrc())
        {
            e.releaseTemplate(objectTemplate);
            result = CEC_mismatchedPobCrc;
            return nullptr;
        }
    }

    Object *const object = e.createObjectFromTemplate(objectTemplate);
    e.setClientCached(object);
    e.releaseTemplate(objectTemplate);
    e.setTransform(object, node->getTransform_p());
    e.setNetworkId(object, node->getNetworkIdInt());
    e.createDefaultController(object);
    e.addObjectNotifications(object);
    e.beginBaselines(object);
    e.setContainedBy(object, node->getContainedByNetworkIdInt());

    if (!e.hasPortalProperty(object))
    {
        if (e.setCellIfCellObject(object, node->getCellIndex()))          // RTDynamicCast to CellObject, the cell number is set when it differs
        {
            // a cell object: its contents are children of the cell node, created when the cell becomes visible
            e.endBaselines(object);
            return object;
        }
        e.addPortalCrossingNotification(object);
    }

    // children (the cells of a building, the objects in a cell are created lazily by update): note the original passes the SAME out parameter down
    for (int i = 0; i < node->getNumberOfNodes(); ++i)
    {
        createObject(node->getNode(i), result);
    }
    e.endBaselines(object);
    return object;
}

void WorldSnapshot::addObjectToWorld(Object *object, const Node *node)
{
    engine().addToWorld(object);
    node->addToWorld();
    s_loadedList.push_back(node);
}

// the distances are compared as floats
bool WorldSnapshot::compareNodesForCreate(const Node *a, const Node *b) { return a->getDistanceSquaredTo() < b->getDistanceSquaredTo(); }
bool WorldSnapshot::compareNodesForDelete(const Node *a, const Node *b) { return b->getDistanceSquaredTo() < a->getDistanceSquaredTo(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// update
// ---------------------------------------------------------------------------------------------------------------------------------------------------
void WorldSnapshot::update(const CellProperty *cell, const Vector &position_w)
{
    Engine &e = engine();
    WorldSnapshotReaderWriter &r = reader();

    if (s_pendingCreateList.empty() && s_pendingDeleteList.empty() && cell == s_lastCell)
    {
        // (z1 - z2)^2 + (y1 - y2)^2 + (x1 - x2)^2 < updateDistance^2, in float (the 24 bit x87 unit).  The original sums dz^2 + dy^2 first and adds dx^2
        // last; at 24 bit the order decides positions within an ulp of the boundary
        const float dx = s_lastPosition.x - position_w.x;
        const float dy = s_lastPosition.y - position_w.y;
        const float dz = s_lastPosition.z - position_w.z;
        if ((dz * dz + dy * dy) + dx * dx < s_updateDistanceSquared)
            return;
    }
    s_lastCell = cell;
    s_lastPosition = position_w;
    FrameStutter::Scope stutterScope("snapshotUpdate");                   // diagnostics: the world snapshot's creates / deletes of a long frame

    // what the sphere tree says should be loaded around the position
    clearVector(s_queryList);
    tree().getRoot().findInRange(Sphere(position_w, 1.0f), nullptr, s_queryList);

    if (s_queryList.empty() && s_loadedList.empty())
        return;                                                           // (the original leaves the pending lists as they are)

    sortByPointer(s_queryList);
    sortByPointer(s_loadedList);

    clearVector(s_pendingCreateList);
    clearVector(s_pendingDeleteList);
    {
        // the merge: a node that is in the query only has to be created, one that is loaded only has to be deleted
        size_t queryIndex = 0;
        size_t loadedIndex = 0;
        const size_t querySize = s_queryList.size();
        const size_t loadedSize = s_loadedList.size();
        for (;;)
        {
            const Node *queryNode;
            if (queryIndex < querySize)
                queryNode = s_queryList[queryIndex];
            else if (loadedSize <= loadedIndex)
                break;
            else
                queryNode = nullptr;
            const Node *const loadedNode = loadedIndex < loadedSize ? s_loadedList[loadedIndex] : nullptr;

            if (!queryNode)
            {
                if (!loadedNode)
                {
                    ++queryIndex;
                    ++loadedIndex;
                }
                else
                {
                    s_pendingDeleteList.push_back(loadedNode);
                    ++loadedIndex;
                }
            }
            else if (!loadedNode)
            {
                s_pendingCreateList.push_back(queryNode);
                ++queryIndex;
            }
            else if (queryNode == loadedNode)
            {
                ++queryIndex;
                ++loadedIndex;
            }
            else if (reinterpret_cast<uintptr_t>(loadedNode) <= reinterpret_cast<uintptr_t>(queryNode))
            {
                s_pendingDeleteList.push_back(loadedNode);
                ++loadedIndex;
            }
            else
            {
                s_pendingCreateList.push_back(queryNode);
                ++queryIndex;
            }
        }
    }

    // (SWG_REPLAY_FIXED_STEP=1 only, setStableCreateOrderForTesting): the creates in network id order, not in the order of the nodes' addresses
    if (s_stableCreateOrder && !s_pendingCreateList.empty())
        std::stable_sort(s_pendingCreateList.begin(), s_pendingCreateList.end(), [](const Node *a, const Node *b) {
            if (a->getNetworkIdInt() != b->getNetworkIdInt())
                return a->getNetworkIdInt() < b->getNetworkIdInt();
            if (a->getObjectTemplateNameIndex() != b->getObjectTemplateNameIndex())
                return a->getObjectTemplateNameIndex() < b->getObjectTemplateNameIndex();
            return a->getCellIndex() < b->getCellIndex();
        });
    // create the nearest first (the distance is never computed in this build, see WorldSnapshot.h)
    if (!s_pendingCreateList.empty())
        StlportSort::sort(&s_pendingCreateList[0], &s_pendingCreateList[0] + s_pendingCreateList.size(), &WorldSnapshot::compareNodesForCreate);
    {
        const size_t createCount = std::min(s_pendingCreateList.size(), static_cast<size_t>(static_cast<unsigned>(s_maximumNumberOfCreatesPerFrame)));   // (the original compares the budget as an unsigned value: a negative budget is no limit)
        for (size_t i = 0; i < createCount; ++i)
        {
            const Node *const node = s_pendingCreateList[i];
            CreateErrorCode result = CEC_objectAlreadyExists;
            Object *const object = createObject(node, result);
            if (!object)
            {
                removeFromSphereTree(node);                               // the node can never be made: forget it
                ++s_counters.refused;
            }
            else
            {
                addObjectToWorld(object, node);
                ++s_counters.created;
            }
        }
    }

    // the cells that are visible get their contents
    {
        const std::vector<const CellProperty *> &cells = e.getVisibleCells();
        for (size_t i = 0; i < cells.size(); ++i)
        {
            const CellProperty *const visible = cells[i];
            if (!visible || visible == e.getWorldCellProperty())
                continue;
            Object *const owner = e.getCellOwner(visible);
            if (!owner || !e.isInWorld(owner))
                continue;
            const Node *const cellNode = r.find(e.getNetworkIdInt(owner));   // the low 32 bits of the cell's network id
            if (cellNode && !cellNode->isInWorld())
            {
                cellNode->addToWorld();
                for (int j = 0; j < cellNode->getNumberOfNodes(); ++j)
                {
                    const Node *const child = cellNode->getNode(j);
                    if (e.findObject(child->getNetworkIdInt()) == nullptr)
                    {
                        CreateErrorCode result = CEC_objectAlreadyExists;
                        Object *const object = createObject(child, result);
                        if (object)
                        {
                            addObjectToWorld(object, child);
                            ++s_counters.created;
                        }
                    }
                }
            }
        }
    }

    // delete the farthest first (only a node whose distance^2 reaches radius^2 + 128 goes)
    if (!s_pendingDeleteList.empty())
        StlportSort::sort(&s_pendingDeleteList[0], &s_pendingDeleteList[0] + s_pendingDeleteList.size(), &WorldSnapshot::compareNodesForDelete);
    {
        const size_t deleteCount = std::min(s_pendingDeleteList.size(), static_cast<size_t>(static_cast<unsigned>(s_maximumNumberOfDeletesPerFrame)));
        for (size_t i = 0; i < deleteCount; ++i)
        {
            const Node *const node = s_pendingDeleteList[i];
            const float radius = node->getRadius();
            const float radiusSquared = radius * radius;
            // (float)(radius^2) + 128.0 <= distance^2
            if (radiusSquared + 128.0f <= node->getDistanceSquaredTo())
            {
                node->removeFromWorld();
                Object *const object = e.findObject(node->getNetworkIdInt());
                if (object && e.isClientCachedOnly(object))
                {
                    if (e.isInWorld(object))
                        e.removeFromWorld(object);
                    e.destroyObject(object);
                    ++s_counters.deleted;
                }
                // erase the node from the loaded list (first match, order kept)
                NodeList::iterator it = std::find(s_loadedList.begin(), s_loadedList.end(), node);
                if (it != s_loadedList.end())
                    s_loadedList.erase(it);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the rest of the interface
// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool WorldSnapshot::isClientCached(int networkIdInt) { return reader().find(networkIdInt) != nullptr; }

void WorldSnapshot::removeObject(int networkIdInt)
{
    WorldSnapshotReaderWriter &r = reader();
    const Node *const node = r.find(networkIdInt);
    if (node && !node->isDeleted() && node->getSpatialSubdivisionHandle())
        removeFromSphereTree(node);
    r.removeNode(networkIdInt);
}

void WorldSnapshot::setDetailLevelBias(float detailLevelBias) { Node::setDetailLevelBias(detailLevelBias); }
float WorldSnapshot::getDetailLevelBias() { return Node::getDetailLevelBias(); }

// the radii of the nodes follow the detail level, so every node that is in the tree is taken out and put in again.  The original re-adds
// reader.getNode(k) for k < saved count (not the saved nodes themselves); that is kept.
void WorldSnapshot::detailLevelChanged()
{
    WorldSnapshotReaderWriter &r = reader();
    if (r.getNumberOfNodes() == 0)
        return;
    NodeList saveList;
    saveList.reserve(static_cast<size_t>(r.getNumberOfNodes()));
    for (int i = 0; i < r.getNumberOfNodes(); ++i)
    {
        const Node *const node = r.getNode(i);
        if (node->getSpatialSubdivisionHandle())
        {
            removeFromSphereTree(node);
            saveList.push_back(node);
        }
    }
    for (size_t i = 0; i < saveList.size(); ++i)
        addToSphereTree(r.getNode(static_cast<int>(i)));
}

void WorldSnapshot::loadIfClientCached(const NetworkId &networkId)
{
    const int64_t value = networkId.getValue();
    if (value > 0x7fffffffLL)
        return;
    const Node *node = reader().find(static_cast<int>(value));            // the low 32 bits
    if (!node)
        return;
    while (node->getParent())
        node = node->getParent();
    CreateErrorCode result = CEC_objectAlreadyExists;
    Object *const object = createObject(node, result);
    if (object)
        addObjectToWorld(object, node);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// state
// ---------------------------------------------------------------------------------------------------------------------------------------------------
WorldSnapshotReaderWriter &WorldSnapshot::getReader() { return reader(); }
WorldSnapshotSphereTree &WorldSnapshot::getSphereTree() { return tree(); }
const WorldSnapshot::NodeList &WorldSnapshot::getLoadedList() { return s_loadedList; }
const WorldSnapshot::NodeList &WorldSnapshot::getQueryList() { return s_queryList; }
const WorldSnapshot::NodeList &WorldSnapshot::getPendingCreateList() { return s_pendingCreateList; }
const WorldSnapshot::NodeList &WorldSnapshot::getPendingDeleteList() { return s_pendingDeleteList; }
const std::string &WorldSnapshot::getSceneName() { return s_sceneName; }
int WorldSnapshot::getNumberOfPreloadedTemplates() { return static_cast<int>(s_preloadList.size()); }
void WorldSnapshot::setTemplateNamesReadyHook(TemplateNamesReadyHook hook) { s_templateNamesReadyHook = hook; }
float WorldSnapshot::getUpdateDistanceSquared() { return s_updateDistanceSquared; }
const Vector &WorldSnapshot::getLastPosition() { return s_lastPosition; }
int WorldSnapshot::getMaximumNumberOfCreatesPerFrame() { return s_maximumNumberOfCreatesPerFrame; }
int WorldSnapshot::getMaximumNumberOfDeletesPerFrame() { return s_maximumNumberOfDeletesPerFrame; }

void WorldSnapshot::setLimits(float updateDistanceSquared, int maximumCreatesPerFrame, int maximumDeletesPerFrame)
{
    s_updateDistanceSquared = updateDistanceSquared;
    s_maximumNumberOfCreatesPerFrame = maximumCreatesPerFrame;
    s_maximumNumberOfDeletesPerFrame = maximumDeletesPerFrame;
}

void WorldSnapshot::setStableCreateOrderForTesting(bool on) { s_stableCreateOrder = on; }

void WorldSnapshot::setEnvironment(bool singlePlayer, bool ignorePobChanges, bool preloadWorldSnapshot)
{
    s_singlePlayer = singlePlayer;
    s_ignorePobChanges = ignorePobChanges;
    s_preloadWorldSnapshot = preloadWorldSnapshot;
}
bool WorldSnapshot::getSinglePlayerSwitch() { return s_singlePlayer; }
bool WorldSnapshot::getIgnorePobChangesSwitch() { return s_ignorePobChanges; }
bool WorldSnapshot::getPreloadWorldSnapshotSwitch() { return s_preloadWorldSnapshot; }

const WorldSnapshot::Counters &WorldSnapshot::getCounters() { return s_counters; }
void WorldSnapshot::resetCounters() { s_counters.created = s_counters.refused = s_counters.deleted = 0; }
