// ClientProceduralTerrainAppearance::ClientChunk (RTTI vtable, 48 slots, sizeof 0xec) and ::ClientCreateChunkData
// See for the per-function status.
// ClientTerrainClientChunk.h -- the renderable terrain chunk: the shared ProceduralTerrainAppearance::Chunk (maps, extent, neighbour flags) plus the shader sets of the
// tiles, the pooled client maps (colour, flora, environment, vertex normals) and the DPVS object that puts the chunk's box into the world.
//
//
// Original layout (0xec bytes = the element size of the "ClientProceduralTerrainAppearance_ClientChunk" MemoryBlockManager)
//   +0x00 .. +0xb3 Chunk (0xb4)   +0xb4 vector<ShaderSet *> (begin / end / cap)   +0xc0 TerrainShaderManager *   +0xc4 colour map   +0xc8 static non collidable flora map
//   +0xcc dynamic near flora map  +0xd0 dynamic far flora map  +0xd4 environment map  +0xd8 vertex normal map  +0xdc IndexedTriangleList * (occluder geometry)
//   0xe0 bool "DPVS object is in the world"  +0xe4 DPVS::Object *  +0xe8 extra shader key (set for one render, cleared by render)
// The members are held by ClientTerrainChunk here; the pool is plain new / delete.
//
// Virtual slots overridden: 0 deleting destructor, 3 collide, 23 render, 27 renderShadowBlob, 45 / 46 getHeightAt
// the others are the Chunk / Appearance defaults.
#ifndef SWG_CLIENT_TERRAIN_APPEARANCE_CLIENTTERRAINCLIENTCHUNK_H
#define SWG_CLIENT_TERRAIN_APPEARANCE_CLIENTTERRAINCLIENTCHUNK_H

#include "ClientProceduralTerrainAppearance.h"
#include "ClientTerrainBlend.h"
#include "ClientTerrainChunk.h"
#include "ProceduralTerrainAppearance.h"

class IndexedTriangleList;
class Shader;
namespace DPVS { class Object; }

// The request the appearance hands to the generator and to ClientChunk::create: the shared CreateChunkData plus the shader manager and the exclude switch
//   ctor (base ctor, +0x48 = 0, +0x4c = 0), deleting destructor (vptr, +0x48 = 0, base destructor)
class ClientProceduralTerrainAppearance::ClientCreateChunkData : public ProceduralTerrainAppearance::CreateChunkData
{
public:
    explicit ClientCreateChunkData(swg::terrain::CreateChunkBuffer *newCreateChunkBuffer);
    virtual ~ClientCreateChunkData();

    ClientTerrainBlend::Resolver *shaderManager;     // +0x48
    bool excludeEnabled;                             // +0x4c  (set for chunk size 1: the tiles of the exclude map are really excluded)
};

class ClientProceduralTerrainAppearance::ClientChunk : public ProceduralTerrainAppearance::Chunk
{
public:
    explicit ClientChunk(ClientProceduralTerrainAppearance &appearance);
    virtual ~ClientChunk();

    // the data part is ClientTerrainChunk::create; afterwards the Chunk base fields mirror the created data
    void create(const ClientCreateChunkData &data);

    //-- Appearance
    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const;
    virtual void render() const;
    virtual void renderShadowBlob(const Vector &position_o, float radius) const;
    //-- ProceduralTerrainAppearance::Chunk
    virtual bool getHeightAt(const Vector &position, float *height, Vector *normal) const;
    virtual bool getHeightAt(const Vector &position, float *height) const;

    // the neighbour bits (which neighbouring chunks are drawn at a lower detail) and the index list of every tile for them
    void setNeighborMask(unsigned mask);
    // puts the chunk's box into the DPVS world (creating the DPVS object and, with occlusion, its write model on the first call) / takes it out
    void addChunkToWorld();
    void removeChunkFromWorld();
    // the shader key that render adds to every tile for the next render (+0xe8); render clears it
    void setExtraShaderKey(const Shader *shader) { m_extraShaderKey = shader; }
    const Shader *getExtraShaderKey() const { return m_extraShaderKey; }
    // the polygon soup of the tiles within a rectangle (minX, minZ, maxX, maxZ), appended to `soup`
    void getPolygonSoup(const float rect[4], IndexedTriangleList &soup) const;

    // flora / environment queries used by the flora managers (their function pointers are the appearance's, which find the chunk under the position first)
    // the static non collidable flora of the cell under (x, z); `floraAllowed` is set when the position lies in a tile that is not excluded
    bool findStaticNonCollidableFlora(float x, float z, StaticFloraData &data, bool &floraAllowed) const;
    // via near / far: the dynamic flora info of the cell, its colour and the family's FloraInfo (the original resolves the radial group child).
    // Near flora exists on chunks up to 16 m wide, far flora up to 128 m (the chunk width gate of the original).
    bool findDynamicFlora(float x, float z, bool isNear, DynamicFloraResult &result, bool &inside) const;
    // the non zero environment family byte of the cell under the position
    bool findEnvironment(const Vector &position, int &environmentFamily) const;

    //-- data access (the created maps live in the ClientTerrainChunk)
    const ClientTerrainChunk &getData() const { return m_data; }
    ClientTerrainChunk &getData() { return m_data; }
    bool isInWorld() const { return m_inWorld; }
    DPVS::Object *getChunkDpvsObject() const { return m_dpvsObject; }

    // statics: the shader key of the DOT3 pass (set by the appearance constructor from the environment) and the sorter sink (ClientTerrainSorter::add)
    static void setDot3ShaderKey(const Shader *key);
    static const Shader *getDot3ShaderKey();

private:
    ClientChunk(const ClientChunk &);
    ClientChunk &operator=(const ClientChunk &);

    void syncBase();

    ClientTerrainChunk m_data;               // +0xb4 .. +0xdc: shader sets, maps
    IndexedTriangleList *m_occluder;         // 0xdc  the occluder geometry, owned
    bool m_inWorld;                          // +0xe0
    DPVS::Object *m_dpvsObject;              // +0xe4
    const Shader *m_extraShaderKey;          // +0xe8
};

#endif
