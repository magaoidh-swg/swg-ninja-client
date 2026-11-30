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
#include "clientGraphics/BatchShadowStatistics.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/VertexBufferDescriptor.h"
#include "ClientImprovements.h"                     // [ClientImprovements] gpuBatchSkinning
#include "ConfigFile.h"
#include "GpuSkinningApi.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <unordered_map>
#include <utility>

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

    const int cs_maximumIndicesPerBatch = 32768;

    // diagnostics (no original counterpart): what was drawn, one log line at the first batch and a summary at remove
    FullGeometrySkeletalAppearanceBatchRenderer::Statistics s_statistics;

    // SkeletalAppearance2::Services::addToBatchRenderer: SkeletalAppearance2::render calls getInstance and the instance's slot 1
    void addToBatchRenderer(const SkeletalAppearance2 &appearance)
    {
        FullGeometrySkeletalAppearanceBatchRenderer::getInstance()->addAppearance(appearance);
    }

    // ---- the batch on the GPU skinning path (improvement: new code, no counterpart in the original) ----------------------------------------------------------------
    //
    // A batched appearance whose primitives all fit is drawn from vertex buffers of its own (made once per appearance and display lod: the bind pose position and
    // normal, the representative colour of each primitive, the weights and palette offsets of up to eight influences), with the skinned variant of the batch
    // shader's vertex program, a palette of the skinning transforms of the frame and the appearance's transform as the object transform of the draw (the vertex
    // program then does what fillAndDraw does on the CPU: world = transform * skinned vertex; the weights of a vertex do not always add up to 1, so the transform
    // can not be folded into the palette) -- instead of skinning into the system vertex buffers and transforming every vertex into world space on the CPU.
    // The skinning itself is recorded exactly as the CPU path would have made it (SoftwareBlendSkeletalShaderPrimitive::recordBatchSkinning), so picking /
    // extents / a later CPU draw are unchanged.  One draw call per palette's worth of primitives (usually one per appearance), with the batch's static shader; the
    // identity object transform is set again for the CPU part.  Anything the GPU path can not reproduce goes through the original code: a primitive that does
    // not fit, a kept CPU skinning, primitives of one appearance whose kept skinnings differ, a prepareToView override (the UI's object viewers), a pass the
    // plugin can not skin.
    bool s_gpuBatchConfigured = false;                        // [ClientImprovements] enabled && gpuBatchSkinning, and GPU skinning on (its extension)
    const GpuSkinningApi *s_gpuApi = nullptr;
    int s_maximumBones = 0;
    const Transform *s_firstQueuedTransform = nullptr;        // the first appearance queued this frame on either path: the batch primitive's position
    FullGeometrySkeletalAppearanceBatchRenderer::GpuStatistics s_gpuStatistics;
    const int cs_groupSweepFrames = 300;                      // every so many frames the buffers of appearances not batched for cs_groupIdleFrames go
    const int cs_groupIdleFrames = 3600;
    int s_lastSweepFrame = 0;

    // the buffers of one draw call: primitives of one appearance that share a palette
    struct GpuDraw
    {
        GpuDraw() {}
        ~GpuDraw()
        {
            delete vertexBuffer;
            delete indexBuffer;
        }
        GpuDraw(const GpuDraw &) = delete;
        GpuDraw &operator=(const GpuDraw &) = delete;

        StaticVertexBuffer *vertexBuffer = nullptr;
        StaticIndexBuffer  *indexBuffer = nullptr;
        std::vector<int>    bones;                            // palette index -> transform index
        std::vector<int>    members;                          // indices into Group::primitives
        std::vector<std::vector<int> > paletteOfLocal;        // per member: the palette index of each of its local bones
        bool                eight = false;                    // a member has more than four influences on a vertex: four blend sets
        int                 vertices = 0;
        int                 indices = 0;
    };

    // the GPU buffers of one batched appearance's display lod; valid while its primitives (address and serial) and their colours are the same
    struct Group
    {
        std::vector<const SoftwareBlendSkeletalShaderPrimitive *> primitives;
        std::vector<unsigned>    serials;
        std::vector<PackedArgb>  colors;
        std::vector<std::unique_ptr<GpuDraw> > draws;
        bool        usable = false;
        const char *reason = "";
        int         lastUsedFrame = 0;
    };
    // by appearance and display level of detail (a character that switches between two levels keeps the buffers of both)
    typedef std::pair<const SkeletalAppearance2 *, int> GroupKey;
    struct GroupKeyHash
    {
        size_t operator()(const GroupKey &key) const { return std::hash<const void *>()(key.first) ^ (static_cast<size_t>(key.second) * 0x9e3779b9u); }
    };
    std::unordered_map<GroupKey, std::unique_ptr<Group>, GroupKeyHash> s_groups;

    struct QueuedGpuDraw
    {
        const GpuDraw   *draw;
        const Transform *transform_w;                         // read at draw time, as fillAndDraw reads the queued transforms
        unsigned         layoutKey;
        size_t           bonesOffset;                         // into s_queuedBones: 16 floats (PoseModelTransform) per palette bone
    };
    std::vector<QueuedGpuDraw> s_gpuQueue;
    std::vector<float>         s_queuedBones;
    std::vector<float>         s_rows;                        // draw time: 12 floats per palette bone
    std::vector<SoftwareBlendSkeletalShaderPrimitive::BatchSkinningDecision> s_decisions;
    std::vector<uint8_t>       s_filled;

    bool gpuBatchActive()
    {
        if (!s_gpuBatchConfigured)
            return false;
        return BatchShadowStatistics::alternatePhase() != 0;   // the A/B measurement's off windows (SWG_W34_03_ALTERNATE)
    }

    void countFallback(const char *reason)
    {
        ++s_gpuStatistics.fallbacks;
        BatchShadowStatistics::add(BatchShadowStatistics::C_batchFallbacks);
        if (std::strcmp(reason, "mesh") == 0)
            ++s_gpuStatistics.fallbackMesh;
        else if (std::strcmp(reason, "kept CPU skinning") == 0)
            ++s_gpuStatistics.fallbackKeptCpu;
        else if (std::strcmp(reason, "palette conflict") == 0)
            ++s_gpuStatistics.fallbackConflict;
        else if (std::strcmp(reason, "shader") == 0)
            ++s_gpuStatistics.fallbackShader;
        else
            ++s_gpuStatistics.fallbackOther;
    }

    // the group's buffers for `primitives` (the blend primitives of the display lod, in order); unusable: the CPU path
    void buildGroup(Group &group)
    {
        group.draws.clear();
        group.usable = false;
        group.reason = "";
        ++s_gpuStatistics.groupBuilds;
        BatchShadowStatistics::add(BatchShadowStatistics::C_batchGroupBuilds);
        if (group.primitives.empty())
        {
            group.reason = "empty";
            return;
        }
        // the members of each draw: in order, a new draw when the union of the bones would exceed the palette or the vertices 16 bit indices
        std::vector<const std::vector<int> *> bonesOf(group.primitives.size(), nullptr);
        std::vector<int> influencesOf(group.primitives.size(), 0);
        for (size_t k = 0; k < group.primitives.size(); ++k)
        {
            const SoftwareBlendSkeletalShaderPrimitive &primitive = *group.primitives[k];
            if (!primitive.getBatchGpuMesh(bonesOf[k], influencesOf[k]) || !primitive.getIndexBufferForBatch() || primitive.getVertexCount() <= 0 ||
                (primitive.getIndexBufferForBatch()->getNumberOfIndices() % 3) != 0)
            {
                group.reason = "mesh";
                return;
            }
        }
        std::vector<int> unionBones;
        std::vector<int> merged;
        std::unique_ptr<GpuDraw> current;
        for (size_t k = 0; k <= group.primitives.size(); ++k)
        {
            bool close = k == group.primitives.size();
            if (!close && current)
            {
                merged.clear();
                std::set_union(unionBones.begin(), unionBones.end(), bonesOf[k]->begin(), bonesOf[k]->end(), std::back_inserter(merged));
                if (static_cast<int>(merged.size()) > s_maximumBones || current->vertices + group.primitives[k]->getVertexCount() > 0xffff)
                    close = true;
            }
            if (close && current)
            {
                current->bones = unionBones;
                group.draws.push_back(std::move(current));
                current.reset();
                unionBones.clear();
            }
            if (k == group.primitives.size())
                break;
            if (!current)
            {
                current.reset(new GpuDraw);
                merged = *bonesOf[k];
            }
            unionBones.swap(merged);
            current->members.push_back(static_cast<int>(k));
            current->vertices += group.primitives[k]->getVertexCount();
            current->indices += group.primitives[k]->getIndexBufferForBatch()->getNumberOfIndices();
            current->eight = current->eight || influencesOf[k] > 4;
        }

        // the buffers of every draw
        for (size_t i = 0; i < group.draws.size(); ++i)
        {
            GpuDraw &draw = *group.draws[i];
            std::vector<int> paletteIndexOf(static_cast<size_t>(draw.bones.back() + 1), -1);
            for (size_t b = 0; b < draw.bones.size(); ++b)
                paletteIndexOf[static_cast<size_t>(draw.bones[b])] = static_cast<int>(b);

            VertexBufferFormat format;
            format.setFlags(VertexBufferFormat::F_position | VertexBufferFormat::F_normal | VertexBufferFormat::F_color0);
            format.setNumberOfTextureCoordinateSets(draw.eight ? 4 : 2);
            for (int set = 0; set < (draw.eight ? 4 : 2); ++set)
                format.setTextureCoordinateSetDimension(set, 4);
            draw.vertexBuffer = new StaticVertexBuffer(format, draw.vertices);
            draw.indexBuffer = new StaticIndexBuffer(draw.indices);
            draw.vertexBuffer->lock();
            draw.indexBuffer->lock();
            {
                VertexBufferReadWriteIterator destination = draw.vertexBuffer->begin();
                const VertexBufferDescriptor &descriptor = *destination.getDescriptor();
                uint8_t *data = destination.rawData();
                Index *indexData = draw.indexBuffer->begin();
                int base = 0;
                for (size_t m = 0; m < draw.members.size(); ++m)
                {
                    const size_t k = static_cast<size_t>(draw.members[m]);
                    const SoftwareBlendSkeletalShaderPrimitive &primitive = *group.primitives[k];
                    primitive.writeBatchVertices(data + static_cast<size_t>(base) * static_cast<size_t>(descriptor.vertexSize), descriptor, paletteIndexOf,
                                                 group.colors[k], draw.eight);
                    // the indices rebased onto the vertices before them (16 bit add, as fillAndDraw)
                    const StaticIndexBuffer &indexBuffer = *primitive.getIndexBufferForBatch();
                    indexBuffer.lockReadOnly();
                    for (const Index *index = indexBuffer.beginReadOnly(); index != indexBuffer.endReadOnly(); ++index)
                        *indexData++ = static_cast<Index>(*index + static_cast<Index>(base));
                    indexBuffer.unlock();
                    std::vector<int> local(bonesOf[k]->size());
                    for (size_t j = 0; j < local.size(); ++j)
                        local[j] = paletteIndexOf[static_cast<size_t>((*bonesOf[k])[j])];
                    draw.paletteOfLocal.push_back(local);
                    base += primitive.getVertexCount();
                }
            }
            draw.indexBuffer->unlock();
            draw.vertexBuffer->unlock();
        }
        group.usable = true;
    }

    // the group of the appearance, rebuilt when its primitives or their colours changed
    Group &groupOf(const SkeletalAppearance2 &appearance, const SkeletalAppearance2::ShaderPrimitiveVector &primitives)
    {
        std::unique_ptr<Group> &slot = s_groups[GroupKey(&appearance, appearance.getDisplayLodIndex())];
        if (!slot)
            slot.reset(new Group);
        Group &group = *slot;
        bool same = true;
        size_t count = 0;
        for (SkeletalAppearance2::ShaderPrimitiveVector::const_iterator it = primitives.begin(); it != primitives.end(); ++it)
        {
            const ShaderPrimitive *const primitive = *it;
            const SoftwareBlendSkeletalShaderPrimitive *const blend = primitive ? primitive->asSoftwareBlendSkeletalShaderPrimitive() : nullptr;
            if (!blend)
                continue;
            const PackedArgb color = blend->getRepresentativeColor();                   // as the original asks it every frame (cached)
            if (same && (count >= group.primitives.size() || group.primitives[count] != blend || group.serials[count] != blend->getBatchSerial() ||
                         group.colors[count].getArgb() != color.getArgb()))
                same = false;
            if (!same)
            {
                group.primitives.resize(count);
                group.serials.resize(count);
                group.colors.resize(count);
                group.primitives.push_back(blend);
                group.serials.push_back(blend->getBatchSerial());
                group.colors.push_back(color);
            }
            ++count;
        }
        if (same && count != group.primitives.size())
        {
            same = false;
            group.primitives.resize(count);
            group.serials.resize(count);
            group.colors.resize(count);
        }
        if (!same)
            buildGroup(group);
        group.lastUsedFrame = Graphics::getFrameNumber();
        return group;
    }

    // forgets the buffers of appearances not batched for a while (an appearance's address can be reused: the serials tell a new one apart anyway)
    void sweepGroups()
    {
        const int frame = Graphics::getFrameNumber();
        if (frame - s_lastSweepFrame < cs_groupSweepFrames && frame >= s_lastSweepFrame)
            return;
        s_lastSweepFrame = frame;
        for (std::unordered_map<GroupKey, std::unique_ptr<Group>, GroupKeyHash>::iterator it = s_groups.begin(); it != s_groups.end();)
        {
            if (frame - it->second->lastUsedFrame > cs_groupIdleFrames || frame < it->second->lastUsedFrame)
                it = s_groups.erase(it);
            else
                ++it;
        }
    }

    // queues the appearance on the GPU path; false (nothing queued) when it must go through the original code this frame
    bool queueOnGpu(const SkeletalAppearance2 &appearance)
    {
        if (ShaderPrimitiveSorter::hasPrepareToViewOverride())
        {
            countFallback("other");
            return false;
        }
        Group &group = groupOf(appearance, appearance.getDisplayLodShaderPrimitives());
        if (!group.usable)
        {
            if (std::strcmp(group.reason, "empty") != 0)
                countFallback(group.reason);
            return false;
        }

        // what each primitive's skinIntoSystemVertexBufferForBatch would do (pure), and the draws' layouts
        s_decisions.resize(group.primitives.size());
        for (size_t k = 0; k < group.primitives.size(); ++k)
            if (!group.primitives[k]->decideBatchSkinning(s_decisions[k]))
            {
                countFallback("kept CPU skinning");
                return false;
            }
        const StaticShader &shader = FullGeometrySkeletalAppearanceBatchRenderer::getShader()->prepareToView();
        for (size_t i = 0; i < group.draws.size(); ++i)
        {
            const GpuDraw &draw = *group.draws[i];
            const bool hard = s_decisions[static_cast<size_t>(draw.members[0])].hard;
            for (size_t m = 1; m < draw.members.size(); ++m)
                if (s_decisions[static_cast<size_t>(draw.members[m])].hard != hard)
                {
                    countFallback("palette conflict");
                    return false;
                }
            if (!s_gpuApi->isStaticShaderSkinnable(shader, gpuSkinningLayoutKey(0, 1, -1, hard, draw.eight)))
            {
                countFallback("shader");
                return false;
            }
        }

        // the skinnings of this frame, recorded as the CPU path would have made them
        for (size_t k = 0; k < group.primitives.size(); ++k)
            group.primitives[k]->recordBatchSkinning(s_decisions[k]);

        // every draw's palette from its members' recorded skinnings (a transform two members share must be the same: else the original code draws this frame;
        // it replays the recorded skinnings first, so nothing is lost)
        const size_t queuedBones = s_queuedBones.size();
        const size_t queuedDraws = s_gpuQueue.size();
        for (size_t i = 0; i < group.draws.size(); ++i)
        {
            const GpuDraw &draw = *group.draws[i];
            const size_t offset = s_queuedBones.size();
            s_queuedBones.resize(offset + draw.bones.size() * 16);
            s_filled.assign(draw.bones.size(), 0);
            for (size_t m = 0; m < draw.members.size(); ++m)
            {
                const SoftwareBlendSkeletalShaderPrimitive &primitive = *group.primitives[static_cast<size_t>(draw.members[m])];
                const std::vector<int> &paletteOfLocal = draw.paletteOfLocal[m];
                for (size_t j = 0; j < paletteOfLocal.size(); ++j)
                {
                    const float *const bone = primitive.getRecordedBone(j);
                    const size_t p = static_cast<size_t>(paletteOfLocal[j]);
                    float *const target = &s_queuedBones[offset + p * 16];
                    if (!bone)
                    {
                        s_queuedBones.resize(queuedBones);
                        s_gpuQueue.resize(queuedDraws);
                        countFallback("kept CPU skinning");
                        return false;
                    }
                    if (!s_filled[p])
                    {
                        std::memcpy(target, bone, 16 * sizeof(float));
                        s_filled[p] = 1;
                    }
                    else if (std::memcmp(target, bone, 16 * sizeof(float)) != 0)
                    {
                        s_queuedBones.resize(queuedBones);
                        s_gpuQueue.resize(queuedDraws);
                        countFallback("palette conflict");
                        return false;
                    }
                }
            }
            QueuedGpuDraw queued;
            queued.draw = &draw;
            queued.transform_w = &appearance.getTransform_w();
            queued.layoutKey = gpuSkinningLayoutKey(0, 1, -1, s_decisions[static_cast<size_t>(draw.members[0])].hard, draw.eight);
            queued.bonesOffset = offset;
            s_gpuQueue.push_back(queued);
        }
        for (size_t i = 0; i < group.draws.size(); ++i)
        {
            ++s_gpuStatistics.draws;
            s_gpuStatistics.primitives += static_cast<unsigned>(group.draws[i]->members.size());
            s_gpuStatistics.vertices += static_cast<unsigned>(group.draws[i]->vertices);
            BatchShadowStatistics::add(BatchShadowStatistics::C_batchGpuDraws);
            BatchShadowStatistics::add(BatchShadowStatistics::C_batchGpuPrimitives, static_cast<unsigned>(group.draws[i]->members.size()));
            BatchShadowStatistics::add(BatchShadowStatistics::C_batchGpuVertices, static_cast<unsigned>(group.draws[i]->vertices));
        }
        ++s_gpuStatistics.appearances;
        BatchShadowStatistics::add(BatchShadowStatistics::C_batchGpuAppearances);
        return true;
    }

    // the palette rows of a queued draw (as SoftwareBlendSkeletalShaderPrimitive's GPU path builds them): row r of palette bone b = row r of the skinning transform (x, y, z, translation), 12 floats per bone
    void composeRows(const QueuedGpuDraw &queued, std::vector<float> &rows)
    {
        const size_t bones = queued.draw->bones.size();
        rows.resize(bones * 12);
        for (size_t b = 0; b < bones; ++b)
        {
            const float *const t = &s_queuedBones[queued.bonesOffset + b * 16];         // PoseModelTransform: element (row r, column c) at t[4c + r]
            float *const row = &rows[b * 12];
            for (int r = 0; r < 3; ++r)
            {
                row[r * 4 + 0] = t[r];
                row[r * 4 + 1] = t[4 + r];
                row[r * 4 + 2] = t[8 + r];
                row[r * 4 + 3] = t[12 + r];
            }
        }
    }

    // the GPU draws of the queue (the sorter has set the batch shader's pass and the identity object transform; every draw sets its appearance's transform, as an
    // unbatched skeletal primitive's prepareToDraw does, and the identity is set again for the CPU part of the batch)
    void drawGpuQueue()
    {
        for (size_t i = 0; i < s_gpuQueue.size(); ++i)
        {
            const QueuedGpuDraw &queued = s_gpuQueue[i];
            composeRows(queued, s_rows);
            Graphics::setObjectToWorldTransformAndScale(*queued.transform_w, Vector::xyz111);
            Graphics::setVertexBuffer(*queued.draw->vertexBuffer);
            Graphics::setIndexBuffer(*queued.draw->indexBuffer);
            s_gpuApi->beginSkinnedDraw(queued.layoutKey, s_rows.data(), static_cast<int>(queued.draw->bones.size()));
            if (!s_gpuApi->resumeSkinnedDraw(queued.layoutKey))
                ++s_gpuStatistics.passMisses;                                          // the pass has no skinned program (must stay 0; the plugin reports it once)
            Graphics::drawIndexedTriangleList();
            s_gpuApi->endSkinnedDraw();
        }
        Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);   // as LocalShaderPrimitive::prepareToDraw
        ++s_gpuStatistics.frames;
        s_gpuQueue.clear();
        s_queuedBones.clear();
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
    // (improvement: with appearances on the GPU path the first queued one may be there; with the key off the GPU queue is always empty)
    const Transform &transform = (!s_gpuQueue.empty() && s_firstQueuedTransform) ? *s_firstQueuedTransform : *s_transforms.front();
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
    format.setFlags(VertexBufferFormat::F_position | VertexBufferFormat::F_normal | VertexBufferFormat::F_color0);   // format 0xd
    s_dynamicVertexBuffer = new DynamicVertexBuffer(format);
    s_dynamicIndexBuffer = new DynamicIndexBuffer;
    s_instance = new FullGeometrySkeletalAppearanceBatchRenderer;
    s_shader = &ShaderTemplateList::get3dVertexColorLZStaticShader();
    s_installed = true;
    ExitChain::add(&FullGeometrySkeletalAppearanceBatchRenderer::remove, "FullGeometrySkeletalAppearanceBatchRenderer", 0, false);

    // glue: SkeletalAppearance2::render reaches the batcher through its Services (the original calls the batch renderer directly)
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
    if (s_gpuBatchConfigured && (s_gpuStatistics.appearances > 0 || s_gpuStatistics.fallbacks > 0))       // improvement: GPU batch skinning
        Log::write("GPU batch skinning at exit: %u appearances in %u draws over %u frames (%u primitives, %u vertices), %u buffer builds; %u appearances "
                   "on the CPU path (%u mesh, %u kept CPU skinning, %u palette conflict, %u shader, %u other), %u pass misses",
                   s_gpuStatistics.appearances, s_gpuStatistics.draws, s_gpuStatistics.frames, s_gpuStatistics.primitives, s_gpuStatistics.vertices,
                   s_gpuStatistics.groupBuilds, s_gpuStatistics.fallbacks, s_gpuStatistics.fallbackMesh, s_gpuStatistics.fallbackKeptCpu,
                   s_gpuStatistics.fallbackConflict, s_gpuStatistics.fallbackShader, s_gpuStatistics.fallbackOther, s_gpuStatistics.passMisses);
    s_gpuQueue.clear();
    s_queuedBones.clear();
    s_groups.clear();

    // each vector swapped with an empty one: the storage is released
    VertexBufferVector().swap(s_vertexBuffers);
    IndexBufferVector().swap(s_indexBuffers);
    TransformVector().swap(s_transforms);
    ColorVector().swap(s_colors);

    delete s_instance;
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
    const BatchShadowStatistics::Scope timer(BatchShadowStatistics::T_batchQueue);  // measurement only (a single test of a flag unless SWG_W34_03_STATS is set)
    if (gpuBatchActive())
    {
        addAppearanceImproved(appearance);                                         // improvement ([ClientImprovements] gpuBatchSkinning)
        return;
    }
    const bool wasEmpty = s_vertexBuffers.empty();
    const Transform *const transform_w = &appearance.getTransform_w();
    int numberOfQueued = 0;

    const SkeletalAppearance2::ShaderPrimitiveVector &primitives = appearance.getDisplayLodShaderPrimitives();
    for (SkeletalAppearance2::ShaderPrimitiveVector::const_iterator it = primitives.begin(); it != primitives.end(); ++it)
    {
        ShaderPrimitive *const primitive = *it;
        if (!primitive)
            continue;
        const SoftwareBlendSkeletalShaderPrimitive *const blend = primitive->asSoftwareBlendSkeletalShaderPrimitive();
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
    BatchShadowStatistics::add(BatchShadowStatistics::C_batchCpuPrimitives, static_cast<unsigned>(numberOfQueued));
    if (numberOfQueued > 0)
        BatchShadowStatistics::add(BatchShadowStatistics::C_batchAppearances);
}

// Improvement (no original counterpart): addAppearance with the GPU path.  The batch primitive goes into the sorter with the first appearance of the frame
// that queues anything on either path (the original's rule with both queues); an appearance the GPU path does not take is queued exactly as the original queues it.
void FullGeometrySkeletalAppearanceBatchRenderer::addAppearanceImproved(const SkeletalAppearance2 &appearance)
{
    sweepGroups();
    const bool wasEmpty = s_vertexBuffers.empty() && s_gpuQueue.empty();
    if (queueOnGpu(appearance))
    {
        BatchShadowStatistics::add(BatchShadowStatistics::C_batchAppearances);
        if (wasEmpty)
        {
            s_firstQueuedTransform = &appearance.getTransform_w();
            ShaderPrimitiveSorter::add(s_localShaderPrimitive);
        }
        return;
    }

    // the original's loop
    const Transform *const transform_w = &appearance.getTransform_w();
    int numberOfQueued = 0;
    const SkeletalAppearance2::ShaderPrimitiveVector &primitives = appearance.getDisplayLodShaderPrimitives();
    for (SkeletalAppearance2::ShaderPrimitiveVector::const_iterator it = primitives.begin(); it != primitives.end(); ++it)
    {
        ShaderPrimitive *const primitive = *it;
        if (!primitive)
            continue;
        const SoftwareBlendSkeletalShaderPrimitive *const blend = primitive->asSoftwareBlendSkeletalShaderPrimitive();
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
    {
        ++s_statistics.appearances;
        BatchShadowStatistics::add(BatchShadowStatistics::C_batchAppearances);
        BatchShadowStatistics::add(BatchShadowStatistics::C_batchCpuPrimitives, static_cast<unsigned>(numberOfQueued));
    }
    if (wasEmpty && numberOfQueued > 0)
    {
        s_firstQueuedTransform = transform_w;
        ShaderPrimitiveSorter::add(s_localShaderPrimitive);
    }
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
        numberOfVertices += s_vertexBuffers[static_cast<size_t>(i)]->getNumberOfVertices();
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

    s_dynamicVertexBuffer->lock(numberOfVertices, forceDiscard);
    VertexBufferWriteIterator destination = s_dynamicVertexBuffer->begin();
    s_dynamicIndexBuffer->lock(numberOfIndices);
    Index *destinationIndex = s_dynamicIndexBuffer->begin();

    const X87::Rounder rd;
    int baseVertex = 0;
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

        indexBuffer.unlock();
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
    BatchShadowStatistics::add(BatchShadowStatistics::C_batchCpuVertices, static_cast<unsigned>(numberOfVertices));   // measurement only
}

void FullGeometrySkeletalAppearanceBatchRenderer::drawQueue()
{
    const BatchShadowStatistics::Scope timer(BatchShadowStatistics::T_batchDraw);   // measurement only (a single test of a flag unless SWG_W34_03_STATS is set)
    if (!s_gpuQueue.empty())
        drawGpuQueue();                                                            // improvement (only ever filled with [ClientImprovements] gpuBatchSkinning)
    if (s_vertexBuffers.empty())
        return;

    const int count = static_cast<int>(s_vertexBuffers.size());
    ++s_statistics.frames;
    int begin = 0;
    int end = 0;
    do
    {
        bool forceDiscard = false;
        end = findBatchEnd(begin, s_dynamicVertexBuffer->getNumberOfLockableDynamicVertices(false));
        if (!(begin < end))
        {
            end = findBatchEnd(begin, s_dynamicVertexBuffer->getNumberOfLockableDynamicVertices(true));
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

// ---- GPU batch skinning (improvement, no original counterpart) ---------------------------------------------------------------------------------------------------------------

void FullGeometrySkeletalAppearanceBatchRenderer::configureGpuBatchSkinning(const ConfigFile *config)
{
    const bool improvements = config ? ClientImprovements::isEnabled(*config) : true;
    const bool requested = config ? ClientImprovements::isOn(*config, "gpuBatchSkinning") : true;
    s_gpuApi = SoftwareBlendSkeletalShaderPrimitive::getGpuSkinningApi();
    s_maximumBones = s_gpuApi ? s_gpuApi->getMaximumBones() : 0;
    const char *reason = "";
    if (!requested)
        reason = improvements ? " ([ClientImprovements] gpuBatchSkinning=0)" : " ([ClientImprovements] enabled=0)";
    else if (!SoftwareBlendSkeletalShaderPrimitive::isGpuSkinningEnabled() || !s_gpuApi || s_maximumBones <= 0)
        reason = " (GPU skinning is off: see its line)";
    s_gpuBatchConfigured = requested && SoftwareBlendSkeletalShaderPrimitive::isGpuSkinningEnabled() && s_gpuApi && s_maximumBones > 0;
    s_gpuStatistics = GpuStatistics();
    s_gpuQueue.clear();
    s_queuedBones.clear();
    s_groups.clear();
    BatchShadowStatistics::setConfigured(s_gpuBatchConfigured ? 1 : 0, -1);
    Log::write("GPU batch skinning %s%s", s_gpuBatchConfigured ? "on" : "off", reason);
}

// (the buffers of the appearances and the statistics stay: a test switches the key between two copies of a scene)
void FullGeometrySkeletalAppearanceBatchRenderer::setGpuBatchSkinningForTesting(bool enabled)
{
    s_gpuApi = SoftwareBlendSkeletalShaderPrimitive::getGpuSkinningApi();
    s_maximumBones = s_gpuApi ? s_gpuApi->getMaximumBones() : 0;
    s_gpuBatchConfigured = enabled && SoftwareBlendSkeletalShaderPrimitive::isGpuSkinningEnabled() && s_gpuApi && s_maximumBones > 0;
    s_gpuQueue.clear();
    s_queuedBones.clear();
}

bool FullGeometrySkeletalAppearanceBatchRenderer::isGpuBatchSkinningEnabled() { return s_gpuBatchConfigured; }
const FullGeometrySkeletalAppearanceBatchRenderer::GpuStatistics &FullGeometrySkeletalAppearanceBatchRenderer::getGpuStatistics() { return s_gpuStatistics; }
int FullGeometrySkeletalAppearanceBatchRenderer::getNumberOfQueuedGpuDraws() { return static_cast<int>(s_gpuQueue.size()); }

bool FullGeometrySkeletalAppearanceBatchRenderer::getQueuedGpuDraw(int index, QueuedGpuDrawView &view)
{
    if (index < 0 || index >= static_cast<int>(s_gpuQueue.size()))
        return false;
    const QueuedGpuDraw &queued = s_gpuQueue[static_cast<size_t>(index)];
    view.vertexBuffer = queued.draw->vertexBuffer;
    view.indexBuffer = queued.draw->indexBuffer;
    view.layoutKey = queued.layoutKey;
    view.bones = static_cast<int>(queued.draw->bones.size());
    view.transform_w = queued.transform_w;
    composeRows(queued, view.rows);
    return true;
}
