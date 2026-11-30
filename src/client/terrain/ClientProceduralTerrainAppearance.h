// ClientProceduralTerrainAppearance.h -- the client side of the procedural terrain (ProceduralTerrainAppearance -> ClientProceduralTerrainAppearance,
// RTTI vtable, 101 slots, sizeof 0x24c).
//
// The class is declared here (the nested ShaderSet, ClientChunk, ClientCreateChunkData and LevelOfDetail are defined in their own headers; the statics are
// implemented in ClientProceduralTerrainAppearance.cpp of swg_client_terrain, the instance in src/client/terrain/appearance of swg_client_terrain_appearance).
//
// Layout of the instance in the original (ProceduralTerrainAppearance occupies +0 .. +0x1b3; the members below are held in the same order, some of them
// behind the Impl pointer because their types are standard containers / synchronisation objects here):
//   +0x1b4 TerrainQuadTree *          +0x1b8 vector<flora manager *> *      +0x1bc dynamic near flora manager   +0x1c0 dynamic far flora manager
//   +0x1c4 static non collidable flora manager                              +0x1c8 vector<water manager *> *    +0x1cc local water manager
//   +0x1d0 environment (0xc0 bytes)   +0x1d4 TerrainShaderManager *          +0x1d8 LevelOfDetail *              +0x1dc Volume (the camera frustum in world space)
//   +0x1e4 / +0x1e8 / +0x1ec the last reference position (floor + 0.5)      +0x1f0 bool "the last selection was complete"
//   +0x1f4 vector<Request> * (chunks to rebuild after a region invalidation) +0x1f8 vector<Rectangle2d> * (invalidated regions)
//   +0x1fc int chunks rendered this frame   +0x200 / +0x204 float seconds spent in ClientChunk::create / generateChunk   +0x208 int chunks created
//   +0x20c CRITICAL_SECTION   +0x224 Gate (work available)   +0x228 worker thread   +0x22c int worker state (0 idle, 1 / 2 region rebuild)   +0x230 bool worker exit
//   +0x234 multimap<int priority, Request> * (queued requests)   +0x238 vector<Request> * (requests handed to the worker)   +0x23c bool region rebuild running
//   +0x240 DPVS::Object * (the global object, slot 44 getDpvsObject)   +0x244 / +0x248 the two radar map helpers (0x20 bytes each)
//
// Static data (all in .data/.bss):
//   s_renderTerrain (setter) staticNonCollidableFloraEnabled
//   dynamicFarFloraEnabled dynamicNearFloraEnabled
//   staticNonCollidableFloraDistance dynamicNearFloraDistance
//   getter ... (getter) s_player object: the CAMERA (its frustum volume is read at +0x170)
//   s_lastCameraPosition (set / get) terrainMultiThreaded copy
#ifndef SWG_CLIENT_TERRAIN_CLIENTPROCEDURALTERRAINAPPEARANCE_H
#define SWG_CLIENT_TERRAIN_CLIENTPROCEDURALTERRAINAPPEARANCE_H

#include "ClientTerrainBlend.h"
#include "ProceduralTerrainAppearance.h"
#include "Vector.h"

#include <utility>
#include <vector>

namespace FastAlters { struct TerrainHeightReuse; }   // src/shared/fastAlters/FastAlters.h

class Camera;
class ConfigFile;
class IndexedTriangleList;
class Object;
class Rectangle2d;
class Shader;
class Volume;
class TerrainQuadTree;
class ClientTerrainRadarMap;
namespace DPVS { class Object; }

class Appearance;
class ClientProceduralTerrainAppearance : public ProceduralTerrainAppearance
{
public:
    class ClientChunk;
    class ClientCreateChunkData;
    class ShaderSet;
    class ShaderManager;
    class LevelOfDetail;

    // A chunk to create / that the worker is creating (0x14 bytes in the original vectors and map nodes): quad tree position and size of the chunk, the frame based
    // priority and the chunk once it exists
    struct ChunkRequest
    {
        int x;                      // +0x00
        int z;                      // +0x04
        int size;                   // +0x08
        int priority;               // +0x0c
        Chunk *chunk;               // +0x10
    };

    // result of the radar map generation: the shader (one more user) and the lower left corner of the square in world x / y(0) / z
    struct RadarMapResult
    {
        Shader *shader;
        float x;
        float y;
        float z;
    };

    // result of the dynamic (radial) flora queries: the colour of the cell and the cell's FloraInfo (the original resolves the radial group child)
    struct DynamicFloraResult
    {
        DynamicFloraResult() : familyChildData(nullptr)
        {
            color.r = color.g = color.b = 0;
            info.a = info.b = 0;
        }
        swg::terrain::PackedRgb color;
        swg::terrain::FloraInfo info;
        const swg::terrain::RadialChild *familyChildData;   // the radial group child (RadialGroup::createRadial)
    };

    // The objects of other packages that the appearance owns or forwards to.  The shipped constructor builds them itself (TerrainShaderManager
    // the radial flora managers, the water managers, the environment) and the methods call into them through
    // their vtables; none of those classes is part of this library (the flora and water managers are in src/client/flora and src/client/water, the shader manager in
    // src/client/terrain/wiring), so every call site is a virtual here with the behaviour of "no such manager" as default (the original code's own null checks).  An owner
    // that has the real classes derives from this.
    class Collaborators
    {
    public:
        virtual ~Collaborators() {}
        // reconstruction addition (no counterpart in the original): the lifetime of the appearance.  The shipped constructor builds the flora / water / environment managers itself with
        //   `this`; an owner that has the real classes creates them in appearanceCreated (called at the end of the constructor, with the quad tree, level of detail and
        //   DPVS object in place) and destroys them in appearanceDestroying (first thing in the destructor).  Defaults: nothing.
        virtual void appearanceCreated(ClientProceduralTerrainAppearance &appearance);
        virtual void appearanceDestroying(ClientProceduralTerrainAppearance &appearance);
        // Graphics::getFrameNumber: the priority base of the chunk requests
        virtual int getFrameNumber() const;
        // the global DPVS object of the appearance (RenderWorld::createGlobalObject in the constructor, slot 44 getDpvsObject)
        virtual DPVS::Object *createDpvsObject(void *userPointer);
        virtual void destroyDpvsObject(DPVS::Object *object);
        // the flora objects are created for every chunk that joins the tree; an owner without the object system (hermetic tests, tools) can switch them off
        virtual bool createsFloraObjects() const;
        // a selected chunk joins / leaves the DPVS world (ClientChunk: RenderWorld + dpvs.dll); an owner without the render world overrides these
        virtual void addChunkToWorld(ClientChunk &chunk);
        virtual void removeChunkFromWorld(ClientChunk &chunk);
        // TerrainShaderManager (ctor from the shader group, destructor, alter); it is the Resolver of the blend selection
        virtual ClientTerrainBlend::Resolver *createShaderManager(const ProceduralTerrainAppearanceTemplate &appearanceTemplate);
        virtual void destroyShaderManager(ClientTerrainBlend::Resolver *shaderManager);
        // the environment's DOT3 shader key (stored in for ClientChunk::render)
        virtual const Shader *getEnvironmentDot3ShaderKey() const;
        // the flora managers (0x1b8 list: dynamic near / far, static non collidable): alter, preRender, render
        virtual void alterFlora(float time);
        virtual void preRenderFlora(const Camera *camera);                      // the camera is handed on (the original's preRender slot takes it)
        virtual void renderFlora();
        // the rectangle (minX, minZ, maxX, maxZ) of chunks that changed; mask bit 0 static non collidable (+0x1c4), bit 1 dynamic far (+0x1c0), bit 2 dynamic near (+0x1bc)
        virtual void invalidateFloraRectangle(const float rectangle[4], unsigned managerMask);
        // the static flora manager's object collision
        virtual bool collideStaticFlora(const Vector &start_o, const Vector &end_o, void *collisionInfo);
        virtual bool approximateCollideStaticFlora(const Vector &start_o, const Vector &end_o, void *collisionInfo);
        // the clear flora registry of the static radial flora manager (statics)
        virtual void addClearNonCollidableFloraObject(const Object *object, const ClearFloraEntryList &entries);
        virtual void removeClearNonCollidableFloraObject(const Object *object);       // the object (takes it)
        // the water managers (0x1c8 list): alter, render
        virtual void alterWater(float time);
        virtual void renderWater();
        // the environment object (ctor with the template's cycle time): alter, render and the TerrainAppearance forwards ..
        virtual bool hasEnvironment() const;
        virtual void alterEnvironment(float time);
        virtual void renderEnvironment();
        virtual bool getPauseEnvironment() const;
        virtual void setPauseEnvironment(bool pause);
        virtual swg::terrain::PackedRgb getClearColor() const;
        virtual swg::terrain::PackedRgb getFogColor() const;
        virtual float getFogDensity() const;
        virtual float getTime() const;
        virtual void getTime(int &hour, int &minute) const;
        virtual void setTime(float time, bool force);
        virtual bool isDay() const;
    };

    // worker mode of the chunk request pipeline.  The original's constructor always starts a MemberFunctionThreadZero<ClientProceduralTerrainAppearance> named "ClientTerrain"
    // at priority 2 (THREAD_PRIORITY_NORMAL) that runs the worker.  The appearances the client makes (the template's createAppearance)
    // do the same (getCreateAppearanceOptions: useWorkerThread on).  The default constructed Options keep the inline pump for the tests that construct an
    // appearance themselves and step the pipeline by hand (pumpWorker), and for the deterministic walk replay (ClientMain): not the original, never an interactive run.
    struct Options
    {
        Options() : useWorkerThread(false), maximumChunksPerPump(8), warmCache(false) {}
        bool warmCache;                 // ClientTerrain/warmCache (read from the ConfigFile by ClientTerrainArrayPools::install in the original): pre-reserve the array pools
        bool useWorkerThread;           // true: the original's worker thread runs workerMain; false: the pipeline runs on the caller's thread, from alter() (tests only)
        int maximumChunksPerPump;       // inline mode only: chunks created per alter (0 = all queued ones)
    };
    // the options ClientProceduralTerrainAppearanceTemplate::createAppearance constructs with; default the original's (the worker thread)
    static void setCreateAppearanceOptions(const Options &options);
    static const Options &getCreateAppearanceOptions();

    // ---- improvement (new code, no counterpart in the original): [ClientImprovements] safeTeardown ---------------------------------------------------------------
    // The original stops the chunk worker in this class's destructor, which ~Object reaches only after it has deleted the owner's properties
    // and given its property list back to the pool (deleted when the pool is full), while the worker gives every chunk it builds its owner (createClientChunk ->
    // Appearance::setOwner -> Object::getProperty): a chunk built during the teardown reads freed memory (a Debug build crashes there, 0xDDDDDDE1).
    // With safeTeardown on the worker is stopped first: when the owning TerrainObject's destructor begins (TerrainObject::setDestroyingFunction) and at the top of this
    // class's destructor; the queued requests and the chunk it was building go with the appearance as before.  Off (the default without a ConfigFile, enabled=0 or
    // safeTeardown=0): the original's order, unchanged.
    static void configureSafeTeardown(const ConfigFile *config);       // SetupClientTerrain::install: ClientImprovements::isOn(config, "safeTeardown"); null: off
    static void setSafeTeardown(bool safeTeardown);                    // the switch itself (and the TerrainObject destroying function); tests
    static bool getSafeTeardown();
    // stops the worker thread now (the exit flag and the gate under the lock, then the wait: the stop); idempotent, no thread: nothing to do
    void stopWorkerForTeardown();
    // diagnostics, filled by every destructor: the mode, whether the worker had stopped before the owner's teardown began, and the chunk builds the worker took after
    // the owner's teardown had begun (Object::isDestroyed, set by ~Object before the properties go) -- the builds that read a dying owner.  Also logged as
    // "ClientProceduralTerrainAppearance: teardown: safeTeardown=<0|1> lateBuilds=<n> builtByWorker=<m> (...)".
    struct TeardownReport
    {
        TeardownReport() : safeTeardown(false), workerStoppedBeforeOwnerTeardown(false), lateBuilds(0), builtByWorker(0) {}
        bool safeTeardown;
        bool workerStoppedBeforeOwnerTeardown;
        int lateBuilds;
        int builtByWorker;
    };
    static TeardownReport getLastTeardownReport();
    int getLateBuildCount() const;

    // ---- improvement (new code, no counterpart in the original): [ClientImprovements] fastObjectWork -------------------------------------------------------------
    // The reuser of TerrainObject::getHeightReusing (every appearance's constructor registers it): for the newest client appearance it answers what
    // ProceduralTerrainAppearance::getHeight answers -- the getDisableGetHeight shortcut, the first renderable chunk under the position, the chunk's height
    // and normal -- and asks the chunk (ClientChunk::getHeightAt) only when the chunk, its geometry stamp (ClientTerrainChunk::getGeometryStamp), the bits of
    // the position's x / z or the x87 precision differ from the caller's record; otherwise the record's answer, which is what the chunk would answer again (its
    // geometry and the position are the same).  Any other appearance: its getHeight virtual.  SWG_W35_01_VERIFY: a reused answer is computed again and compared.
    static bool reuseHeight(const TerrainAppearance &appearance, const Vector &position_o, float &height, Vector &normal, FastAlters::TerrainHeightReuse &reuse);
    bool getHeightReusingChunk(const Vector &position_o, float &height, Vector &normal, FastAlters::TerrainHeightReuse &reuse) const;

    // copies terrainMultiThreaded and the flora settings from ConfigClientTerrain into the appearance statics, picks the two detail
    // dependent flora values from the amount of system memory (in megabytes: injected, the memory manager that owns it is
    // not part of this package), registers the five flora settings as LocalMachineOptionManager options ("ClientTerrain" section) and adds the (empty)
    // remove to the exit chain.  ConfigClientTerrain::install must have run, and the LocalMachineOptionManager must be installed.
    static void install(int systemMemoryMegabytes);
    static void remove();                                        // ExitChain callback; empty in the shipped build
    static int getSystemMemoryMegabytes();                       // the figure that install was given (in the original)
    // the (section, key) pairs that install() registers, in the order of the original (for the tests)
    struct RegisteredOption { const char *section; const char *key; char type; };   // type: 'b' bool, 'f' float
    static const RegisteredOption *getRegisteredOptions(int &count);

    static void setRenderTerrain(bool enable);
    static bool getRenderTerrain();
    static void setDynamicNearFloraEnabled(bool enable);
    static bool getDynamicNearFloraEnabled();
    static void setDynamicNearFloraDistance(float distance);
    static float getDynamicNearFloraDistance();
    static void setDynamicFarFloraEnabled(bool enable);
    static bool getDynamicFarFloraEnabled();
    static void setStaticNonCollidableFloraEnabled(bool enable);
    static bool getStaticNonCollidableFloraEnabled();
    static void setStaticNonCollidableFloraDistance(float distance);
    static float getStaticNonCollidableFloraDistance();
    // the radial flora managers keep references to these statics (the constructor hands them out); the far
    // dynamic flora distance is written by the constructor from the far tier's maximum distance
    static const bool &getStaticNonCollidableFloraEnabledReference();
    static const bool &getDynamicFarFloraEnabledReference();
    static const bool &getDynamicNearFloraEnabledReference();
    static const float &getStaticNonCollidableFloraDistanceReference();
    static const float &getDynamicFarFloraDistanceReference();
    static const float &getDynamicNearFloraDistanceReference();
    static void setDynamicFarFloraDistance(float distance);
    static float getDetailLevelFloraValue0();
    static float getDetailLevelFloraValue1();
    // the object whose frustum volume (at +0x170) the level of detail reads and whose position decides when it runs: the camera.
    static void setPlayerObject(const Object *player);
    static const Object *getPlayerObject();

    static void setLastCameraPosition(const Vector &position);
    static const Vector &getLastCameraPosition();
    static void setMultiThreadedCopy(bool enable);
    static bool getMultiThreadedCopy();
    static void setDebugFlag91(bool enable);
    static void setDebugFlag92(bool enable);
    static void setDebugFlag81(bool enable);
    static bool getDebugFlag81();
    static void setShowShaderPassability(bool enable);
    static bool getShowShaderPassability();

    // true when the DOT3 terrain shaders are usable: the shader capability gate ('DOT3') and
    // Graphics::getShaderCapability() > 0x100 and the system-memory figure > 374 (MB)
    static bool isDot3Enabled(bool dot3Supported, int shaderCapability, int systemMemoryMegabytes);

    // the shadow blob manager function that ShaderSet::renderShadowBlob hands each vertex to (ShadowBlobManager::addVertex, src/client/objectSpecial)
    typedef void (*ShadowBlobFunction)(const Vector *vertex, float u, float v);
    static void setShadowBlobFunction(ShadowBlobFunction function);
    static ShadowBlobFunction getShadowBlobFunction();
    // ShadowBlobManager::renderShadowBlobs(appearance), which ClientChunk::render calls last: every entered shadow blob object lets the chunk add its
    // blob triangles (ClientChunk::renderShadowBlob -> ShaderSet::renderShadowBlob with the function above).  Injected like it; without it the terrain receives no blobs.
    typedef void (*RenderShadowBlobsFunction)(const Appearance &appearance);
    static void setRenderShadowBlobsFunction(RenderShadowBlobsFunction function);
    static RenderShadowBlobsFunction getRenderShadowBlobsFunction();

    //-- the process wide collaborators used when a constructor is given none (default: no managers, RenderWorld for the DPVS object, Graphics for the frame number)
    static void setDefaultCollaborators(Collaborators *collaborators);
    static Collaborators &getDefaultCollaborators();

    // =================================================================================================================================================================
    // the appearance
    // =================================================================================================================================================================
    // Unlike the original, this constructor does not build the flora / water / environment managers and the shader manager itself: they come from `collaborators`
    // (none of them is part of this library).  The worker thread runs with Options::useWorkerThread (the client's appearances); without it the pipeline runs on the caller's thread from alter() (see Options).
    explicit ClientProceduralTerrainAppearance(const ProceduralTerrainAppearanceTemplate *appearanceTemplate, Collaborators *collaborators = nullptr,
                                               const Options &options = Options());
    virtual ~ClientProceduralTerrainAppearance();

    //-- Appearance
    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const;
    virtual float alter(float time);
    virtual void render() const;
    //-- TerrainAppearance
    virtual bool isPassableForceChunkCreation(const Vector &position_w) const;
    virtual int getNumberOfChunks() const;
    virtual bool hasHighLevelOfDetailTerrain(const Vector &position_o) const;
    virtual void preRender(const Camera *camera) const;
    virtual void postRender() const;                                                           // 68 (empty)
    virtual bool collideObjects(const Vector &start_o, const Vector &end_o, void *collisionInfo) const;
    virtual bool approximateCollideObjects(const Vector &start_o, const Vector &end_o, void *collisionInfo) const;
    virtual bool getPauseEnvironment() const;
    virtual void setPauseEnvironment(bool pauseEnvironment);
    virtual swg::terrain::PackedRgb getClearColor() const;
    virtual swg::terrain::PackedRgb getFogColor() const;
    virtual float getFogDensity() const;
    virtual float getTime() const;
    virtual void getTime(int &hour, int &minute) const;
    virtual void setTime(float time, bool force);
    virtual bool isDay() const;
    virtual void addClearNonCollidableFloraObject(const Object *object, const ClearFloraEntryList &clearFloraEntryList);
    virtual void removeClearNonCollidableFloraObject(const Object *object);
    virtual float getHighLevelOfDetailThreshold() const;
    virtual void setHighLevelOfDetailThreshold(float highLevelOfDetailThreshold);
    virtual float getLevelOfDetailThreshold() const;
    virtual void setLevelOfDetailThreshold(float levelOfDetailThreshold);
    virtual void getPolygonSoup(const Rectangle2d &extent2d_o, IndexedTriangleList &indexedTriangleList) const;
    virtual void invalidateRegion(const Rectangle2d &extent2d);
    virtual void debugDump() const;                                                            // 92 (empty)
    virtual void purgeChunks();

    // the extra shader key of one chunk (the chunk of size 1 at x, z) / of every chunk
    void setChunkExtraShader(int chunkX, int chunkZ, const Shader *shader);
    void clearAllChunkExtraShaders();
    // the flora / environment queries that the flora managers call (they find the renderable chunk under the position)
    bool findStaticNonCollidableFlora(float x, float z, StaticFloraData &data, bool &floraAllowed) const;
    bool findDynamicNearFlora(float x, float z, DynamicFloraResult &result, bool &inside) const;
    bool findDynamicFarFlora(float x, float z, DynamicFloraResult &result, bool &inside) const;
    bool findEnvironment(const Vector &position, int &environmentFamily) const;

    //-- the pieces of the per frame work (public for the tests)
    // builds one chunk (generator, ClientChunk::create); `size` is in minimum chunk widths, `hasLargerNeighborFlags` becomes the neighbour mask of the chunk
    virtual ClientChunk *createClientChunk(int x, int z, int size, unsigned hasLargerNeighborFlags);   // virtual here only so that tests can replace the (expensive) generator run
    // runs the level of detail for the camera and reference object when the last pass was incomplete, the reference moved or an option changed
    void updateLevelOfDetail();
    // one level of detail pass against `frustum`; queues or creates the requested chunks.  Returns whether every chunk of the selection exists.
    bool updateLevelOfDetail(const Object *camera, const Object *reference, const Volume *frustum);
    // creates the top chunk (and the empty sub nodes below it) for a tree that has none, `level` 1 = the top node only
    void createInitialChunks(int level);
    // takes the chunks the worker finished into the tree (state machine of the region rebuild included)
    void processCompletedRequests();
    // starts rebuilding the chunks under the last invalidated region
    void startRegionRebuild();
    // the largest number of chunks of one region rebuild so far (a statistic that writes and nothing in the binary reads)
    static int getMaximumRegionChunks();
    // queue requests (a request already queued is re-queued with priority + 1; older, lower priority requests are dropped)
    void enqueueRequests(const std::vector<ChunkRequest> &requests);
    void enqueueRegionRequests(const std::vector<ChunkRequest> &requests);
    // the worker.  With a thread this is the thread's body; without, pumpWorker runs the loop body for at most `maximumChunks` queued requests.
    void workerMain();
    int pumpWorker(int maximumChunks);
    // diagnostics / tests: whether the worker thread was started, its thread id (0 without one) and the number of chunks it built
    bool hasWorkerThread() const;
    unsigned getWorkerThreadId() const;
    int getChunksBuiltByWorkerThread() const;

    // the radar / map square around a position (the first of the two radar helpers, +0x244); see ClientTerrainRadarMap::generate
    void generateRadarMap(const Vector &position, float radius, int size, RadarMapResult &result, bool radar, const float color[4], bool drawCells);
    ClientTerrainRadarMap *getRadarMap(int index) const { return m_radarMaps[index]; }     // +0x244 / +0x248

    //-- state access (tests / owners)
    TerrainQuadTree &getQuadTree() { return *m_quadTree; }
    const TerrainQuadTree &getQuadTree() const { return *m_quadTree; }
    LevelOfDetail &getLevelOfDetail() { return *m_levelOfDetail; }
    ClientTerrainBlend::Resolver *getShaderManager() const { return m_shaderManager; }
    int getRenderedChunkCount() const { return m_renderedChunkCount; }
    int getPendingRequestCount() const;
    int getInProgressRequestCount() const;
    int getWorkerState() const { return m_workerState; }
    // copies of the request containers (+0x234 in priority order, +0x238, +0x1f4, +0x1f8) and the gate (+0x224)
    std::vector<std::pair<int, ChunkRequest> > getPendingRequests() const;
    std::vector<ChunkRequest> getInProgressRequests() const;
    std::vector<ChunkRequest> getRegionRequests() const;
    std::vector<Rectangle2d> getInvalidatedRegions() const;
    bool isWorkAvailable() const;
    bool isRegionRebuildRunning() const { return m_regionRebuildRunning; }
    Collaborators &getCollaborators() const { return *m_collaborators; }
    float getChunkBuildSeconds() const { return m_chunkBuildSeconds; }
    float getChunkGenerateSeconds() const { return m_chunkGenerateSeconds; }
    int getChunksBuilt() const { return m_chunksBuilt; }

protected:
    using ProceduralTerrainAppearance::findChunk;                 // the overloads taking a position stay visible
    using ProceduralTerrainAppearance::findFirstRenderableChunk;
    using ProceduralTerrainAppearance::createChunk;
    //-- the slots 94..100 of ProceduralTerrainAppearance
    virtual const Chunk *findChunk(int x, int z, int chunkSize) const;
    virtual const Chunk *findFirstRenderableChunk(int x, int z) const;
    virtual void addChunk(Chunk *chunk, int chunkSize);
    virtual void createChunk(int x, int z, int chunkSize, unsigned hasLargerNeighborFlags);
    virtual void removeUnnecessaryChunk();
    virtual DPVS::Object *getDpvsObject() const;                                               // Appearance slot 44

private:
    ClientProceduralTerrainAppearance(const ClientProceduralTerrainAppearance &);
    ClientProceduralTerrainAppearance &operator=(const ClientProceduralTerrainAppearance &);

    friend class ClientChunk;
    struct Impl;

    void startWorker();
    void stopWorker();

    Collaborators *m_collaborators;                  // not owned
    Options m_options;
    TerrainQuadTree *m_quadTree;                     // +0x1b4
    ClientTerrainBlend::Resolver *m_shaderManager;   // +0x1d4 (created by the collaborators)
    LevelOfDetail *m_levelOfDetail;                  // +0x1d8
    Impl *m_impl;                                    // the level of detail's Owner adapter, the world frustum volume, the containers and the synchronisation of +0x1dc .. +0x238
    int m_renderedChunkCount;                        // +0x1fc
    float m_chunkBuildSeconds;                       // +0x200
    float m_chunkGenerateSeconds;                    // +0x204
    int m_chunksBuilt;                               // +0x208
    int m_workerState;                               // +0x22c
    bool m_regionRebuildRunning;                     // +0x23c
    DPVS::Object *m_dpvsObject;                      // +0x240
    ClientTerrainRadarMap *m_radarMaps[2];           // +0x244 / +0x248
    float m_lastReferencePosition[3];                // +0x1e4 .. +0x1ec
    bool m_lastUpdateComplete;                       // +0x1f0
};

#endif
