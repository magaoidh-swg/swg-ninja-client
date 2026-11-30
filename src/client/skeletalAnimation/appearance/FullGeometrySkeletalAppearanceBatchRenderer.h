// FullGeometrySkeletalAppearanceBatchRenderer.h -- the batch renderer of small (distant) skeletal appearances: instead of submitting its own primitives (one draw call
// each, with the full shader), a batched SkeletalAppearance2 hands every CPU skinned primitive to this class, which transforms the skinned vertices into world space,
// gives them the primitive's representative colour and draws all of them with ONE shader (ShaderTemplateList's 3d vertex colour LZ static shader) in as few
// indexed triangle lists as the dynamic vertex / index buffers allow.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_FULLGEOMETRYSKELETALAPPEARANCEBATCHRENDERER_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_FULLGEOMETRYSKELETALAPPEARANCEBATCHRENDERER_H

#include "Colors.h"
#include "SkeletalAppearanceBatchRenderer.h"

#include <vector>

class DynamicIndexBuffer;
class DynamicVertexBuffer;
class ShaderPrimitive;
class StaticIndexBuffer;
class StaticShader;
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

    // reconstruction diagnostics (no original counterpart; reset by install): drawQueue calls with a queue, batches, primitives / vertices drawn, appearances queued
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

private:
    static void remove();

    FullGeometrySkeletalAppearanceBatchRenderer(const FullGeometrySkeletalAppearanceBatchRenderer &);
    FullGeometrySkeletalAppearanceBatchRenderer &operator=(const FullGeometrySkeletalAppearanceBatchRenderer &);
};

#if defined(_M_IX86)
static_assert(sizeof(FullGeometrySkeletalAppearanceBatchRenderer) == 4, "FullGeometrySkeletalAppearanceBatchRenderer is the vptr only (operator new(4))");
#endif

#endif
