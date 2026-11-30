// ProceduralTerrainAppearance.h -- the shared (client and server) base of the chunked procedural terrain, its CreateChunkData and its Chunk.
//
// ---- ProceduralTerrainAppearance layout (static_assert below) ----
//   +0x00 vptr            +0x04..+0x53 Appearance            +0x54 ObjectList * (TerrainAppearance)
//   +0x58 int pad (3)     +0x5c int upperPad (2)             +0x60 Sphere sphere {center xyz = 0, radius 2048.0}
//   +0x70 CreateChunkBuffer createChunkBuffer (0x90: 12 Array2d)       +0x100 CreateChunkBuffer generateHeightChunkBuffer
//   +0x190 int maximumNumberOfChunksAllowed (the static's value at construction)
//   +0x194 int maximumNumberOfChunksAlongSide (ftol(mapWidth/... see the constructor note))
//   +0x198 const ProceduralTerrainAppearanceTemplate *   +0x19c vector<TerrainGenerator::Layer *> * (runtime rules)   +0x1a0 int chunksGeneratedThisFrame
//   +0x1a4 bool m_server   +0x1a8 map<uint32, Object *> * m_floraMap   +0x1ac map<uint32, Object *> * m_cachedFloraMap
//   +0x1b0 map<const Object *, ClearCollidableFloraEntry> * m_clearCollidableFloraMap       sizeof 0x1b4
//
// ---- virtual slots added by the class (94..100) ----
//   94 findChunk(x, z, chunkSize) = 0 (0x178)  95 findFirstRenderableChunk(x, z) = 0 (0x17c)  96 findAnyChunk
//   97 addChunk(chunk, chunkSize) = 0 (0x184)    98 createChunk(x, z, chunkSize, hasLargerNeighborFlags) = 0 (0x188)
//   99 removeUnnecessaryChunk = 0 (0x18c)  100 prepareForDelete(chunk) (-> destroyFlora)
// and the overrides: 2 getSphere, 45 getHeight+normal, 46 getHeight, 47 getHeightForceChunkCreation,
// 48 getSurfaceProperties, 50 getWaterHeight, 51 getWater(x, z), 52 getWater(rect), 53 getSlope(x, z), 54 getSlope(rect),
// 55 isPassable, 56 isPassableForceChunkCreation, 57 getMapWidthInMeters, 58 getChunkWidthInMeters, 61/62 calculateChunkX/Z,
// 63 getChunkHeight, 64 getChunkExtent, 65 getChunkExtentForceChunkCreation, 73 getEnvironmentCycleTime,
// 81 addClearCollidableFloraObject, 82 removeClearCollidableFloraObject, 92 debugDump (empty).
// The pure slots of the original (destructor 0, collide 3, alter 8, getNumberOfChunks 59, 94, 95, 97, 98, 99) are pure here as well; alter has the shared body
// (ProceduralTerrainAppearance::alter) that the derived classes call.
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_PROCEDURALTERRAINAPPEARANCE_H
#define SWG_SHARED_TERRAIN_APPEARANCE_PROCEDURALTERRAINAPPEARANCE_H

#include "BoxExtent.h"
#include "ChunkData.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "Sphere.h"
#include "TerrainAppearance.h"
#include "Vector.h"
#include "Vector2d.h"

#include <cstdint>
#include <map>
#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;
class ObjectTemplate;
class SpatialSubdivisionHandle;
class TerrainLayerBase;

// FloraManager (RTTI "FloraManager", vtable: one pure virtual destructor slot).  Constructors only store the vtable.  The static pair
// reads / writes, an Object pointer that the client terrain uses as its reference object (GroundScene stores the player there)
// the name of the pair is inferred.
class FloraManager
{
public:
    FloraManager() {}
    virtual ~FloraManager() = 0;
    static const Object *getReferenceObject();
    static void setReferenceObject(const Object *object);
};

class ProceduralTerrainAppearance : public TerrainAppearance
{
public:
    typedef void (*CreateFloraHookFunction)(Object &object);
    // the Object that carries a collision property for a collidable flora object: sharedCollision's CollisionProperty is not part of this library, the caller supplies it
    typedef void (*AttachFloraCollisionFunction)(Object &object);

    // CreateChunkData
    // The request that the derived appearance hands to the generator.  Layout (the constructor stores +4 and zeroes +8 .. +0x40 and the byte at +0x44)
    // +0 vptr, +4 CreateChunkBuffer *, +8 chunkX, +0xc chunkZ, +0x10 numberOfTilesPerChunk, +0x14 chunkWidthInMeters, +0x18 tileWidthInMeters, +0x1c Vector start,
    // +0x28 numberOfPoles, +0x2c shader / +0x30 flora / +0x34 radial / +0x38 environment / +0x3c fractal / +0x40 bitmap group, +0x44 byte hasLargerNeighborFlags.
    // (No originOffset member in the pre-CU structure: the chunk keeps the pad in the appearance, +0x58.)
    struct CreateChunkData
    {
        explicit CreateChunkData(swg::terrain::CreateChunkBuffer *newCreateChunkBuffer);
        virtual ~CreateChunkData();
        virtual void validate() const;

        swg::terrain::CreateChunkBuffer *createChunkBuffer;   // +4
        int chunkX;                                           // +8
        int chunkZ;                                           // +0xc
        int numberOfTilesPerChunk;                            // +0x10
        float chunkWidthInMeters;                             // +0x14
        float tileWidthInMeters;                              // +0x18
        Vector start;                                         // +0x1c
        int numberOfPoles;                                    // +0x28
        const void *shaderGroup;                              // +0x2c
        const void *floraGroup;                               // +0x30
        const void *radialGroup;                              // +0x34
        const void *environmentGroup;                         // +0x38
        const void *fractalGroup;                             // +0x3c
        const void *bitmapGroup;                              // +0x40
        uint8_t hasLargerNeighborFlags;                       // +0x44
    private:
        CreateChunkData(const CreateChunkData &);
        CreateChunkData &operator=(const CreateChunkData &);
    };

    // SurfaceData (ctor: the pointer is zeroed)
    struct SurfaceData
    {
        SurfaceData() : objectTemplate(nullptr) {}
        const ObjectTemplate *objectTemplate;
    };

    // StaticFloraData (ctor: floats = false, childChoice = 0; the child pointer is left alone by the original, zeroed here)
    struct StaticFloraData
    {
        StaticFloraData() : floats(false), childChoice(0.0f), familyChildData(nullptr) {}
        bool floats;                                          // +0
        float childChoice;                                    // +4
        const swg::terrain::FloraChild *familyChildData;      // +8
    };

    // Chunk: an Appearance (0x54 bytes) followed by +0x54 PTA &, +0x58 chunkX, +0x5c chunkZ, +0x60 chunkWidth, +0x64 byte hasLargerNeighborFlags, +0x68 originOffset
    // +0x6c BoxExtent (0x34), +0xa0 shaderMap, +0xa4 floraStaticCollidableMap, +0xa8 passableMap, +0xac unsigned excluded tile bits, +0xb0 SpatialSubdivisionHandle *; sizeof 0xb4 ----
    class Chunk : public Appearance
    {
    public:
        explicit Chunk(ProceduralTerrainAppearance &proceduralTerrainAppearance);
        virtual ~Chunk();

        // slot 3 collide = 0 and slots 45 / 46 are pure; 47 is the default body
        virtual bool getHeightAt(const Vector &position, float *height, Vector *normal) const = 0;   // 45
        virtual bool getHeightAt(const Vector &position, float *height) const = 0;                   // 46
        virtual int getChunkMemorySize() const;

        const BoxExtent &getBoxExtent() const { return m_boxExtent; }
        int getChunkX() const { return m_chunkX; }
        int getChunkZ() const { return m_chunkZ; }
        float getChunkWidthInMeters() const { return m_chunkWidthInMeters; }
        bool getHasLargerNeighbor(int direction) const;
        bool getHasAnyLargerNeighbors() const { return m_hasLargerNeighborFlags != 0; }
        SpatialSubdivisionHandle *getSpatialSubdivisionHandle() const { return m_spatialSubdivisionHandle; }
        void setSpatialSubdivisionHandle(SpatialSubdivisionHandle *handle) const { m_spatialSubdivisionHandle = handle; }

        bool findSurface(const Vector &position, SurfaceData &data) const;
        bool isPassable(const Vector &position) const;
        bool isExcluded(int tileX, int tileZ) const;
        bool findStaticCollidableFlora(const Vector &position, StaticFloraData &data, bool &floraAllowed) const;

        static void setDrawVertexNormals(bool drawVertexNormals);
        static bool getDrawVertexNormals();
        static void setDrawExtent(bool drawExtent);
        static bool getDrawExtent();

    protected:
        void findMapXz(const Vector &position, int &x, int &z) const;
        void findTileXz(const Vector &position, int &x, int &z) const;
        void setExcluded(int tileX, int tileZ);
        bool findStaticFlora(const swg::terrain::Array2d<swg::terrain::FloraInfo> &floraMap, float positionX, float positionZ, StaticFloraData &data, bool &floraAllowed) const;
        void prepareForDelete();

    private:
        Chunk();
        Chunk(const Chunk &);
        Chunk &operator=(const Chunk &);

    protected:
        ProceduralTerrainAppearance *m_proceduralTerrainAppearance;   // +0x54
        int m_chunkX;                                                 // +0x58
        int m_chunkZ;                                                 // +0x5c
        float m_chunkWidthInMeters;                                   // +0x60
        uint8_t m_hasLargerNeighborFlags;                             // +0x64
        int m_originOffset;                                           // +0x68
        BoxExtent m_boxExtent;                                        // +0x6c
        swg::terrain::Array2d<swg::terrain::ShaderInfo> *m_shaderMap;                  // +0xa0
        swg::terrain::Array2d<swg::terrain::FloraInfo> *m_floraStaticCollidableMap;    // +0xa4
        swg::terrain::Array2d<uint8_t> *m_passableMap;                                 // +0xa8
        unsigned m_excluded;                                          // +0xac
        mutable SpatialSubdivisionHandle *m_spatialSubdivisionHandle;  // +0xb0
    };

    // the entry of the clear-collidable-flora map (node value: key, position, radius)
    struct ClearCollidableFloraEntry
    {
        Vector position;
        float radius;
    };
    typedef std::map<const Object *, ClearCollidableFloraEntry> ClearCollidableFloraMap;
    typedef std::map<uint32_t, Object *> FloraMap;

public:
    explicit ProceduralTerrainAppearance(const ProceduralTerrainAppearanceTemplate *appearanceTemplate);
    virtual ~ProceduralTerrainAppearance() = 0;                                                            // slot 0 is pure, but it has a body

    static void install();
    static void remove();
    static void setCreateFloraHookFunction(CreateFloraHookFunction function);
    static void setMaximumNumberOfChunksAllowed(int newMaximumNumberOfChunksAllowed);
    static void setAttachFloraCollisionFunction(AttachFloraCollisionFunction function);
    static AttachFloraCollisionFunction getAttachFloraCollisionFunction();   // reconstruction addition (tests)
    static bool getLogFloraCreation();                           // DebugFlags "SharedTerrain/logFloraCreation"
    static bool getLogGetHeightFailures();                       // DebugFlags "SharedTerrain/logGetHeightFailures"

    //-- Appearance
    virtual const Sphere *getSphere() const;                     // slot 2 (this + 0x60)
    virtual float alter(float time) = 0;                         // slot 8; the shared body is alterBase

    //-- TerrainAppearance
    virtual bool getHeight(const Vector &position_o, float &height, Vector &normal) const;
    virtual bool getHeight(const Vector &position_o, float &height) const;
    virtual bool getHeightForceChunkCreation(const Vector &position_o, float &height) const;
    virtual const ObjectTemplate *getSurfaceProperties(const Vector &position_o) const;
    virtual bool getWaterHeight(const Vector &position_o, float &height) const;
    virtual bool getWater(int chunkX, int chunkZ) const;
    virtual bool getWater(const Rectangle2d &rectangle) const;
    virtual bool getSlope(int chunkX, int chunkZ) const;
    virtual bool getSlope(const Rectangle2d &rectangle) const;
    virtual bool isPassable(const Vector &position_w) const;
    virtual bool isPassableForceChunkCreation(const Vector &position_w) const;
    virtual float getMapWidthInMeters() const;
    virtual float getChunkWidthInMeters() const;
    virtual int getNumberOfChunks() const = 0;                                                       // 59
    virtual int calculateChunkX(float positionX) const;
    virtual int calculateChunkZ(float positionZ) const;
    virtual float getChunkHeight(int chunkX, int chunkZ) const;
    virtual const BoxExtent *getChunkExtent(const Vector &position_o) const;
    virtual const BoxExtent *getChunkExtentForceChunkCreation(const Vector &position_o) const;
    virtual float getEnvironmentCycleTime() const;
    virtual void addClearCollidableFloraObject(const Object *object, const Vector &position_w, float radius);
    virtual void removeClearCollidableFloraObject(const Object *object);
    virtual void debugDump() const;

    // the shared alter body: Appearance::alter, then trim the flora cache
    float alterBase(float time);

    int getNumberOfTilesPerChunk() const;                                                            // template
    bool findSurface(const Vector &position, SurfaceData &data) const;                               // chunk
    bool findStaticCollidableFlora(const Vector &position, StaticFloraData &data, bool &floraAllowed) const;

    // run-time rule interface (the terrain modification layers of the objects drive the TerrainGenerator).  The layer is the
    //-- TerrainModificationLayer a LayerProperty owns; it has to stay alive (and in the generator's layer array) until removeLayer.
    void addLayer(TerrainLayerBase *layer);
    void removeLayer(TerrainLayerBase *layer);
    void prepareGenerator();
    float generateHeight_expensive(const Vector2d &position_w);

    const TerrainShaderGroup &getShaderGroup() const;
    const TerrainFloraGroup &getFloraGroup() const;

    // pre-CU flora cache bookkeeping, public for the tests: the number of entries of the maps
    int getNumberOfFloraObjects() const { return static_cast<int>(m_floraMap->size()); }
    // diagnostics (no original counterpart): the outcomes of createFlora since the last reset
    struct CreateFloraStatistics
    {
        int calls = 0, alreadyThere = 0, cleared = 0, outsideChunk = 0, noHeight = 0, noFlora = 0, revived = 0, created = 0;
    };
    static const CreateFloraStatistics &getCreateFloraStatistics();
    static void resetCreateFloraStatistics();
    const std::map<uint32_t, Object *> &getFloraMap() const { return *m_floraMap; }   // inspection (no original counterpart): the live static collidable flora objects (+0x1a8)
    const std::map<uint32_t, Object *> &getCachedFloraMap() const { return *m_cachedFloraMap; }   // inspection (no original counterpart): the parked ones (+0x1ac)
    int getNumberOfCachedFloraObjects() const { return static_cast<int>(m_cachedFloraMap->size()); }
    int getNumberOfClearCollidableFloraEntries() const { return static_cast<int>(m_clearCollidableFloraMap->size()); }
    const ClearCollidableFloraMap &getClearCollidableFloraMap() const { return *m_clearCollidableFloraMap; }   // pointer in the original

    int getPad() const { return m_pad; }
    int getUpperPad() const { return m_upperPad; }
    int getMaximumNumberOfChunksAllowed() const { return m_maximumNumberOfChunksAllowed; }
    int getMaximumNumberOfChunksAlongSide() const { return m_maximumNumberOfChunksAlongSide; }
    int getChunksGeneratedThisFrame() const { return m_chunksGeneratedThisFrame; }
    swg::terrain::CreateChunkBuffer &getCreateChunkBuffer() { return m_createChunkBuffer; }
    const ProceduralTerrainAppearanceTemplate *getTemplate() const { return m_template; }
    bool isServer() const { return m_server; }

protected:
    //-- the 7 slots 94..100
    virtual const Chunk *findChunk(int x, int z, int chunkSize) const = 0;                            // 94
    virtual const Chunk *findFirstRenderableChunk(int x, int z) const = 0;                            // 95
    virtual const Chunk *findAnyChunk() const;
    virtual void addChunk(Chunk *chunk, int chunkSize) = 0;                                           // 97
    virtual void createChunk(int x, int z, int chunkSize, unsigned hasLargerNeighborFlags) = 0;       // 98
    virtual void removeUnnecessaryChunk() = 0;                                                        // 99
    virtual void prepareForDelete(const Chunk *chunk);

    bool areValidChunkIndices(int x, int z) const;
    const Chunk *findChunk(const Vector &position, int chunkSize) const;
    const Chunk *findFirstRenderableChunk(const Vector &position) const;
    const Chunk *findFirstRenderableChunk2D(float positionX, float positionZ) const;
    void createChunk(const Vector &position, int chunkSize);

    void createFlora(const Chunk *chunk);
    void destroyFlora(const Chunk *chunk);
    bool shouldClearCollidableFlora(const Vector &position) const;
    void setClient();
    const ClearCollidableFloraMap *getClearCollidableFloraMapPointer() const { return m_clearCollidableFloraMap; }

    static int floorDivide(float value, float divisor);                                               // core
    static int makeFloraKey(int x, int z, int width) { return z * width + x; }

    static CreateFloraHookFunction ms_createFloraHookFunction;

    int m_pad;
    int m_upperPad;                                               // +0x5c
    Sphere m_sphere;                                              // +0x60
    swg::terrain::CreateChunkBuffer m_createChunkBuffer;          // +0x70
    swg::terrain::CreateChunkBuffer m_generateHeightChunkBuffer;  // +0x100
    int m_maximumNumberOfChunksAllowed;                           // +0x190
    int m_maximumNumberOfChunksAlongSide;                         // +0x194
    const ProceduralTerrainAppearanceTemplate *m_template;        // +0x198
    std::vector<const void *> *m_runTimeRuleList;                 // +0x19c
    int m_chunksGeneratedThisFrame;                               // +0x1a0
    bool m_server;                                                // +0x1a4
    FloraMap *m_floraMap;                                         // +0x1a8
    FloraMap *m_cachedFloraMap;                                   // +0x1ac
    ClearCollidableFloraMap *m_clearCollidableFloraMap;           // +0x1b0

private:
    ProceduralTerrainAppearance();
    ProceduralTerrainAppearance(const ProceduralTerrainAppearance &);
    ProceduralTerrainAppearance &operator=(const ProceduralTerrainAppearance &);

    friend class Chunk;
};

SWG_ORIGINAL_LAYOUT(sizeof(ProceduralTerrainAppearance) == 0x1b4, "ProceduralTerrainAppearance is 0x1b4 bytes (the last member is the clear-flora map pointer at +0x1b0)");
SWG_ORIGINAL_LAYOUT(sizeof(ProceduralTerrainAppearance::Chunk) == 0xb4, "Chunk is 0xb4 bytes: getChunkMemorySize adds 0x3c * 3 = 180 to the map sizes");

#endif
