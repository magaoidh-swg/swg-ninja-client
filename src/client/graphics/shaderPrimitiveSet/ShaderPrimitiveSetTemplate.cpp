// ShaderPrimitiveSetTemplate.cpp -- see ShaderPrimitiveSetTemplate.h.
#include "ShaderPrimitiveSetTemplate.h"

#include "ClientObjectIff.h"
#include "ExitChain.h"
#include "ConfigFile.h"
#include "Fatal.h"
#include "Iff.h"
#include "IndexedTriangleList.h"
#include "MemoryManager.h"
#include "Plane.h"
#include "PositionVertexIndexer.h"
#include "Shader.h"
#include "ShaderPrimitiveSet.h"
#include "ShaderTemplateList.h"
#include "TriangleTests.h"
#include "X87Precision.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/StaticVertexBuffer.h"

#include <cmath>
#include <cstring>

namespace
{
    typedef ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate LSPT;

    const Tag TAG_SPS_ = TAG_STR("SPS ");
    const Tag TAG_0000 = TAG(0, 0, 0, 0);
    const Tag TAG_0001 = TAG(0, 0, 0, 1);
    const Tag TAG_CNT_ = TAG_STR("CNT ");
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_INDX = TAG(I, N, D, X);
    const Tag TAG_SIDX = TAG(S, I, D, X);

    // 73 / 74 / 75 (BSS, zero until written)
    bool s_createCollisionDataForNonCollidablePrimitives = false;
    bool s_ignoreCollideParameters = false;
    bool s_collisionStatisticsEnabled = false;
    bool s_createFloorTriangles = false;
    bool s_installed = false;

    // sinf(PI * 1/6) -- minimum normal.y of a triangle that counts as floor (static initialiser:
    // FLD (PI); FMUL (0.16666667f); FSIN; FSTP float)
    float floorNormalThreshold()
    {
        static const float value = static_cast<float>(std::sin(static_cast<double>(3.1415927f * 0.16666667f)));
        return value;
    }

    // the draw function of each primitive type (enum order)
    LSPT::DrawFunction const s_drawFunctions[LSPT::PT_COUNT] =
    {
        static_cast<void (*)()>(&Graphics::drawPointList),
        static_cast<void (*)()>(&Graphics::drawLineList),
        static_cast<void (*)()>(&Graphics::drawLineStrip),
        static_cast<void (*)()>(&Graphics::drawTriangleList),
        static_cast<void (*)()>(&Graphics::drawTriangleStrip),
        static_cast<void (*)()>(&Graphics::drawTriangleFan),
        static_cast<void (*)()>(&Graphics::drawIndexedPointList),
        static_cast<void (*)()>(&Graphics::drawIndexedLineList),
        static_cast<void (*)()>(&Graphics::drawIndexedLineStrip),
        static_cast<void (*)()>(&Graphics::drawIndexedTriangleList),
        static_cast<void (*)()>(&Graphics::drawIndexedTriangleStrip),
        static_cast<void (*)()>(&Graphics::drawIndexedTriangleFan),
    };

    // The original's MemoryManager small-block sizing is not reproduced: std::vector owns its storage.

    // triangle normal of the collision data: the cross product of (p1 - p0) and (p0 - p2), approximately normalised.  The collision normals are
    // this normal scaled by 100; the floor test uses the unscaled normal.  Operand order as in the original.
    // The original is x87 code: the differences are stored to floats, the products and the difference of the products stay in registers (rounded to the
    // precision control: X87Precision.h) and only the cross product components are stored.
    Vector triangleNormal(const Vector &p0, const Vector &p1, const Vector &p2)
    {
        const X87::Rounder rd;
        const float a_x = p0.x - p2.x;
        const float a_y = p0.y - p2.y;
        const float a_z = p0.z - p2.z;
        const float b_x = p1.x - p0.x;
        const float b_y = p1.y - p0.y;
        const float b_z = p1.z - p0.z;
        Vector n(static_cast<float>(rd(rd(static_cast<double>(a_y) * b_z) - rd(static_cast<double>(a_z) * b_y))),
                 static_cast<float>(rd(rd(static_cast<double>(a_z) * b_x) - rd(static_cast<double>(a_x) * b_z))),
                 static_cast<float>(rd(rd(static_cast<double>(a_x) * b_y) - rd(static_cast<double>(a_y) * b_x))));
        n.approximateNormalize();
        return n;
    }

    // slot 2 of the collision data: indices of all triangles that point up ("floor triangles")
    bool isFloorTriangle(const Vector &p0, const Vector &p1, const Vector &p2)
    {
        const Vector n = triangleNormal(p0, p1, p2);
        return floorNormalThreshold() < n.y;
    }

    // Both collide() bodies test one triangle the same way; returns true when `result` was updated.  The original's x87 evaluation order and
    // store points are kept: the dot product
    // (dz*nz + dy*ny) + dx*nx and the plane distance -((ny*p.y + nz*p.z) + nx*p.x) are sums of products held in registers (rounded to the precision
    // control), the plane distance is stored as a float, the squared distances (hz^2 + hy^2) + hx^2 < (fz^2 + fx^2) + fy^2 are compared in registers.
    bool collideTriangle(const Vector &start, const Vector &delta, const Vector &normalScaled, const Vector &p0, const Vector &p1, const Vector &p2,
                         CollisionInfo &result)
    {
        const X87::Rounder rd;
        const double dot = rd(rd(rd(static_cast<double>(delta.z) * normalScaled.z) + rd(static_cast<double>(delta.y) * normalScaled.y)) + rd(static_cast<double>(delta.x) * normalScaled.x));
        if (dot < 0.0)
        {
            const float d = static_cast<float>(-rd(rd(rd(static_cast<double>(normalScaled.y) * p0.y) + rd(static_cast<double>(normalScaled.z) * p0.z)) + rd(static_cast<double>(normalScaled.x) * p0.x)));
            const Plane plane(normalScaled, d);
            Vector hit;
            if (plane.findIntersection(start, result.m_point, hit))
            {
                const double fx = rd(static_cast<double>(start.x) - result.m_point.x);
                const double fy = rd(static_cast<double>(start.y) - result.m_point.y);
                const float fz = start.z - result.m_point.z;                                                    // stored
                const double hx = rd(static_cast<double>(start.x) - hit.x);
                const double hy = rd(static_cast<double>(start.y) - hit.y);
                const double hz = rd(static_cast<double>(start.z) - hit.z);
                const double nearer = rd(rd(rd(hz * hz) + rd(hy * hy)) + rd(hx * hx));
                const double current = rd(rd(rd(static_cast<double>(fz) * fz) + rd(fx * fx)) + rd(fy * fy));
                if (nearer < current && Intersect3d::pointInTriangle(hit, p0, p1, p2))
                {
                    Vector normal = normalScaled;
                    normal.normalize();
                    result.m_point = hit;
                    result.m_normal = normal;
                    return true;
                }
            }
        }
        return false;
    }
}

// =================================================================================================================================
// CollisionData
// =================================================================================================================================

ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::CollisionData::CollisionData(IndexedTriangleList *indexedTriangleList)
: m_floorTriangles(nullptr), m_indexedTriangleList(indexedTriangleList), m_extent()
{
    AxialBox box;
    box.add(indexedTriangleList->getVertices());
    m_extent.setBox(box);
}

ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::CollisionData::~CollisionData()
{
    delete m_indexedTriangleList;
    if (m_floorTriangles)
        delete m_floorTriangles;
}

// calls slot 2 (builds the list on first use) and returns the member
const std::vector<uint16_t> *ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::CollisionData::getFloorTriangles() const
{
    createFloorTriangles();
    return m_floorTriangles;
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::CollisionData::deleteFloorTriangles()
{
    if (m_floorTriangles)
    {
        delete m_floorTriangles;
        m_floorTriangles = nullptr;
    }
}

// =================================================================================================================================
// SimpleCollisionData
// =================================================================================================================================

ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::SimpleCollisionData::SimpleCollisionData(IndexedTriangleList *indexedTriangleList)
: CollisionData(indexedTriangleList), m_normals(nullptr)
{
    const std::vector<Vector> &vertices = indexedTriangleList->getVertices();
    const std::vector<int32_t> &indices = indexedTriangleList->getIndices();
    const int numberOfTriangles = static_cast<int>(indices.size() / 3);
    m_normals = new Vector[static_cast<size_t>(numberOfTriangles)];
    for (int i = 0; i < numberOfTriangles; ++i)
    {
        // the original reads the low 16 bits of each int32 index (ushort * stepping 6 per triangle)
        const Vector &p1 = vertices[static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 1])];
        const Vector &p0 = vertices[static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 0])];
        const Vector &p2 = vertices[static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 2])];
        const Vector n = triangleNormal(p0, p1, p2);
        m_normals[i] = Vector(n.x * 100.0f, n.y * 100.0f, n.z * 100.0f);
    }
}

ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::SimpleCollisionData::~SimpleCollisionData()
{
    delete[] m_normals;
}

bool ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::SimpleCollisionData::collide(const Vector &start, const Vector &end, CollisionInfo &result) const
{
    result.m_point = end;
    bool hit = false;
    if (m_extent.intersect(start, result.m_point))
    {
        const std::vector<Vector> &vertices = m_indexedTriangleList->getVertices();
        const std::vector<int32_t> &indices = m_indexedTriangleList->getIndices();
        const int numberOfTriangles = static_cast<int>(indices.size() / 3);
        const Vector delta(end.x - start.x, end.y - start.y, end.z - start.z);
        for (int i = 0; i < numberOfTriangles; ++i)
        {
            const Vector &p0 = vertices[static_cast<size_t>(indices[static_cast<size_t>(i) * 3 + 0])];
            const Vector &p1 = vertices[static_cast<size_t>(indices[static_cast<size_t>(i) * 3 + 1])];
            const Vector &p2 = vertices[static_cast<size_t>(indices[static_cast<size_t>(i) * 3 + 2])];
            if (collideTriangle(start, delta, m_normals[i], p0, p1, p2, result))
                hit = true;
        }
    }
    return hit;
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::SimpleCollisionData::createFloorTriangles() const
{
    if (m_floorTriangles || !s_createFloorTriangles)
        return;
    const std::vector<Vector> &vertices = m_indexedTriangleList->getVertices();
    const std::vector<int32_t> &indices = m_indexedTriangleList->getIndices();
    const int numberOfTriangles = static_cast<int>(indices.size() / 3);
    std::vector<uint16_t> floor;
    for (int i = 0; i < numberOfTriangles; ++i)
    {
        const uint16_t i0 = static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 0]);
        const uint16_t i1 = static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 1]);
        const uint16_t i2 = static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 2]);
        if (isFloorTriangle(vertices[i0], vertices[i1], vertices[i2]))
        {
            floor.push_back(i0);
            floor.push_back(i1);
            floor.push_back(i2);
        }
    }
    m_floorTriangles = new std::vector<uint16_t>(floor);
}

// =================================================================================================================================
// BucketedCollisionData
// =================================================================================================================================

// octant of `point` relative to `center`
int ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::BucketedCollisionData::getBucket(const Vector &center, const Vector &point)
{
    const bool below = point.z < center.z;
    if (center.x <= point.x)
    {
        if (center.y <= point.y)
            return below ? 3 : 0;
        return below ? 7 : 4;
    }
    if (center.y <= point.y)
        return below ? 2 : 1;
    return below ? 6 : 5;
}

// the octant all three vertices are in, else the shared bucket 8
int ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::BucketedCollisionData::getBucket(const Vector &center, const Vector &v0, const Vector &v1, const Vector &v2)
{
    const int b0 = getBucket(center, v0);
    const int b1 = getBucket(center, v1);
    if (b0 == b1 && b1 == getBucket(center, v2))
        return b0;
    return 8;
}

ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::BucketedCollisionData::BucketedCollisionData(IndexedTriangleList *indexedTriangleList)
: CollisionData(indexedTriangleList)
{
    for (int i = 0; i < NUMBER_OF_BUCKETS; ++i)
    {
        m_bucketIndices[i] = nullptr;
        m_bucketNormals[i] = nullptr;
    }

    const Vector center = m_extent.getSphere().getCenter();
    const std::vector<Vector> &vertices = indexedTriangleList->getVertices();
    const std::vector<int32_t> &indices = indexedTriangleList->getIndices();
    const int numberOfTriangles = static_cast<int>(indices.size() / 3);

    std::vector<uint16_t> bucketIndexLists[NUMBER_OF_BUCKETS];     // static scratch in the original
    std::vector<Vector>   bucketNormalLists[NUMBER_OF_BUCKETS];

    for (int i = 0; i < numberOfTriangles; ++i)
    {
        const uint16_t i0 = static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 0]);
        const uint16_t i1 = static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 1]);
        const uint16_t i2 = static_cast<uint16_t>(indices[static_cast<size_t>(i) * 3 + 2]);
        const Vector &p0 = vertices[i0];
        const Vector &p1 = vertices[i1];
        const Vector &p2 = vertices[i2];

        Vector n = triangleNormal(p0, p1, p2);
        n = Vector(n.x * 100.0f, n.y * 100.0f, n.z * 100.0f);

        const int bucket = getBucket(center, p0, p1, p2);
        bucketIndexLists[bucket].push_back(i0);
        bucketIndexLists[bucket].push_back(i1);
        bucketIndexLists[bucket].push_back(i2);
        bucketNormalLists[bucket].push_back(n);
        m_bucketExtents[bucket].updateMinAndMax(p0);
        m_bucketExtents[bucket].updateMinAndMax(p1);
        m_bucketExtents[bucket].updateMinAndMax(p2);
    }

    for (int bucket = 0; bucket < NUMBER_OF_BUCKETS; ++bucket)
    {
        if (bucketIndexLists[bucket].empty())
            continue;
        m_bucketExtents[bucket].calculateCenterAndRadius();
        m_bucketIndices[bucket] = new std::vector<uint16_t>(bucketIndexLists[bucket]);
        m_bucketNormals[bucket] = new Vector[bucketNormalLists[bucket].size()];
        std::memcpy(m_bucketNormals[bucket], bucketNormalLists[bucket].data(), bucketNormalLists[bucket].size() * sizeof(Vector));
    }

    // the triangle list's own indices are no longer needed (they live in the buckets): swapped with an empty vector
    std::vector<int32_t> empty;
    indexedTriangleList->getIndices().swap(empty);
}

ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::BucketedCollisionData::~BucketedCollisionData()
{
    for (int i = 0; i < NUMBER_OF_BUCKETS; ++i)
    {
        delete m_bucketIndices[i];
        delete[] m_bucketNormals[i];
    }
}

bool ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::BucketedCollisionData::collide(const Vector &start, const Vector &end, CollisionInfo &result) const
{
    result.m_point = end;
    bool hit = false;
    if (m_extent.intersect(start, result.m_point))
    {
        const std::vector<Vector> &vertices = m_indexedTriangleList->getVertices();
        const Vector delta(end.x - start.x, end.y - start.y, end.z - start.z);
        for (int bucket = 0; bucket < NUMBER_OF_BUCKETS; ++bucket)
        {
            if (m_bucketIndices[bucket] && m_bucketExtents[bucket].intersect(start, result.m_point))
            {
                const std::vector<uint16_t> &list = *m_bucketIndices[bucket];
                const int numberOfTriangles = static_cast<int>(list.size() / 3);
                for (int i = 0; i < numberOfTriangles; ++i)
                {
                    const Vector &p0 = vertices[list[static_cast<size_t>(i) * 3 + 0]];
                    const Vector &p1 = vertices[list[static_cast<size_t>(i) * 3 + 1]];
                    const Vector &p2 = vertices[list[static_cast<size_t>(i) * 3 + 2]];
                    if (collideTriangle(start, delta, m_bucketNormals[bucket][i], p0, p1, p2, result))
                        hit = true;
                }
            }
        }
    }
    return hit;
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::BucketedCollisionData::createFloorTriangles() const
{
    if (m_floorTriangles || !s_createFloorTriangles)
        return;
    const std::vector<Vector> &vertices = m_indexedTriangleList->getVertices();
    std::vector<uint16_t> floor;
    for (int bucket = 0; bucket < NUMBER_OF_BUCKETS; ++bucket)
    {
        if (!m_bucketIndices[bucket])
            continue;
        const std::vector<uint16_t> &list = *m_bucketIndices[bucket];
        const int numberOfTriangles = static_cast<int>(list.size() / 3);
        for (int i = 0; i < numberOfTriangles; ++i)
        {
            const uint16_t i0 = list[static_cast<size_t>(i) * 3 + 0];
            const uint16_t i1 = list[static_cast<size_t>(i) * 3 + 1];
            const uint16_t i2 = list[static_cast<size_t>(i) * 3 + 2];
            if (isFloorTriangle(vertices[i0], vertices[i1], vertices[i2]))
            {
                floor.push_back(i0);
                floor.push_back(i1);
                floor.push_back(i2);
            }
        }
    }
    m_floorTriangles = new std::vector<uint16_t>(floor);
}

// =================================================================================================================================
// LocalShaderPrimitiveTemplate
// =================================================================================================================================

// the name parameter is accepted and ignored, as in the original
ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::LocalShaderPrimitiveTemplate(const char *, const ShaderTemplate *shaderTemplate)
: m_shaderTemplate(shaderTemplate), m_vertexBuffer(nullptr), m_indexBuffer(nullptr), m_sortedIndexBuffers(nullptr), m_drawFunction(nullptr),
  m_collisionData(nullptr), m_primitiveType(PT_pointList)
{
    m_shaderTemplate->fetch();
}

ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::~LocalShaderPrimitiveTemplate()
{
    m_shaderTemplate->release();
    delete m_vertexBuffer;
    delete m_indexBuffer;
    if (m_sortedIndexBuffers)
    {
        for (size_t i = 0; i < m_sortedIndexBuffers->size(); ++i)
            delete (*m_sortedIndexBuffers)[i].indexBuffer;
        delete m_sortedIndexBuffers;
    }
    delete m_collisionData;
}

namespace
{
    // reads an index list: int32 indices truncated to 16 bit, or 16 bit indices when sixteenBit is set
    StaticIndexBuffer *createIndexBuffer(Iff &iff, bool sixteenBit)
    {
        const int count = iff.read_int32();
        StaticIndexBuffer *indexBuffer = new StaticIndexBuffer(count);
        indexBuffer->lock();
        Index *data = indexBuffer->begin();
        for (int i = 0; i < count; ++i)
            data[i] = sixteenBit ? static_cast<Index>(iff.read_uint16()) : static_cast<Index>(iff.read_int32());
        indexBuffer->unlock();
        return indexBuffer;
    }

    LSPT::PrimitiveType primitiveTypeFromInt(int type)
    {
        if (type < 0 || type >= LSPT::PT_COUNT)
            Fatal("ShaderPrimitiveSetTemplate: invalid primitive type %d", type);   // the original indexes its table unchecked
        return static_cast<LSPT::PrimitiveType>(type);
    }
}

// the old, untagged primitive form (SPS 0000):  FORM <any> { INFO {int32 type}, VTXA, [INDX {int32 indices to the end of the chunk}] }
void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::loadOld(Iff &iff)
{
    ClientObjectIff::requireAnyForm(iff);
    ClientObjectIff::requireChunk(iff, TAG_INFO);
    m_primitiveType = primitiveTypeFromInt(iff.read_int32());
    m_drawFunction = s_drawFunctions[m_primitiveType];
    iff.exitChunk();

    m_vertexBuffer = new StaticVertexBuffer(iff);

    if (m_primitiveType > PT_triangleFan && m_primitiveType <= PT_indexedTriangleFan)   // 5 < type < 12
    {
        ClientObjectIff::requireChunk(iff, TAG_INDX);
        const int count = static_cast<int>(iff.getChunkLengthLeft() / 4);       // bytes left / 4
        m_indexBuffer = new StaticIndexBuffer(count);
        m_indexBuffer->lock();
        Index *data = m_indexBuffer->begin();
        for (int i = 0; i < count; ++i)
            data[i] = static_cast<Index>(iff.read_int32());
        m_indexBuffer->unlock();
        iff.exitChunk();
    }
    iff.exitForm();
    createCollisionData();
}

// shared body of load_0000 / load_0001 (they differ only in the width of the stored indices)
void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::loadCommon(Iff &iff, bool sixteenBitIndices)
{
    ClientObjectIff::requireChunk(iff, TAG_INFO);
    m_primitiveType = primitiveTypeFromInt(iff.read_int32());
    m_drawFunction = s_drawFunctions[m_primitiveType];
    const bool hasIndices = iff.read_uint8() != 0;
    const bool hasSortedIndices = iff.read_uint8() != 0;
    iff.exitChunk();

    m_vertexBuffer = new StaticVertexBuffer(iff);

    if (hasIndices)
    {
        ClientObjectIff::requireChunk(iff, TAG_INDX);
        m_indexBuffer = createIndexBuffer(iff, sixteenBitIndices);
        iff.exitChunk();
    }

    if (hasSortedIndices)
    {
        if (MemoryManager::getLimit() < 0x101)                     // the limit WinMain set; 2047 when unset
        {
            ClientObjectIff::requireChunk(iff, TAG_SIDX);            // low memory: the sorted index buffers are skipped
        }
        else
        {
            m_sortedIndexBuffers = new std::vector<SortedIndexBuffer>;
            ClientObjectIff::requireChunk(iff, TAG_SIDX);
            const int count = iff.read_int32();
            for (int i = 0; i < count; ++i)
            {
                SortedIndexBuffer sorted;
                sorted.direction = ClientObjectIff::readVector(iff);
                sorted.indexBuffer = createIndexBuffer(iff, sixteenBitIndices);
                m_sortedIndexBuffers->push_back(sorted);
            }
        }
        iff.exitChunk();
    }
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::load_0000(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0000);
    loadCommon(iff, false);
    iff.exitForm();
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::load_0001(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0001);
    loadCommon(iff, true);
    iff.exitForm();
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::load(Iff &iff)
{
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else
        Fatal("ShaderPrimitiveSetTemplate: unsupported primitive version %s", ClientObjectIff::tagName(version).c_str());   // retail formats the location and continues (then crashes in createCollisionData)
    createCollisionData();
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::createCollisionData()
{
    if (!m_indexBuffer || m_indexBuffer->getNumberOfIndices() == 0 || !m_vertexBuffer)
        return;                                                       // retail dereferences a NULL index buffer for non-indexed primitives

    if (!s_createCollisionDataForNonCollidablePrimitives && !m_shaderTemplate->isCollidable() && !m_shaderTemplate->isOpaqueSolid())
        return;

    m_vertexBuffer->lockReadOnly();
    m_indexBuffer->lockReadOnly();

    const Index *indexData = m_indexBuffer->beginReadOnly();
    const int numberOfIndices = m_indexBuffer->getNumberOfIndices();
    const VertexBufferReadIterator vertexBegin = m_vertexBuffer->beginReadOnly();

    PositionVertexIndexer indexer;
    std::vector<int32_t> uniqueIndices;
    uniqueIndices.reserve(static_cast<size_t>(numberOfIndices));
    for (int i = 0; i < numberOfIndices; ++i)
    {
        const VertexBufferReadIterator v = vertexBegin + static_cast<int>(indexData[i]);
        const Vector position = v.getPosition();
        uniqueIndices.push_back(static_cast<int32_t>(indexer.addVertex(position)));
    }

    IndexedTriangleList *triangleList = new IndexedTriangleList;
    PositionVertexIndexer::VectorVector *uniqueVertices = indexer.releaseVertices();
    triangleList->getVertices().swap(*uniqueVertices);
    delete uniqueVertices;
    triangleList->getIndices().assign(uniqueIndices.begin(), uniqueIndices.end());

    m_vertexBuffer->unlock();
    m_indexBuffer->unlock();

    if (triangleList->getIndices().size() / 3 < 0x41)
        m_collisionData = new SimpleCollisionData(triangleList);
    else
        m_collisionData = new BucketedCollisionData(triangleList);
}

int ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::getVertexBufferSortKey() const
{
    return m_vertexBuffer->getSortKey();
}

// binds the vertex buffer and either the plain index buffer or, for sorted primitives, the sorted copy that best faces the viewer
void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::prepareToDraw(const Transform &appearanceToWorld) const
{
    Graphics::setVertexBuffer(*m_vertexBuffer);
    const std::vector<SortedIndexBuffer> *sorted = m_sortedIndexBuffers;
    if (!sorted)
    {
        if (m_indexBuffer)
            Graphics::setIndexBuffer(*m_indexBuffer);
        return;
    }

    // The original's x87 evaluation order is kept: the camera offset stays in registers,
    // every product / sum is rounded to the precision control (X87Precision.h), lx / ly / lz and the best value are stored as floats
    const X87::Rounder rd;
    const Vector &camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
    const float (*m)[4] = appearanceToWorld.matrix;
    const double dx = rd(static_cast<double>(camera.x) - m[0][3]);
    const double dy = rd(static_cast<double>(camera.y) - m[1][3]);
    const double dz = rd(static_cast<double>(camera.z) - m[2][3]);
    // the camera offset in appearance space: multiplication by the transposed rotation
    const float lx = static_cast<float>(rd(rd(rd(dz * m[2][0]) + rd(dy * m[1][0])) + rd(dx * m[0][0])));
    const float ly = static_cast<float>(rd(rd(rd(dz * m[2][1]) + rd(dy * m[1][1])) + rd(dx * m[0][1])));
    const float lz = static_cast<float>(rd(rd(rd(dz * m[2][2]) + rd(dy * m[1][2])) + rd(dx * m[0][2])));
    const auto facing = [&](const Vector &d) { return rd(rd(rd(static_cast<double>(lz) * d.z) + rd(static_cast<double>(ly) * d.y)) + rd(static_cast<double>(lx) * d.x)); };

    size_t best = 0;
    float bestValue = static_cast<float>(facing((*sorted)[0].direction));
    for (size_t i = 1; i < sorted->size(); ++i)
    {
        const double value = facing((*sorted)[i].direction);
        if (value < bestValue)                                       // fcom / test ah,5: an unordered compare keeps the current one
        {
            best = i;
            bestValue = static_cast<float>(value);
        }
    }
    Graphics::setIndexBuffer(*(*sorted)[best].indexBuffer);
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const
{
    const int vertices = m_vertexBuffer->getNumberOfVertices();
    numberOfVertices += vertices;
    switch (m_primitiveType)
    {
        case PT_triangleList:           numberOfTriangles += vertices / 3; break;
        case PT_triangleStrip:
        case PT_triangleFan:            numberOfTriangles += vertices - 2; break;
        case PT_indexedTriangleList:    numberOfTriangles += m_indexBuffer->getNumberOfIndices() / 3; break;
        case PT_indexedTriangleStrip:
        case PT_indexedTriangleFan:     numberOfTriangles += m_indexBuffer->getNumberOfIndices() - 2; break;
        default: break;
    }
    complexity = static_cast<float>(vertices) + complexity;
}

bool ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::collide(const Vector &start, const Vector &end, const CollideParameters &collideParameters, CollisionInfo &result) const
{
    (void)end;   // `end` has been copied into result.m_point by the caller (ShaderPrimitiveSet::collide)
    if (!m_collisionData)
        return false;
    if (!s_ignoreCollideParameters)
    {
        const bool opaque = m_shaderTemplate->isOpaqueSolid();
        const bool collidable = m_shaderTemplate->isCollidable();
        if (!collideParameters.typeMatches(collidable, opaque))
            return false;
    }
    return m_collisionData->collide(start, result.m_point, result);
}

void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::setCollisionStatisticsEnabled(bool enabled) { s_collisionStatisticsEnabled = enabled; }
void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::setIgnoreCollideParameters(bool ignore) { s_ignoreCollideParameters = ignore; }
void ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::setCreateFloorTriangles(bool create) { s_createFloorTriangles = create; }

// =================================================================================================================================
// ShaderPrimitiveSetTemplate
// =================================================================================================================================

// The two DebugFlags registrations of the original (reportCollision / logCollisionSplit) are not made here.
void ShaderPrimitiveSetTemplate::install(const ConfigFile &config)
{
    s_createCollisionDataForNonCollidablePrimitives =
        config.getKeyBool("ClientGraphics/ShaderPrimitiveSetTemplate", "createCollisionDataForNonCollidablePrimitives", 0, false);
    if (!s_installed)
    {
        s_installed = true;
        ExitChain::add(&ShaderPrimitiveSetTemplate::remove, "ShaderPrimitiveSetTemplateNamespace::remove");
    }
}

void ShaderPrimitiveSetTemplate::remove()
{
    s_installed = false;
}

ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::DrawFunction ShaderPrimitiveSetTemplate::getDrawFunction(int primitiveType)
{
    return s_drawFunctions[primitiveTypeFromInt(primitiveType)];
}

bool ShaderPrimitiveSetTemplate::getCreateCollisionDataForNonCollidablePrimitives()
{
    return s_createCollisionDataForNonCollidablePrimitives;
}

ShaderPrimitiveSetTemplate::ShaderPrimitiveSetTemplate(const char *name, Iff &iff)
: m_localShaderPrimitiveTemplates(new std::vector<LocalShaderPrimitiveTemplate *>)
{
    load(name, iff);
}

ShaderPrimitiveSetTemplate::~ShaderPrimitiveSetTemplate()
{
    for (size_t i = 0; i < m_localShaderPrimitiveTemplates->size(); ++i)
        delete (*m_localShaderPrimitiveTemplates)[i];
    delete m_localShaderPrimitiveTemplates;
}

// anything but FORM 'SPS ' is ignored (retail only formats the location text and returns)
void ShaderPrimitiveSetTemplate::load(const char *name, Iff &iff)
{
    if (iff.atEndOfForm() || iff.getCurrentName() != TAG_SPS_)
        return;
    ClientObjectIff::requireForm(iff, TAG_SPS_);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(name, iff);
    else if (version == TAG_0001)
        load_0001(name, iff);
    // any other version: nothing is loaded (retail: Iff::formatLocation only)
    iff.exitForm();
}

// CNT {int32 shaders}, per shader FORM <any> { <shader template>, INFO {int32 primitives}, primitives }
void ShaderPrimitiveSetTemplate::load_0000(const char *name, Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0000);
    ClientObjectIff::requireChunk(iff, TAG_CNT_);
    int shaderCount = iff.read_int32();
    iff.exitChunk();
    for (; shaderCount > 0; --shaderCount)
    {
        ClientObjectIff::requireAnyForm(iff);
        const ShaderTemplate *shaderTemplate = ShaderTemplateList::fetch(iff);
        ClientObjectIff::requireChunk(iff, TAG_INFO);
        int primitiveCount = iff.read_int32();
        iff.exitChunk();
        for (; primitiveCount > 0; --primitiveCount)
        {
            LocalShaderPrimitiveTemplate *primitive = new LocalShaderPrimitiveTemplate(name, shaderTemplate);
            primitive->loadOld(iff);
            m_localShaderPrimitiveTemplates->push_back(primitive);
        }
        shaderTemplate->release();
        iff.exitForm();
    }
    iff.exitForm();
}

void ShaderPrimitiveSetTemplate::load_0001(const char *name, Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0001);
    ClientObjectIff::requireChunk(iff, TAG_CNT_);
    int shaderCount = iff.read_int32();
    iff.exitChunk();
    for (; shaderCount > 0; --shaderCount)
    {
        ClientObjectIff::requireAnyForm(iff);
        const ShaderTemplate *shaderTemplate = ShaderTemplateList::fetch(iff);
        ClientObjectIff::requireChunk(iff, TAG_INFO);
        int primitiveCount = iff.read_int32();
        iff.exitChunk();
        for (; primitiveCount > 0; --primitiveCount)
        {
            LocalShaderPrimitiveTemplate *primitive = new LocalShaderPrimitiveTemplate(name, shaderTemplate);
            primitive->load(iff);
            m_localShaderPrimitiveTemplates->push_back(primitive);
        }
        shaderTemplate->release();
        iff.exitForm();
    }
    iff.exitForm();
}

int ShaderPrimitiveSetTemplate::getNumberOfLocalShaderPrimitiveTemplates() const
{
    return static_cast<int>(m_localShaderPrimitiveTemplates->size());
}

const ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate *ShaderPrimitiveSetTemplate::getLocalShaderPrimitiveTemplate(int index) const
{
    return (*m_localShaderPrimitiveTemplates)[static_cast<size_t>(index)];
}

ShaderPrimitiveSet *ShaderPrimitiveSetTemplate::createShaderPrimitiveSet(const Appearance *appearance) const
{
    return new ShaderPrimitiveSet(appearance, this);
}
