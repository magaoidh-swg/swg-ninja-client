// FullGeometrySkeletalAppearanceBatchRenderer.cpp -- see FullGeometrySkeletalAppearanceBatchRenderer.h.
#include "FullGeometrySkeletalAppearanceBatchRenderer.h"

#include "ExitChain.h"
#include "Log.h"
#include "ShaderTemplateList.h"
#include "SkeletalAppearance2.h"
#include "SoftwareBlendSkeletalShaderPrimitive.h"
#include "StaticShader.h"
#include "Transform.h"
#include "Vector.h"
#include "X87Precision.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/SystemVertexBuffer.h"
#include "clientGraphics/VertexBufferFormat.h"

#include <cstdlib>

namespace FullGeometrySkeletalAppearanceBatchRendererNamespace
{
    // RTTI ".?AVLocalShaderPrimitive@FullGeometrySkeletalAppearanceBatchRendererNamespace@@", vtable
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        LocalShaderPrimitive() {}
        virtual ~LocalShaderPrimitive() {}

        virtual const StaticShader &prepareToView() const;
        virtual const Vector        getPosition_w() const;
        virtual float               getDepthSquaredSortKey() const;
        virtual int                 getVertexBufferSortKey() const;
        virtual void                prepareToDraw() const;
        virtual void                draw() const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
    };
}

using namespace FullGeometrySkeletalAppearanceBatchRendererNamespace;

namespace
{
    // the batch: four parallel vectors (static initialisers)
    FullGeometrySkeletalAppearanceBatchRenderer::ColorVector        s_colors;
    FullGeometrySkeletalAppearanceBatchRenderer::TransformVector    s_transforms;
    FullGeometrySkeletalAppearanceBatchRenderer::IndexBufferVector  s_indexBuffers;
    FullGeometrySkeletalAppearanceBatchRenderer::VertexBufferVector s_vertexBuffers;
    LocalShaderPrimitive                                            s_localShaderPrimitive;

    bool                                         s_installed = false;
    FullGeometrySkeletalAppearanceBatchRenderer *s_instance = nullptr;
    DynamicVertexBuffer                         *s_dynamicVertexBuffer = nullptr;
    DynamicIndexBuffer                          *s_dynamicIndexBuffer = nullptr;
    const StaticShader                          *s_shader = nullptr;

    const int cs_maximumIndicesPerBatch = 0x8000;

    // diagnostics (no original counterpart): what was drawn, one log line at the first batch and a summary at remove
    FullGeometrySkeletalAppearanceBatchRenderer::Statistics s_statistics;

    // SkeletalAppearance2::Services::addToBatchRenderer: SkeletalAppearance2::render calls getInstance and the instance's slot 1
    void addToBatchRenderer(const SkeletalAppearance2 &appearance)
    {
        FullGeometrySkeletalAppearanceBatchRenderer::getInstance()->addAppearance(appearance);
    }
}

// ======================================================================================================================================================
// LocalShaderPrimitive
// ======================================================================================================================================================

// jmp [shader vtable + 0x14] (Shader slot 5)
const StaticShader &LocalShaderPrimitive::prepareToView() const
{
    return s_shader->prepareToView();
}

// the translation column of the first queued transform (+0xc, +0x1c, +0x2c)
const Vector LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = *s_transforms.front();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

// the position through getPosition_w (stored floats), the differences in registers, (dz * dz + dy * dy) + dx * dx returned in st0
float LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    const Vector position = getPosition_w();
    const Vector &camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
    const X87::Rounder rd;
    const double dx = rd(static_cast<double>(position.x) - camera.x);
    const double dy = rd(static_cast<double>(position.y) - camera.y);
    const double dz = rd(static_cast<double>(position.z) - camera.z);
    return static_cast<float>(rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(dx * dx)));
}

// jmp [dynamic vertex buffer vtable + 0xc] (DynamicVertexBuffer::getSortKey)
int LocalShaderPrimitive::getVertexBufferSortKey() const
{
    return s_dynamicVertexBuffer->getSortKey();
}

// the vertices are already in world space
void LocalShaderPrimitive::prepareToDraw() const
{
    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
}

void LocalShaderPrimitive::draw() const
{
    FullGeometrySkeletalAppearanceBatchRenderer::drawQueue();
}

// ======================================================================================================================================================
// FullGeometrySkeletalAppearanceBatchRenderer
// ======================================================================================================================================================

void FullGeometrySkeletalAppearanceBatchRenderer::install()
{
    VertexBufferFormat format;
    format.setFlags(VertexBufferFormat::F_position | VertexBufferFormat::F_normal | VertexBufferFormat::F_color0);
    s_dynamicVertexBuffer = new DynamicVertexBuffer(format);
    s_dynamicIndexBuffer = new DynamicIndexBuffer;                                 // 0x14 bytes in the original
    s_instance = new FullGeometrySkeletalAppearanceBatchRenderer;                  // 4 bytes in the original
    s_shader = &ShaderTemplateList::get3dVertexColorLZStaticShader();
    s_installed = true;
    ExitChain::add(&FullGeometrySkeletalAppearanceBatchRenderer::remove, "FullGeometrySkeletalAppearanceBatchRenderer", 0, false);

    // glue: SkeletalAppearance2::render reaches the batcher through its Services (the original calls directly)
    SkeletalAppearance2::Services services = SkeletalAppearance2::getServices();
    services.addToBatchRenderer = &addToBatchRenderer;
    SkeletalAppearance2::setServices(services);
    s_statistics = Statistics();

    // TEST SWITCH (no original counterpart): the world replay tests force the batcher on (1) or off (0) whatever the saved option disableBatcher
    // (swgemu_machineoptions.iff) says; the override is never saved.  Unset, the option decides (the image's default: off = 1).
    if (const char *const value = std::getenv("SWG_REPLAY_BATCH_RENDERER"))
        if (value[0] != 0)
        {
            const bool on = value[0] != '0';
            SkeletalAppearance2::setBatchRendererTestOverride(on ? 1 : 0);
            bool enabled = false;
            float fraction = 0.0f;
            SkeletalAppearance2::getBatchRenderScreenFraction(enabled, fraction);
            Log::write("FullGeometrySkeletalAppearanceBatchRenderer: batch renderer switched %s by SWG_REPLAY_BATCH_RENDERER (screen fraction %g; the saved option says %s)",
                       on ? "on" : "off", static_cast<double>(fraction), enabled ? "on" : "off");
        }
}

void FullGeometrySkeletalAppearanceBatchRenderer::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    if (s_statistics.batches > 0)
        Log::write("FullGeometrySkeletalAppearanceBatchRenderer: %d appearances batched, %d primitives drawn in %d batches over %d frames (%d vertices)",
                   s_statistics.appearances, s_statistics.primitives, s_statistics.batches, s_statistics.frames, s_statistics.vertices);

    // each vector swapped with an empty one: the storage is released
    VertexBufferVector().swap(s_vertexBuffers);
    IndexBufferVector().swap(s_indexBuffers);
    TransformVector().swap(s_transforms);
    ColorVector().swap(s_colors);

    delete s_instance;                                                             // slot 0 (1)
    s_instance = nullptr;
    delete s_dynamicVertexBuffer;
    s_dynamicVertexBuffer = nullptr;
    delete s_dynamicIndexBuffer;
    s_dynamicIndexBuffer = nullptr;
    s_shader = nullptr;

    SkeletalAppearance2::Services services = SkeletalAppearance2::getServices();
    services.addToBatchRenderer = nullptr;
    SkeletalAppearance2::setServices(services);
}

bool FullGeometrySkeletalAppearanceBatchRenderer::isInstalled() { return s_installed; }

SkeletalAppearanceBatchRenderer *FullGeometrySkeletalAppearanceBatchRenderer::getInstance() { return s_instance; }

FullGeometrySkeletalAppearanceBatchRenderer::FullGeometrySkeletalAppearanceBatchRenderer() : SkeletalAppearanceBatchRenderer() {}

FullGeometrySkeletalAppearanceBatchRenderer::~FullGeometrySkeletalAppearanceBatchRenderer() {}

// every CPU skinned primitive of the display lod that has both a skinned vertex buffer and an index buffer is queued with the appearance's transform and
// the primitive's colour; the first appearance that queues anything into an empty batch adds the batch primitive to the sorter
void FullGeometrySkeletalAppearanceBatchRenderer::addAppearance(const SkeletalAppearance2 &appearance)
{
    const bool wasEmpty = s_vertexBuffers.empty();                                 // local_5
    const Transform *const transform_w = &appearance.getTransform_w();             // appearance + 0x24
    int numberOfQueued = 0;                                                        // local_14

    const SkeletalAppearance2::ShaderPrimitiveVector &primitives = appearance.getDisplayLodShaderPrimitives();
    for (SkeletalAppearance2::ShaderPrimitiveVector::const_iterator it = primitives.begin(); it != primitives.end(); ++it)
    {
        ShaderPrimitive *const primitive = *it;
        if (!primitive)
            continue;
        const SoftwareBlendSkeletalShaderPrimitive *const blend = primitive->asSoftwareBlendSkeletalShaderPrimitive();   // slot 16 (+0x40, non-const)
        if (!blend)
            continue;
        const SystemVertexBuffer *const vertexBuffer = blend->skinIntoSystemVertexBufferForBatch();
        const StaticIndexBuffer *const indexBuffer = blend->getIndexBufferForBatch();
        const PackedArgb color = blend->getRepresentativeColor();
        if (!vertexBuffer || !indexBuffer)
            continue;
        s_vertexBuffers.push_back(vertexBuffer);
        s_indexBuffers.push_back(indexBuffer);
        s_transforms.push_back(transform_w);
        s_colors.push_back(color);
        ++numberOfQueued;
    }

    if (numberOfQueued > 0)
        ++s_statistics.appearances;
    if (wasEmpty && numberOfQueued > 0)
        ShaderPrimitiveSorter::add(s_localShaderPrimitive);
}

void FullGeometrySkeletalAppearanceBatchRenderer::queue(const SystemVertexBuffer &vertexBuffer, const StaticIndexBuffer &indexBuffer, const Transform &transform_w,
                                                        const PackedArgb &color)
{
    s_vertexBuffers.push_back(&vertexBuffer);
    s_indexBuffers.push_back(&indexBuffer);
    s_transforms.push_back(&transform_w);
    s_colors.push_back(color);
}

void FullGeometrySkeletalAppearanceBatchRenderer::clearQueue()
{
    s_vertexBuffers.clear();
    s_indexBuffers.clear();
    s_transforms.clear();
    s_colors.clear();
}

void FullGeometrySkeletalAppearanceBatchRenderer::countRange(int begin, int end, int &numberOfVertices, int &numberOfIndices)
{
    numberOfVertices = 0;
    numberOfIndices = 0;
    for (int i = begin; i < end; ++i)
    {
        numberOfVertices += s_vertexBuffers[static_cast<size_t>(i)]->getNumberOfVertices();   // +0x10
        numberOfIndices += s_indexBuffers[static_cast<size_t>(i)]->getNumberOfIndices();      // +8
    }
}

// the end of the batch that starts at `begin`.  The entry whose vertices exhaust the budget (the remainder reaches 0 or less) is NOT part of the batch
// the index sum is checked after the entry was counted: an entry that takes it over 0x8000 is not taken and ends the batch.
int FullGeometrySkeletalAppearanceBatchRenderer::findBatchEnd(int begin, int numberOfLockableVertices)
{
    const int count = static_cast<int>(s_vertexBuffers.size());
    int index = begin;
    int remainingVertices = numberOfLockableVertices;
    int numberOfIndices = 0;
    for (;;)
    {
        remainingVertices -= s_vertexBuffers[static_cast<size_t>(index)]->getNumberOfVertices();
        numberOfIndices += s_indexBuffers[static_cast<size_t>(index)]->getNumberOfIndices();
        if (remainingVertices <= 0)
            return index;
        if (numberOfIndices <= cs_maximumIndicesPerBatch)
            ++index;
        if (index >= count)
            return index;
        if (numberOfIndices > cs_maximumIndicesPerBatch)
            return index;
    }
}

// the vertices of [begin, end) transformed into world space with their colour, the indices rebased, one indexed triangle list
void FullGeometrySkeletalAppearanceBatchRenderer::fillAndDraw(bool forceDiscard, int begin, int end)
{
    int numberOfVertices = 0;
    int numberOfIndices = 0;
    countRange(begin, end, numberOfVertices, numberOfIndices);

    s_dynamicVertexBuffer->lock(numberOfVertices, forceDiscard);                   // +0x1c = count, +0x18 = data->lock(count, discard)
    VertexBufferWriteIterator destination = s_dynamicVertexBuffer->begin();
    s_dynamicIndexBuffer->lock(numberOfIndices);                                   // +0xc = count, +0x10 = data->lock(count)
    Index *destinationIndex = s_dynamicIndexBuffer->begin();

    const X87::Rounder rd;
    int baseVertex = 0;                                                            // [ebp-0x14]
    for (int i = begin; i < end; ++i)
    {
        const SystemVertexBuffer &vertexBuffer = *s_vertexBuffers[static_cast<size_t>(i)];
        const StaticIndexBuffer &indexBuffer = *s_indexBuffers[static_cast<size_t>(i)];
        const Transform &transform = *s_transforms[static_cast<size_t>(i)];
        const uint32_t color = s_colors[static_cast<size_t>(i)].getArgb();
        const float (&m)[3][4] = transform.matrix;

        indexBuffer.lockReadOnly();
        const int vertexCount = vertexBuffer.getNumberOfVertices();
        const VertexBufferReadIterator sourceEnd = vertexBuffer.endReadOnly();
        for (VertexBufferReadIterator source = vertexBuffer.beginReadOnly(); source != sourceEnd; ++source, ++destination)
        {
            // the position: rotateTranslate_l2p, each row in the order of the x87 code (stored as floats through Vector's constructor)
            const Vector &p = source.getPosition();
            const float px = static_cast<float>(rd(rd(rd(rd(static_cast<double>(p.z) * m[0][2]) + rd(static_cast<double>(m[0][0]) * p.x)) + rd(static_cast<double>(m[0][1]) * p.y)) + m[0][3]));
            const float py = static_cast<float>(rd(rd(rd(rd(static_cast<double>(m[1][1]) * p.y) + rd(static_cast<double>(p.x) * m[1][0])) + rd(static_cast<double>(m[1][2]) * p.z)) + m[1][3]));
            const float pz = static_cast<float>(rd(rd(rd(rd(static_cast<double>(p.x) * m[2][0]) + rd(static_cast<double>(m[2][1]) * p.y)) + rd(static_cast<double>(m[2][2]) * p.z)) + m[2][3]));
            destination.setPosition(px, py, pz);

            // the normal: rotate_l2p
            const Vector &n = source.getNormal();
            const float nx = static_cast<float>(rd(rd(rd(static_cast<double>(m[0][2]) * n.z) + rd(static_cast<double>(m[0][1]) * n.y)) + rd(static_cast<double>(n.x) * m[0][0])));
            const float ny = static_cast<float>(rd(rd(rd(static_cast<double>(n.x) * m[1][0]) + rd(static_cast<double>(m[1][2]) * n.z)) + rd(static_cast<double>(m[1][1]) * n.y)));
            const float nz = static_cast<float>(rd(rd(rd(static_cast<double>(n.x) * m[2][0]) + rd(static_cast<double>(m[2][2]) * n.z)) + rd(static_cast<double>(m[2][1]) * n.y)));
            destination.setNormal(nx, ny, nz);

            destination.setColor0(color);
        }

        // the indices, rebased onto the vertices already written (16 bit add)
        for (const Index *index = indexBuffer.beginReadOnly(); index != indexBuffer.endReadOnly(); ++index)
            *destinationIndex++ = static_cast<Index>(*index + static_cast<Index>(baseVertex));

        indexBuffer.unlock();                                                      // graphics data slot 2, +0x10 = 0
        baseVertex += vertexCount;
    }

    s_dynamicIndexBuffer->unlock();
    s_dynamicVertexBuffer->unlock();
    Graphics::setVertexBuffer(*s_dynamicVertexBuffer);
    Graphics::setIndexBuffer(*s_dynamicIndexBuffer);
    Graphics::drawIndexedTriangleList();

    if (s_statistics.batches == 0)
        Log::write("FullGeometrySkeletalAppearanceBatchRenderer: first batch drawn (%d primitives, %d vertices, %d indices)", end - begin, numberOfVertices, numberOfIndices);
    ++s_statistics.batches;
    s_statistics.primitives += end - begin;
    s_statistics.vertices += numberOfVertices;
}

void FullGeometrySkeletalAppearanceBatchRenderer::drawQueue()
{
    if (s_vertexBuffers.empty())
        return;

    const int count = static_cast<int>(s_vertexBuffers.size());
    ++s_statistics.frames;
    int begin = 0;
    int end = 0;
    do
    {
        bool forceDiscard = false;
        end = findBatchEnd(begin, s_dynamicVertexBuffer->getNumberOfLockableDynamicVertices(false));   // graphics data slot 5 (0)
        if (!(begin < end))
        {
            end = findBatchEnd(begin, s_dynamicVertexBuffer->getNumberOfLockableDynamicVertices(true));    // slot 5 (1)
            if (end <= begin)
                return;                                                            // the queue is kept (see the header)
            forceDiscard = true;
        }
        fillAndDraw(forceDiscard, begin, end);
        begin = end;
    } while (end < count);

    s_vertexBuffers.clear();
    s_indexBuffers.clear();
    s_transforms.clear();
    s_colors.clear();
}

const ShaderPrimitive &FullGeometrySkeletalAppearanceBatchRenderer::getShaderPrimitive() { return s_localShaderPrimitive; }
const FullGeometrySkeletalAppearanceBatchRenderer::VertexBufferVector &FullGeometrySkeletalAppearanceBatchRenderer::getQueuedVertexBuffers() { return s_vertexBuffers; }
const FullGeometrySkeletalAppearanceBatchRenderer::IndexBufferVector &FullGeometrySkeletalAppearanceBatchRenderer::getQueuedIndexBuffers() { return s_indexBuffers; }
const FullGeometrySkeletalAppearanceBatchRenderer::TransformVector &FullGeometrySkeletalAppearanceBatchRenderer::getQueuedTransforms() { return s_transforms; }
const FullGeometrySkeletalAppearanceBatchRenderer::ColorVector &FullGeometrySkeletalAppearanceBatchRenderer::getQueuedColors() { return s_colors; }
DynamicVertexBuffer *FullGeometrySkeletalAppearanceBatchRenderer::getDynamicVertexBuffer() { return s_dynamicVertexBuffer; }
DynamicIndexBuffer *FullGeometrySkeletalAppearanceBatchRenderer::getDynamicIndexBuffer() { return s_dynamicIndexBuffer; }
const StaticShader *FullGeometrySkeletalAppearanceBatchRenderer::getShader() { return s_shader; }
const FullGeometrySkeletalAppearanceBatchRenderer::Statistics &FullGeometrySkeletalAppearanceBatchRenderer::getStatistics() { return s_statistics; }
