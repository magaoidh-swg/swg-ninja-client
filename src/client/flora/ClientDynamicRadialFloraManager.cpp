// see ClientDynamicRadialFloraManager.h.
#include "ClientDynamicRadialFloraManager.h"

#include "Camera.h"
#include "ConfigClientTerrain.h"
#include "DynamicVertexBuffer.h"
#include "ExitChain.h"
#include "FileName.h"
#include "Graphics.h"
#include "IndexBuffers.h"
#include "MathCommon.h"
#include "Object.h"
#include "Random.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "Sphere.h"
#include "Terrain.h"
#include "Transform.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const unsigned TAG_WABV = 0x57414256;           // 'WABV' (0x57414256): flora above the water
    const unsigned TAG_WBLW = 0x57424c57;           // 'WBLW': flora below the water
    // 2 pi is SharedMath::PI_TIMES_2 (the client reads its own copy of the float)
    const int kSliceSize = 500;                     // quads per primitive (the shared index buffer holds 500 * 6 indices)

    StaticIndexBuffer *s_indexBuffer = nullptr;

    // The vertex of the flora quads: format 0x110d (position, normal, colour 0, one 2D texture set), 36 bytes
    struct FloraVertex
    {
        Vector     pos;
        Vector     norm;
        PackedArgb col0;
        float      tc0[2];
    };
    SWG_PORTABLE_LAYOUT(sizeof(FloraVertex) == 36, "flora vertex is 36 bytes");

    // -----------------------------------------------------------------------------------------------------------------------------
    // The STLport (SGI) introsort over (depth, node) pairs with the comparator "depth greater than depth" (back to front), transcribed
    // from sort, __introsort_loop, __final_insertion_sort, __median,
    // __unguarded_partition, partial_sort, sort_heap, make_heap and adjust_heap
    // copies.
    // -----------------------------------------------------------------------------------------------------------------------------
    struct Entry
    {
        float                                              depth;
        const ClientDynamicRadialFloraManager::DynamicRadialNode *node;
    };

    inline bool comp(const Entry &a, const Entry &b) { return a.depth > b.depth; }

    const int kThreshold = 16;

    const Entry *medianOf(const Entry *a, const Entry *b, const Entry *c)
    {
        if (a->depth <= b->depth)
        {
            if (c->depth < a->depth)
                return a;
            if (c->depth < b->depth)
                return c;
        }
        else if (b->depth <= c->depth)
        {
            if (a->depth <= c->depth)
                return a;
            return c;
        }
        return b;
    }

    Entry *unguardedPartition(Entry *first, Entry *last, float pivot)
    {
        for (;;)
        {
            while (pivot < first->depth)
                ++first;
            --last;
            while (last->depth < pivot)
                --last;
            if (!(first < last))
                return first;
            std::swap(*first, *last);
            ++first;
        }
    }

    void adjustHeap(Entry *first, int holeIndex, int len, Entry value)
    {
        const int topIndex = holeIndex;
        int secondChild = 2 * holeIndex + 2;
        while (secondChild < len)
        {
            if (first[secondChild - 1].depth < first[secondChild].depth)
                --secondChild;
            first[holeIndex] = first[secondChild];
            holeIndex = secondChild;
            secondChild = 2 * (secondChild + 1);
        }
        if (secondChild == len)
        {
            first[holeIndex] = first[secondChild - 1];
            holeIndex = secondChild - 1;
        }
        int parent = (holeIndex - 1) / 2;
        while (holeIndex > topIndex && value.depth < first[parent].depth)
        {
            first[holeIndex] = first[parent];
            holeIndex = parent;
            parent = (holeIndex - 1) / 2;
        }
        first[holeIndex] = value;
    }

    void makeHeap(Entry *first, Entry *last)
    {
        const int len = static_cast<int>(last - first);
        if (len < 2)
            return;
        int parent = (len - 2) / 2;
        for (;;)
        {
            adjustHeap(first, parent, len, first[parent]);
            if (parent == 0)
                return;
            --parent;
        }
    }

    void sortHeap(Entry *first, Entry *last)
    {
        while (last - first > 1)
        {
            --last;
            const Entry value = *last;
            *last = *first;
            adjustHeap(first, 0, static_cast<int>(last - first), value);
        }
    }

    void partialSortAll(Entry *first, Entry *last)                                      // a partial sort with middle == last
    {
        makeHeap(first, last);
        sortHeap(first, last);
    }

    void introsortLoop(Entry *first, Entry *last, int depthLimit)
    {
        while (last - first > kThreshold)
        {
            if (depthLimit == 0)
            {
                partialSortAll(first, last);
                return;
            }
            --depthLimit;
            const Entry *const median = medianOf(first, first + (last - first) / 2, last - 1);
            Entry *const cut = unguardedPartition(first, last, median->depth);
            introsortLoop(cut, last, depthLimit);
            last = cut;
        }
    }

    void unguardedLinearInsert(Entry *last, Entry value)
    {
        Entry *next = last - 1;
        while (next->depth < value.depth)
        {
            *last = *next;
            last = next;
            --next;
        }
        *last = value;
    }

    void insertionSort(Entry *first, Entry *last)
    {
        if (first == last)
            return;
        for (Entry *i = first + 1; i != last; ++i)
        {
            const Entry value = *i;
            if (value.depth > first->depth)
            {
                std::copy_backward(first, i, i + 1);
                *first = value;
            }
            else
                unguardedLinearInsert(i, value);
        }
    }

    void finalInsertionSort(Entry *first, Entry *last)
    {
        if (last - first > kThreshold)
        {
            insertionSort(first, first + kThreshold);
            for (Entry *i = first + kThreshold; i != last; ++i)
                unguardedLinearInsert(i, *i);
        }
        else
            insertionSort(first, last);
    }

    void stlportSort(Entry *first, Entry *last)
    {
        if (first == last)
            return;
        int depthLimit = 0;
        for (int n = static_cast<int>(last - first); n != 1; n >>= 1)
            ++depthLimit;
        introsortLoop(first, last, depthLimit * 2);
        finalInsertionSort(first, last);
    }

    // The 12 floats of a Transform as the original keeps them: row major 3 x 4, translation in the last column
    typedef float Matrix34[3][4];
}

// =====================================================================================================================================
// DynamicRadialNode
// =====================================================================================================================================

class ClientDynamicRadialFloraManager::DynamicRadialNode : public ClientRadialFloraManager::RadialNode
{
public:
    DynamicRadialNode() : RadialNode(), m_transform(), m_deltaDirection(0.0f), m_color(), m_floraData() {}
    virtual ~DynamicRadialNode() {}

    virtual const Vector getPosition() const { return m_transform.getPosition_p(); }
    virtual void setPosition(const Vector &position) { m_transform.setPosition_p(position); }
    virtual bool shouldFloat() const { return false; }
    virtual bool shouldAlignToTerrain() const { return m_floraData.familyChildData->alignToTerrain; }
    virtual const Transform &getTransform() const { return m_transform; }
    virtual void setTransform(const Transform &transform) { m_transform = transform; }

    void draw() const;

    const Transform &transform() const { return m_transform; }
    Transform &transform() { return m_transform; }
    float getDeltaDirection() const { return m_deltaDirection; }
    void setDeltaDirection(float direction) { m_deltaDirection = direction; }
    const PackedRgb &getColor() const { return m_color; }
    void setColor(const PackedRgb &color) { m_color = color; }
    const DynamicFloraData &getFloraData() const { return m_floraData; }
    void setFloraData(const DynamicFloraData &data) { m_floraData = data; }

private:
    DynamicRadialNode(const DynamicRadialNode &);
    DynamicRadialNode &operator=(const DynamicRadialNode &);

    Transform        m_transform;       // +0x18
    float            m_deltaDirection;  // +0x48
    PackedRgb        m_color;           // +0x4c
    DynamicFloraData m_floraData;       // +0x50
};

// =====================================================================================================================================
// FloraRenderBucket::LocalShaderPrimitive
// =====================================================================================================================================

class ClientDynamicRadialFloraManager::FloraRenderBucket
{
public:
    class LocalShaderPrimitive;

    struct SortableRadialNode
    {
        float                    depth;
        const DynamicRadialNode *radialNode;
    };

    FloraRenderBucket(const ClientDynamicRadialFloraManager &owner, float renderDepth, bool applyColor, bool belowWater, const std::string &shaderTemplateName);
    ~FloraRenderBucket();

    const ClientDynamicRadialFloraManager &getOwner() const { return m_owner; }
    const std::string &getShaderTemplateName() const { return m_shaderTemplateName; }
    // returns the name POINTER the constructor was given (+0x14, not a copy): the radial child's own name, which RadialGroup::Family::addChild
    // duplicates per child.  addToBucket compares that pointer, so every radial child gets its own bucket even when two children name the same shader.
    const std::string *getShaderTemplateNameKey() const { return m_shaderTemplateNameKey; }
    void clearBuckets() const;
    void addToBucket(float depth, const DynamicRadialNode *node) const;
    void draw() const;
    int getNumberOfNodes() const { return static_cast<int>(m_radialNodes.size()); }
    int getNumberOfPrimitives() const { return static_cast<int>(m_localShaderPrimitiveList.size()); }

private:
    FloraRenderBucket(const FloraRenderBucket &);
    FloraRenderBucket &operator=(const FloraRenderBucket &);

    void clearLocalShaderPrimitiveList() const;
    void sortRadialNodes() const;

    friend class LocalShaderPrimitive;

    const ClientDynamicRadialFloraManager &m_owner;                           // +0
    const TerrainAppearance               &m_terrainAppearance;               // +4
    float                                  m_renderDepth;                     // +8
    bool                                   m_applyColor;                      // +0xc
    int                                    m_phase;                           // +0x10
    const std::string                     *m_shaderTemplateNameKey;           // +0x14 (the child's name pointer)
    std::string                            m_shaderTemplateName;
    const Shader                          *m_shader;                          // +0x18
    mutable std::vector<SortableRadialNode> m_radialNodes;                    // +0x1c
    mutable std::vector<LocalShaderPrimitive *> m_localShaderPrimitiveList;   // +0x28
};

class ClientDynamicRadialFloraManager::FloraRenderBucket::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    LocalShaderPrimitive(const FloraRenderBucket &owner, const SortableRadialNode *radialNodes, int radialNodeCount)
    : ShaderPrimitive(), m_owner(owner), m_radialNodes(radialNodes), m_radialNodeCount(radialNodeCount), m_vertexBuffer(makeFormat()) {}
    virtual ~LocalShaderPrimitive() {}

    virtual const StaticShader &prepareToView() const { return m_owner.m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return Vector::zero; }
    virtual float getDepthSquaredSortKey() const { return m_owner.m_renderDepth * m_owner.m_renderDepth; }
    virtual int getVertexBufferSortKey() const { return 0; }
    virtual void prepareToDraw() const;
    virtual void draw() const
    {
        const GlCullMode cullMode = Graphics::getCullMode();
        Graphics::setCullMode(GCM_none);
        Graphics::drawIndexedTriangleList(0, 0, m_radialNodeCount * 4, 0, m_radialNodeCount * 2);
        Graphics::setCullMode(cullMode);
    }

private:
    LocalShaderPrimitive(const LocalShaderPrimitive &);
    LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

    static VertexBufferFormat makeFormat()                                                                                  // 0x110d
    {
        VertexBufferFormat format;
        format.setPosition();
        format.setNormal();
        format.setColor0();
        format.setNumberOfTextureCoordinateSets(1);
        format.setTextureCoordinateSetDimension(0, 2);
        return format;
    }

    const FloraRenderBucket    &m_owner;
    const SortableRadialNode   *m_radialNodes;
    int                         m_radialNodeCount;
    mutable DynamicVertexBuffer m_vertexBuffer;
};

void ClientDynamicRadialFloraManager::FloraRenderBucket::LocalShaderPrimitive::prepareToDraw() const
{
    const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();
    const Vector cameraPosition = camera.getPosition_w();
    const double swayAngle = m_owner.m_owner.getFloraSwayAngle();
    const bool applyColor = m_owner.m_applyColor;
    const X87::Rounder rd;
    VectorArgb color = VectorArgb::solidWhite;

    const float uvs[4][2] = { { 0.0f, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f } };

    m_vertexBuffer.lock(m_radialNodeCount * 4);
    VertexBufferWriteIterator vertexIterator = m_vertexBuffer.begin();
    FloraVertex *out = reinterpret_cast<FloraVertex *>(vertexIterator.rawData());

    Transform facingTransform;
    for (int j = 0; j < m_radialNodeCount; ++j)
    {
        const DynamicRadialNode *const radialNode = m_radialNodes[j].radialNode;
        const Vector normal = radialNode->getNormal();

        if (applyColor)
            color = radialNode->getColor().convert(1.0f);
        color.a = radialNode->getAlpha();                                                           // byte * 0.003921569
        const PackedArgb packed(color);

        const Transform *transform = &radialNode->transform();
        if (!applyColor)
        {
            // the quad turns around its vertical axis to face the camera: yaw by atan2(x, z) of the camera in the node's frame
            facingTransform = radialNode->transform();
            const Vector toCamera = facingTransform.rotateTranslate_p2l(cameraPosition);
            facingTransform.yaw_l(std::atan2(toCamera.x, toCamera.z));                                            // fpatan(x, z)
            transform = &facingTransform;
        }
        const float (*matrix)[4] = transform->getMatrix();

        const DynamicFloraData &floraData = radialNode->getFloraData();
        const swg::terrain::RadialChild &child = *floraData.familyChildData;
        const float width = child.width;
        const float height = child.height;

        Vector sway = Vector::zero;
        if (child.sway)
        {
            // fld dword +0x48; fadd qword (the sway angle); fmul dword period; fsin; fmul dword displacement: every add / multiply rounds to the precision control
            const double angle = rd(rd(static_cast<double>(radialNode->getDeltaDirection()) + swayAngle) * static_cast<double>(child.period));
            const float displacement = static_cast<float>(rd(std::sin(angle) * static_cast<double>(child.displacement)));
            sway = Vector(displacement * Vector::unitX.x, displacement * Vector::unitX.y, displacement * Vector::unitX.z);
        }

        const Vector offset(matrix[0][3], matrix[1][3], matrix[2][3]);
        const Vector wvec(width * matrix[0][0], width * matrix[1][0], width * matrix[2][0]);
        const Vector hvec(height * matrix[0][1], height * matrix[1][1], height * matrix[2][1]);

        FloraVertex quad[4];
        for (int k = 0; k < 4; ++k)
        {
            quad[k].norm = normal;
            quad[k].col0 = packed;
            quad[k].tc0[0] = uvs[k][0];
            quad[k].tc0[1] = uvs[k][1];
        }
        quad[0].pos = Vector(offset.x - wvec.x, offset.y - wvec.y, offset.z - wvec.z);
        quad[1].pos = Vector((offset.x + hvec.x - wvec.x) + sway.x, (offset.y + hvec.y - wvec.y) + sway.y, (offset.z + hvec.z - wvec.z) + sway.z);
        quad[2].pos = Vector((offset.x + hvec.x + wvec.x) + sway.x, (offset.y + hvec.y + wvec.y) + sway.y, (offset.z + hvec.z + wvec.z) + sway.z);
        quad[3].pos = Vector(offset.x + wvec.x, offset.y + wvec.y, offset.z + wvec.z);
        std::memcpy(out, quad, sizeof(quad));
        out += 4;
    }
    m_vertexBuffer.unlock();

    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    Graphics::setVertexBuffer(m_vertexBuffer);
    Graphics::setIndexBuffer(*s_indexBuffer);
}

// =====================================================================================================================================
// FloraRenderBucket
// =====================================================================================================================================

ClientDynamicRadialFloraManager::FloraRenderBucket::FloraRenderBucket(const ClientDynamicRadialFloraManager &owner, float renderDepth, bool applyColor, bool belowWater,
                                                                      const std::string &shaderTemplateName)
: m_owner(owner), m_terrainAppearance(owner.m_terrainAppearance), m_renderDepth(renderDepth), m_applyColor(applyColor),
  m_phase(ShaderPrimitiveSorter::getPhase(belowWater ? TAG_WBLW : TAG_WABV)), m_shaderTemplateNameKey(&shaderTemplateName), m_shaderTemplateName(shaderTemplateName),
  m_shader(nullptr)
{
    const FileName fileName(FileName::P_shader, shaderTemplateName.c_str(), nullptr);
    m_shader = ShaderTemplateList::fetchShader(fileName.getString());
}

ClientDynamicRadialFloraManager::FloraRenderBucket::~FloraRenderBucket()
{
    clearLocalShaderPrimitiveList();
    if (m_shader)
        m_shader->release();
    m_shader = nullptr;
}

void ClientDynamicRadialFloraManager::FloraRenderBucket::clearLocalShaderPrimitiveList() const
{
    for (size_t i = 0; i < m_localShaderPrimitiveList.size(); ++i)
        delete m_localShaderPrimitiveList[i];
    m_localShaderPrimitiveList.clear();
}

void ClientDynamicRadialFloraManager::FloraRenderBucket::clearBuckets() const
{
    m_radialNodes.clear();
    clearLocalShaderPrimitiveList();
}

void ClientDynamicRadialFloraManager::FloraRenderBucket::addToBucket(float depth, const DynamicRadialNode *node) const
{
    SortableRadialNode entry;
    entry.depth = depth;
    entry.radialNode = node;
    m_radialNodes.push_back(entry);
}

void ClientDynamicRadialFloraManager::FloraRenderBucket::sortRadialNodes() const
{
    Entry *const first = reinterpret_cast<Entry *>(m_radialNodes.data());
    Entry *const last = first + m_radialNodes.size();
    stlportSort(first, last);
    if (ConfigClientTerrain::getRadialFloraSortFrontToBack())
    {
        Entry *low = first;
        Entry *high = last - 1;
        while (low < high)
        {
            std::swap(*low, *high);
            ++low;
            --high;
        }
    }
}

void ClientDynamicRadialFloraManager::FloraRenderBucket::draw() const
{
    if (m_radialNodes.empty())
        return;
    sortRadialNodes();
    const int total = static_cast<int>(m_radialNodes.size());
    for (int i = 0; i < total; i += kSliceSize)
    {
        const int count = total - i > kSliceSize ? kSliceSize : total - i;
        m_localShaderPrimitiveList.push_back(new LocalShaderPrimitive(*this, &m_radialNodes[static_cast<size_t>(i)], count));
    }
    for (size_t i = 0; i < m_localShaderPrimitiveList.size(); ++i)
        ShaderPrimitiveSorter::add(*m_localShaderPrimitiveList[i], m_phase);
}

SWG_PORTABLE_LAYOUT(sizeof(ClientDynamicRadialFloraManager::FloraRenderBucket::SortableRadialNode) == sizeof(Entry), "sortable node layout");

// =====================================================================================================================================
// DynamicRadialNode::draw
// =====================================================================================================================================

void ClientDynamicRadialFloraManager::DynamicRadialNode::draw() const
{
    const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();
    const swg::terrain::RadialChild &child = *m_floraData.familyChildData;
    const float width = child.width;
    const float height = child.height;
    const float floraRadius = height <= width ? width : height;
    const Vector position = m_transform.getPosition_p();
    const Vector center(position.x, height * 0.5f + position.y, position.z);
    if (camera.testVisibility_w(Sphere(center, floraRadius)))
    {
        const Vector cameraPosition = camera.getPosition_w();
        const float dx = cameraPosition.x - position.x;
        const float dy = cameraPosition.y - position.y;
        const float dz = cameraPosition.z - position.z;
        const float depth = std::sqrt(dx * dx + dy * dy + dz * dz);
        static_cast<ClientDynamicRadialFloraManager *>(m_manager)->addToBucket(position, depth, this);
    }
}

// =====================================================================================================================================
// the manager
// =====================================================================================================================================

// the shared index buffer and the node block manager
void ClientDynamicRadialFloraManager::install()
{
    s_indexBuffer = new StaticIndexBuffer(kSliceSize * 6);
    s_indexBuffer->lock();
    Index *index = s_indexBuffer->begin();
    for (int i = 0; i < kSliceSize; ++i)
    {
        const Index base = static_cast<Index>(i * 4);
        index[0] = base;
        index[1] = static_cast<Index>(base + 1);
        index[2] = static_cast<Index>(base + 2);
        index[3] = base;
        index[4] = static_cast<Index>(base + 2);
        index[5] = static_cast<Index>(base + 3);
        index += 6;
    }
    s_indexBuffer->unlock();
    ExitChain::add(&ClientDynamicRadialFloraManager::remove, "ClientDynamicRadialFloraManager::remove", 0, false);
}

void ClientDynamicRadialFloraManager::remove()
{
    delete s_indexBuffer;
    s_indexBuffer = nullptr;
}

ClientDynamicRadialFloraManager::ClientDynamicRadialFloraManager(const TerrainAppearance &terrainAppearance, const bool &enabled, float minimumDistance,
                                                                 const float &maximumDistance, FindFloraFunction findFloraFunction, bool applyColor)
: ClientRadialFloraManager(terrainAppearance, enabled, minimumDistance, maximumDistance), m_floraSwayAngle(0.0), m_floraBucketList(),
  m_findFloraFunction(findFloraFunction), m_applyColor(applyColor)
{
    internalInitialize();
}

ClientDynamicRadialFloraManager::~ClientDynamicRadialFloraManager()
{
    freeBuckets();
    m_findFloraFunction = nullptr;
}

// ten rings between the minimum and the maximum distance, plus the 1024 sentinel
void ClientDynamicRadialFloraManager::internalInitialize()
{
    const float ringWidth = (m_maximumDistance - m_minimumDistance) * 0.1f;
    float start = ringWidth;
    while (start <= m_maximumDistance)
    {
        m_floraBucketList.push_back(FloraBucket(start));
        start += ringWidth;
    }
    m_floraBucketList.push_back(FloraBucket(1024.0f));                                              // 0x44800000
}

void ClientDynamicRadialFloraManager::maximumDistanceChanged()
{
    ClientRadialFloraManager::maximumDistanceChanged();
    freeBuckets();
    internalInitialize();
}

void ClientDynamicRadialFloraManager::freeBuckets()
{
    for (size_t i = 0; i < m_floraBucketList.size(); ++i)
    {
        FloraBucket &bucket = m_floraBucketList[i];
        for (size_t k = 0; k < bucket.belowWater.size(); ++k)
            delete bucket.belowWater[k];
        bucket.belowWater.clear();
        for (size_t k = 0; k < bucket.aboveWater.size(); ++k)
            delete bucket.aboveWater[k];
        bucket.aboveWater.clear();
    }
    m_floraBucketList.clear();
}

void ClientDynamicRadialFloraManager::clearBuckets() const
{
    for (size_t i = 0; i < m_floraBucketList.size(); ++i)
    {
        const FloraBucket &bucket = m_floraBucketList[i];
        for (size_t k = 0; k < bucket.belowWater.size(); ++k)
            bucket.belowWater[k]->clearBuckets();
        for (size_t k = 0; k < bucket.aboveWater.size(); ++k)
            bucket.aboveWater[k]->clearBuckets();
    }
}

void ClientDynamicRadialFloraManager::drawBuckets() const
{
    for (size_t i = 0; i < m_floraBucketList.size(); ++i)
    {
        const FloraBucket &bucket = m_floraBucketList[i];
        for (size_t k = 0; k < bucket.belowWater.size(); ++k)
            bucket.belowWater[k]->draw();
        for (size_t k = 0; k < bucket.aboveWater.size(); ++k)
            bucket.aboveWater[k]->draw();
    }
}

int ClientDynamicRadialFloraManager::getNumberOfQueuedNodes() const
{
    int count = 0;
    for (size_t i = 0; i < m_floraBucketList.size(); ++i)
    {
        for (size_t k = 0; k < m_floraBucketList[i].belowWater.size(); ++k)
            count += m_floraBucketList[i].belowWater[k]->getNumberOfNodes();
        for (size_t k = 0; k < m_floraBucketList[i].aboveWater.size(); ++k)
            count += m_floraBucketList[i].aboveWater[k]->getNumberOfNodes();
    }
    return count;
}

int ClientDynamicRadialFloraManager::getNumberOfPrimitives() const
{
    int count = 0;
    for (size_t i = 0; i < m_floraBucketList.size(); ++i)
    {
        for (size_t k = 0; k < m_floraBucketList[i].belowWater.size(); ++k)
            count += m_floraBucketList[i].belowWater[k]->getNumberOfPrimitives();
        for (size_t k = 0; k < m_floraBucketList[i].aboveWater.size(); ++k)
            count += m_floraBucketList[i].aboveWater[k]->getNumberOfPrimitives();
    }
    return count;
}

// the sway angle grows by 2 pi per second, then the base.  fld dword; fmul dword; fadd qword [+0x58]; fstp qword [+0x58]: the double angle is added in the
// register (rounded to the precision control: 24 bits in the retail client, 53 in the unit tests), not truncated to a float first
void ClientDynamicRadialFloraManager::alter(float elapsedTime)
{
    const X87::Rounder rd;
    m_floraSwayAngle = rd(rd(static_cast<double>(SharedMath::PI_TIMES_2) * static_cast<double>(elapsedTime)) + m_floraSwayAngle);
    ClientRadialFloraManager::alter(elapsedTime);
}

void ClientDynamicRadialFloraManager::draw() const
{
    if (!isEnabled())
        return;
    const Object *const reference = FloraManager::getReferenceObject();
    const Vector origin = reference ? reference->getTransform_o2w().getPosition_p() : ShaderPrimitiveSorter::getCurrentCamera().getPosition_w();
    update(origin);
    clearRegionList();
    clearBuckets();
    for (size_t i = 0; i < m_radialNodeList.size(); ++i)
        if ((m_radialNodeList[i].flags & 2) != 0)                                                   // hasFlora
            static_cast<DynamicRadialNode *>(m_radialNodeList[i].nodePointer)->draw();
    drawBuckets();
}

bool ClientDynamicRadialFloraManager::createFlora(float positionX, float positionZ, RadialNode *radialNode, bool &floraAllowed) const
{
    DynamicFloraData data;
    if (!m_findFloraFunction(m_terrainAppearance, positionX, positionZ, data, floraAllowed))
        return false;
    DynamicRadialNode *const node = static_cast<DynamicRadialNode *>(radialNode);
    node->setFloraData(data);
    node->setColor(PackedRgb(data.colorR, data.colorG, data.colorB));
    return true;
}

ClientRadialFloraManager::RadialNode *ClientDynamicRadialFloraManager::createRadialNode(const Vector &position) const
{
    const float offset = position.x + position.z;
    DynamicRadialNode *const node = new DynamicRadialNode;
    node->transform().setPosition_p(position);
    node->transform().yaw_l(offset);
    // fild random; fmul dword 2 pi; fmul dword 2^-31; fstp: each product rounds to the precision control (RandomGenerator::randomReal would
    // round the product to 53 bits first and differ in the last bit at the retail 24 bit setting)
    const X87::Rounder rd;
    node->setDeltaDirection(static_cast<float>(rd(rd(static_cast<double>(Random::random()) * SharedMath::PI_TIMES_2) * 4.656613e-10f)));
    return node;
}

void ClientDynamicRadialFloraManager::addToBucket(const Vector &position, float depth, const DynamicRadialNode *node) const
{
    const float alpha = computeFadeAlpha(m_minimumDistance, depth, m_maximumDistance);
    const_cast<DynamicRadialNode *>(node)->setAlpha(alpha);

    const float squaredDepth = depth * depth;
    size_t ring = 0;
    const size_t numberOfRings = m_floraBucketList.size();
    for (; ring < numberOfRings; ++ring)
        if (squaredDepth < m_floraBucketList[ring].ringDistance)
            break;
    if (ring == numberOfRings)
        --ring;
    FloraBucket &floraBucket = m_floraBucketList[ring];
    const float renderDepth = ring == 0 ? 0.0f : m_floraBucketList[ring - 1].ringDistance;

    float waterHeight = 0.0f;
    const bool belowWater = m_terrainAppearance.getWaterHeight(position, waterHeight) && position.y < waterHeight;

    std::vector<FloraRenderBucket *> &list = belowWater ? floraBucket.belowWater : floraBucket.aboveWater;
    // the original compares the name POINTERS (child +8, duplicated per child), not the strings: one bucket per radial child
    const std::string &shaderName = node->getFloraData().familyChildData->shader;
    size_t i = 0;
    for (; i < list.size(); ++i)
        if (list[i]->getShaderTemplateNameKey() == &shaderName)
            break;
    if (i == list.size())
        list.push_back(new FloraRenderBucket(*this, renderDepth, m_applyColor, belowWater, shaderName));
    list[i]->addToBucket(squaredDepth, node);
}
