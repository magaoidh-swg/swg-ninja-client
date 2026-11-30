// FullGeometrySkeletalAppearanceBatchRenderer.h -- the batch renderer of small (distant) skeletal appearances: instead of submitting its own primitives (one draw call
// each, with the full shader), a batched SkeletalAppearance2 hands every CPU skinned primitive to this class, which transforms the skinned vertices into world space,
// gives them the primitive's representative colour and draws all of them with ONE shader (ShaderTemplateList's 3d vertex colour LZ static shader) in as few
// indexed triangle lists as the dynamic vertex / index buffers allow.
//
// Improvement, GPU batch skinning (no original counterpart): with [ClientImprovements] gpuBatchSkinning
// (default on; enabled=0 turns every improvement off; it needs [ClientImprovements] gpuSkinning) an appearance whose primitives fit is drawn from vertex buffers of its own
// (bind pose, representative colours, blend sets; made once per appearance and display lod) with the skinned variant of the batch shader's vertex program, a
// palette of this frame's skinning transforms and the appearance's transform as the draw's object transform: no CPU skinning, no world space fill.  The skinnings are recorded as the CPU path
// would have made them (picking and extents unchanged).  Everything else goes through the original code.
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_FULLGEOMETRYSKELETALAPPEARANCEBATCHRENDERER_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_FULLGEOMETRYSKELETALAPPEARANCEBATCHRENDERER_H

#include "Colors.h"
#include "SkeletalAppearanceBatchRenderer.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ConfigFile;
class DynamicIndexBuffer;
class DynamicVertexBuffer;
class ShaderPrimitive;
class StaticIndexBuffer;
class StaticShader;
class StaticVertexBuffer;
class SystemVertexBuffer;
class Transform;

class FullGeometrySkeletalAppearanceBatchRenderer : public SkeletalAppearanceBatchRenderer
{
public:
    typedef std::vector<const SystemVertexBuffer *> VertexBufferVector;
    typedef std::vector<const StaticIndexBuffer *>  IndexBufferVector;
    typedef std::vector<const Transform *>          TransformVector;
    typedef std::vector<PackedArgb>                 ColorVector;

    static void install();                                                // also binds SkeletalAppearance2::Services::addToBatchRenderer
    static bool isInstalled();
    static SkeletalAppearanceBatchRenderer *getInstance();

    FullGeometrySkeletalAppearanceBatchRenderer();
    virtual ~FullGeometrySkeletalAppearanceBatchRenderer();
    virtual void addAppearance(const SkeletalAppearance2 &appearance);

    // ---- the queue and its primitive (the draw is the ShaderPrimitiveSorter's call of the primitive) -------------------------------------------------------
    static const ShaderPrimitive &getShaderPrimitive();                   // the static LocalShaderPrimitive
    static const VertexBufferVector &getQueuedVertexBuffers();
    static const IndexBufferVector &getQueuedIndexBuffers();
    static const TransformVector &getQueuedTransforms();
    static const ColorVector &getQueuedColors();
    static DynamicVertexBuffer *getDynamicVertexBuffer();
    static DynamicIndexBuffer *getDynamicIndexBuffer();
    static const StaticShader *getShader();

    // the steps of the draw, public for the differential test (they work on the queue above)
    static void countRange(int begin, int end, int &numberOfVertices, int &numberOfIndices);
    static int  findBatchEnd(int begin, int numberOfLockableVertices);
    static void fillAndDraw(bool forceDiscard, int begin, int end);
    static void drawQueue();
    // test support: one entry exactly as addAppearance pushes it (the four push_backs)
    static void queue(const SystemVertexBuffer &vertexBuffer, const StaticIndexBuffer &indexBuffer, const Transform &transform_w, const PackedArgb &color);
    static void clearQueue();                                             // test support: empties the four vectors (what a completed draw does)

    // diagnostics (no original counterpart; reset by install): drawQueue calls with a queue, batches, primitives / vertices drawn, appearances queued
    struct Statistics
    {
        Statistics() : frames(0), batches(0), primitives(0), vertices(0), appearances(0) {}
        int frames;
        int batches;
        int primitives;
        int vertices;
        int appearances;
    };
    static const Statistics &getStatistics();

    // ---- the GPU path (improvement, no original counterpart) --------------------------------------------------------------------------------------
    // [ClientImprovements] enabled && gpuBatchSkinning (both default on; no ConfigFile: on) and GPU skinning enabled; SetupClientSkeletalAnimationFull
    // calls it after configureGpuSkinning.  Off: every function runs the original code.
    static void configureGpuBatchSkinning(const ConfigFile *config);
    static void setGpuBatchSkinningForTesting(bool enabled);              // tests: as configure with the key `enabled` (still needs GPU skinning)
    static bool isGpuBatchSkinningEnabled();
    struct GpuStatistics
    {
        unsigned appearances = 0;        // appearances drawn on the GPU path
        unsigned draws = 0;              // their draw calls
        unsigned primitives = 0;
        unsigned vertices = 0;
        unsigned frames = 0;             // drawQueue calls with GPU draws
        unsigned groupBuilds = 0;        // an appearance's buffers (re)built
        unsigned fallbacks = 0;          // appearances handed to the original code: by reason
        unsigned fallbackMesh = 0;
        unsigned fallbackKeptCpu = 0;
        unsigned fallbackConflict = 0;
        unsigned fallbackShader = 0;
        unsigned fallbackOther = 0;
        unsigned passMisses = 0;         // draws whose pass had no skinned vertex program (must stay 0)
    };
    static const GpuStatistics &getGpuStatistics();
    // the GPU draws queued for the next drawQueue (tests): the buffers, the layout and the palette rows as they would be drawn now
    struct QueuedGpuDrawView
    {
        const StaticVertexBuffer *vertexBuffer = nullptr;
        const StaticIndexBuffer  *indexBuffer = nullptr;
        unsigned                  layoutKey = 0;
        int                       bones = 0;
        const Transform          *transform_w = nullptr;
        std::vector<float>        rows;                                   // 12 floats per bone: row r of the skinning transform (the draw's object transform: transform_w)
    };
    static int  getNumberOfQueuedGpuDraws();
    static bool getQueuedGpuDraw(int index, QueuedGpuDrawView &view);

private:
    static void remove();
    static void addAppearanceImproved(const SkeletalAppearance2 &appearance);   // improvement: addAppearance with the GPU path

    FullGeometrySkeletalAppearanceBatchRenderer(const FullGeometrySkeletalAppearanceBatchRenderer &);
    FullGeometrySkeletalAppearanceBatchRenderer &operator=(const FullGeometrySkeletalAppearanceBatchRenderer &);
};

SWG_ORIGINAL_LAYOUT(sizeof(FullGeometrySkeletalAppearanceBatchRenderer) == 4, "FullGeometrySkeletalAppearanceBatchRenderer is the vptr only (operator new(4))");

#endif
