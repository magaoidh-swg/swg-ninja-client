// ClientProceduralTerrainAppearance: the appearance object.  The flora / water / environment / shader managers come through
// Collaborators (src/client/terrain/wiring); the debug drawing is not implemented.
#include "ClientProceduralTerrainAppearance.h"

#include "Camera.h"
#include "ClientImprovements.h"
#include "CollisionInfo.h"   // the layout TerrainCollisionInfo mirrors
#include "ClientTerrainArrayPools.h"
#include "ClientTerrainClientChunk.h"
#include "ClientTerrainLevelOfDetail.h"
#include "ClientTerrainRadarMap.h"
#include "ClientTerrainShaderSet.h"
#include "ClientTerrainSorter.h"
#include "ConfigClientTerrain.h"
#include "ConfigSharedTerrain.h"
#include "DPVS.h"
#include "FastAlters.h"
#include "Graphics.h"
#include "IndexedTriangleList.h"
#include "Log.h"
#include "Object.h"
#include "Os.h"
#include "PerThreadData.h"
#include "Rectangle2d.h"
#include "RenderWorld.h"
#include "Report.h"
#include "TerrainObject.h"
#include "TerrainQuadTree.h"
#include "Transform.h"
#include "Volume.h"
#include "X87Precision.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <unordered_map>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <process.h>

typedef TerrainQuadTree::Node Node;
typedef ClientProceduralTerrainAppearance::ChunkRequest Request;

// collide writes a TerrainCollisionInfo into the CollisionInfo its caller passes as void *: the fields must coincide on
// both the x86 and the x64 build (with an int first member the x64 build would write the hit 4 bytes too low)
SWG_PORTABLE_LAYOUT(offsetof(TerrainCollisionInfo, point) == offsetof(CollisionInfo, m_point), "TerrainCollisionInfo::point is CollisionInfo::m_point");
SWG_PORTABLE_LAYOUT(offsetof(TerrainCollisionInfo, normal) == offsetof(CollisionInfo, m_normal), "TerrainCollisionInfo::normal is CollisionInfo::m_normal");
SWG_PORTABLE_LAYOUT(offsetof(TerrainCollisionInfo, distance) == offsetof(CollisionInfo, m_time), "TerrainCollisionInfo::distance is CollisionInfo::m_time");
SWG_PORTABLE_LAYOUT(sizeof(TerrainCollisionInfo) <= sizeof(CollisionInfo), "TerrainCollisionInfo fits a CollisionInfo");

namespace
{
    ClientProceduralTerrainAppearance::Collaborators *s_defaultCollaborators = nullptr;

    // improvement: the appearance reuseHeight answers for (the newest; cleared by its destructor).  Main thread: the ground queries of the alters.
    const ClientProceduralTerrainAppearance *s_reuseAppearance = nullptr;

    // the options of the appearances that ClientProceduralTerrainAppearanceTemplate::createAppearance makes: the original's worker thread
    ClientProceduralTerrainAppearance::Options makeCreateAppearanceOptions()
    {
        ClientProceduralTerrainAppearance::Options options;
        options.useWorkerThread = true;
        return options;
    }
    ClientProceduralTerrainAppearance::Options s_createAppearanceOptions = makeCreateAppearanceOptions();

    const char *const kWorkerThreadName = "ClientTerrain";        // the Thread name

    int s_installCount = 0;                         // the original installs / removes the pools in every constructor / destructor (a single appearance exists at a time)

    int s_maximumRegionChunks = 0;                  // the largest region rebuild so far (a debug statistic)

    // the managerMask of Collaborators::invalidateFloraRectangle: bit 0 the static non collidable, bit 1 the dynamic far, bit 2 the dynamic near flora manager
    const unsigned kAllFloraManagers = 7u;
    const unsigned kFarAndStaticFloraManagers = 3u;
    const unsigned kDynamicNearFloraManager = 4u;

    // ---- improvement (new code, no counterpart in the original): [ClientImprovements] safeTeardown, see ClientProceduralTerrainAppearance.h ----
    bool s_safeTeardown = false;                    // off until SetupClientTerrain::install configures it: the original's order
    ClientProceduralTerrainAppearance::TeardownReport s_lastTeardownReport;      // main thread only (destructors)

    // TerrainObject's destroying function: the terrain object is still whole (its properties, its appearance); stop the worker of its appearance now
    void stopWorkerOfTerrainObject(TerrainObject &terrainObject)
    {
        if (ClientProceduralTerrainAppearance *const appearance = dynamic_cast<ClientProceduralTerrainAppearance *>(terrainObject.getAppearance()))
            appearance->stopWorkerForTeardown();
    }

    double now()
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    // Tree order helper: the pre order walk of the original's explicit stack (children pushed in reverse so that the first child is visited first)
    template <class F> void forEachNode(TerrainQuadTree &tree, F function)
    {
        TerrainQuadTree::Iterator it = tree.getIterator();
        for (Node *node = it.getCurNode(); node; node = it.descend())
            function(node);
    }
}

// =====================================================================================================================================
// Collaborators: the defaults are "no such manager" (the original's null checks)
// =====================================================================================================================================

int ClientProceduralTerrainAppearance::Collaborators::getFrameNumber() const { return Graphics::getFrameNumber(); }
bool ClientProceduralTerrainAppearance::Collaborators::createsFloraObjects() const { return true; }
void ClientProceduralTerrainAppearance::Collaborators::addChunkToWorld(ClientChunk &chunk) { chunk.addChunkToWorld(); }
void ClientProceduralTerrainAppearance::Collaborators::removeChunkFromWorld(ClientChunk &chunk) { chunk.removeChunkFromWorld(); }
DPVS::Object *ClientProceduralTerrainAppearance::Collaborators::createDpvsObject(void *userPointer) { return RenderWorld::createGlobalObject(userPointer); }
void ClientProceduralTerrainAppearance::Collaborators::destroyDpvsObject(DPVS::Object *object) { if (object) object->release(); }
ClientTerrainBlend::Resolver *ClientProceduralTerrainAppearance::Collaborators::createShaderManager(const ProceduralTerrainAppearanceTemplate &) { return nullptr; }
void ClientProceduralTerrainAppearance::Collaborators::destroyShaderManager(ClientTerrainBlend::Resolver *) {}
const Shader *ClientProceduralTerrainAppearance::Collaborators::getEnvironmentDot3ShaderKey() const { return nullptr; }
void ClientProceduralTerrainAppearance::Collaborators::alterFlora(float) {}
void ClientProceduralTerrainAppearance::Collaborators::preRenderFlora(const Camera *) {}
void ClientProceduralTerrainAppearance::Collaborators::appearanceCreated(ClientProceduralTerrainAppearance &) {}
void ClientProceduralTerrainAppearance::Collaborators::appearanceDestroying(ClientProceduralTerrainAppearance &) {}
void ClientProceduralTerrainAppearance::Collaborators::renderFlora() {}
void ClientProceduralTerrainAppearance::Collaborators::invalidateFloraRectangle(const float[4], unsigned) {}
bool ClientProceduralTerrainAppearance::Collaborators::collideStaticFlora(const Vector &, const Vector &, void *) { return false; }
bool ClientProceduralTerrainAppearance::Collaborators::approximateCollideStaticFlora(const Vector &, const Vector &, void *) { return false; }
void ClientProceduralTerrainAppearance::Collaborators::addClearNonCollidableFloraObject(const Object *, const ClearFloraEntryList &) {}
void ClientProceduralTerrainAppearance::Collaborators::removeClearNonCollidableFloraObject(const Object *) {}
void ClientProceduralTerrainAppearance::Collaborators::alterWater(float) {}
void ClientProceduralTerrainAppearance::Collaborators::renderWater() {}
bool ClientProceduralTerrainAppearance::Collaborators::hasEnvironment() const { return false; }
void ClientProceduralTerrainAppearance::Collaborators::alterEnvironment(float) {}
void ClientProceduralTerrainAppearance::Collaborators::renderEnvironment() {}
bool ClientProceduralTerrainAppearance::Collaborators::getPauseEnvironment() const { return false; }
void ClientProceduralTerrainAppearance::Collaborators::setPauseEnvironment(bool) {}
swg::terrain::PackedRgb ClientProceduralTerrainAppearance::Collaborators::getClearColor() const { swg::terrain::PackedRgb black = { 0, 0, 0 }; return black; }
swg::terrain::PackedRgb ClientProceduralTerrainAppearance::Collaborators::getFogColor() const { swg::terrain::PackedRgb black = { 0, 0, 0 }; return black; }
float ClientProceduralTerrainAppearance::Collaborators::getFogDensity() const { return 0.0f; }
float ClientProceduralTerrainAppearance::Collaborators::getTime() const { return 0.0f; }
void ClientProceduralTerrainAppearance::Collaborators::getTime(int &hour, int &minute) const { hour = 0; minute = 0; }
void ClientProceduralTerrainAppearance::Collaborators::setTime(float, bool) {}
bool ClientProceduralTerrainAppearance::Collaborators::isDay() const { return true; }

void ClientProceduralTerrainAppearance::setDefaultCollaborators(Collaborators *collaborators) { s_defaultCollaborators = collaborators; }
ClientProceduralTerrainAppearance::Collaborators &ClientProceduralTerrainAppearance::getDefaultCollaborators()
{
    static Collaborators s_fallback;
    return s_defaultCollaborators ? *s_defaultCollaborators : s_fallback;
}

// =====================================================================================================================================
// the private state
// =====================================================================================================================================

struct ClientProceduralTerrainAppearance::Impl
{
    // what the level of detail reads from the appearance (the chunk width, the frame number, the three ClientChunk members)
    class Owner : public LevelOfDetail::Owner
    {
    public:
        explicit Owner(ClientProceduralTerrainAppearance &appearance) : m_appearance(appearance) {}
        virtual float getChunkWidthInMeters() const { return m_appearance.getChunkWidthInMeters(); }
        virtual int getFrameNumber() const { return m_appearance.m_collaborators->getFrameNumber(); }
        virtual void addChunkToWorld(LevelOfDetail::Chunk *chunk) { m_appearance.m_collaborators->addChunkToWorld(*static_cast<ClientChunk *>(chunk)); }
        virtual void removeChunkFromWorld(LevelOfDetail::Chunk *chunk) { m_appearance.m_collaborators->removeChunkFromWorld(*static_cast<ClientChunk *>(chunk)); }
        virtual void setChunkNeighborMask(LevelOfDetail::Chunk *chunk, unsigned mask) { static_cast<ClientChunk *>(chunk)->setNeighborMask(mask); }
    private:
        ClientProceduralTerrainAppearance &m_appearance;
    };

    explicit Impl(ClientProceduralTerrainAppearance &appearance)
        : owner(appearance), frustumWorld(6), gate(false), exitRequested(false), thread(nullptr), threadId(0), perThreadData(false), chunksBuiltByWorker(0),
          safeTeardown(s_safeTeardown), stoppedBeforeOwnerTeardown(false), lateBuilds(0) {}

    // Thread::threadFunc around MemberFunctionThreadZero<ClientProceduralTerrainAppearance>::run: the thread is
    // named (Os::setThreadName), gets its per thread data (PerThreadData::threadInstall, when the process has them: a test without PerThreadData::install
    // has none) and runs the worker; when the worker returns the data go again and the thread ends (Thread::kill -> _endthreadex)
    static unsigned __stdcall threadEntry(void *data)
    {
        ClientProceduralTerrainAppearance *const appearance = static_cast<ClientProceduralTerrainAppearance *>(data);
        Os::setThreadName(GetCurrentThreadId(), kWorkerThreadName);
        const bool perThread = appearance->m_impl->perThreadData;
        if (perThread)
            PerThreadData::threadInstall();
        appearance->workerMain();
        if (perThread)
            PerThreadData::threadRemove();
        return 0;
    }

    // inner loop: take the queued request with the largest priority, build its chunk without the lock, hand it over (at most `maximumChunks`, 0 = all)
    int process(ClientProceduralTerrainAppearance &appearance, std::unique_lock<std::recursive_mutex> &lock, int maximumChunks)
    {
        int created = 0;
        while (!pending.empty() && !exitRequested && (maximumChunks <= 0 || created < maximumChunks))
        {
            std::multimap<int, Request>::iterator last = std::prev(pending.end());
            Request request = last->second;
            erasePending(last);                                                // after (the predecessor of the header) and the rebalance
            request.chunk = nullptr;
            inProgress.push_back(request);
            // diagnostics only, with safeTeardown on or off: a build for an owner whose ~Object has begun (Object::isDestroyed: set before its properties go) reads a dying
            // owner in createClientChunk (Appearance::setOwner -> Object::getProperty).  The owner's storage is still valid here (the worker is stopped before ~Object ends).
            if (const Object *const buildOwner = appearance.getOwner())
                if (buildOwner->isDestroyed())
                    ++lateBuilds;
            lock.unlock();
            ClientChunk *chunk = appearance.createClientChunk(request.x, request.z, request.size, 0);
            lock.lock();
            inProgress.back().chunk = chunk;
            ++created;
        }
        return created;
    }

    // ---- the queue of requests with an index by chunk (new code, no counterpart in the original) -------------------------------------------------------------
    // The original finds a queued request of a chunk by walking the whole queue for every request of every frame.  That walk is
    // costly once the queue holds thousands of requests, which happens while the player travels and the chunks are built by the inline pump (at most
    // Options::maximumChunksPerPump a frame) instead of the worker thread.  The index finds the same entry the
    // walk finds -- the first one in the queue's order: the lowest priority, and among equal priorities the one queued first (std::multimap::insert puts an equal
    // key behind the others) -- so the queue, its order and every decision stay the original's.
    struct ChunkKey
    {
        int x, z, size;
        bool operator==(const ChunkKey &other) const { return x == other.x && z == other.z && size == other.size; }
    };
    struct ChunkKeyHash
    {
        size_t operator()(const ChunkKey &k) const
        {
            return static_cast<size_t>(static_cast<uint32_t>(k.x) * 73856093u) ^ static_cast<size_t>(static_cast<uint32_t>(k.z) * 19349663u) ^
                   static_cast<size_t>(static_cast<uint32_t>(k.size) * 83492791u);
        }
    };
    typedef std::multimap<int, Request>::iterator PendingIterator;
    typedef std::unordered_map<ChunkKey, std::vector<PendingIterator>, ChunkKeyHash> PendingIndex;
    static ChunkKey keyOf(const Request &request)
    {
        ChunkKey key = { request.x, request.z, request.size };
        return key;
    }

    PendingIterator insertPending(int priority, const Request &request)
    {
        const PendingIterator it = pending.insert(std::make_pair(priority, request));
        pendingIndex[keyOf(request)].push_back(it);                       // the entries of a key in the order they were queued
        return it;
    }
    void unindex(PendingIterator it)
    {
        const PendingIndex::iterator entry = pendingIndex.find(keyOf(it->second));
        if (entry == pendingIndex.end())
            return;
        std::vector<PendingIterator> &list = entry->second;
        const std::vector<PendingIterator>::iterator position = std::find(list.begin(), list.end(), it);
        if (position != list.end())
            list.erase(position);
        if (list.empty())
            pendingIndex.erase(entry);
    }
    void erasePending(PendingIterator it)
    {
        unindex(it);
        pending.erase(it);
    }
    void erasePendingRange(PendingIterator first, PendingIterator last)
    {
        for (PendingIterator it = first; it != last; ++it)
            unindex(it);
        pending.erase(first, last);
    }
    void clearPending()
    {
        pending.clear();
        pendingIndex.clear();
    }
    // the entry the original's walk from the front of the queue finds first (pending.end() when the chunk is not queued)
    PendingIterator findPending(const Request &request)
    {
        const PendingIndex::const_iterator entry = pendingIndex.find(keyOf(request));
        if (entry == pendingIndex.end() || entry->second.empty())
            return pending.end();
        PendingIterator best = entry->second.front();
        for (size_t i = 1; i < entry->second.size(); ++i)
            if (entry->second[i]->first < best->first)                    // a lower priority comes first; an equal one queued later comes after `best`
                best = entry->second[i];
        return best;
    }

    Owner owner;
    Volume frustumWorld;                                    // +0x1dc
    std::vector<Request> regionChunks;                      // +0x1f4: the chunks under an invalidated region, rebuilt by the worker
    std::vector<Rectangle2d> invalidatedRegions;            // +0x1f8
    mutable std::recursive_mutex mutex;                     // +0x20c CRITICAL_SECTION (recursive: it is entered again with the lock held)
    Gate gate;                                              // +0x224 Gate "work available": a manual reset event, created closed
    bool exitRequested;                                     // +0x230
    std::multimap<int, Request> pending;                    // +0x234 key = priority; the worker takes the LARGEST key (the nearest, most urgent chunk) first
    PendingIndex pendingIndex;                              // the entries of `pending` by chunk (not in the original, see above)
    std::vector<Request> inProgress;                        // +0x238
    HANDLE thread;                                          // +0x228 the Thread (its handle: Thread +4, _beginthreadex in Thread::start)
    unsigned threadId;                                      // Thread +8
    bool perThreadData;                                     // the constructing thread has per thread data: the worker gets its own (Thread::threadFunc)
    std::atomic<int> chunksBuiltByWorker;                   // diagnostics: the chunks the worker thread built
    // improvement (not in the original): the safeTeardown mode this appearance was made with, whether its worker was stopped while the owner was still whole,
    // and (diagnostics) the builds taken for an owner in teardown
    const bool safeTeardown;
    bool stoppedBeforeOwnerTeardown;
    std::atomic<int> lateBuilds;
};

// =====================================================================================================================================
// construction
// =====================================================================================================================================

// The order of the original is kept where it matters: the base, the containers, the pool installs, the
// shader manager, the quad tree, the environment, the request containers, the level of detail, the global DPVS object.
ClientProceduralTerrainAppearance::ClientProceduralTerrainAppearance(const ProceduralTerrainAppearanceTemplate *appearanceTemplate, Collaborators *collaborators, const Options &options)
    : ProceduralTerrainAppearance(appearanceTemplate),
      m_collaborators(collaborators ? collaborators : &getDefaultCollaborators()),
      m_options(options),
      m_quadTree(nullptr),
      m_shaderManager(nullptr),
      m_levelOfDetail(nullptr),
      m_impl(nullptr),
      m_renderedChunkCount(0),
      m_chunkBuildSeconds(0.0f),
      m_chunkGenerateSeconds(0.0f),
      m_chunksBuilt(0),
      m_workerState(0),
      m_regionRebuildRunning(false),
      m_dpvsObject(nullptr),
      m_lastUpdateComplete(false)
{
    m_radarMaps[0] = nullptr;
    m_radarMaps[1] = nullptr;
    m_lastReferencePosition[0] = 0.0f;
    m_lastReferencePosition[1] = 0.0f;
    m_lastReferencePosition[2] = 0.0f;
    m_impl = new Impl(*this);

    if (s_installCount++ == 0)
    {
        ClientTerrainArrayPools::install(options.warmCache);
        ShaderSet::install();
        ClientTerrainSorter::install();
        // the ClientChunk memory block manager: plain new / delete
    }
    setClient();

    const ProceduralTerrainAppearanceTemplate &terrainTemplate = *appearanceTemplate;
    // The original's step in which every shader family fetches its surface properties ObjectTemplate (when the file exists) is not done here: the shared
    // TerrainShaderGroup::getFamilySurfaceProperties fetches on demand
    m_shaderManager = m_collaborators->createShaderManager(terrainTemplate);

    // TerrainQuadTree(ftol(mapWidth / chunkWidth), chunkWidth)
    {
        const X87::Rounder rd;
        const float chunkWidth = terrainTemplate.getChunkWidthInMeters();
        const float mapWidth = terrainTemplate.getMapWidthInMeters();
        m_quadTree = new TerrainQuadTree(static_cast<int>(rd(static_cast<double>(mapWidth) / static_cast<double>(chunkWidth))), chunkWidth);
    }
    // Not built here (the collaborators build them in appearanceCreated below): the radial flora managers (created when the file defines flora tiers and ConfigClientTerrain
    // getEnableFlora), the water managers and the boundary scan (DOT3 and ClientGlobalWaterManager2), the environment.
    ClientChunk::setDot3ShaderKey(m_collaborators->getEnvironmentDot3ShaderKey());

    m_radarMaps[0] = new ClientTerrainRadarMap(*this, *m_quadTree, terrainTemplate.getNumberOfTilesPerChunk(), m_pad);
    m_radarMaps[1] = new ClientTerrainRadarMap(*this, *m_quadTree, terrainTemplate.getNumberOfTilesPerChunk(), m_pad);     // +0x248
    m_levelOfDetail = new LevelOfDetail(m_impl->owner);
    m_dpvsObject = m_collaborators->createDpvsObject(this);
    m_collaborators->appearanceCreated(*this);                                               // the flora / water / environment managers of the owner
    ClientChunk::setDot3ShaderKey(m_collaborators->getEnvironmentDot3ShaderKey());          // after the environment exists

    // starts the worker after the environment and before the radar maps / the level of detail / the DPVS object (it waits on the closed gate until the first
    // request is queued, so its place among the constructor's steps changes nothing); here it starts last, after the owner's managers (appearanceCreated) exist
    if (m_options.useWorkerThread)
        startWorker();

    // improvement: the newest appearance answers TerrainObject::getHeightReusing (used only with [ClientImprovements] fastObjectWork on)
    s_reuseAppearance = this;
    TerrainObject::setHeightReuser(&ClientProceduralTerrainAppearance::reuseHeight);
}

// With [ClientImprovements] safeTeardown on the worker stops before anything else goes (the owning TerrainObject's destructor
// has usually stopped it already, before the owner's properties went); with the key off the stop stays at the original's place below.
ClientProceduralTerrainAppearance::~ClientProceduralTerrainAppearance()
{
    if (s_reuseAppearance == this)
        s_reuseAppearance = nullptr;                                                         // reuseHeight answers for it no more
    if (m_impl->safeTeardown)
        stopWorkerForTeardown();
    m_collaborators->appearanceDestroying(*this);                                            // the owner's flora / water / environment managers go
    // every chunk leaves the world first
    forEachNode(*m_quadTree, [this](Node *node) { if (node->getChunk()) m_collaborators->removeChunkFromWorld(*static_cast<ClientChunk *>(node->getChunk())); });
    delete m_levelOfDetail;
    m_levelOfDetail = nullptr;
    delete m_radarMaps[0];
    delete m_radarMaps[1];
    m_radarMaps[0] = nullptr;
    m_radarMaps[1] = nullptr;
    stopWorker();                                                                            // the original's place (nothing left to do after a safeTeardown stop)
    // diagnostics, with safeTeardown on or off: what this teardown did, for the log and the tests
    {
        TeardownReport report;
        report.safeTeardown = m_impl->safeTeardown;
        report.workerStoppedBeforeOwnerTeardown = m_impl->stoppedBeforeOwnerTeardown;
        report.lateBuilds = m_impl->lateBuilds.load();
        report.builtByWorker = m_impl->chunksBuiltByWorker.load();
        s_lastTeardownReport = report;
        if (m_options.useWorkerThread)
            Log::write("ClientProceduralTerrainAppearance: teardown: safeTeardown=%d lateBuilds=%d builtByWorker=%d (%s)", report.safeTeardown ? 1 : 0,
                       report.lateBuilds, report.builtByWorker,
                       report.workerStoppedBeforeOwnerTeardown ? "the worker stopped before its terrain object's teardown"
                                                               : "the worker stopped in the appearance's destructor, after the owner's properties: the original's order");
    }
    {
        std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
        m_impl->clearPending();
        for (size_t i = 0; i < m_impl->inProgress.size(); ++i)
        {
            delete static_cast<ClientChunk *>(m_impl->inProgress[i].chunk);                  // the chunks the worker made and nobody took
            m_impl->inProgress[i].chunk = nullptr;
        }
        m_impl->inProgress.clear();
    }
    m_collaborators->destroyShaderManager(m_shaderManager);
    m_shaderManager = nullptr;
    ClientChunk::setDot3ShaderKey(nullptr);
    m_collaborators->destroyDpvsObject(m_dpvsObject);
    m_dpvsObject = nullptr;
    delete m_quadTree;                                                                        // deletes every chunk
    m_quadTree = nullptr;
    if (--s_installCount == 0)
    {
        ClientTerrainSorter::remove();
        ShaderSet::remove();
        ClientTerrainArrayPools::remove();
    }
    delete m_impl;
    m_impl = nullptr;
}

// =====================================================================================================================================
// chunk creation
// =====================================================================================================================================

// the arithmetic follows the original's x87 sequence: fild / fmul / fsub / fstp in that order
ClientProceduralTerrainAppearance::ClientChunk *ClientProceduralTerrainAppearance::createClientChunk(int x, int z, int size, unsigned hasLargerNeighborFlags)
{
    const X87::Rounder rd;
    const ProceduralTerrainAppearanceTemplate &terrainTemplate = *m_template;
    const int tiles = terrainTemplate.getNumberOfTilesPerChunk();
    const float chunkWidth = terrainTemplate.getChunkWidthInMeters();
    const float tileWidth = terrainTemplate.getTileWidthInMeters();
    const int numberOfPoles = (m_pad + tiles) * 2;
    const float sizeAsFloat = static_cast<float>(size);                                      // fild / fst
    const float halfStep = static_cast<float>(rd(rd(static_cast<double>(size) * static_cast<double>(tileWidth)) * 0.5));
    const float offset = static_cast<float>(rd(static_cast<double>(m_pad) * static_cast<double>(halfStep)));
    const float startZ = static_cast<float>(rd(rd(static_cast<double>(z) * static_cast<double>(chunkWidth)) - static_cast<double>(offset)));
    const float startX = static_cast<float>(rd(rd(static_cast<double>(x) * static_cast<double>(chunkWidth)) - static_cast<double>(offset)));

    ClientChunk *chunk = new ClientChunk(*this);
    chunk->setOwner(getOwner());

    ClientCreateChunkData data(&m_createChunkBuffer);
    data.chunkX = x;
    data.chunkZ = z;
    data.numberOfTilesPerChunk = tiles;
    data.chunkWidthInMeters = static_cast<float>(rd(static_cast<double>(sizeAsFloat) * static_cast<double>(chunkWidth)));
    data.start = Vector(startX, 0.0f, startZ);
    data.numberOfPoles = m_pad;
    if (hasLargerNeighborFlags != 0)
        data.hasLargerNeighborFlags = static_cast<uint8_t>(hasLargerNeighborFlags);
    data.shaderManager = m_shaderManager;
    data.excludeEnabled = (size == 1);

    // the generator's chunk record: the maps are those of the appearance's create buffer
    std::unique_ptr<swg::terrain::GeneratorChunkData, void (*)(void *)> storage(static_cast<swg::terrain::GeneratorChunkData *>(std::calloc(1, sizeof(swg::terrain::GeneratorChunkData))), std::free);
    swg::terrain::GeneratorChunkData &generatorData = *storage;
    generatorData.numberOfPoles = numberOfPoles;
    generatorData.distanceBetweenPoles = halfStep;
    generatorData.upperPad = m_upperPad;
    generatorData.startX = startX;
    generatorData.startY = 0.0f;
    generatorData.startZ = startZ;
    swg::terrain::CreateChunkBuffer &buffer = m_createChunkBuffer;
    generatorData.heightMap = &buffer.heightMap;
    generatorData.colorMap = &buffer.colorMap;
    generatorData.shaderMap = &buffer.shaderMap;
    generatorData.floraStaticCollidableMap = &buffer.floraStaticCollidableMap;
    generatorData.floraStaticNonCollidableMap = &buffer.floraStaticNonCollidableMap;
    generatorData.floraDynamicNearMap = &buffer.floraDynamicNearMap;
    generatorData.floraDynamicFarMap = &buffer.floraDynamicFarMap;
    generatorData.environmentMap = &buffer.environmentMap;
    generatorData.vertexPositionMap = &buffer.vertexPositionMap;
    generatorData.vertexNormalMap = &buffer.vertexNormalMap;
    generatorData.excludeMap = &buffer.excludeMap;
    generatorData.passableMap = &buffer.passableMap;

    double started = now();
    terrainTemplate.getGenerator().generateChunk(generatorData);
    m_chunkGenerateSeconds = static_cast<float>(static_cast<double>(m_chunkGenerateSeconds) + (now() - started));
    started = now();
    chunk->create(data);
    ++m_chunksBuilt;
    m_chunkBuildSeconds = static_cast<float>(static_cast<double>(m_chunkBuildSeconds) + (now() - started));
    return chunk;
}

void ClientProceduralTerrainAppearance::createChunk(int x, int z, int chunkSize, unsigned hasLargerNeighborFlags)
{
    if (!areValidChunkIndices(x, z))
        return;
    if (findChunk(x, z, chunkSize))
        return;
    ClientChunk *chunk = createClientChunk(x, z, chunkSize, hasLargerNeighborFlags);
    if (m_collaborators->createsFloraObjects())
        createFlora(chunk);
    m_quadTree->addChunk(chunk, chunkSize);
}

const ProceduralTerrainAppearance::Chunk *ClientProceduralTerrainAppearance::findChunk(int x, int z, int chunkSize) const { return m_quadTree->findChunk(x, z, chunkSize); }
const ProceduralTerrainAppearance::Chunk *ClientProceduralTerrainAppearance::findFirstRenderableChunk(int x, int z) const
{
    const Node *node = m_quadTree->getTopNode()->findFirstRenderableNode(x, z);
    return node ? node->getChunk() : nullptr;
}
// improvement (new code, [ClientImprovements] fastObjectWork): see ClientProceduralTerrainAppearance.h
bool ClientProceduralTerrainAppearance::reuseHeight(const TerrainAppearance &appearance, const Vector &position_o, float &height, Vector &normal, FastAlters::TerrainHeightReuse &reuse)
{
    if (!s_reuseAppearance || static_cast<const TerrainAppearance *>(s_reuseAppearance) != &appearance)
        return appearance.getHeight(position_o, height, normal);                             // another appearance: its own getHeight
    return s_reuseAppearance->getHeightReusingChunk(position_o, height, normal, reuse);
}

// ProceduralTerrainAppearance::getHeight, step for step, with the chunk's answer taken from the record when the chunk would compute it again
bool ClientProceduralTerrainAppearance::getHeightReusingChunk(const Vector &position_o, float &height, Vector &normal, FastAlters::TerrainHeightReuse &reuse) const
{
    if (ConfigSharedTerrain::getDisableGetHeight())
    {
        height = 0.0f;
        normal = Vector::unitY;
        return true;
    }
    const Chunk *const chunk = findFirstRenderableChunk(position_o);
    if (!chunk)
        return false;
    // every chunk of this appearance's tree is a ClientChunk (createClientChunk); its getHeightAt reads nothing but its geometry and the position's x / z
    const uint64_t stamp = static_cast<const ClientChunk *>(chunk)->getData().getGeometryStamp();
    uint32_t x = 0;
    uint32_t z = 0;
    std::memcpy(&x, &position_o.x, sizeof(x));
    std::memcpy(&z, &position_o.z, sizeof(z));
    const bool precision24 = X87::precision24();
    if (stamp != 0 && reuse.chunk == chunk && reuse.stamp == stamp && reuse.x == x && reuse.z == z && reuse.precision24 == precision24)
    {
        FastAlters::countWork(FastAlters::WC_groundReused);
        if (FastAlters::isObjectWorkVerifying())
        {
            float checkHeight = 0.0f;
            Vector checkNormal = Vector::unitY;
            const bool found = chunk->getHeightAt(position_o, &checkHeight, &checkNormal);
            const bool same = found == reuse.found && (!found || (std::memcmp(&checkHeight, &reuse.height, sizeof(float)) == 0 &&
                                                                   std::memcmp(&checkNormal.x, &reuse.normal[0], sizeof(float)) == 0 &&
                                                                   std::memcmp(&checkNormal.y, &reuse.normal[1], sizeof(float)) == 0 &&
                                                                   std::memcmp(&checkNormal.z, &reuse.normal[2], sizeof(float)) == 0));
            FastAlters::noteVerify(same, "ClientProceduralTerrainAppearance::getHeightReusingChunk");
        }
        if (reuse.found)
        {
            height = reuse.height;
            normal = Vector(reuse.normal[0], reuse.normal[1], reuse.normal[2]);
        }
        return reuse.found;
    }
    FastAlters::countWork(FastAlters::WC_groundComputed);
    float chunkHeight = 0.0f;
    Vector chunkNormal = Vector::unitY;
    const bool found = chunk->getHeightAt(position_o, &chunkHeight, &chunkNormal);          // ClientChunk::getHeightAt: writes both when found, neither when not
    reuse.chunk = chunk;
    reuse.stamp = stamp;
    reuse.x = x;
    reuse.z = z;
    reuse.precision24 = precision24;
    reuse.found = found;
    if (found)
    {
        reuse.height = chunkHeight;
        reuse.normal[0] = chunkNormal.x;
        reuse.normal[1] = chunkNormal.y;
        reuse.normal[2] = chunkNormal.z;
        height = chunkHeight;
        normal = chunkNormal;
    }
    return found;
}

// The second argument is ignored by the original (it recomputes the size as ftol(mapWidth / chunkWidth), the inverse of what the tree stores: the function is never reached
// with a chunk that matters in the shipped client; reproduced as it is).
void ClientProceduralTerrainAppearance::addChunk(Chunk *chunk, int)
{
    const X87::Rounder rd;
    const int size = static_cast<int>(rd(static_cast<double>(m_template->getMapWidthInMeters()) / static_cast<double>(chunk->getChunkWidthInMeters())));
    m_quadTree->addChunk(chunk, size);
}
int ClientProceduralTerrainAppearance::getNumberOfChunks() const { return m_quadTree->getNumberOfChunks(); }

bool ClientProceduralTerrainAppearance::isPassableForceChunkCreation(const Vector &position_w) const
{
    const Chunk *chunk = findFirstRenderableChunk(position_w);
    if (chunk && !chunk->isPassable(position_w))
        return false;
    return true;
}

// true when no request is queued
bool ClientProceduralTerrainAppearance::hasHighLevelOfDetailTerrain(const Vector &) const
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    return m_impl->pending.empty();
}

DPVS::Object *ClientProceduralTerrainAppearance::getDpvsObject() const { return m_dpvsObject; }

// =====================================================================================================================================
// level of detail driver
// =====================================================================================================================================

void ClientProceduralTerrainAppearance::updateLevelOfDetail()
{
    const Object *cameraObject = getPlayerObject();
    if (!cameraObject)
        return;
    const Object *reference = cameraObject;
    if (getNumberOfReferenceObjects() != 0)
        reference = getReferenceObject(0);
    if (!reference)
        return;

    const Camera *camera = static_cast<const Camera *>(cameraObject);
    m_impl->frustumWorld.transform(camera->getFrustumVolume(), cameraObject->getTransform_o2w());
    if (m_regionRebuildRunning)
        return;
    const Vector position = cameraObject->getTransform_o2w().getPosition_p();
    const float x = static_cast<float>(std::floor(static_cast<double>(position.x)) + 0.5);
    const float y = static_cast<float>(std::floor(static_cast<double>(position.y)) + 0.5);
    const float z = static_cast<float>(std::floor(static_cast<double>(position.z)) + 0.5);
    if (m_levelOfDetail->getForceUpdate() || !m_lastUpdateComplete || x != m_lastReferencePosition[0] || y != m_lastReferencePosition[1] || z != m_lastReferencePosition[2])
    {
        m_lastReferencePosition[0] = x;
        m_lastReferencePosition[1] = y;
        m_lastReferencePosition[2] = z;
        m_lastUpdateComplete = updateLevelOfDetail(cameraObject, reference, &m_impl->frustumWorld);
    }
}

bool ClientProceduralTerrainAppearance::updateLevelOfDetail(const Object *, const Object *reference, const Volume *frustum)
{
    Node *top = m_quadTree->getTopNode();
    top->clearHasLargerNeighbors();
    if (!top->getChunk())
        createInitialChunks(1);
    const bool complete = m_levelOfDetail->update(reference, frustum, top);
    const std::vector<Request> &requests = m_levelOfDetail->getRequests();
    if (!requests.empty())
    {
        if (getMultiThreadedCopy())
            enqueueRequests(requests);
        else
            for (size_t i = 0; i < requests.size(); ++i)
                createChunk(requests[i].x, requests[i].z, requests[i].size, 0);
    }
    return complete;
}

void ClientProceduralTerrainAppearance::createInitialChunks(int level)
{
    Node *top = m_quadTree->getTopNode();
    const int smallest = top->getSize() / (1 << (level - 1));
    TerrainQuadTree::Iterator it = m_quadTree->getIterator();
    for (Node *node = it.getCurNode(); node;)
    {
        if (!node->getChunk() && smallest <= node->getSize())
        {
            createChunk(node->getX(), node->getZ(), node->getSize(), node->getHasLargerNeighbors());                // the neighbour bits, shifted down
            if (node->getSize() > 1)
            {
                const int half = node->getSize() / 2;
                for (int quadrant = 0; quadrant < 4; ++quadrant)
                {
                    if (node->getSubNode(quadrant))
                        continue;
                    const int nz = (quadrant == 2 || quadrant == 3) ? node->getZ() : node->getZ() + half;
                    const int nx = (quadrant == 2 || quadrant == 1) ? node->getX() : node->getX() + half;
                    Node *child = new Node(nx, nz, half, m_template->getChunkWidthInMeters());
                    node->addNode(child, quadrant);
                }
            }
            node = it.descend();
        }
        else
        {
            node = it.advance();
        }
    }
}

void ClientProceduralTerrainAppearance::generateRadarMap(const Vector &position, float radius, int size, RadarMapResult &result, bool radar, const float color[4], bool drawCells)
{
    m_radarMaps[0]->generate(position, radius, size, result, radar, color, drawCells);
}

void ClientProceduralTerrainAppearance::setChunkExtraShader(int chunkX, int chunkZ, const Shader *shader)
{
    const Chunk *chunk = findChunk(chunkX, chunkZ, 1);
    if (chunk)
        const_cast<ClientChunk *>(static_cast<const ClientChunk *>(chunk))->setExtraShaderKey(shader);
}
void ClientProceduralTerrainAppearance::clearAllChunkExtraShaders()
{
    forEachNode(*m_quadTree, [](Node *node) { if (node->getChunk()) static_cast<ClientChunk *>(node->getChunk())->setExtraShaderKey(nullptr); });
}

// when the chunk count is too high, drop the farthest size-1 chunk (the squared distance to the chunk's sphere centre, x87 sums, compared as float)
void ClientProceduralTerrainAppearance::removeUnnecessaryChunk()
{
    const X87::Rounder rd;
    const Object *reference = getReferenceObject(0);
    const Vector position = reference->getTransform_o2w().getPosition_p();
    float best = -1.0f;
    Node *farthest = nullptr;
    TerrainQuadTree::Iterator it = m_quadTree->getIterator();
    for (Node *node = it.getCurNode(); node;)
    {
        if (node->getSize() > 1)
        {
            node = it.descend();
            continue;
        }
        if (node->getChunk())
        {
            const Sphere *sphere = node->getChunk()->getSphere();
            const double dx = rd(static_cast<double>(position.x) - static_cast<double>(sphere->getCenter().x));
            const double dy = rd(static_cast<double>(position.y) - static_cast<double>(sphere->getCenter().y));
            const double dz = rd(static_cast<double>(position.z) - static_cast<double>(sphere->getCenter().z));
            const double sum = rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(dx * dx));
            if (sum > static_cast<double>(best))
            {
                best = static_cast<float>(sum);
                farthest = node;
            }
        }
        node = it.advance();
    }
    if (farthest)
        farthest->getParent()->destroyNode(farthest);
    m_quadTree->pruneTree();
}

void ClientProceduralTerrainAppearance::purgeChunks()
{
    if (m_chunksBuilt != 0)
    {
        Report::setFlags(3);
        const float inverse = static_cast<float>(1.0 / static_cast<double>(m_chunksBuilt));
        Report::printf("average chunk create: %1.3f generate, %1.3f client\n", static_cast<double>(inverse * m_chunkGenerateSeconds), static_cast<double>(inverse * m_chunkBuildSeconds));
    }
    Node *top = m_quadTree->getTopNode();
    top->removeSubNodes(true);
    if (top->getChunk())
        top->removeChunk(top->getChunk(), true);
    m_chunkBuildSeconds = 0.0f;
    m_chunkGenerateSeconds = 0.0f;
    m_chunksBuilt = 0;
    createInitialChunks(1);
    m_levelOfDetail->setForceUpdate(true);
}

// =====================================================================================================================================
// the chunk request pipeline
// =====================================================================================================================================

// called with the pending requests of the level of detail.  A request that the worker already has, or whose chunk exists, is dropped; one that is already queued
// is queued again with priority + 1; when the new requests are fewer than half of the queue, the queued requests below the lowest new priority are stale and dropped.
void ClientProceduralTerrainAppearance::enqueueRequests(const std::vector<Request> &requests)
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    std::multimap<int, Request> &pending = m_impl->pending;
    int lowestPriority = 9999999;
    int added = 0;
    for (size_t i = 0; i < requests.size(); ++i)
    {
        const Request &request = requests[i];
        bool inProgress = false;
        for (size_t k = 0; k < m_impl->inProgress.size(); ++k)
            if (m_impl->inProgress[k].x == request.x && m_impl->inProgress[k].z == request.z && m_impl->inProgress[k].size == request.size)
            {
                inProgress = true;
                break;
            }
        if (inProgress)
            continue;                                                                        // found it in the worker's list
        if (m_quadTree->findChunk(request.x, request.z, request.size))
            continue;
        // the first queued request of the chunk (through the index: the same entry as the original's walk from the front)
        const std::multimap<int, Request>::iterator found = m_impl->findPending(request);
        if (found == pending.end())
        {
            if (request.priority < lowestPriority)
                lowestPriority = request.priority;
            m_impl->insertPending(request.priority, request);
            ++added;
        }
        else
        {
            m_impl->erasePending(found);
            Request again = request;
            again.priority += 1;
            if (again.priority < lowestPriority)
                lowestPriority = again.priority;
            m_impl->insertPending(again.priority, again);
        }
    }
    if (added != 0)
    {
        if (static_cast<size_t>(added) * 2 < pending.size())
            m_impl->erasePendingRange(pending.begin(), pending.lower_bound(lowestPriority));
        m_impl->gate.open();                                                                 // Gate::open
    }
}

// every request under the invalidated region goes to the worker with priority 0
void ClientProceduralTerrainAppearance::enqueueRegionRequests(const std::vector<Request> &requests)
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    for (size_t i = 0; i < requests.size(); ++i)
    {
        Request request = requests[i];
        request.priority = 0;
        request.chunk = nullptr;
        m_impl->insertPending(0, request);
    }
    m_impl->gate.open();
}

// the worker thread body.  The gate is open while work is queued; the worker waits for it outside the lock, takes the lock and builds
// the queued requests one by one, largest priority first, without the lock while a chunk is built (Impl::process); with the queue empty it closes the gate and
// lets the lock go.  The exit flag (+0x230), set under the lock by the destructor, ends it with the lock released.
void ClientProceduralTerrainAppearance::workerMain()
{
    Impl &impl = *m_impl;
    std::unique_lock<std::recursive_mutex> lock(impl.mutex, std::defer_lock);
    for (;;)
    {
        impl.gate.wait();
        lock.lock();
        for (;;)
        {
            if (impl.exitRequested)
            {
                lock.unlock();
                return;
            }
            if (impl.pending.empty())
                break;
            impl.chunksBuiltByWorker += impl.process(*this, lock, 1);
        }
        impl.gate.close();
        lock.unlock();
    }
}

// the inline stand-in of the worker thread (tests): runs the loop body on the caller's thread for at most `maximumChunks` requests (0 = all of them)
int ClientProceduralTerrainAppearance::pumpWorker(int maximumChunks)
{
    if (m_options.useWorkerThread)
        return 0;
    std::unique_lock<std::recursive_mutex> lock(m_impl->mutex);
    const int created = m_impl->process(*this, lock, maximumChunks);
    if (m_impl->pending.empty())
        m_impl->gate.close();                                                                // as the worker does with the queue empty
    return created;
}

// The original: new MemberFunctionThreadZero<ClientProceduralTerrainAppearance>("ClientTerrain", this), started
// (_beginthreadex), held at +0x228 and given priority 2 (SetThreadPriority with THREAD_PRIORITY_NORMAL)
void ClientProceduralTerrainAppearance::startWorker()
{
    m_impl->perThreadData = PerThreadData::isThreadInstalled();
    unsigned id = 0;
    m_impl->thread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, &Impl::threadEntry, this, 0, &id));
    m_impl->threadId = id;
    if (m_impl->thread)
        SetThreadPriority(m_impl->thread, THREAD_PRIORITY_NORMAL);
    // diagnostics: a log line per terrain appearance, so that a client log shows which pipeline built the chunks
    Log::write("ClientProceduralTerrainAppearance: the chunk worker thread '%s' %s (thread id %u)", kWorkerThreadName,
               m_impl->thread ? "runs" : "could NOT be started", id);
}

// the exit flag and the gate under the lock, then the wait for the thread (Thread::wait: WaitForSingleObject INFINITE); the Thread goes with the
// destructor's last reference (InterlockedDecrement +0x228 -> the deleting destructor: CloseHandle)
void ClientProceduralTerrainAppearance::stopWorker()
{
    {
        std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
        m_impl->exitRequested = true;
        m_impl->gate.open();
    }
    if (m_impl->thread)
    {
        WaitForSingleObject(m_impl->thread, INFINITE);
        CloseHandle(m_impl->thread);
        m_impl->thread = nullptr;
    }
}

bool ClientProceduralTerrainAppearance::hasWorkerThread() const { return m_impl->thread != nullptr; }
unsigned ClientProceduralTerrainAppearance::getWorkerThreadId() const { return m_impl->thread ? m_impl->threadId : 0u; }
int ClientProceduralTerrainAppearance::getChunksBuiltByWorkerThread() const { return m_impl->chunksBuiltByWorker.load(); }

void ClientProceduralTerrainAppearance::setCreateAppearanceOptions(const Options &options) { s_createAppearanceOptions = options; }
const ClientProceduralTerrainAppearance::Options &ClientProceduralTerrainAppearance::getCreateAppearanceOptions() { return s_createAppearanceOptions; }

// ---- improvement (new code, no counterpart in the original): [ClientImprovements] safeTeardown ---------------------------------------------------------------------

void ClientProceduralTerrainAppearance::configureSafeTeardown(const ConfigFile *config)
{
    const bool on = config && ClientImprovements::isOn(*config, "safeTeardown");
    setSafeTeardown(on);
    if (config)
        Log::write("ClientImprovements: safeTeardown %s", on ? "on (the terrain chunk worker stops before its terrain object is torn down)"
                                                             : "off (the original's order: the worker stops in the appearance's destructor)");
}

void ClientProceduralTerrainAppearance::setSafeTeardown(bool safeTeardown)
{
    s_safeTeardown = safeTeardown;
    TerrainObject::setDestroyingFunction(safeTeardown ? &stopWorkerOfTerrainObject : nullptr);
}

bool ClientProceduralTerrainAppearance::getSafeTeardown() { return s_safeTeardown; }

// the destructor's stop (stopWorker), done earlier; records whether the owner was still whole (Object::isDestroyed is set by ~Object before its properties go)
void ClientProceduralTerrainAppearance::stopWorkerForTeardown()
{
    if (!m_impl->thread)
        return;                                                                              // stopped already, or the inline pipeline
    const Object *const owner = getOwner();
    m_impl->stoppedBeforeOwnerTeardown = !owner || !owner->isDestroyed();
    stopWorker();
}

ClientProceduralTerrainAppearance::TeardownReport ClientProceduralTerrainAppearance::getLastTeardownReport() { return s_lastTeardownReport; }
int ClientProceduralTerrainAppearance::getLateBuildCount() const { return m_impl->lateBuilds.load(); }

int ClientProceduralTerrainAppearance::getPendingRequestCount() const
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    return static_cast<int>(m_impl->pending.size());
}
std::vector<std::pair<int, Request> > ClientProceduralTerrainAppearance::getPendingRequests() const
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    return std::vector<std::pair<int, Request> >(m_impl->pending.begin(), m_impl->pending.end());
}
std::vector<Request> ClientProceduralTerrainAppearance::getInProgressRequests() const
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    return m_impl->inProgress;
}
std::vector<Request> ClientProceduralTerrainAppearance::getRegionRequests() const
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    return m_impl->regionChunks;
}
std::vector<Rectangle2d> ClientProceduralTerrainAppearance::getInvalidatedRegions() const { return m_impl->invalidatedRegions; }
bool ClientProceduralTerrainAppearance::isWorkAvailable() const
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    return m_impl->gate.isOpen();
}
int ClientProceduralTerrainAppearance::getInProgressRequestCount() const
{
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    return static_cast<int>(m_impl->inProgress.size());
}

// Only the multi threaded configuration uses the pipeline.
void ClientProceduralTerrainAppearance::processCompletedRequests()
{
    if (!getMultiThreadedCopy())
        return;
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    std::vector<Request> &inProgress = m_impl->inProgress;
    m_chunksGeneratedThisFrame = static_cast<int>(inProgress.size());
    if (m_workerState == 0)
    {
        if (inProgress.empty())
            return;
        BoxExtent grown;                                                                     // the min / max constants..68
        grown.setNegative();
        size_t done = 0;
        for (; done < inProgress.size() && inProgress[done].chunk; ++done)
        {
            Request &request = inProgress[done];
            if (!m_quadTree->findChunk(request.x, request.z, request.size))
            {
                m_quadTree->addChunk(request.chunk, request.size);
                if (m_collaborators->createsFloraObjects())
                    createFlora(request.chunk);
                grown.grow(request.chunk->getBoxExtent());
            }
            else
            {
                delete request.chunk;
            }
            request.chunk = nullptr;
        }
        // the finished requests leave the front of the list (moves the rest down, clears the tail)
        inProgress.erase(inProgress.begin(), inProgress.begin() + static_cast<std::ptrdiff_t>(done));
        const float rectangle[4] = { grown.getMin().x, grown.getMin().z, grown.getMax().x, grown.getMax().z };
        m_collaborators->invalidateFloraRectangle(rectangle, kAllFloraManagers);                           // for every flora manager
        TerrainObject::terrainChanged(Rectangle2d(grown.getMin().x, grown.getMin().z, grown.getMax().x, grown.getMax().z));
        return;
    }
    if (m_workerState == 1)
    {
        if (inProgress.empty())
        {
            enqueueRegionRequests(m_impl->regionChunks);
            m_workerState = 2;
        }
        else
        {
            // drop what the worker finished meanwhile (they belong to the old state of the terrain)
            while (!inProgress.empty() && inProgress.front().chunk)
            {
                delete inProgress.front().chunk;
                inProgress.erase(inProgress.begin());
            }
        }
        return;
    }
    if (m_workerState != 2 || !m_impl->pending.empty())
        return;
    for (size_t i = 0; i < inProgress.size(); ++i)
        if (!inProgress[i].chunk)
            return;                                                                          // the worker is not done with all of them
    for (size_t i = 0; i < inProgress.size(); ++i)
    {
        Request &request = inProgress[i];
        Node *node = m_quadTree->findChunkNode(request.x, request.z, request.size);
        if (node)
        {
            node->removeChunk(node->getChunk(), true);
            node->addChunk(request.chunk, request.size);
        }
        else
        {
            delete request.chunk;
        }
        request.chunk = nullptr;
    }
    inProgress.clear();
    m_impl->regionChunks.clear();
    m_workerState = 0;
    m_regionRebuildRunning = false;
    BoxExtent empty;                                                                         // the original notifies the managers with this untouched, empty extent
    empty.setNegative();
    const float rectangle[4] = { empty.getMin().x, empty.getMin().z, empty.getMax().x, empty.getMax().z };
    m_collaborators->invalidateFloraRectangle(rectangle, kAllFloraManagers);
}

// the region is remembered and picked up in alter
void ClientProceduralTerrainAppearance::invalidateRegion(const Rectangle2d &extent2d)
{
    m_impl->invalidatedRegions.push_back(extent2d);
}

// the last invalidated region (when no rebuild is running): every chunk whose extent overlaps it is requested again, the queue is emptied
void ClientProceduralTerrainAppearance::startRegionRebuild()
{
    if (m_impl->invalidatedRegions.empty() || m_regionRebuildRunning)
        return;
    const Rectangle2d region = m_impl->invalidatedRegions.back();
    m_impl->invalidatedRegions.pop_back();
    std::lock_guard<std::recursive_mutex> guard(m_impl->mutex);
    m_regionRebuildRunning = true;
    m_workerState = 1;
    m_impl->clearPending();
    m_impl->regionChunks.clear();
    forEachNode(*m_quadTree, [&](Node *node)
    {
        if (!node->getChunk())
            return;
        const BoxExtent &extent = node->getChunk()->getBoxExtent();
        if (extent.getMin().x <= region.x1 && region.x0 <= extent.getMax().x && extent.getMin().z <= region.y1 && region.y0 <= extent.getMax().z)
        {
            Request request;
            request.x = node->getX();
            request.z = node->getZ();
            request.size = node->getSize();
            request.priority = 0;
            request.chunk = nullptr;
            m_impl->regionChunks.push_back(request);
        }
    });
    // the largest number of region chunks so far, still under the lock
    const int regionChunks = static_cast<int>(m_impl->regionChunks.size());
    if (s_maximumRegionChunks < regionChunks)
        s_maximumRegionChunks = regionChunks;
}

int ClientProceduralTerrainAppearance::getMaximumRegionChunks() { return s_maximumRegionChunks; }

// =====================================================================================================================================
// alter / render
// =====================================================================================================================================

float ClientProceduralTerrainAppearance::alter(float time)
{
    alterBase(time);
    if (getRenderedThisFrame())
        updateLevelOfDetail();
    startRegionRebuild();
    if (!m_options.useWorkerThread && getMultiThreadedCopy())
        pumpWorker(m_options.maximumChunksPerPump);                                          // the worker thread's work, inline (documented deviation)
    processCompletedRequests();
    if (m_shaderManager)
        m_shaderManager->alter(time);                                                        // the blend shader cache expiry
    m_collaborators->alterFlora(time);                                                       // per manager
    m_collaborators->alterWater(time);
    if (m_collaborators->hasEnvironment())
        m_collaborators->alterEnvironment(time);
    return 0.0f;
}

void ClientProceduralTerrainAppearance::render() const
{
    if (m_collaborators->hasEnvironment())
        m_collaborators->renderEnvironment();
    m_collaborators->renderFlora();
    m_collaborators->renderWater();
}

// The debug drawing of the chunks with larger neighbours is UNIMPLEMENTED.
void ClientProceduralTerrainAppearance::preRender(const Camera *camera) const
{
    const_cast<ClientProceduralTerrainAppearance *>(this)->m_renderedChunkCount = 0;
    m_collaborators->preRenderFlora(camera);                                                 // the preRender of every flora manager
}

void ClientProceduralTerrainAppearance::postRender() const {}

bool ClientProceduralTerrainAppearance::collideObjects(const Vector &start_o, const Vector &end_o, void *collisionInfo) const { return m_collaborators->collideStaticFlora(start_o, end_o, collisionInfo); }
bool ClientProceduralTerrainAppearance::approximateCollideObjects(const Vector &start_o, const Vector &end_o, void *collisionInfo) const { return m_collaborators->approximateCollideStaticFlora(start_o, end_o, collisionInfo); }

// the segment against the selected chunks of the tree (a node without a selected chunk is entered when its extent is touched)
bool ClientProceduralTerrainAppearance::collide(const Vector &start_o, const Vector &end_o, const void *, void *collisionInfo) const
{
    TerrainCollisionInfo *info = static_cast<TerrainCollisionInfo *>(collisionInfo);
    info->point = end_o;
    bool hit = false;
    TerrainQuadTree::ConstIterator it(m_quadTree->getTopNode());
    for (const Node *node = it.getCurNode(); node;)
    {
        if (node->getChunk() && node->isSelectedForRender())
        {
            if (node->getChunk()->collide(start_o, end_o, nullptr, collisionInfo))           // with the default CollideParameters
                hit = true;
            node = it.advance();
        }
        else
        {
            float time = 0.0f;
            if (node->getBoxExtent().testSphereOnly(start_o, end_o, nullptr, &time))         // on the node's world extent
                node = it.descend();
            else
                node = it.advance();
        }
    }
    return hit;
}

// the polygon soup of the size-1 chunks that overlap the rectangle
void ClientProceduralTerrainAppearance::getPolygonSoup(const Rectangle2d &extent2d_o, IndexedTriangleList &indexedTriangleList) const
{
    const float rectangle[4] = { extent2d_o.x0, extent2d_o.y0, extent2d_o.x1, extent2d_o.y1 };
    TerrainQuadTree::ConstIterator it(m_quadTree->getTopNode());
    for (const Node *node = it.getCurNode(); node;)
    {
        if (node->getSize() < 2)
        {
            const Chunk *chunk = node->getChunk();
            if (chunk)
            {
                const BoxExtent &extent = chunk->getBoxExtent();
                if (extent.getMin().x <= rectangle[2] && rectangle[0] <= extent.getMax().x && extent.getMin().z <= rectangle[3] && rectangle[1] <= extent.getMax().z)
                    static_cast<const ClientChunk *>(chunk)->getPolygonSoup(rectangle, indexedTriangleList);
            }
            node = it.advance();
        }
        else
        {
            node = it.descend();
        }
    }
}

void ClientProceduralTerrainAppearance::debugDump() const {}

// =====================================================================================================================================
// flora / environment queries (the flora managers call these through function pointers)
// =====================================================================================================================================

bool ClientProceduralTerrainAppearance::findStaticNonCollidableFlora(float x, float z, StaticFloraData &data, bool &floraAllowed) const
{
    const Chunk *chunk = findFirstRenderableChunk2D(x, z);
    return chunk && static_cast<const ClientChunk *>(chunk)->findStaticNonCollidableFlora(x, z, data, floraAllowed);
}
bool ClientProceduralTerrainAppearance::findDynamicNearFlora(float x, float z, DynamicFloraResult &result, bool &inside) const
{
    const Chunk *chunk = findFirstRenderableChunk2D(x, z);
    return chunk && static_cast<const ClientChunk *>(chunk)->findDynamicFlora(x, z, true, result, inside);
}
bool ClientProceduralTerrainAppearance::findDynamicFarFlora(float x, float z, DynamicFloraResult &result, bool &inside) const
{
    const Chunk *chunk = findFirstRenderableChunk2D(x, z);
    return chunk && static_cast<const ClientChunk *>(chunk)->findDynamicFlora(x, z, false, result, inside);
}
bool ClientProceduralTerrainAppearance::findEnvironment(const Vector &position, int &environmentFamily) const
{
    const Chunk *chunk = findFirstRenderableChunk(position);
    return chunk && static_cast<const ClientChunk *>(chunk)->findEnvironment(position, environmentFamily);
}

// the environment forwards (no environment: the TerrainAppearance defaults)
bool ClientProceduralTerrainAppearance::getPauseEnvironment() const { return m_collaborators->hasEnvironment() ? m_collaborators->getPauseEnvironment() : false; }
void ClientProceduralTerrainAppearance::setPauseEnvironment(bool pauseEnvironment) { if (m_collaborators->hasEnvironment()) m_collaborators->setPauseEnvironment(pauseEnvironment); }
swg::terrain::PackedRgb ClientProceduralTerrainAppearance::getClearColor() const { return m_collaborators->hasEnvironment() ? m_collaborators->getClearColor() : TerrainAppearance::getClearColor(); }
swg::terrain::PackedRgb ClientProceduralTerrainAppearance::getFogColor() const { return m_collaborators->hasEnvironment() ? m_collaborators->getFogColor() : TerrainAppearance::getFogColor(); }
float ClientProceduralTerrainAppearance::getFogDensity() const { return m_collaborators->hasEnvironment() ? m_collaborators->getFogDensity() : 0.0f; }
float ClientProceduralTerrainAppearance::getTime() const { return m_collaborators->hasEnvironment() ? m_collaborators->getTime() : 0.0f; }
void ClientProceduralTerrainAppearance::getTime(int &hour, int &minute) const
{
    if (m_collaborators->hasEnvironment())
        m_collaborators->getTime(hour, minute);
    else
    {
        hour = 0;
        minute = 0;
    }
}
void ClientProceduralTerrainAppearance::setTime(float time, bool force) { if (m_collaborators->hasEnvironment()) m_collaborators->setTime(time, force); }
bool ClientProceduralTerrainAppearance::isDay() const { return m_collaborators->hasEnvironment() ? m_collaborators->isDay() : TerrainAppearance::isDay(); }

// the registry of the static radial flora manager, then the rectangle +/- 128 m around the object is invalidated for the far and the static managers
void ClientProceduralTerrainAppearance::addClearNonCollidableFloraObject(const Object *object, const ClearFloraEntryList &clearFloraEntryList)
{
    m_collaborators->addClearNonCollidableFloraObject(object, clearFloraEntryList);
    const X87::Rounder rd;
    const Vector position = object->getTransform_o2w().getPosition_p();
    const float rectangle[4] = { static_cast<float>(rd(static_cast<double>(position.x) - 128.0)), static_cast<float>(rd(static_cast<double>(position.z) - 128.0)),
                                 static_cast<float>(rd(static_cast<double>(position.x) + 128.0)), static_cast<float>(rd(static_cast<double>(position.z) + 128.0)) };
    m_collaborators->invalidateFloraRectangle(rectangle, kFarAndStaticFloraManagers);                                // for the dynamic far and the static non collidable flora managers
}
void ClientProceduralTerrainAppearance::removeClearNonCollidableFloraObject(const Object *object) { m_collaborators->removeClearNonCollidableFloraObject(object); }

// level of detail options
float ClientProceduralTerrainAppearance::getHighLevelOfDetailThreshold() const { return m_levelOfDetail ? LevelOfDetail::getForceHighThreshold() : 1.0f; }
float ClientProceduralTerrainAppearance::getLevelOfDetailThreshold() const { return m_levelOfDetail ? LevelOfDetail::getThreshold() : 1.0f; }
void ClientProceduralTerrainAppearance::setHighLevelOfDetailThreshold(float highLevelOfDetailThreshold)
{
    const float mapWidth = m_template->getMapWidthInMeters();
    const float rectangle[4] = { -mapWidth, -mapWidth, mapWidth, mapWidth };
    m_collaborators->invalidateFloraRectangle(rectangle, kDynamicNearFloraManager);                                // the dynamic near flora manager
    if (m_levelOfDetail)
        m_levelOfDetail->setForceHighThreshold(highLevelOfDetailThreshold);
}
void ClientProceduralTerrainAppearance::setLevelOfDetailThreshold(float levelOfDetailThreshold)
{
    const float mapWidth = m_template->getMapWidthInMeters();
    const float rectangle[4] = { -mapWidth, -mapWidth, mapWidth, mapWidth };
    m_collaborators->invalidateFloraRectangle(rectangle, kDynamicNearFloraManager);
    if (m_levelOfDetail)
        m_levelOfDetail->setThreshold(levelOfDetailThreshold);
}
