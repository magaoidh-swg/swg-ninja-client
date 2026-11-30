// ClientProceduralTerrainAppearance::ShaderSet / ShaderSet::Primitive / ShaderSet::PlaneArray
// ClientTerrainShaderSet.h
//
//
// ShaderSet (0x10 bytes, MemoryBlockManager "...::ShaderSet memoryBlockManager"):  +0 Shader *shader  +4/+8/+0xc std::vector<Primitive *>
// ShaderSet::Primitive (0x148):
//   +0x000 bool excluded            +0x004 int x   +0x008 int z (tile index inside the chunk)
//   +0x00c Vector vertex[9]         +0x078 Vector normal[9]   +0x0e4 PackedArgb colour[9]
//   +0x108 int numberOfPasses       +0x10c float textureScale
//   +0x110 int orientation[3]       +0x11c Shader *shader   (the four dwords passed in by ClientChunk::create from the blend record)
//   +0x120 const IndexList *indexList   +0x124 PlaneArray *planes
//   +0x128 Sphere sphere            +0x138 float rect[4] = {minX, minZ, maxX, maxZ}
// ShaderSet::Primitive::PlaneArray (0x80 bytes, MemoryBlockManager "...::ShaderSet::Primitive::PlaneArray memoryBlockManager"): 8 Planes,
//   default-constructed as Plane(Vector::unitZ, 0).
//
// Function map (original -> here):
//   PlaneArray memoryBlockManager install remove PlaneArray::operator new operator delete
//   PlaneArray::getPlanes (identity) ShaderSet mbm install remove
//   ShaderSet::operator new operator delete ShaderSet::install (the nine index lists, + the two pools above)
//   ShaderSet::remove ShaderSet::ShaderSet(shader) ~ShaderSet (frees every primitive)
//   ShaderSet::addPrimitive ShaderSet::setNeighbourDetail (index list + planes per tile)
//   getShader addToSorter (visibility test + ClientTerrainSorter::add)
//   collide findTriangle getPolygonSoup renderShadowBlob
//   Primitive mbm install remove operator new operator delete
//   install / remove of the Primitive pool getTextureCoordinates(orientation, vertex) Primitive::Primitive
//   ~Primitive (clears the index list pointer)
#ifndef SWG_CLIENT_TERRAIN_CLIENTTERRAINSHADERSET_H
#define SWG_CLIENT_TERRAIN_CLIENTTERRAINSHADERSET_H

#include "ClientProceduralTerrainAppearance.h"
#include "Colors.h"
#include "Plane.h"
#include "Sphere.h"
#include "Vector.h"

#include <cstddef>
#include <cstdint>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Camera;
class IndexedTriangleList;
class Shader;

// The part of the original CollisionInfo (sharedCollision; src/shared/collision/CollisionInfo.h) that the terrain code reads and writes
// +0 unknown (never touched here), +4 point, +0x10 normal, +0x1c distance from the segment start.
// The callers hand a real CollisionInfo through a void pointer, whose first member is the object pointer: the first member here is pointer-sized, so
// point / normal / distance sit where CollisionInfo has m_point / m_normal / m_time on both builds (x86: +4 / +0x10 / +0x1c, the original layout;
// x64: +8 / +0x14 / +0x20).  With an int first member the x64 build would write the hit 4 bytes too low.  The offsets are asserted against CollisionInfo
// in ClientTerrainAppearance.cpp.
struct TerrainCollisionInfo
{
    const void *unknown;                                             // +0x00 (CollisionInfo::m_object)
    Vector point;                                                    // +0x04
    Vector normal;                                                   // +0x10
    float  distance;                                                 // +0x1c
};
SWG_ORIGINAL_LAYOUT(sizeof(TerrainCollisionInfo) == 0x20, "CollisionInfo fields used by the terrain: point @4, normal @0x10, distance @0x1c");

class ClientProceduralTerrainAppearance::ShaderSet
{
public:
    // one of the nine static triangle lists (counts, data, 48 bytes per list)
    struct IndexList
    {
        int            count;
        const int16_t *indices;
    };

    static const int NUMBER_OF_INDEX_LISTS = 9;
    static const int VERTICES_PER_PRIMITIVE = 9;
    static const int PLANES_PER_PRIMITIVE = 8;

    class PlaneArray
    {
    public:
        PlaneArray();                                                // the per-plane default (unitZ, 0)
        Plane       planes[8];
    };

    class Primitive
    {
    public:
        Primitive();
        ~Primitive();                                                // the plane array release done by ShaderSet::~ShaderSet

        bool            excluded;                                    // +0x000
        int             x;                                           // +0x004
        int             z;                                           // +0x008
        Vector          vertex[9];                                   // +0x00c
        Vector          normal[9];                                   // +0x078
        PackedArgb      colour[9];                                   // +0x0e4
        int             numberOfPasses;                              // +0x108
        float           textureScale;                                // +0x10c
        int             orientation[3];                              // +0x110
        const Shader   *shader;                                      // +0x11c
        const IndexList *indexList;                                  // +0x120
        PlaneArray     *planes;                                      // +0x124
        Sphere          sphere;                                      // +0x128
        float           rect[4];                                     // +0x138  minX, minZ, maxX, maxZ
    };

    // sink of addToSorter: ClientTerrainSorter::add
    typedef void (*SorterAddFunction)(const Shader *shader, const Primitive *primitive);

    // one record of ClientChunk::create's per tile blend result, the part that ShaderSet::addPrimitive stores
    struct BlendRecord
    {
        int          orientation[3];
        const Shader *shader;
    };

    static void install();                                           // also the pool installs, which have no state here
    static void remove();
    static const IndexList &getIndexList(int index);
    static void getTextureCoordinates(int orientation, int vertex, float &u, float &v);

    explicit ShaderSet(const Shader *shader);
    ~ShaderSet();                                                    // returns the primitives and their plane arrays to the pools

    const Shader *getShader() const { return m_shader; }
    const std::vector<Primitive *> &getPrimitives() const { return m_primitives; }

    Primitive *addPrimitive(int x, int z, const Vector vertices[9], const Vector normals[9], const PackedArgb colours[9], int numberOfPasses,
                            float textureScale, const BlendRecord &blend, const Sphere &sphere, const float rect[4], bool excluded);
    // picks the index list of every tile from the mask of the neighbouring chunks that are rendered at a lower detail and
    // rebuilds the eight triangle planes
    void setNeighbourDetail(unsigned neighbourMask, int tilesPerChunk);
    void addToSorter(const Camera &camera, const Shader *extraShaderKey, const Shader *dot3ShaderKey, bool dot3Enabled, SorterAddFunction add) const;
    // the same with the camera reduced to what the function uses: its world position and the sphere visibility test (Camera::testVisibility_w)
    typedef bool (*VisibilityFunction)(const void *context, const Sphere &sphere);
    void addToSorter(const Vector &cameraPosition, VisibilityFunction isVisible, const void *context, const Shader *extraShaderKey,
                     const Shader *dot3ShaderKey, bool dot3Enabled, SorterAddFunction add) const;
    // nearest front-facing hit of the segment start -> end against the tiles' triangles (the result keeps the closest of what it
    // already holds, exactly like the original; result layout of CollisionInfo: +4 point, +0x10 normal, +0x1c distance)
    bool collide(const Vector &start, const Vector &end, TerrainCollisionInfo &result) const;
    // first triangle whose x/z footprint contains the point (a vertical ray test used by getHeight)
    bool findTriangle(const Vector &start, const Vector &end, TerrainCollisionInfo &result) const;
    // appends the vertices (9 per hit tile) and the indices of every tile whose x/z rectangle intersects `rect` (minX, minZ, maxX, maxZ)
    void getPolygonSoup(const float rect[4], IndexedTriangleList &soup) const;
    // for every tile whose x/z rectangle lies within `radius` (>= 0.25) of `position`, hands each vertex of the tile's index list
    // to the shadow blob manager (ShadowBlobManager::addVertex, injected) with its blob texture coordinates
    // ((vertex - position) * (1 / radius) + 0.5 as float values, NOT integers: the blob texture coordinates)
    typedef void (*ShadowBlobFunction)(const Vector *vertex, float u, float v);
    void renderShadowBlob(const Vector &position, float radius, ShadowBlobFunction function) const;

private:
    ShaderSet(const ShaderSet &);
    ShaderSet &operator=(const ShaderSet &);

    const Shader *m_shader;                                          // +0
    std::vector<Primitive *> m_primitives;                           // +4
};

#endif
