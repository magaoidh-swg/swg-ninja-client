// ProceduralTerrainAppearance.cpp -- see ProceduralTerrainAppearance.h.
#include "ProceduralTerrainAppearance.h"

#include "AppearanceTemplateList.h"
#include "ConfigSharedTerrain.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "FileName.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "RandomGenerator.h"
#include "Rectangle2d.h"
#include "TerrainModificationLayer.h"
#include "Vector2d.h"
#include "World.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

using swg::terrain::Array2d;
using swg::terrain::CreateChunkBuffer;
using swg::terrain::FloraInfo;
using swg::terrain::ShaderInfo;

namespace
{
    bool s_logFloraCreation = false;
    bool s_logGetHeightFailures = false;
    int s_maximumNumberOfChunksAllowed = 0;
    bool s_drawVertexNormals = false;
    bool s_drawExtent = false;
    const Object *s_floraManagerObject = nullptr;
    ProceduralTerrainAppearance::AttachFloraCollisionFunction s_attachFloraCollision = nullptr;
    const float kTwoPi = 6.2831855f;                      // 2 * (pi) stored as float
    ProceduralTerrainAppearance::CreateFloraStatistics s_createFloraStatistics;   // diagnostics (no original counterpart)

    inline int roundTowardZero(double value) { return static_cast<int>(value); }       // _ftol
    inline float f(double v) { return static_cast<float>(v); }

    // CreateChunkBuffer: 12 Array2d (zero constructor, allocate(n), free)
    template <class T> void allocateMap(Array2d<T> &map, int n)
    {
        if (map.width < n || map.height < n)
        {
            std::free(map.data);
            map.width = n;
            map.height = n;
            map.data = static_cast<T *>(std::calloc(static_cast<size_t>(n) * static_cast<size_t>(n), sizeof(T)));
        }
    }
    template <class T> void freeMap(Array2d<T> &map)
    {
        map.width = 0;
        map.height = 0;
        std::free(map.data);
        map.data = nullptr;
    }
    void clearBuffer(CreateChunkBuffer &b) { std::memset(&b, 0, sizeof(b)); }
    void allocateBuffer(CreateChunkBuffer &b, int n)
    {
        allocateMap(b.heightMap, n); allocateMap(b.colorMap, n); allocateMap(b.shaderMap, n);
        allocateMap(b.floraStaticCollidableMap, n); allocateMap(b.floraStaticNonCollidableMap, n);
        allocateMap(b.floraDynamicNearMap, n); allocateMap(b.floraDynamicFarMap, n);
        allocateMap(b.environmentMap, n); allocateMap(b.vertexPositionMap, n); allocateMap(b.vertexNormalMap, n);
        allocateMap(b.excludeMap, n); allocateMap(b.passableMap, n);
    }
    void freeBuffer(CreateChunkBuffer &b)
    {
        freeMap(b.heightMap); freeMap(b.colorMap); freeMap(b.shaderMap);
        freeMap(b.floraStaticCollidableMap); freeMap(b.floraStaticNonCollidableMap);
        freeMap(b.floraDynamicNearMap); freeMap(b.floraDynamicFarMap);
        freeMap(b.environmentMap); freeMap(b.vertexPositionMap); freeMap(b.vertexNormalMap);
        freeMap(b.excludeMap); freeMap(b.passableMap);
    }

    // The inclusive point-in-rectangle test of (the code is Rectangle2d::isWithin inlined: it also copes with an inverted rectangle).
    bool pointInRectangleInclusive(float x, float z, float left, float right, float back, float front)
    {
        const float xLow = left < right ? left : right;
        const float xHigh = left < right ? right : left;
        const float zLow = back < front ? back : front;
        const float zHigh = back < front ? front : back;
        return xLow <= x && x <= xHigh && zLow <= z && z <= zHigh;
    }
}

// =====================================================================================================================================
// FloraManager
// =====================================================================================================================================

FloraManager::~FloraManager() {}
const Object *FloraManager::getReferenceObject() { return s_floraManagerObject; }
void FloraManager::setReferenceObject(const Object *object) { s_floraManagerObject = object; }

// =====================================================================================================================================
// CreateChunkData
// =====================================================================================================================================

ProceduralTerrainAppearance::CreateChunkData::CreateChunkData(CreateChunkBuffer *newCreateChunkBuffer)
    : createChunkBuffer(newCreateChunkBuffer), chunkX(0), chunkZ(0), numberOfTilesPerChunk(0), chunkWidthInMeters(0.0f), tileWidthInMeters(0.0f),
      start(0.0f, 0.0f, 0.0f), numberOfPoles(0), shaderGroup(nullptr), floraGroup(nullptr), radialGroup(nullptr), environmentGroup(nullptr),
      fractalGroup(nullptr), bitmapGroup(nullptr), hasLargerNeighborFlags(0)
{
}

// the buffer and the group pointers are cleared
ProceduralTerrainAppearance::CreateChunkData::~CreateChunkData()
{
    createChunkBuffer = nullptr;
    shaderGroup = nullptr;
    floraGroup = nullptr;
    radialGroup = nullptr;
    environmentGroup = nullptr;
    fractalGroup = nullptr;
    bitmapGroup = nullptr;
}

// createChunkBuffer->validate = ret (the checks are compiled out)
void ProceduralTerrainAppearance::CreateChunkData::validate() const {}

// =====================================================================================================================================
// Chunk
// =====================================================================================================================================

// Appearance(0), the extent pointer is the embedded box extent, every map is empty, the tile bit sets are clear
ProceduralTerrainAppearance::Chunk::Chunk(ProceduralTerrainAppearance &proceduralTerrainAppearance)
    : Appearance(nullptr),
      m_proceduralTerrainAppearance(&proceduralTerrainAppearance),
      m_chunkX(0),
      m_chunkZ(0),
      m_chunkWidthInMeters(0.0f),
      m_hasLargerNeighborFlags(0),
      m_originOffset(0),
      m_boxExtent(),
      m_shaderMap(nullptr),
      m_floraStaticCollidableMap(nullptr),
      m_passableMap(nullptr),
      m_excluded(0),
      m_spatialSubdivisionHandle(nullptr)
{
    m_extent = &m_boxExtent;
}

// prepareForDelete, clear the extent pointer and the maps, ~BoxExtent, ~Appearance
ProceduralTerrainAppearance::Chunk::~Chunk()
{
    prepareForDelete();
    m_extent = nullptr;
    m_shaderMap = nullptr;
    m_floraStaticCollidableMap = nullptr;
    m_passableMap = nullptr;
}

// m_proceduralTerrainAppearance->prepareForDelete(this) (virtual slot 100)
void ProceduralTerrainAppearance::Chunk::prepareForDelete() { m_proceduralTerrainAppearance->prepareForDelete(this); }

// bit (tilesPerChunk * tileZ + tileX) & 31 of the excluded set
void ProceduralTerrainAppearance::Chunk::setExcluded(int tileX, int tileZ)
{
    m_excluded |= 1u << ((m_proceduralTerrainAppearance->getNumberOfTilesPerChunk() * tileZ + tileX) & 0x1f);
}

bool ProceduralTerrainAppearance::Chunk::isExcluded(int tileX, int tileZ) const
{
    return (m_excluded & (1u << ((m_proceduralTerrainAppearance->getNumberOfTilesPerChunk() * tileZ + tileX) & 0x1f))) != 0;
}

// sizeof(Chunk) (0xb4 = 0x3c * 3) + 3 bytes per shader map cell + 2 per flora cell + 1 per passable cell
int ProceduralTerrainAppearance::Chunk::getChunkMemorySize() const
{
    const int shaderCells = m_shaderMap ? m_shaderMap->width * m_shaderMap->height : 0;
    const int floraCells = m_floraStaticCollidableMap ? m_floraStaticCollidableMap->width * m_floraStaticCollidableMap->height : 0;
    const int passableCells = m_passableMap ? m_passableMap->width * m_passableMap->height : 0;
    return (shaderCells + 0x3c) * 3 + floraCells * 2 + passableCells;
}

// byte +0x64 bit n
bool ProceduralTerrainAppearance::Chunk::getHasLargerNeighbor(int direction) const
{
    return (m_hasLargerNeighborFlags & static_cast<uint8_t>(1u << (direction & 0x1f))) != 0;
}

void ProceduralTerrainAppearance::Chunk::setDrawVertexNormals(bool drawVertexNormals) { s_drawVertexNormals = drawVertexNormals; }
bool ProceduralTerrainAppearance::Chunk::getDrawVertexNormals() { return s_drawVertexNormals; }
void ProceduralTerrainAppearance::Chunk::setDrawExtent(bool drawExtent) { s_drawExtent = drawExtent; }
bool ProceduralTerrainAppearance::Chunk::getDrawExtent() { return s_drawExtent; }

// the map cell of a position: ratio of the position inside the chunk's box extent (clamped to [0, 1]) times two cells per tile, plus the pad
void ProceduralTerrainAppearance::Chunk::findMapXz(const Vector &position, int &x, int &z) const
{
    const X87::Rounder rd;
    const Vector minimum = m_boxExtent.getMin();          // this + 0x88 (extent + 0x1c)
    const Vector maximum = m_boxExtent.getMax();          // this + 0x94
    const double mapCells = static_cast<double>(m_proceduralTerrainAppearance->getNumberOfTilesPerChunk() * 2);   // fild
    // ratio = (p - min) / (max - min), clamped; the clamp tests are `fcom 0.0 / test ah, 5 / jp` (not less -> check the upper bound) and `fcom 1.0 / test ah, 0x41 / jne`
    double ratioX = rd(rd(static_cast<double>(position.x) - static_cast<double>(minimum.x)) / rd(static_cast<double>(maximum.x) - static_cast<double>(minimum.x)));
    float ratioXStored;
    if (ratioX < 0.0)
        ratioXStored = 0.0f;
    else if (ratioX <= 1.0 || ratioX != ratioX)
        ratioXStored = static_cast<float>(ratioX);
    else
        ratioXStored = 1.0f;
    double ratioZ = rd(rd(static_cast<double>(position.z) - static_cast<double>(minimum.z)) / rd(static_cast<double>(maximum.z) - static_cast<double>(minimum.z)));
    float ratioZStored;
    if (ratioZ < 0.0)
        ratioZStored = 0.0f;
    else if (ratioZ <= 1.0 || ratioZ != ratioZ)
        ratioZStored = static_cast<float>(ratioZ);
    else
        ratioZStored = 1.0f;
    x = roundTowardZero(rd(static_cast<double>(ratioXStored) * mapCells)) + m_originOffset;
    z = roundTowardZero(rd(mapCells * static_cast<double>(ratioZStored))) + m_originOffset;
}

// the tile of a position: (p - min) * (1 / (chunkWidth / tilesPerChunk)) truncated and clamped to [0, tilesPerChunk - 1]
void ProceduralTerrainAppearance::Chunk::findTileXz(const Vector &position, int &x, int &z) const
{
    const X87::Rounder rd;
    const Vector minimum = m_boxExtent.getMin();
    const int tiles = m_proceduralTerrainAppearance->getNumberOfTilesPerChunk();
    const double inverseTileWidth = rd(1.0 / rd(static_cast<double>(m_chunkWidthInMeters) / static_cast<double>(tiles)));   // fild; fdivr [chunkWidth]; fdivr 1.0 (never stored)
    const int last = tiles - 1;
    int tileX = roundTowardZero(rd(rd(static_cast<double>(position.x) - static_cast<double>(minimum.x)) * inverseTileWidth));
    x = tileX < 0 ? 0 : (tileX > last ? last : tileX);
    int tileZ = roundTowardZero(rd(rd(static_cast<double>(position.z) - static_cast<double>(minimum.z)) * inverseTileWidth));
    z = tileZ < 0 ? 0 : (tileZ > last ? last : tileZ);
}

// the passable map cell is non-zero; no map means everything is passable
bool ProceduralTerrainAppearance::Chunk::isPassable(const Vector &position) const
{
    int x = 0;
    int z = 0;
    findMapXz(position, x, z);
    if (m_passableMap)
        return m_passableMap->data[z * m_passableMap->width + x] != 0;
    return true;
}

bool ProceduralTerrainAppearance::Chunk::findSurface(const Vector &position, SurfaceData &data) const
{
    int tileX = 0;
    int tileZ = 0;
    findTileXz(position, tileX, tileZ);
    if (isExcluded(tileX, tileZ))
        return false;
    int x = 0;
    int z = 0;
    findMapXz(position, x, z);
    const ShaderInfo info = m_shaderMap->data[m_shaderMap->width * z + x];         // 3 bytes
    if (info.familyId != 0)
    {
        data.objectTemplate = m_proceduralTerrainAppearance->getShaderGroup().getFamilySurfaceProperties(info.familyId);
        return true;
    }
    return false;
}

// flora is only looked up on chunks at most 8 m wide; an excluded tile has no flora (and floraAllowed is left alone)
bool ProceduralTerrainAppearance::Chunk::findStaticFlora(const Array2d<FloraInfo> &floraMap, float positionX, float positionZ, StaticFloraData &data, bool &floraAllowed) const
{
    if (!(m_chunkWidthInMeters <= 8.0f))
        return false;
    const Vector position(positionX, 0.0f, positionZ);
    int tileX = 0;
    int tileZ = 0;
    findTileXz(position, tileX, tileZ);
    if (isExcluded(tileX, tileZ))
        return false;
    floraAllowed = true;
    int x = 0;
    int z = 0;
    findMapXz(position, x, z);
    const FloraInfo info = floraMap.data[z * floraMap.width + x];                    // 2 bytes
    if (info.a == 0)                                                                 // family id
        return false;
    const TerrainFloraGroup &floraGroup = m_proceduralTerrainAppearance->getFloraGroup();
    data.floats = floraGroup.getFamilyFloats(info.a);
    data.childChoice = TerrainFloraGroup::getChildChoice(info);
    data.familyChildData = &floraGroup.createFlora(info);
    return true;
}

// the collidable flora map of the chunk at the position's x / z
bool ProceduralTerrainAppearance::Chunk::findStaticCollidableFlora(const Vector &position, StaticFloraData &data, bool &floraAllowed) const
{
    return findStaticFlora(*m_floraStaticCollidableMap, position.x, position.z, data, floraAllowed);
}

// =====================================================================================================================================
// ProceduralTerrainAppearance: statics
// =====================================================================================================================================

ProceduralTerrainAppearance::CreateFloraHookFunction ProceduralTerrainAppearance::ms_createFloraHookFunction = nullptr;

void ProceduralTerrainAppearance::install()
{
    DebugFlags::registerFlag(s_logFloraCreation, "SharedTerrain", "logFloraCreation");
    DebugFlags::registerFlag(s_logGetHeightFailures, "SharedTerrain", "logGetHeightFailures");
    s_maximumNumberOfChunksAllowed = ConfigSharedTerrain::getMaximumNumberOfChunksAllowed();
    ExitChain::add(remove, "ProceduralTerrainAppearance::remove", 0, false);
}

void ProceduralTerrainAppearance::remove()
{
    DebugFlags::unregisterFlag(s_logFloraCreation);
    DebugFlags::unregisterFlag(s_logGetHeightFailures);
}

void ProceduralTerrainAppearance::setCreateFloraHookFunction(CreateFloraHookFunction function) { ms_createFloraHookFunction = function; }
void ProceduralTerrainAppearance::setMaximumNumberOfChunksAllowed(int newMaximumNumberOfChunksAllowed) { s_maximumNumberOfChunksAllowed = newMaximumNumberOfChunksAllowed; }
void ProceduralTerrainAppearance::setAttachFloraCollisionFunction(AttachFloraCollisionFunction function) { s_attachFloraCollision = function; }
ProceduralTerrainAppearance::AttachFloraCollisionFunction ProceduralTerrainAppearance::getAttachFloraCollisionFunction() { return s_attachFloraCollision; }
bool ProceduralTerrainAppearance::getLogFloraCreation() { return s_logFloraCreation; }
bool ProceduralTerrainAppearance::getLogGetHeightFailures() { return s_logGetHeightFailures; }

// =====================================================================================================================================
// ProceduralTerrainAppearance: construction
// =====================================================================================================================================

ProceduralTerrainAppearance::ProceduralTerrainAppearance(const ProceduralTerrainAppearanceTemplate *appearanceTemplate)
    : TerrainAppearance(appearanceTemplate),
      m_pad(3),
      m_upperPad(2),
      m_sphere(0.0f, 0.0f, 0.0f, 0.0f),
      m_maximumNumberOfChunksAllowed(0),
      m_maximumNumberOfChunksAlongSide(0),
      m_template(appearanceTemplate),
      m_runTimeRuleList(new std::vector<const void *>()),
      m_chunksGeneratedThisFrame(0),
      m_server(false),
      m_floraMap(new FloraMap()),
      m_cachedFloraMap(new FloraMap()),
      m_clearCollidableFloraMap(new ClearCollidableFloraMap())
{
    clearBuffer(m_createChunkBuffer);
    clearBuffer(m_generateHeightChunkBuffer);
    // the vptr is stored here in the original: from now on the virtual getters (via the template) are usable
    const int poles = (m_pad + m_template->getNumberOfTilesPerChunk()) * 2;       // (pad + tilesPerChunk) * 2: (3 + tiles) * 2
    m_sphere.setRadius(2048.0f);                                                   // *(this + 0x6c) = 0x45000000
    allocateBuffer(m_createChunkBuffer, poles);
    allocateBuffer(m_generateHeightChunkBuffer, m_pad * 2 + 2);
    // FractalGroup::setCacheDimensions(poles, poles): the ChunkGenerator sizes its own fractal caches
    m_maximumNumberOfChunksAllowed = s_maximumNumberOfChunksAllowed;
    {
        const X87::Rounder rd;
        // ftol(mapWidth / (chunkWidth + chunkWidth))
        m_maximumNumberOfChunksAlongSide = roundTowardZero(rd(static_cast<double>(m_template->getMapWidthInMeters()) /
                                                              rd(static_cast<double>(m_template->getChunkWidthInMeters()) + static_cast<double>(m_template->getChunkWidthInMeters()))));
    }
}

// destroys the flora (in-world objects are removed first, the cache is simply deleted), the run time rule list, the buffers and the base class
ProceduralTerrainAppearance::~ProceduralTerrainAppearance()
{
    delete m_clearCollidableFloraMap;
    m_clearCollidableFloraMap = nullptr;

    while (!m_floraMap->empty())
    {
        Object *object = m_floraMap->begin()->second;
        object->removeFromWorld();                  // vtable +0xc
        delete object;
        m_floraMap->erase(m_floraMap->begin());
    }
    delete m_floraMap;
    m_floraMap = nullptr;

    while (!m_cachedFloraMap->empty())
    {
        delete m_cachedFloraMap->begin()->second;
        m_cachedFloraMap->erase(m_cachedFloraMap->begin());
    }
    delete m_cachedFloraMap;
    m_cachedFloraMap = nullptr;

    // Teardown order: the terrain goes before the objects whose terrain modification layers this appearance added (~GroundScene runs
    // TerrainWiring::destroyTerrainObject before ClientWorld::remove; the original removed them while the terrain existed).  Their removeFromWorld no longer reaches the
    // terrain, so the layers leave the template's generator here -- the template is shared and may be kept by the timed template cache for the next scene, which would
    // otherwise run deleted layers.  The pointers only are dropped: a layer may already be gone (LayerProperty::setLayer deletes the previous one).
    if (m_template && m_runTimeRuleList && !m_runTimeRuleList->empty())
        m_template->getGeneratorForModification().clearRuntimeLayers();

    m_template = nullptr;
    delete m_runTimeRuleList;
    m_runTimeRuleList = nullptr;
    freeBuffer(m_generateHeightChunkBuffer);
    freeBuffer(m_createChunkBuffer);
}

// =====================================================================================================================================
// ProceduralTerrainAppearance: queries
// =====================================================================================================================================

bool ProceduralTerrainAppearance::areValidChunkIndices(int x, int z) const
{
    const int limit = m_maximumNumberOfChunksAlongSide;
    return -limit <= x && -limit <= z && x < limit && z < limit;
}

// floor(value / divisor) the way do it: for a negative value ceil(q) - 1 (so an exact negative multiple lands one cell lower)
int ProceduralTerrainAppearance::floorDivide(float value, float divisor)
{
    const X87::Rounder rd;
    const double quotient = rd(static_cast<double>(value) / static_cast<double>(divisor));
    const bool negative = value < 0.0f;
    const double integral = negative ? std::ceil(quotient) : std::floor(quotient);
    const int truncated = roundTowardZero(integral);
    return negative ? truncated - 1 : truncated;
}

int ProceduralTerrainAppearance::calculateChunkX(float positionX) const { return floorDivide(positionX, m_template->getChunkWidthInMeters()); }
int ProceduralTerrainAppearance::calculateChunkZ(float positionZ) const { return floorDivide(positionZ, m_template->getChunkWidthInMeters()); }

// the height range (max y - min y) of the one chunk wide chunk at the indices
float ProceduralTerrainAppearance::getChunkHeight(int chunkX, int chunkZ) const
{
    const Chunk *chunk = findChunk(chunkX, chunkZ, 1);
    if (!chunk)
        return 0.0f;
    const X87::Rounder rd;
    const BoxExtent &extent = chunk->getBoxExtent();
    return f(rd(static_cast<double>(extent.getMax().y) - static_cast<double>(extent.getMin().y)));      // fld [+0x2c]; fsub [+0x20]
}

// the first renderable chunk at the position
const ProceduralTerrainAppearance::Chunk *ProceduralTerrainAppearance::findFirstRenderableChunk(const Vector &position) const
{
    const int x = calculateChunkX(position.x);
    const int z = calculateChunkZ(position.z);
    return findFirstRenderableChunk(x, z);
}

const ProceduralTerrainAppearance::Chunk *ProceduralTerrainAppearance::findFirstRenderableChunk2D(float positionX, float positionZ) const
{
    const int x = calculateChunkX(positionX);
    const int z = calculateChunkZ(positionZ);
    return findFirstRenderableChunk(x, z);
}

const ProceduralTerrainAppearance::Chunk *ProceduralTerrainAppearance::findChunk(const Vector &position, int chunkSize) const
{
    const int x = calculateChunkX(position.x);
    const int z = calculateChunkZ(position.z);
    return findChunk(x, z, chunkSize);
}

// slot 96, xor eax, eax
const ProceduralTerrainAppearance::Chunk *ProceduralTerrainAppearance::findAnyChunk() const { return nullptr; }

const BoxExtent *ProceduralTerrainAppearance::getChunkExtent(const Vector &position_o) const
{
    const Chunk *chunk = findFirstRenderableChunk(position_o);
    return chunk ? &chunk->getBoxExtent() : nullptr;
}

const BoxExtent *ProceduralTerrainAppearance::getChunkExtentForceChunkCreation(const Vector &position_o) const
{
    const Chunk *chunk = findChunk(position_o, 1);
    if (!chunk)
    {
        const_cast<ProceduralTerrainAppearance *>(this)->createChunk(position_o, 1);
        chunk = findChunk(position_o, 1);
        if (!chunk)
            return nullptr;
    }
    return &chunk->getBoxExtent();
}

// free memory by removing chunks until the count is within max(maximum chunks, reference objects + 10), then create the chunk (and in a server its 8 neighbours)
void ProceduralTerrainAppearance::createChunk(const Vector &position, int chunkSize)
{
    const int limit = std::max(m_maximumNumberOfChunksAllowed, getNumberOfReferenceObjects() + 10);
    while (limit < getNumberOfChunks())
        removeUnnecessaryChunk();
    const int x = calculateChunkX(position.x);
    const int z = calculateChunkZ(position.z);
    if (!m_server)
    {
        createChunk(x, z, chunkSize, 0);
    }
    else
    {
        for (int cz = z - 1; cz <= z + 1; ++cz)
            for (int cx = x - 1; cx <= x + 1; ++cx)
                createChunk(cx, cz, chunkSize, 0);
    }
}

const Sphere *ProceduralTerrainAppearance::getSphere() const { return &m_sphere; }

bool ProceduralTerrainAppearance::getHeight(const Vector &position_o, float &height, Vector &normal) const
{
    if (ConfigSharedTerrain::getDisableGetHeight())
    {
        height = 0.0f;
        normal = Vector::unitY;
        return true;
    }
    const Chunk *chunk = findFirstRenderableChunk(position_o);
    return chunk && chunk->getHeightAt(position_o, &height, &normal);
}

bool ProceduralTerrainAppearance::getHeight(const Vector &position_o, float &height) const
{
    if (ConfigSharedTerrain::getDisableGetHeight())
    {
        height = 0.0f;
        return true;
    }
    const Chunk *chunk = findFirstRenderableChunk(position_o);
    return chunk && chunk->getHeightAt(position_o, &height);
}

bool ProceduralTerrainAppearance::getHeightForceChunkCreation(const Vector &position_o, float &height) const
{
    const Chunk *chunk = findChunk(position_o, 1);
    if (!chunk)
    {
        const_cast<ProceduralTerrainAppearance *>(this)->createChunk(position_o, 1);
        chunk = findChunk(position_o, 1);
        if (!chunk)
            return false;
    }
    return chunk->getHeightAt(position_o, &height);
}

bool ProceduralTerrainAppearance::findSurface(const Vector &position, SurfaceData &data) const
{
    const Chunk *chunk = findFirstRenderableChunk(position);
    return chunk && chunk->findSurface(position, data);
}

// the surface properties of the tile (0 when there is none)
const ObjectTemplate *ProceduralTerrainAppearance::getSurfaceProperties(const Vector &position_o) const
{
    SurfaceData data;
    return findSurface(position_o, data) ? data.objectTemplate : nullptr;
}

// template
bool ProceduralTerrainAppearance::getWaterHeight(const Vector &position_o, float &height) const { return m_template->getWaterHeight(position_o, height); }

// the baked terrain's bit maps (false without one)
bool ProceduralTerrainAppearance::getWater(int chunkX, int chunkZ) const { return m_template->hasBakedTerrain() && m_template->getBakedTerrain().isWater(chunkX, chunkZ); }
bool ProceduralTerrainAppearance::getWater(const Rectangle2d &rectangle) const { return m_template->hasBakedTerrain() && m_template->getBakedTerrain().isWater(rectangle); }
bool ProceduralTerrainAppearance::getSlope(int chunkX, int chunkZ) const { return m_template->hasBakedTerrain() && m_template->getBakedTerrain().isSlope(chunkX, chunkZ); }
bool ProceduralTerrainAppearance::getSlope(const Rectangle2d &rectangle) const { return m_template->hasBakedTerrain() && m_template->getBakedTerrain().isSlope(rectangle); }

// tail calls into the template getters
float ProceduralTerrainAppearance::getChunkWidthInMeters() const { return m_template->getChunkWidthInMeters(); }
float ProceduralTerrainAppearance::getMapWidthInMeters() const { return m_template->getMapWidthInMeters(); }
float ProceduralTerrainAppearance::getEnvironmentCycleTime() const { return m_template->getEnvironmentCycleTime(); }

// template
int ProceduralTerrainAppearance::getNumberOfTilesPerChunk() const { return m_template->getNumberOfTilesPerChunk(); }

bool ProceduralTerrainAppearance::isPassable(const Vector &position_w) const
{
    const Chunk *chunk = findFirstRenderableChunk(position_w);
    return chunk && chunk->isPassable(position_w);
}

bool ProceduralTerrainAppearance::isPassableForceChunkCreation(const Vector &position_w) const
{
    const Chunk *chunk = findChunk(position_w, 1);
    if (!chunk)
    {
        const_cast<ProceduralTerrainAppearance *>(this)->createChunk(position_w, 1);
        chunk = findChunk(position_w, 1);
        if (!chunk)
            return false;
    }
    return chunk->isPassable(position_w);
}

bool ProceduralTerrainAppearance::findStaticCollidableFlora(const Vector &position, StaticFloraData &data, bool &floraAllowed) const
{
    const Chunk *chunk = findFirstRenderableChunk(position);
    return chunk && chunk->findStaticCollidableFlora(position, data, floraAllowed);
}

// the generator's shader and flora groups
const TerrainShaderGroup &ProceduralTerrainAppearance::getShaderGroup() const { return m_template->getShaderGroup(); }
const TerrainFloraGroup &ProceduralTerrainAppearance::getFloraGroup() const { return m_template->getFloraGroup(); }

void ProceduralTerrainAppearance::debugDump() const {}

void ProceduralTerrainAppearance::setClient() { m_server = false; }

// =====================================================================================================================================
// run time rules (the terrain modification layers of the objects, run by the TerrainGenerator = swg::terrain::ChunkGenerator)
// =====================================================================================================================================

// TerrainGenerator::addLayer then push_back into the rule list
void ProceduralTerrainAppearance::addLayer(TerrainLayerBase *layer)
{
    TerrainModificationLayer *const modification = dynamic_cast<TerrainModificationLayer *>(layer);
    if (!modification)
    {
        ObjectExternals::unimplemented("ProceduralTerrainAppearance::addLayer: the layer is not a terrain modification layer");
        return;
    }
    m_template->getGeneratorForModification().addLayer(&modification->getLayer());
    m_runTimeRuleList->push_back(layer);
}

// TerrainGenerator::removeLayer then erase the first match from the rule list
void ProceduralTerrainAppearance::removeLayer(TerrainLayerBase *layer)
{
    if (TerrainModificationLayer *const modification = dynamic_cast<TerrainModificationLayer *>(layer))
        m_template->getGeneratorForModification().removeLayer(&modification->getLayer());
    std::vector<const void *>::iterator it = std::find(m_runTimeRuleList->begin(), m_runTimeRuleList->end(), static_cast<const void *>(layer));
    if (it != m_runTimeRuleList->end())
        m_runTimeRuleList->erase(it);
}

// TerrainGenerator::prepare
void ProceduralTerrainAppearance::prepareGenerator()
{
    m_template->getGeneratorForModification().prepare();
}

// the height at a position by running the generator on the 8 x 8 pole scratch chunk (ChunkGenerator::generateHeightExpensive)
float ProceduralTerrainAppearance::generateHeight_expensive(const Vector2d &position_w)
{
    return m_template->getGenerator().generateHeightExpensive(position_w.x, position_w.y);
}

// =====================================================================================================================================
// flora
// =====================================================================================================================================

// The flora cell of a position is floorDivide(position.x, 16.0) / floorDivide(position.z, 16.0); the map key of a cell is z * width + x.
// The shared alter: Appearance::alter, then drop the oldest cached flora down to 256 entries (everything when caching is disabled).
float ProceduralTerrainAppearance::alterBase(float time)
{
    Appearance::alter(time);
    int toDelete = ConfigSharedTerrain::getDisableFloraCaching() ? static_cast<int>(m_cachedFloraMap->size()) : static_cast<int>(m_cachedFloraMap->size()) - 0x100;
    while (toDelete-- > 0)
    {
        delete m_cachedFloraMap->begin()->second;
        m_cachedFloraMap->erase(m_cachedFloraMap->begin());
    }
    return 0.0f;                                           // AlterResult::cms_alterNextFrame
}

// slot 100 prepareForDelete: the flora object of the 16 m cell of the chunk's centre goes to the cache when its position is inside the chunk
void ProceduralTerrainAppearance::destroyFlora(const Chunk *chunk)
{
    const X87::Rounder rd;
    const int width = roundTowardZero(rd(static_cast<double>(getMapWidthInMeters()) * 0.0625));
    const int half = width / 2;
    const BoxExtent &extent = chunk->getBoxExtent();
    const Vector minimum = extent.getMin();
    const Vector maximum = extent.getMax();
    const float centerX = f(rd(rd(rd(static_cast<double>(maximum.x) - minimum.x) * 0.5) + minimum.x));
    const float centerZ = f(rd(rd(rd(static_cast<double>(maximum.z) - minimum.z) * 0.5) + minimum.z));
    const int cellX = floorDivide(centerX, 16.0f);
    const int cellZ = floorDivide(centerZ, 16.0f);
    const int key = makeFloraKey(cellX + half, cellZ + half, width);
    FloraMap::iterator it = m_floraMap->find(static_cast<uint32_t>(key));
    if (it == m_floraMap->end())
        return;
    Object *object = it->second;
    const Vector position = object->getTransform_o2w().getPosition_p();
    if (position.x < minimum.x || !(position.x < maximum.x))
        return;
    if (position.z < minimum.z || !(position.z < maximum.z))
        return;
    object->removeFromWorld();                      // vtable +0xc
    m_cachedFloraMap->insert(FloraMap::value_type(static_cast<uint32_t>(key), object));
    m_floraMap->erase(it);
}

void ProceduralTerrainAppearance::prepareForDelete(const Chunk *chunk) { destroyFlora(chunk); }

// true when the position is within the radius of one of the registered clear-flora objects (squared distance in x / z against radius squared; the stored y is 0)
bool ProceduralTerrainAppearance::shouldClearCollidableFlora(const Vector &position) const
{
    const X87::Rounder rd;
    for (ClearCollidableFloraMap::const_iterator it = m_clearCollidableFloraMap->begin(); it != m_clearCollidableFloraMap->end(); ++it)
    {
        const ClearCollidableFloraEntry &entry = it->second;
        const double dx = rd(static_cast<double>(entry.position.x) - static_cast<double>(position.x));
        const double dz = rd(static_cast<double>(entry.position.z) - static_cast<double>(position.z));
        const double sum = rd(rd(rd(dz * dz) + rd(static_cast<double>(entry.position.y) * static_cast<double>(entry.position.y))) + rd(dx * dx));
        const double radiusSquared = rd(static_cast<double>(entry.radius) * static_cast<double>(entry.radius));
        if (radiusSquared > sum)                  // fcompp; test ah, 0x41; je -> radius^2 > distance^2
            return true;
    }
    return false;
}

// slot 81: remember the clear circle (y = 0) and rebuild the flora of every one-chunk chunk the circle's bounding square touches
void ProceduralTerrainAppearance::addClearCollidableFloraObject(const Object *object, const Vector &position_w, float radius)
{
    ClearCollidableFloraEntry entry;
    entry.position = Vector(position_w.x, 0.0f, position_w.z);
    entry.radius = radius;
    m_clearCollidableFloraMap->insert(ClearCollidableFloraMap::value_type(object, entry));

    const X87::Rounder rd;
    const int x0 = calculateChunkX(f(rd(static_cast<double>(position_w.x) - static_cast<double>(radius))));
    const int x1 = calculateChunkX(f(rd(static_cast<double>(radius) + static_cast<double>(position_w.x))));
    const int z0 = calculateChunkZ(f(rd(static_cast<double>(position_w.z) - static_cast<double>(radius))));
    const int z1 = calculateChunkZ(f(rd(static_cast<double>(radius) + static_cast<double>(position_w.z))));
    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x)
        {
            const Chunk *chunk = findChunk(x, z, 1);
            if (chunk)
            {
                destroyFlora(chunk);
                createFlora(chunk);
            }
        }
}

// slot 82: forget the circle and recreate the flora the circle used to suppress (only while the world is valid)
void ProceduralTerrainAppearance::removeClearCollidableFloraObject(const Object *object)
{
    ClearCollidableFloraMap::iterator it = m_clearCollidableFloraMap->find(object);
    if (it == m_clearCollidableFloraMap->end())
        return;
    const ClearCollidableFloraEntry entry = it->second;
    m_clearCollidableFloraMap->erase(it);

    const X87::Rounder rd;
    const int x0 = calculateChunkX(f(rd(static_cast<double>(entry.position.x) - static_cast<double>(entry.radius))));
    const int x1 = calculateChunkX(f(rd(static_cast<double>(entry.radius) + static_cast<double>(entry.position.x))));
    const int z0 = calculateChunkZ(f(rd(static_cast<double>(entry.position.z) - static_cast<double>(entry.radius))));
    const int z1 = calculateChunkZ(f(rd(static_cast<double>(entry.radius) + static_cast<double>(entry.position.z))));
    if (!World::isValid())
        return;
    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x)
        {
            const Chunk *chunk = findChunk(x, z, 1);
            if (chunk)
                createFlora(chunk);
        }
}

// the (at most one per 16 m cell) static collidable flora object of a chunk.  The cell is keyed by its index; a cached object of the cell is revived, otherwise the object is
// built from the family child chosen by the chunk's flora map at a random place in the cell (random numbers seeded by the key).
void ProceduralTerrainAppearance::createFlora(const Chunk *chunk)
{
    ++s_createFloraStatistics.calls;
    const X87::Rounder rd;
    const float border = m_template->getStaticCollidableFloraTier().tileBorder;
    const int width = roundTowardZero(rd(static_cast<double>(getMapWidthInMeters()) * 0.0625));
    const int half = width / 2;
    const BoxExtent &extent = chunk->getBoxExtent();
    const Vector minimum = extent.getMin();
    const Vector maximum = extent.getMax();
    const float centerX = f(rd(rd(rd(static_cast<double>(maximum.x) - minimum.x) * 0.5) + minimum.x));
    const float centerZ = f(rd(rd(rd(static_cast<double>(maximum.z) - minimum.z) * 0.5) + minimum.z));
    const int cellX = floorDivide(centerX, 16.0f);
    const int cellZ = floorDivide(centerZ, 16.0f);
    const int key = makeFloraKey(cellX + half, cellZ + half, width);

    if (m_floraMap->find(static_cast<uint32_t>(key)) != m_floraMap->end())
    {
        ++s_createFloraStatistics.alreadyThere;
        return;                                                                                  // already there
    }

    RandomGenerator random(static_cast<uint32_t>(key));                                          // idnum = -key
    const float randomScale = 4.656613e-10f;
    const float u1 = f(rd(static_cast<double>(random.random()) * static_cast<double>(randomScale)));   // stored
    const double u2 = rd(static_cast<double>(random.random()) * static_cast<double>(randomScale));    // stays in the register
    const float originX = f(rd(static_cast<double>(cellX) * 16.0));
    const float originZ = f(rd(static_cast<double>(cellZ) * 16.0));
    const double spread = rd(16.0 - rd(static_cast<double>(border) + static_cast<double>(border)));
    const float offsetX = f(rd(rd(static_cast<double>(u1) * spread) + static_cast<double>(border)));
    const float offsetZ = f(rd(rd(spread * u2) + static_cast<double>(border)));

    const float left = minimum.x, right = maximum.x, back = minimum.z, front = maximum.z;
    Vector position(f(rd(static_cast<double>(offsetX) + static_cast<double>(originX))), 0.0f, f(rd(static_cast<double>(originZ) + static_cast<double>(offsetZ))));

    if (shouldClearCollidableFlora(position))
    {
        ++s_createFloraStatistics.cleared;
        return;
    }
    if (!pointInRectangleInclusive(position.x, position.z, left, right, back, front))
    {
        ++s_createFloraStatistics.outsideChunk;
        return;
    }

    float height = 0.0f;
    if (!chunk->getHeightAt(position, &height))
    {
        ++s_createFloraStatistics.noHeight;
        return;
    }
    position.y = height;

    StaticFloraData data;
    bool floraAllowed = false;
    if (!chunk->findStaticCollidableFlora(position, data, floraAllowed))
    {
        ++s_createFloraStatistics.noFlora;
        return;
    }
    const swg::terrain::FloraChild *child = data.familyChildData;
    if (!child || child == &TerrainFloraGroup::getNoFlora())                                  // *familyChildData != 0: the first word of a real child is its family id (the zero record has none)
    {
        ++s_createFloraStatistics.noFlora;
        return;
    }

    // a revived cached object
    FloraMap::iterator cached = m_cachedFloraMap->find(static_cast<uint32_t>(key));
    if (cached != m_cachedFloraMap->end())
    {
        Object *object = cached->second;
        object->addToWorld();                                                                  // vtable +8
        m_floraMap->insert(FloraMap::value_type(static_cast<uint32_t>(key), object));
        m_cachedFloraMap->erase(cached);
        ++s_createFloraStatistics.revived;
        return;
    }

    const double yawProduct = rd(static_cast<double>(random.random()) * static_cast<double>(kTwoPi));
    const float yaw = f(rd(yawProduct * static_cast<double>(randomScale)));
    float scale;
    if (child->scale)                                                                          // byte +0x19
    {
        const float minimumScale = child->minScale;                                            // +0x1c
        const float maximumScale = child->maxScale;                                            // +0x20
        const double r = static_cast<double>(random.random());
        scale = f(rd(rd(rd(r * rd(static_cast<double>(maximumScale) - static_cast<double>(minimumScale))) * static_cast<double>(randomScale)) + static_cast<double>(minimumScale)));
    }
    else
        scale = 1.0f;

    Object *object = new Object();
    if (yaw != 0.0f)
        object->yaw_o(yaw);                                                                    // Transform::yaw_l, ++m_rotations, reorthonormalize every 255, rotationChanged(false)
    // the family child names the appearance file without its directory ("rock_beach_spike.apt"): builds FileName(4 = P_appearance, name, NULL)
    // and hands its text to createAppearance.  The bare name is not a file of the install: fetched as it is, every collidable rock and tree
    // would become the default appearance (the box with the question mark) outside the towns.
    const FileName appearanceName(FileName::P_appearance, child->appearance.c_str(), nullptr);
    Appearance *appearance = AppearanceTemplateList::createAppearance(appearanceName.getString());
    appearance->setKeepAlive(true);                                                            // vtable +0x34
    object->setAppearance(appearance);
    object->setScale(Vector(scale, scale, scale));
    if (ms_createFloraHookFunction)
        ms_createFloraHookFunction(*object);
    object->setPosition_p(position);                                                           // old position out, translation written, positionChanged(false, old)
    if (s_attachFloraCollision)
        s_attachFloraCollision(*object);                                                       // CollisionProperty + flag +0x79 = 1 + addProperty
    else
        ObjectExternals::unimplemented("ProceduralTerrainAppearance::createFlora: the flora object gets no CollisionProperty (sharedCollision is not part of this package)");
    object->addToWorld();                                                                      // vtable +8
    m_floraMap->insert(FloraMap::value_type(static_cast<uint32_t>(key), object));
    ++s_createFloraStatistics.created;
}

// diagnostics: what createFlora did since the last reset
const ProceduralTerrainAppearance::CreateFloraStatistics &ProceduralTerrainAppearance::getCreateFloraStatistics() { return s_createFloraStatistics; }
void ProceduralTerrainAppearance::resetCreateFloraStatistics() { s_createFloraStatistics = CreateFloraStatistics(); }
