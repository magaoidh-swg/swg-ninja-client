// WorldSnapshot.h -- clientGame WorldSnapshot: the static world of the client.  It loads "snapshot/<scene>.ws" (shared utility WorldSnapshotReaderWriter) plus the
// buildout area tables of the scene, keeps every root node in a sphere tree and, every frame, creates / deletes the client cached objects of the nodes the
// reference position is inside of: buildings together with their cells and the objects inside, trees, rocks, lamps ...
//
//
//   * ids are 32 bit, nodes have no event name, there is no setExcludeArea / addObject / moveObject / event objects;
//   * the buildout comes from datatables/buildout/areas_<scene>.iff (columns area, x1, z1) and datatables/buildout/<scene>/<area>.iff (no objid / container
//     columns): ids are -30000 * (area row + 1) + n, n counts the rows whose shared template exists; cells are the rows of a CCLT template, a SBOT template
//     starts a new building, the container of a row with cell_index k > 0 is cell k of the current building;
//   * the buildout is read only when the .ws loaded; every root node (buildout ones too) goes into the sphere tree;
//   * update never computes Node::distanceSquaredTo (has no caller): the create / delete orders are decided by pointer order and the introsort of
//     STLport on equal keys, and the delete branch (distance^2 >= radius^2 + 128) can only trigger when somebody set the distance;
//   * the creates are limited by maximumNumberOfCreatesPerFrame / ...DeletesPerFrame (both 1000 by default), updateDistance defaults to 4 m;
//   * the pob check is skipped only when single player AND worldSnapshotIgnorePobChanges.
// Engine seam: every operation on Objects, ObjectTemplates and the renderer goes through WorldSnapshot::Engine so that the decision logic can be run
// with recording doubles (tests/snapshot); the default engine binds the real classes.
#ifndef SWG_CLIENT_GAME_SNAPSHOT_WORLDSNAPSHOT_H
#define SWG_CLIENT_GAME_SNAPSHOT_WORLDSNAPSHOT_H

#include "Sphere.h"
#include "SphereTree.h"
#include "Transform.h"
#include "Vector.h"
#include "WorldSnapshotReaderWriter.h"

#include <cstdint>
#include <string>
#include <vector>

class CellProperty;
class ConfigFile;
class NetworkId;
class Object;
class ObjectTemplate;

// the extent of a node for the sphere tree (Node::getSphere, the zero sphere for a null node)
class NodeSphereExtentAccessor : public BaseSphereTreeAccessor<const WorldSnapshotReaderWriter::Node *, NodeSphereExtentAccessor>
{
public:
    static Sphere getExtent(const WorldSnapshotReaderWriter::Node *node) { return node ? node->getSphere() : Sphere::zero; }
};

typedef SphereTree<const WorldSnapshotReaderWriter::Node *, NodeSphereExtentAccessor> WorldSnapshotSphereTree;

class WorldSnapshot
{
public:
    typedef WorldSnapshotReaderWriter::Node Node;
    typedef std::vector<const Node *> NodeList;

    // why a node did not become an object (the out parameter; values are the stores of the original)
    enum CreateErrorCode
    {
        CEC_objectAlreadyExists = 0,
        CEC_orphanedAtOrigin = 1,
        CEC_mismatchedPobCrc = 2,
        CEC_tooCloseToOrigin = 3
    };

    // ---- the engine seam ----------------------------------------------------------------------------------------------------------------------
    class Engine
    {
    public:
        virtual ~Engine() {}
        // NetworkIdManager::getObjectById for NetworkId(lo = id, hi = id >> 31)
        virtual Object *findObject(int networkIdInt) = 0;
        virtual bool isInWorld(const Object *object) = 0;
        virtual void addToWorld(Object *object) = 0;                         // Object::addToWorld
        virtual void removeFromWorld(Object *object) = 0;                    // Object::removeFromWorld
        virtual void destroyObject(Object *object) = 0;                      // deletes the object
        virtual bool isClientCachedOnly(Object *object) = 0;                 // ContainerInterface::isClientCachedOnly
        // object templates
        virtual const ObjectTemplate *fetchTemplate(const char *objectTemplateName) = 0;    // null when the file does not load
        virtual uint32_t fetchTemplateTag(uint32_t crc) = 0;                 // the template's getId, then release; 0 when the crc is unknown
        virtual bool lookUpTemplateName(uint32_t crc, std::string &name) = 0;   // ObjectTemplateList::lookUp(crc) (the file name of the crc; false = unknown)
        virtual void preloadTemplate(const ObjectTemplate *objectTemplate) = 0;             // ObjectTemplate::preloadAssets
        virtual void releaseTemplate(const ObjectTemplate *objectTemplate) = 0;             // ObjectTemplate::releaseReference
        virtual const char *getPortalLayoutFileName(const ObjectTemplate *objectTemplate) = 0;   // the string's characters
        virtual bool extractPortalLayoutCrc(const char *fileName, uint32_t &portalLayoutCrc) = 0;
        virtual Object *createObjectFromTemplate(const ObjectTemplate *objectTemplate) = 0;  // ObjectTemplate::createObject
        // the steps of the creation sequence (see createObject)
        virtual void setClientCached(Object *object) = 0;
        virtual void setTransform(Object *object, const Transform &transform_p) = 0;        // copies the transform and notifies positionAndRotationChanged
        virtual void setNetworkId(Object *object, int networkIdInt) = 0;
        virtual void createDefaultController(Object *object) = 0;            // ClientObject::createDefaultController
        virtual void addObjectNotifications(Object *object) = 0;             // RenderWorld::addObjectNotifications
        virtual void beginBaselines(Object *object) = 0;
        virtual void setContainedBy(Object *object, int containerIdInt) = 0; // ContainedByProperty::setContainedBy (local = true)
        virtual bool hasPortalProperty(Object *object) = 0;                  // Object::getPortalProperty != 0
        virtual bool setCellIfCellObject(Object *object, int cellIndex) = 0; // dynamic_cast<CellObject *>; sets the cell number when it differs; true = was a cell
        virtual void addPortalCrossingNotification(Object *object) = 0;      // CellProperty::addPortalCrossingNotification
        virtual void endBaselines(Object *object) = 0;                       // ClientObject::endBaselines
        // cells
        virtual const std::vector<const CellProperty *> &getVisibleCells() = 0;             // RenderWorld::getVisibleCells
        virtual const CellProperty *getWorldCellProperty() = 0;
        virtual Object *getCellOwner(const CellProperty *cell) = 0;          // the owner object of the cell property
        virtual int getNetworkIdInt(const Object *object) = 0;               // low 32 bits of Object::getNetworkId
        // Game::getSinglePlayer and ConfigClientGame::getWorldSnapshotIgnorePobChanges
        virtual bool getSinglePlayer() = 0;
        virtual bool getIgnorePobChanges() = 0;
        // ConfigClientGame::getPreloadWorldSnapshot
        virtual bool getPreloadWorldSnapshot() = 0;
        // seconds since the stopwatch of preloadSomeAssets was started (QueryPerformanceCounter based)
        virtual float getPreloadSplitTime(int64_t startCounter) = 0;
        virtual int64_t getCounter() = 0;
    };

    // the default engine: the real Object / ObjectTemplate / RenderWorld classes
    static Engine &getDefaultEngine();
    // replaces the engine (tests); null restores the default.  Returns the previous one.
    static Engine *setEngine(Engine *newEngine);
    static Engine &getEngine();

    // ---- the original interface ---------------------------------------------------------------------------------------------------------------
    // registers the debug flags (ClientGame/WorldSnapshot), the detail level callback and reads updateDistance (4.0), maximumNumberOfCreatesPerFrame (1000)
    // and maximumNumberOfDeletesPerFrame (1000) of the config file section "ClientGame/WorldSnapshot".  `config` may be null (the defaults apply).
    static void install(const ConfigFile *config);
    static void remove();
    static bool isInstalled();

    static void load(const char *sceneName);                                   // a scene that is already loaded is only reset
    static void unload();
    static void preloadSomeAssets();
    static int getLoadingPercent();
    static bool donePreloading();
    static void update(const CellProperty *cell, const Vector &position_w);
    static bool isClientCached(int networkIdInt);
    static void removeObject(int networkIdInt);
    static void setDetailLevelBias(float detailLevelBias);
    static float getDetailLevelBias();
    static void detailLevelChanged();
    // the server sent an object that has a node: make its root node an object now (ids above INT_MAX are ignored)
    static void loadIfClientCached(const NetworkId &networkId);

    // ---- pieces the tests call directly --------------------------------------------------------------------------------------------------------
    static Object *createObject(const Node *node, CreateErrorCode &result);
    static void addObjectToWorld(Object *object, const Node *node);
    static bool compareNodesForCreate(const Node *a, const Node *b);
    static bool compareNodesForDelete(const Node *a, const Node *b);

    // ---- state (read only) -------------------------------------------------------------------------------------------------------------------
    static WorldSnapshotReaderWriter &getReader();
    static WorldSnapshotSphereTree &getSphereTree();
    static const NodeList &getLoadedList();
    static const NodeList &getQueryList();
    static const NodeList &getPendingCreateList();
    static const NodeList &getPendingDeleteList();
    static const std::string &getSceneName();
    static int getNumberOfPreloadedTemplates();
    static float getUpdateDistanceSquared();
    static const Vector &getLastPosition();                                    // the position of the last update that passed the gate
    static int getMaximumNumberOfCreatesPerFrame();
    static int getMaximumNumberOfDeletesPerFrame();
    static void setLimits(float updateDistanceSquared, int maximumCreatesPerFrame, int maximumDeletesPerFrame);   // tests
    // Test harness only, no original counterpart: the creates of an update in the order of the nodes' network ids instead of their addresses.
    // The pointer order (above) follows where the node pool's blocks landed in the heap, which differs from process to process; the objects of a frame are then
    // made, and draw from the shared random generator (particle emitters, the flags' unload timers), in another order, and the fountain's spray differs between
    // two runs of the same frame-locked replay.  Set by runWorldReplay under SWG_REPLAY_FIXED_STEP=1; off (the default) changes nothing.
    static void setStableCreateOrderForTesting(bool on);

    // the three switches the default engine answers (they are ConfigClientGame / Game values of the original): Game::getSinglePlayer
    // ConfigClientGame worldSnapshotIgnorePobChanges and preloadWorldSnapshot (true: the original defaults it to "the memory limit is
    // above 374 MB").  install(config) reads the two config keys from section [ClientGame].
    static void setEnvironment(bool singlePlayer, bool ignorePobChanges, bool preloadWorldSnapshot);

    // New code, not in the original: called by load with the reader once the snapshot and the buildout are read, right before the first preload
    // slice, so that the faster loading can read the object templates ahead while the slice runs.  Null (the default): nothing.
    typedef void (*TemplateNamesReadyHook)(const WorldSnapshotReaderWriter &reader);
    static void setTemplateNamesReadyHook(TemplateNamesReadyHook hook);
    static bool getSinglePlayerSwitch();
    static bool getIgnorePobChangesSwitch();
    static bool getPreloadWorldSnapshotSwitch();

    // statistics of this reconstruction (the original has none; the world render report prints them)
    struct Counters
    {
        int created;        // objects made by update / loadIfClientCached
        int refused;        // createObject returned null in update
        int deleted;        // objects removed by update
    };
    static const Counters &getCounters();
    static void resetCounters();

private:
    WorldSnapshot();
};

#endif
