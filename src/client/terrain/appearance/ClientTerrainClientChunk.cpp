// ClientProceduralTerrainAppearance::ClientChunk
#include "ClientTerrainClientChunk.h"

#include "Camera.h"
#include "ClientTerrainSorter.h"
#include "ConfigClientTerrain.h"
#include "GraphicsOptionTags.h"
#include "Graphics.h"
#include "IndexedTriangleList.h"
#include "RenderWorld.h"
#include "ShaderPrimitiveSorter.h"
#include "DPVS.h"
#include "Tag.h"

#include <cstring>

using swg::terrain::Array2d;
using swg::terrain::FloraInfo;

typedef ClientProceduralTerrainAppearance::ClientChunk ClientChunk;
typedef ClientProceduralTerrainAppearance::ClientCreateChunkData ClientCreateChunkData;

namespace
{
    const Shader *s_dot3ShaderKey = nullptr;

    // the shader manager is injected (the TerrainShaderManager is not reconstructed); a chunk created without one gets no shaders
    class NullResolver : public ClientTerrainBlend::Resolver
    {
    public:
        virtual void getTextures(const swg::terrain::ShaderInfo &, const void *&texture0, const void *&texture1) { texture0 = nullptr; texture1 = nullptr; }
        virtual const void *getOneQuarterShader() { return nullptr; }
        virtual const void *getOneHalfShader() { return nullptr; }
        virtual const void *getThreeQuarterShader() { return nullptr; }
        virtual bool getMainTexture(const void *, const void *&texture) { texture = nullptr; return false; }
        virtual const void *getShader(const ClientTerrainBlend::Result &) { return nullptr; }
    };
}

// =====================================================================================================================================
// ClientCreateChunkData
// =====================================================================================================================================

// base constructor, then +0x48 = 0, +0x4c = 0 (and the vptr)
ClientCreateChunkData::ClientCreateChunkData(swg::terrain::CreateChunkBuffer *newCreateChunkBuffer)
    : CreateChunkData(newCreateChunkBuffer),
      shaderManager(nullptr),
      excludeEnabled(false)
{
}

// the destructor: vptr, +0x48 = 0, base destructor
ClientCreateChunkData::~ClientCreateChunkData() { shaderManager = nullptr; }

// =====================================================================================================================================
// ClientChunk
// =====================================================================================================================================

// the Chunk constructor, the new fields zero; the memory block is plain new here
ClientChunk::ClientChunk(ClientProceduralTerrainAppearance &appearance)
    : Chunk(appearance),
      m_data(),
      m_occluder(nullptr),
      m_inWorld(false),
      m_dpvsObject(nullptr),
      m_extraShaderKey(nullptr)
{
}

// shader sets, the world membership, the DPVS object, the owner, the pooled maps and the occluder list go; is the deleting wrapper
ClientChunk::~ClientChunk()
{
    removeChunkFromWorld();
    if (m_dpvsObject)
    {
        m_dpvsObject->release();                             // DPVS::ReferenceCount::release
        m_dpvsObject = nullptr;
    }
    Appearance::setOwner(nullptr);
    delete m_occluder;
    m_occluder = nullptr;
    // m_data (members of the original at +0xb4 ..): ~ClientTerrainChunk destroys the shader sets and gives the maps back to the pools
}

// the data half is ClientTerrainChunk::create; the Chunk base then shows the same chunk coordinates, extent, neighbour byte and maps
void ClientChunk::create(const ClientCreateChunkData &data)
{
    data.validate();                                          // vtable +4

    ClientTerrainChunk::CreateParameters parameters;
    parameters.maps = data.createChunkBuffer;
    parameters.chunkX = data.chunkX;
    parameters.chunkZ = data.chunkZ;
    parameters.tilesPerChunk = data.numberOfTilesPerChunk;
    parameters.chunkWidth = data.chunkWidthInMeters;
    parameters.pad = data.numberOfPoles;                      // +0x28
    parameters.neighbourMask = data.hasLargerNeighborFlags;   // +0x44
    parameters.shaderManager = data.shaderManager;
    parameters.excludeEnabled = data.excludeEnabled;

    ClientTerrainChunk::Options options;
    options.shaderGroupUseFirstChildOnly = ConfigClientTerrain::getShaderGroupUseFirstChildOnly();
    options.disableTerrainBlending = ConfigClientTerrain::getDisableTerrainBlending();
    options.useOcclusion = ConfigClientTerrain::getUseOcclusion();
    options.useRealGeometryForOcclusion = ConfigClientTerrain::getUseRealGeometryForOcclusion();
    options.showShaderPassability = ClientProceduralTerrainAppearance::getShowShaderPassability();

    NullResolver nullResolver;
    ClientTerrainBlend::Resolver &resolver = data.shaderManager ? *data.shaderManager : static_cast<ClientTerrainBlend::Resolver &>(nullResolver);
    m_data.create(parameters, options, resolver);

    delete m_occluder;
    m_occluder = nullptr;
    if (m_data.hasOccluderGeometry())
    {
        // IndexedTriangleList::addIndexedTriangleList with the geometry that create prepared
        m_occluder = new IndexedTriangleList();
        m_occluder->addIndexedTriangleList(m_data.getOccluderVertices().data(), static_cast<int>(m_data.getOccluderVertices().size()),
                                           m_data.getOccluderIndices().data(), static_cast<int>(m_data.getOccluderIndices().size()));
    }
    syncBase();
}

// the fields that the original keeps in the Chunk base: +0x58 chunkX, +0x5c chunkZ, +0x60 width, +0x64 neighbour byte, +0x68 pad, +0x6c extent, +0xa0 shader map,
// +0xa4 static collidable flora map, +0xa8 passable map
void ClientChunk::syncBase()
{
    m_chunkX = m_data.getChunkX();
    m_chunkZ = m_data.getChunkZ();
    m_chunkWidthInMeters = m_data.getChunkWidth();
    m_hasLargerNeighborFlags = static_cast<uint8_t>(m_data.getNeighbourMask());
    m_originOffset = m_data.getPad();
    m_boxExtent.copy(&m_data.getExtent());
    m_shaderMap = const_cast<Array2d<swg::terrain::ShaderInfo> *>(m_data.getShaderMap());
    m_floraStaticCollidableMap = const_cast<Array2d<FloraInfo> *>(m_data.getFloraStaticCollidableMap());
    m_passableMap = const_cast<Array2d<uint8_t> *>(m_data.getPassableMap());
}

// the segment must touch the chunk's sphere, then every shader set collides; true when one of them hit
bool ClientChunk::collide(const Vector &start_o, const Vector &end_o, const void *, void *collisionInfo) const
{
    float time = 0.0f;
    if (!m_boxExtent.testSphereOnly(start_o, end_o, nullptr, &time))                         // on getExtent
        return false;
    bool hit = false;
    const std::vector<ShaderSet *> &sets = m_data.getShaderSets();
    for (size_t i = 0; i < sets.size(); ++i)
        if (sets[i]->collide(start_o, end_o, *static_cast<TerrainCollisionInfo *>(collisionInfo)))
            hit = true;
    return hit;
}

bool ClientChunk::getHeightAt(const Vector &position, float *height, Vector *normal) const { return m_data.getHeightAt(position, height, normal); }
bool ClientChunk::getHeightAt(const Vector &position, float *height) const { return m_data.getHeightAt(position, height); }

void ClientChunk::setNeighborMask(unsigned mask)
{
    m_hasLargerNeighborFlags = static_cast<uint8_t>(mask);
    m_data.setNeighbourMask(mask);
    const int tilesPerChunk = m_proceduralTerrainAppearance->getNumberOfTilesPerChunk();
    const std::vector<ShaderSet *> &sets = m_data.getShaderSets();
    for (size_t i = 0; i < sets.size(); ++i)
        sets[i]->setNeighbourDetail(mask, tilesPerChunk);
}

void ClientChunk::addChunkToWorld()
{
    if (!m_dpvsObject)
    {
        DPVS::Model *model = RenderWorld::createObbModel(AxialBox(m_boxExtent.getMin(), m_boxExtent.getMax()));        // on the box at +0x88
        m_dpvsObject = RenderWorld::createObject(this, model);
        model->release();
        if (m_occluder)
        {
            DPVS::Model *occluder = RenderWorld::createMeshModel(*m_occluder, true);
            m_dpvsObject->setWriteModel(occluder);
            occluder->release();
        }
        m_inWorld = false;
    }
    if (!m_inWorld)
    {
        RenderWorld::addDpvsObjectToWorld(m_dpvsObject, getOwner());
        m_inWorld = true;
    }
}

void ClientChunk::removeChunkFromWorld()
{
    if (m_dpvsObject && m_inWorld)
    {
        RenderWorld::removeDpvsObjectFromWorld(m_dpvsObject);
        m_inWorld = false;
    }
}

// The debug drawing of the original (Chunk::getDrawExtent: ShaderSet debug no-op; Chunk::getDrawVertexNormals: the extent box through the debug
// draw) are UNIMPLEMENTED; the shadow blob call goes through ClientProceduralTerrainAppearance::getRenderShadowBlobsFunction.
void ClientChunk::render() const
{
    if (!ClientProceduralTerrainAppearance::getRenderTerrain())
        return;
    static_cast<ClientProceduralTerrainAppearance *>(m_proceduralTerrainAppearance)->m_renderedChunkCount += 1;
    const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();
    const bool dot3 = ClientProceduralTerrainAppearance::isDot3Enabled(GraphicsOptionTags::get(TAG_STR("DOT3")), Graphics::getShaderCapability(),
                                                                       ClientProceduralTerrainAppearance::getSystemMemoryMegabytes());
    const std::vector<ShaderSet *> &sets = m_data.getShaderSets();
    for (size_t i = 0; i < sets.size(); ++i)
        sets[i]->addToSorter(camera, m_extraShaderKey, s_dot3ShaderKey, dot3, &ClientTerrainSorter::add);
    if (const ClientProceduralTerrainAppearance::RenderShadowBlobsFunction renderShadowBlobs = ClientProceduralTerrainAppearance::getRenderShadowBlobsFunction())
        renderShadowBlobs(*this);
    const_cast<ClientChunk *>(this)->m_extraShaderKey = nullptr;
}

void ClientChunk::renderShadowBlob(const Vector &position_o, float radius) const
{
    const std::vector<ShaderSet *> &sets = m_data.getShaderSets();
    for (size_t i = 0; i < sets.size(); ++i)
        sets[i]->renderShadowBlob(position_o, radius, ClientProceduralTerrainAppearance::getShadowBlobFunction());
}

void ClientChunk::getPolygonSoup(const float rect[4], IndexedTriangleList &soup) const
{
    const std::vector<ShaderSet *> &sets = m_data.getShaderSets();
    for (size_t i = 0; i < sets.size(); ++i)
        sets[i]->getPolygonSoup(rect, soup);
}

// Chunk::findStaticFlora on the non collidable map (+0xc8)
bool ClientChunk::findStaticNonCollidableFlora(float x, float z, StaticFloraData &data, bool &floraAllowed) const
{
    return findStaticFlora(*m_data.getFloraStaticNonCollidableMap(), x, z, data, floraAllowed);
}

// passes the near map +0xcc and near = 1, the far map +0xd0 and near = 0
bool ClientChunk::findDynamicFlora(float x, float z, bool isNear, DynamicFloraResult &result, bool &inside) const
{
    // the chunk width gate: far flora lives on chunks up to 128 m, near flora on chunks up to 16 m
    if (!isNear)
    {
        if (!(m_chunkWidthInMeters <= 128.0f) && !(m_chunkWidthInMeters <= 16.0f))
            return false;
    }
    else if (!(m_chunkWidthInMeters <= 16.0f))
        return false;

    const Vector position(x, 0.0f, z);
    int tileX = 0, tileZ = 0;
    findTileXz(position, tileX, tileZ);
    if (isExcluded(tileX, tileZ))
        return false;
    inside = true;
    int mapX = 0, mapZ = 0;
    findMapXz(position, mapX, mapZ);
    const Array2d<FloraInfo> *map = isNear ? m_data.getFloraDynamicNearMap() : m_data.getFloraDynamicFarMap();
    const FloraInfo info = map->data[map->width * mapZ + mapX];
    if (info.a == 0)                                                                           // FloraInfo family id
        return false;
    const Array2d<swg::terrain::PackedRgb> *colors = m_data.getColorMap();                                  // +0xc4
    result.color = colors->data[colors->width * mapZ + mapX];
    result.info = info;
    result.familyChildData = &m_proceduralTerrainAppearance->getTemplate()->getRadialGroup().createRadial(info);
    return true;
}

bool ClientChunk::findEnvironment(const Vector &position, int &environmentFamily) const
{
    int x = 0, z = 0;
    findMapXz(position, x, z);
    const Array2d<swg::terrain::EnvironmentInfo> *map = m_data.getEnvironmentMap();           // +0xd4
    const int value = map->data[map->width * z + x].a;
    if (value == 0)
        return false;
    environmentFamily = value;
    return true;
}

void ClientChunk::setDot3ShaderKey(const Shader *key) { s_dot3ShaderKey = key; }
const Shader *ClientChunk::getDot3ShaderKey() { return s_dot3ShaderKey; }
