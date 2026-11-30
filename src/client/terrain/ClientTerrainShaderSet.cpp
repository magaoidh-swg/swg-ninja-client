// ClientProceduralTerrainAppearance::ShaderSet, see ClientTerrainShaderSet.h
#include "ClientTerrainShaderSet.h"

#include "Camera.h"
#include "ClientTerrainTables.h"
#include "IndexedTriangleList.h"
#include "MemoryBlockManager.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>
#include <new>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

typedef ClientProceduralTerrainAppearance::ShaderSet ShaderSet;

namespace
{
    // The three pools of the original. Created by ShaderSet::install, absent before that: the
    // allocators then fall back to the heap so that the classes can be used without the full install chain (unit tests).
    MemoryBlockManager *s_planeArrayManager;    // "...ShaderSet::Primitive::PlaneArray memoryBlockManager", shared, 0x80, 0, 0, 0
    MemoryBlockManager *s_shaderSetManager;     // "...ShaderSet memoryBlockManager", shared, 0x10, 0, 0, 0
    MemoryBlockManager *s_primitiveManager;     // "...ShaderSet::Primitive memoryBlockManager", shared, 0x148, 0, 0, 0

    void *poolAllocate(MemoryBlockManager *manager, size_t size)
    {
        if (manager && size <= static_cast<size_t>(manager->getElementSize()))
        {
            if (void *p = manager->allocate(false))
                return p;
        }
        return ::operator new(size);
    }

    void poolFree(MemoryBlockManager *manager, void *p, size_t size)
    {
        if (!p)
            return;
        if (manager && size <= static_cast<size_t>(manager->getElementSize()))
            manager->free(p);
        else
            ::operator delete(p);
    }
}

#if !defined(_DEBUG)
SWG_ORIGINAL_LAYOUT(sizeof(ShaderSet::Primitive) == 0x148, "ShaderSet::Primitive is 0x148 bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderSet::PlaneArray) == 0x80, "PlaneArray is 8 planes");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderSet::Primitive, vertex) == 0x0c && offsetof(ShaderSet::Primitive, normal) == 0x78 && offsetof(ShaderSet::Primitive, colour) == 0xe4, "tile layout");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderSet::Primitive, numberOfPasses) == 0x108 && offsetof(ShaderSet::Primitive, orientation) == 0x110 && offsetof(ShaderSet::Primitive, indexList) == 0x120, "tile layout");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderSet::Primitive, sphere) == 0x128 && offsetof(ShaderSet::Primitive, rect) == 0x138, "tile layout");
#endif

// ---------------------------------------------------------------------------------------------------------------------------------------

ShaderSet::PlaneArray::PlaneArray()
{
    // the constructor loop inside addPrimitive: eight times { unitZ, 0 }; Plane() is exactly that
}

ShaderSet::Primitive::Primitive()
:   excluded(false),
    x(0),
    z(0),
    numberOfPasses(0),
    textureScale(1.0f),
    shader(nullptr),
    indexList(nullptr),
    planes(nullptr),
    sphere(),
    rect()
{
    // everything zero, scale 1.0f (0x3f800000 at +0x10c)
    for (int i = 0; i < 9; ++i)
    {
        vertex[i] = Vector::zero;
        normal[i] = Vector::zero;
        colour[i] = PackedArgb();
    }
    orientation[0] = orientation[1] = orientation[2] = 0;
    rect[0] = rect[1] = rect[2] = rect[3] = 0.0f;
}

ShaderSet::Primitive::~Primitive()
{
    indexList = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------

void ShaderSet::install()
{
    // The three pools: PlaneArray, ShaderSet and Primitive (the original installs the PlaneArray pool from another
    // place in the same chain).  The nine IndexList objects are the static tables (the original copies them into
    // heap objects; the content is identical).
    if (!s_planeArrayManager)
        s_planeArrayManager = new MemoryBlockManager("ClientProceduralTerrainAppearance::ShaderSet::Primitive::PlaneArray memoryBlockManager", true, memoryBlockElementSize<ShaderSet::PlaneArray>(0x80), 0, 0, 0);
    if (!s_shaderSetManager)
        s_shaderSetManager = new MemoryBlockManager("ClientProceduralTerrainAppearance::ShaderSet memoryBlockManager", true, memoryBlockElementSize<ShaderSet>(0x10), 0, 0, 0);
#if !defined(_DEBUG)
    SWG_ORIGINAL_LAYOUT(sizeof(ShaderSet) <= 0x10, "pool element 0x10 holds a ShaderSet");
#endif
    if (!s_primitiveManager)
        s_primitiveManager = new MemoryBlockManager("ClientProceduralTerrainAppearance::ShaderSet::Primitive memoryBlockManager", true, memoryBlockElementSize<ShaderSet::Primitive>(0x148), 0, 0, 0);
}

void ShaderSet::remove()
{
    // the original frees its index lists here; then the three managers are deleted
    delete s_planeArrayManager;
    s_planeArrayManager = nullptr;
    delete s_shaderSetManager;
    s_shaderSetManager = nullptr;
    delete s_primitiveManager;
    s_primitiveManager = nullptr;
}

const ShaderSet::IndexList &ShaderSet::getIndexList(int index)
{
    static IndexList lists[NUMBER_OF_INDEX_LISTS];
    static bool initialised = false;
    if (!initialised)
    {
        for (int i = 0; i < NUMBER_OF_INDEX_LISTS; ++i)
        {
            lists[i].count = ClientTerrainTables::kIndexListCounts[i];
            lists[i].indices = ClientTerrainTables::kIndexListData[i];
        }
        initialised = true;
    }
    return lists[index];
}

// cdecl: the table is indexed orientation * 9 + vertex, 8 bytes per entry
void ShaderSet::getTextureCoordinates(int orientation, int vertex, float &u, float &v)
{
    u = ClientTerrainTables::kOrientationUv[orientation][vertex][0];
    v = ClientTerrainTables::kOrientationUv[orientation][vertex][1];
}

// ---------------------------------------------------------------------------------------------------------------------------------------

ShaderSet::ShaderSet(const Shader *shader)
:   m_shader(shader),
    m_primitives()
{
}

ShaderSet::~ShaderSet()
{
    m_shader = nullptr;
    for (size_t i = 0; i < m_primitives.size(); ++i)
    {
        Primitive *primitive = m_primitives[i];
        if (primitive->planes)
        {
            poolFree(s_planeArrayManager, primitive->planes, sizeof(PlaneArray));
            primitive->planes = nullptr;
        }
        primitive->~Primitive();
        poolFree(s_primitiveManager, primitive, sizeof(Primitive));
    }
    m_primitives.clear();
}

ShaderSet::Primitive *ShaderSet::addPrimitive(int x, int z, const Vector vertices[9], const Vector normals[9], const PackedArgb colours[9],
                                              int numberOfPasses, float textureScale, const BlendRecord &blend, const Sphere &sphere,
                                              const float rect[4], bool excluded)
{
    void *memory = poolAllocate(s_primitiveManager, sizeof(Primitive));
    Primitive *primitive = new (memory) Primitive();
    primitive->x = x;
    primitive->z = z;
    primitive->excluded = excluded;
    for (int i = 0; i < 9; ++i)
        primitive->vertex[i] = vertices[i];
    for (int i = 0; i < 9; ++i)
        primitive->normal[i] = normals[i];
    for (int i = 0; i < 9; ++i)
        primitive->colour[i] = colours[i];
    primitive->numberOfPasses = numberOfPasses;
    primitive->textureScale = textureScale;
    primitive->orientation[0] = blend.orientation[0];
    primitive->orientation[1] = blend.orientation[1];
    primitive->orientation[2] = blend.orientation[2];
    primitive->shader = blend.shader;
    primitive->indexList = nullptr;
    primitive->planes = new (poolAllocate(s_planeArrayManager, sizeof(PlaneArray))) PlaneArray();    // the 8 default planes
    primitive->sphere = sphere;
    for (int i = 0; i < 4; ++i)
        primitive->rect[i] = rect[i];
    m_primitives.push_back(primitive);
    return primitive;
}

// `neighbourMask`: bit 0 north (z == last), bit 1 west (x == 0), bit 2 south (z == 0), bit 3 east (x == last) of the neighbouring chunks
// that are rendered at a lower detail; `tilesPerChunk`: ProceduralTerrainAppearance::getNumberOfTilesPerChunk.
void ShaderSet::setNeighbourDetail(unsigned neighbourMask, int tilesPerChunk)
{
    const int last = tilesPerChunk - 1;
    for (size_t index = 0; index < m_primitives.size(); ++index)
    {
        Primitive *tile = m_primitives[index];
        const int tileZ = tile->z;
        const int tileX = tile->x;
        int list;

        // The control flow of the original, label for label = 0
        enum { Done0, At5f, At63, At8f } state;
        if (neighbourMask == 0)
        {
            state = Done0;
        }
        else if (tileX == 0)
        {
            state = At5f;
        }
        else if (tileZ != 0)
        {
            state = (tileX != last && tileZ != last) ? Done0 : At5f;
        }
        else
        {
            state = At63;
        }
        if (state == At5f)
            state = (tileZ == 0) ? At63 : At8f;
        if (state == At63)
            state = (neighbourMask & 4) == 0 ? At8f : At63;

        if (state == Done0)
        {
            list = 0;
        }
        else if (state == At63)
        {
            if (tileX == 0 && (neighbourMask & 2) != 0)
                list = 4;
            else if (tileX == last && (neighbourMask & 8) != 0)
                list = 6;
            else
                list = 5;
        }
        else
        {
            if (tileX == 0 && (neighbourMask & 2) != 0)
            {
                list = (tileZ == last && (neighbourMask & 1) != 0) ? 2 : 3;
            }
            else if (tileZ == last && (neighbourMask & 1) != 0)
            {
                list = (tileX == last && (neighbourMask & 8) != 0) ? 8 : 1;
            }
            else if (tileX == last && (neighbourMask & 8) != 0)
            {
                list = 7;
            }
            else
            {
                list = 0;
            }
        }

        const IndexList &indexList = getIndexList(list);
        Plane *plane = tile->planes->planes;
        const int triangles = indexList.count / 3;
        for (int t = 0; t < triangles; ++t)
        {
            const Vector &v0 = tile->vertex[indexList.indices[t * 3 + 0]];
            const Vector &v1 = tile->vertex[indexList.indices[t * 3 + 1]];
            const Vector &v2 = tile->vertex[indexList.indices[t * 3 + 2]];
            plane[t].set(v0, v1, v2);
        }
        tile->indexList = &indexList;
    }
}

// `add` is ClientTerrainSorter::add.
namespace
{
    bool cameraIsVisible(const void *context, const Sphere &sphere)
    {
        return static_cast<const Camera *>(context)->testVisibility_w(sphere);
    }
}

void ShaderSet::addToSorter(const Camera &camera, const Shader *extraShaderKey, const Shader *dot3ShaderKey, bool dot3Enabled, SorterAddFunction add) const
{
    addToSorter(camera.getTransform_o2w().getPosition_p(), &cameraIsVisible, &camera, extraShaderKey, dot3ShaderKey, dot3Enabled, add);
}

// The primary key is always submitted; the DOT3 key only when the shader capability and ClientProceduralTerrainAppearance::isDot3Enabled agree
// (`dot3Enabled`), the extra key when it is not null.  A tile is submitted when it is not excluded, its sphere is visible and the camera lies in front
// of at least one of its eight triangle planes: ((z * nz + x * nx) + y * ny) + d > 0 with the x87 precision control modelled.
void ShaderSet::addToSorter(const Vector &cameraPosition, VisibilityFunction isVisible, const void *context, const Shader *extraShaderKey,
                            const Shader *dot3ShaderKey, bool dot3Enabled, SorterAddFunction add) const
{
    if (m_primitives.empty())
        return;

    const Shader *const dot3Key = dot3Enabled ? dot3ShaderKey : nullptr;
    const X87::Rounder r;
    for (size_t i = 0; i < m_primitives.size(); ++i)
    {
        const Primitive *tile = m_primitives[i];
        if (tile->excluded || !isVisible(context, tile->sphere))
            continue;
        const Plane *plane = tile->planes->planes;
        for (int p = 0; p < 8; ++p)
        {
            const Vector &n = plane[p].getNormal();
            const double value = r(r(r(r(static_cast<double>(cameraPosition.z) * n.z) + r(static_cast<double>(cameraPosition.x) * n.x)) +
                                     r(static_cast<double>(cameraPosition.y) * n.y)) + plane[p].getD());
            if (0.0 < value)
            {
                add(m_shader, tile);
                if (dot3Key)
                    add(dot3Key, tile);
                if (extraShaderKey)
                    add(extraShaderKey, tile);
                break;
            }
        }
    }
}

// The original is x87 code: the products and sums stay in the 80-bit registers (rounded to the precision control of the
// FPU model, see X87Precision.h) and only the stores to float variables round to 24 bits.  The sequence below follows the instruction order
// of the binary.
bool ShaderSet::collide(const Vector &start, const Vector &end, TerrainCollisionInfo &result) const
{
    if (m_primitives.empty())
        return false;

    const X87::Rounder r;
    // direction = end - start, stored to float locals
    const float dirX = static_cast<float>(r(static_cast<double>(end.x) - start.x));
    const float dirY = static_cast<float>(r(static_cast<double>(end.y) - start.y));
    const float dirZ = static_cast<float>(r(static_cast<double>(end.z) - start.z));

    bool found = false;
    for (size_t i = 0; i < m_primitives.size(); ++i)
    {
        const Primitive *tile = m_primitives[i];
        if (tile->excluded)
            continue;
        const IndexList *indexList = tile->indexList;
        const Plane *planes = tile->planes->planes;
        const int triangles = indexList->count / 3;
        Vector hit(0.0f, 0.0f, 0.0f);
        for (int t = 0; t < triangles; ++t)
        {
            const Vector &a = tile->vertex[indexList->indices[t * 3 + 0]];
            const Vector &b = tile->vertex[indexList->indices[t * 3 + 1]];
            const Vector &c = tile->vertex[indexList->indices[t * 3 + 2]];
            const Vector n = planes[t].getNormal();
            // (n.z * dz + n.y * dy) + dx * n.x   -- the triangle is skipped when the segment does not run against the plane (side > 0 or NaN)
            const double side = r(r(r(static_cast<double>(n.z) * dirZ) + r(static_cast<double>(n.y) * dirY)) + r(static_cast<double>(dirX) * n.x));
            if (side > 0.0 || side != side)
                continue;
            if (!planes[t].findIntersection(start, end, hit))
                continue;
            if (!hit.inPolygon(a, b, c))
                continue;
            // squared distances start -> hit (extended) and start -> the stored point (the z difference of the stored point goes through a float)
            const double a0 = r(static_cast<double>(start.x) - hit.x), a1 = r(static_cast<double>(start.y) - hit.y), a2 = r(static_cast<double>(start.z) - hit.z);
            const double b0 = r(static_cast<double>(start.x) - result.point.x), b1 = r(static_cast<double>(start.y) - result.point.y);
            const double b2 = static_cast<double>(static_cast<float>(r(static_cast<double>(start.z) - result.point.z)));
            const double newSquared = r(r(r(a2 * a2) + r(a1 * a1)) + r(a0 * a0));
            const double oldSquared = r(r(r(b2 * b2) + r(b1 * b1)) + r(b0 * b0));
            if (oldSquared > newSquared)
            {
                result.point = hit;
                result.normal = n;
                found = true;
            }
        }
    }
    if (found)
    {
        const double c0 = r(static_cast<double>(start.x) - result.point.x), c1 = r(static_cast<double>(start.y) - result.point.y), c2 = r(static_cast<double>(start.z) - result.point.z);
        const double squared = r(r(r(c2 * c2) + r(c1 * c1)) + r(c0 * c0));
        result.distance = static_cast<float>(r(std::sqrt(squared)));
    }
    return found;
}

// Same x87 modelling as collide; the footprint tests are inclusive (the original skips a triangle only when the point lies
// strictly outside), the three edge tests accept <= 0.
bool ShaderSet::findTriangle(const Vector &start, const Vector &end, TerrainCollisionInfo &result) const
{
    if (m_primitives.empty())
        return false;

    const X87::Rounder r;
    auto f = [](double v) { return static_cast<float>(v); };
    auto d = [](float v) { return static_cast<double>(v); };

    Vector hit(0.0f, 0.0f, 0.0f);
    for (size_t i = 0; i < m_primitives.size(); ++i)
    {
        const Primitive *tile = m_primitives[i];
        if (tile->excluded)
            continue;
        const IndexList *indexList = tile->indexList;
        const Plane *planes = tile->planes->planes;
        const int triangles = indexList->count / 3;
        for (int t = 0; t < triangles; ++t)
        {
            const Vector &v0 = tile->vertex[indexList->indices[t * 3 + 0]];
            const Vector &v1 = tile->vertex[indexList->indices[t * 3 + 1]];
            const Vector &v2 = tile->vertex[indexList->indices[t * 3 + 2]];
            if (!planes[t].findIntersection(start, end, hit))
                continue;

            // bounding box of the x / z footprint (selection of existing floats, no arithmetic)
            const float minX = (v0.x < v1.x) ? v0.x : v1.x, minX2 = (minX < v2.x) ? minX : v2.x;
            const float minZ = (v0.z < v1.z) ? v0.z : v1.z, minZ2 = (minZ < v2.z) ? minZ : v2.z;
            const float maxX = (v1.x < v0.x) ? v0.x : v1.x, maxX2 = (v2.x < maxX) ? maxX : v2.x;
            const float maxZ = (v1.z < v0.z) ? v0.z : v1.z, maxZ2 = (v2.z < maxZ) ? maxZ : v2.z;
            // `test ah,1; jne` (x / z against the minimum) and `test ah,0x41; jp` (against the maximum) both skip on an
            // unordered compare, so the triangle is taken only when all four comparisons hold (a NaN start or bound rejects it)
            if (!(start.x >= minX2) || !(start.x <= maxX2) || !(start.z >= minZ2) || !(start.z <= maxZ2))
                continue;

            // edge 0 stays in extended precision (g0 = v0.z - v1.z, h = v1.x - v0.x, c0 = -(v0.z * h + g0 * v0.x))
            const double g0 = r(d(v0.z) - v1.z);
            const double h = r(d(v1.x) - v0.x);
            const double c0 = -r(r(d(v0.z) * h) + r(g0 * v0.x));
            // edges 1 and 2: the first two coefficients go through float stores, the third uses the extended difference of the second
            const float e0 = f(r(d(v1.z) - v2.z));
            const double e1x = r(d(v2.x) - v1.x);
            const float e1 = f(e1x);
            const float e2 = f(-r(r(e1x * v1.z) + r(d(e0) * v1.x)));
            const float f0 = f(r(d(v2.z) - v0.z));
            const double f1x = r(d(v0.x) - v2.x);
            const float f1 = f(f1x);
            const float f2 = f(-r(r(f1x * v2.z) + r(d(f0) * v2.x)));

            const double s0 = r(r(r(h * start.z) + r(d(start.x) * g0)) + c0);
            if (s0 > 0.0 || s0 != s0)
                continue;
            const double s1 = r(r(r(d(e1) * start.z) + r(d(start.x) * e0)) + e2);
            if (s1 > 0.0 || s1 != s1)
                continue;
            const double s2 = r(r(r(d(f1) * start.z) + r(d(start.x) * f0)) + f2);
            if (s2 > 0.0 || s2 != s2)
                continue;

            result.point = hit;
            result.normal = planes[t].getNormal();
            return true;
        }
    }
    return false;
}

void ShaderSet::getPolygonSoup(const float rect[4], IndexedTriangleList &soup) const
{
    for (size_t i = 0; i < m_primitives.size(); ++i)
    {
        const Primitive *tile = m_primitives[i];
        if (tile->excluded)
            continue;
        // the first three tests skip only on an ordered result (`test ah,5; jnp` / `test ah,0x41; je`), the last one
        // (`test ah,0x41 ; jp`) also skips when unordered: a NaN in rect[0], rect[2] or rect[3] does not reject the tile, a NaN in rect[1] does
        if (rect[2] < tile->rect[0] || rect[0] > tile->rect[2] || rect[3] < tile->rect[1] || !(rect[1] <= tile->rect[3]))
            continue;
        std::vector<Vector> &vertices = soup.getVertices();
        const int base = static_cast<int>(vertices.size());
        for (int v = 0; v < 9; ++v)
            vertices.push_back(tile->vertex[v]);
        std::vector<int32_t> &indices = soup.getIndices();
        const IndexList *indexList = tile->indexList;
        for (int k = 0; k < indexList->count; ++k)
            indices.push_back(static_cast<int32_t>(static_cast<uint16_t>(indexList->indices[k])) + base);
    }
}

// The four rectangle bounds are float stores of position +- radius; the blob coordinates are float values (not integers)
// (vertex - position) * (1 / radius) + 0.5 with the products in extended precision and one store to float.
void ShaderSet::renderShadowBlob(const Vector &position, float radius, ShadowBlobFunction function) const
{
    if (radius < 0.25f)
        return;
    const X87::Rounder r;
    const float inverse = static_cast<float>(r(1.0 / static_cast<double>(radius)));
    const float zHigh = radius + position.z;
    const float xHigh = radius + position.x;
    const float zLow = position.z - radius;
    const float xLow = position.x - radius;
    for (size_t i = 0; i < m_primitives.size(); ++i)
    {
        const Primitive *tile = m_primitives[i];
        if (tile->excluded)
            continue;
        // as in getPolygonSoup only the last test (`test ah,0x41; jp`) also skips on an unordered compare, so a NaN
        // z or radius renders nothing while a NaN x renders every tile in the z range
        if (xHigh < tile->rect[0] || xLow > tile->rect[2] || zHigh < tile->rect[1] || !(zLow <= tile->rect[3]))
            continue;
        const IndexList *indexList = tile->indexList;
        for (int k = 0; k < indexList->count; ++k)
        {
            const Vector *vertex = &tile->vertex[static_cast<uint16_t>(indexList->indices[k])];
            const float v = static_cast<float>(r(r(r(static_cast<double>(vertex->z) - position.z) * inverse) + 0.5));
            const float u = static_cast<float>(r(r(r(static_cast<double>(vertex->x) - position.x) * inverse) + 0.5));
            function(vertex, u, v);
        }
    }
}
