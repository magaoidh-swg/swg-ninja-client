// ClientProceduralTerrainAppearance::ClientChunk::create, getHeightAt, destructor
// The Appearance base (ProceduralTerrainAppearance::Chunk : Appearance), the DPVS occluder object and the
// rendering / collision virtuals of the chunk are NOT part of this class
// ClientTerrainChunk.h
//
//
// ClientChunk members that create() writes (offsets in the original object; the base classes occupy +0 .. +0x58):
//   +0x58 chunkX   +0x5c chunkZ   +0x60 chunkWidth (world size of the chunk)   +0x64 neighbourMask (byte)   +0x68 pad (poles of padding)
//   +0x6c BoxExtent (extent of the chunk; its sphere is +0x74 centre, +0x80 radius)   +0xa0 shader map   +0xa4 / +0xc8 static flora (collidable /
//   non collidable)   +0xa8 passable map   +0xb4 vector<ShaderSet *> (begin +0xb4, end +0xb8, capacity +0xbc)   +0xc0 TerrainShaderManager *
//   +0xc4 colour map   +0xcc / +0xd0 dynamic flora (near / far)   +0xd4 environment map   +0xd8 vertex normal map   +0xdc DPVS occluder object
//
// What create() does (in this order):
//   1. copies the generator's maps (ClientCreateChunkData +4 -> a CreateChunkBuffer) into Array2d objects from the free lists of
//      ClientTerrainArrayPools (colour, shader, flora x4, environment, vertex normal, passable);
//   2. resets the chunk extent and walks the tilesPerChunk x tilesPerChunk tiles: ClientTerrainBlend::select picks the blended shader of the tile, the
//      tile joins the ShaderSet of that shader (ShaderSet::addPrimitive with the 9 vertices / normals / colours of the tile's 3 x 3 pole block, the
//      pass count = blend layers + 1, the texture scale chunkWidth / 4 / tilesPerChunk, the tile sphere and x / z rectangle) and the set re-chooses
//      the index list of its tiles for the neighbour mask (setNeighbourDetail);
//   3. finalises the chunk extent (sphere radius + 0.001) and, when useOcclusion is set, prepares the occluder geometry (a box under the chunk or the
//      real triangles of the non excluded tiles).  The DPVS occluder object itself (IndexedTriangleList::set) is not built here: the
//      vertices / indices that the original passes to it are exposed, and ClientChunk::create (src/client/terrain/appearance) builds it from them.
#ifndef SWG_CLIENT_TERRAIN_CLIENTTERRAINCHUNK_H
#define SWG_CLIENT_TERRAIN_CLIENTTERRAINCHUNK_H

#include "BoxExtent.h"
#include "ChunkData.h"
#include "ClientTerrainBlend.h"
#include "ClientTerrainShaderSet.h"

#include <cstdint>
#include <vector>

class ClientTerrainChunk
{
public:
    typedef ClientProceduralTerrainAppearance::ShaderSet ShaderSet;

    // the fields of ClientCreateChunkData (RTTI struct ClientProceduralTerrainAppearance::ClientCreateChunkData, vtable) that create reads
    // offsets are those of the original structure
    struct CreateParameters
    {
        const swg::terrain::CreateChunkBuffer *maps;    // +0x04 (the generator's output: a CreateChunkBuffer)
        int   chunkX;                                   // +0x08
        int   chunkZ;                                   // +0x0c
        int   tilesPerChunk;                            // +0x10
        float chunkWidth;                               // +0x14 (also decides the "first child only" shortcut: >= 64.0f)
        int   pad;                                      // +0x28 (poles of padding in front of the chunk's own poles)
        uint8_t neighbourMask;                          // +0x44 (neighbouring chunks that are rendered at a lower detail)
        void *shaderManager;                            // +0x48 (kept in the chunk, +0xc0)
        bool  excludeEnabled;                           // +0x4c (tiles of the exclude map are really excluded; set for chunk size 1)
    };

    // the configuration that create() reads from ConfigClientTerrain / ClientProceduralTerrainAppearance
    struct Options
    {
        bool shaderGroupUseFirstChildOnly;
        bool disableTerrainBlending;
        bool useOcclusion;
        bool useRealGeometryForOcclusion;
        bool showShaderPassability;
    };

    ClientTerrainChunk();
    ~ClientTerrainChunk();                              // the parts that exist here: shader sets, pooled arrays

    void create(const CreateParameters &parameters, const Options &options, ClientTerrainBlend::Resolver &resolver);

    // height (and normal) of the terrain under (x, z) -- a vertical segment from max.y + 0.1 to min.y - 0.1 tested against
    // the chunk's bounding sphere and then ShaderSet::findTriangle of every set
    bool getHeightAt(const Vector &position, float *height) const;
    bool getHeightAt(const Vector &position, float *height, Vector *normal) const;

    int getChunkX() const { return m_chunkX; }
    int getChunkZ() const { return m_chunkZ; }
    float getChunkWidth() const { return m_chunkWidth; }
    int getNeighbourMask() const { return m_neighbourMask; }
    // ClientChunk::setNeighborMask writes the byte at +0x64 (the tiles' index lists follow, so the geometry gets a new stamp)
    void setNeighbourMask(unsigned mask)
    {
        m_neighbourMask = static_cast<uint8_t>(mask);
        m_geometryStamp = newGeometryStamp();
    }

    // improvement ([ClientImprovements] fastObjectWork; new code, no counterpart in the original): the stamp of the geometry getHeightAt answers from --
    // a number of the whole process that no other build of a chunk and no other neighbour mask of it ever had (create() and setNeighbourMask() draw a new one);
    // 0 before the first create().  The same chunk with the same stamp answers getHeightAt for the same x / z exactly as before (ClientProceduralTerrainAppearance::reuseHeight).
    uint64_t getGeometryStamp() const { return m_geometryStamp; }
    static uint64_t newGeometryStamp();
    int getPad() const { return m_pad; }
    const BoxExtent &getExtent() const { return m_extent; }
    const std::vector<ShaderSet *> &getShaderSets() const { return m_shaderSets; }
    void *getShaderManager() const { return m_shaderManager; }

    const swg::terrain::Array2d<swg::terrain::ShaderInfo> *getShaderMap() const { return m_shaderMap; }                  // +0xa0
    const swg::terrain::Array2d<swg::terrain::FloraInfo> *getFloraStaticCollidableMap() const { return m_floraStaticCollidable; }    // +0xa4
    const swg::terrain::Array2d<uint8_t> *getPassableMap() const { return m_passableMap; }                               // +0xa8
    const swg::terrain::Array2d<swg::terrain::FloraInfo> *getFloraStaticNonCollidableMap() const { return m_floraStaticNonCollidable; }  // +0xc8
    const swg::terrain::Array2d<swg::terrain::PackedRgb> *getColorMap() const { return m_colorMap; }                     // +0xc4
    const swg::terrain::Array2d<swg::terrain::FloraInfo> *getFloraDynamicNearMap() const { return m_floraDynamicNear; }  // +0xcc
    const swg::terrain::Array2d<swg::terrain::FloraInfo> *getFloraDynamicFarMap() const { return m_floraDynamicFar; }    // +0xd0
    const swg::terrain::Array2d<swg::terrain::EnvironmentInfo> *getEnvironmentMap() const { return m_environmentMap; }   // +0xd4
    const swg::terrain::Array2d<swg::terrain::Vec3f> *getVertexNormalMap() const { return m_vertexNormalMap; }           // +0xd8

    // the geometry that the original hands to the DPVS occluder (IndexedTriangleList::set) when useOcclusion is set
    bool hasOccluderGeometry() const { return m_hasOccluder; }
    const std::vector<Vector> &getOccluderVertices() const { return m_occluderVertices; }
    const std::vector<int> &getOccluderIndices() const { return m_occluderIndices; }

private:
    ClientTerrainChunk(const ClientTerrainChunk &);
    ClientTerrainChunk &operator=(const ClientTerrainChunk &);

    void releaseArrays();

    int      m_chunkX;
    int      m_chunkZ;
    float    m_chunkWidth;
    uint8_t  m_neighbourMask;
    int      m_pad;
    BoxExtent m_extent;
    std::vector<ShaderSet *> m_shaderSets;
    void    *m_shaderManager;

    swg::terrain::Array2d<swg::terrain::ShaderInfo> *m_shaderMap;
    swg::terrain::Array2d<swg::terrain::FloraInfo> *m_floraStaticCollidable;
    swg::terrain::Array2d<swg::terrain::FloraInfo> *m_floraStaticNonCollidable;
    swg::terrain::Array2d<swg::terrain::FloraInfo> *m_floraDynamicNear;
    swg::terrain::Array2d<swg::terrain::FloraInfo> *m_floraDynamicFar;
    swg::terrain::Array2d<swg::terrain::EnvironmentInfo> *m_environmentMap;
    swg::terrain::Array2d<swg::terrain::PackedRgb> *m_colorMap;
    swg::terrain::Array2d<swg::terrain::Vec3f> *m_vertexNormalMap;
    swg::terrain::Array2d<uint8_t> *m_passableMap;

    bool m_hasOccluder;
    std::vector<Vector> m_occluderVertices;
    std::vector<int> m_occluderIndices;
    uint64_t m_geometryStamp;   // see getGeometryStamp
};

#endif
