// SoftwareBlendSkinning.h -- the CPU skinning data and math of SoftwareBlendSkeletalShaderPrimitive (everything except the ShaderPrimitive / render side).
//
// Object layout (SoftwareBlendSkeletalShaderPrimitive, vtable, sizeof 0xd4-ish; fields used by the code here)
//   +4 SkeletalAppearance2 &appearance, +8 appearance pointer used by the skinning code, +0xc lodIndex, +0x10 vector<RenderCommand*>*, +0x14 DynamicVertexBuffer*,
//   +0x18 StaticVertexBuffer*, +0x1c SystemVertexBuffer*, +0x20 VertexBufferVector*, +0x24 StaticIndexBuffer*, +0x28 int vertexCount, +0x2c void *sourceData
//   (allocation), +0x30 SourceVertex *sourceVectors (32-byte aligned), +0x34 Dot3Vector *sourceDot3Vectors (32-byte aligned), +0x38 TransformData *transformData
//   (the extra weighted transforms of all vertices), +0x3c ShadowVolume*, +0x40 SkinningMode (0 noSkinning, 1 hardSkinning, 2 softSkinning), +0x44 hasBeenSkinned,
//   +0x48 dot3TextureCoordinateSetIndex, +0x4c hasDot3Vector, +0x4d everyOtherFrameSkinningEnabled, +0x4e haveRepresentativeColor, +0x50 representative colour,
//   +0x54 BoxExtent (sizeof 0x34; box min at +0x70, max at +0x7c, sphere at +0x5c).
// Functions: install (useMultiStreamVertexBuffers = Graphics::getShaderCapability() > 1 && ..., useSSE = SseMath::canDoSse),
//   ctor (-> _initialize), dtor, fillConstantVertexBufferData, buildIndexBufferAndRenderCommands,
//   skinData, fillVertexBuffer (soft skinning), the four hard skinning kernels (SSE with dot3, SSE, x87 with dot3, x87),
//   fill_vb_work construct (identity PoseModelTransform), calculateBoundingBox, RenderCommand ctors.
//
// This header provides:
//   PoseModelTransform / SourceVertex / Dot3Vector / TransformData : binary layouts (static_asserts below)
//   SoftwareBlendMesh    : the data the primitive builds from a MeshConstructionHelper (source vertices, extra transforms, dot3 vectors, sorted index buffer, render commands,
//                          constant vertex data)
//   SoftwareBlendSkinning: the skinning functions (soft / hard x87 / hard SSE) and the extent computation, bit exact to the original
#ifndef SWG_CLIENT_SKELETALANIMATION_MESH_SOFTWAREBLENDSKINNING_H
#define SWG_CLIENT_SKELETALANIMATION_MESH_SOFTWAREBLENDSKINNING_H

#include "MeshConstructionHelper.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BoxExtent;
class VertexBufferWriteIterator;

// 64 bytes, 16-byte aligned: matrix[column][row] -- the 3x4 Transform with the columns stored contiguously (translation in matrix[3][0..2]); the 4th row is 0 0 0 1.
struct alignas(16) PoseModelTransform
{
    PoseModelTransform() {}
    explicit PoseModelTransform(const Transform &x)
    {
        const Transform::matrix_t &xm = x.getMatrix();
        matrix[0][0] = xm[0][0]; matrix[1][0] = xm[0][1]; matrix[2][0] = xm[0][2]; matrix[3][0] = xm[0][3];
        matrix[0][1] = xm[1][0]; matrix[1][1] = xm[1][1]; matrix[2][1] = xm[1][2]; matrix[3][1] = xm[1][3];
        matrix[0][2] = xm[2][0]; matrix[1][2] = xm[2][1]; matrix[2][2] = xm[2][2]; matrix[3][2] = xm[2][3];
        matrix[0][3] = 0.0f; matrix[1][3] = 0.0f; matrix[2][3] = 0.0f; matrix[3][3] = 1.0f;
    }
    void makeIdentity();
    Vector rotateTranslate_l2p(const Vector &v) const;
    Vector rotate_l2p(const Vector &v) const;

    float matrix[4][4];
};
SWG_ORIGINAL_LAYOUT(sizeof(PoseModelTransform) == 0x40, "PoseModelTransform is 0x40 bytes (the code scales the transform index by 64)");

namespace SoftwareBlend
{
    struct TransformData                    // 8 bytes
    {
        int   m_transformIndex;
        float m_transformWeight;
    };

    struct SourceVertex                     // 0x24 bytes
    {
        TransformData m_firstTransformData;     // +0
        int           m_extraTransformDataCount;// +8
        Vector        m_position;               // +0xc
        Vector        m_normal;                 // +0x18
    };

    struct Dot3Vector                       // 0x10 bytes
    {
        Vector m_dot3Vector;
        float  m_flipState;
    };

    SWG_ORIGINAL_LAYOUT(sizeof(TransformData) == 8, "TransformData is 8 bytes");
    SWG_ORIGINAL_LAYOUT(sizeof(SourceVertex) == 0x24, "SourceVertex is 0x24 bytes");
    SWG_ORIGINAL_LAYOUT(sizeof(Dot3Vector) == 0x10, "Dot3Vector is 0x10 bytes");

    struct alignas(16) FillVbWork
    {
        PoseModelTransform xf;                  // 0x00 identity
        float position[4];                      // +0x40
        float normal[4];                        // +0x50
        float dot3[4];                          // +0x60
        float minVector[4];                     // +0x70
        float maxVector[4];                     // +0x80
        const PoseModelTransform *xfPointer;    // +0x90
        uint8_t *viter;                         // +0x94 vertex (position/normal) destination
        uint8_t *dot3viter;                     // +0x98 dot3 destination
        const SourceVertex *sourceVectors;      // +0x9c current vertex
        const void *sourceVectorPrefetch;       // +0xa0
        const Dot3Vector *sourceDot3Vectors;    // +0xa4 current dot3 vector
        const void *sourceDot3Prefetch;         // +0xa8
        const PoseModelTransform *transformArray;   // +0xac
        int vertexCount;                        // +0xb0
        const SourceVertex *sourceVectorsEnd;   // +0xb4
        const Dot3Vector *sourceDot3VectorsEnd; // +0xb8
        int vertexSize;                         // +0xbc
    };
    SWG_ORIGINAL_LAYOUT(sizeof(FillVbWork) == 0xc0, "fill_vb_work is 0xc0 bytes");
    SWG_ORIGINAL_LAYOUT(offsetof(FillVbWork, viter) == 0x94 && offsetof(FillVbWork, sourceVectors) == 0x9c && offsetof(FillVbWork, vertexSize) == 0xbc, "fill_vb_work layout");

    // fill_vb_work initialisation as done by skinData: identity xf, min = +FLT_MAX, max = -FLT_MAX, pointers and counts set
    void constructWork(FillVbWork &w, int vertexCount, const SourceVertex *sourceVectors, const Dot3Vector *sourceDot3Vectors, const PoseModelTransform *transformArray,
                       int vertexSize, uint8_t *viter, uint8_t *dot3viter);

    // The four hard skinning kernels (first transform only; position at viter+0, normal at viter+12, dot3 at dot3viter):
    void fillVertexBufferHard_x87(FillVbWork &w);
    void fillDot3VertexBufferHard_x87(FillVbWork &w);
    void fillVertexBufferHard_sse(FillVbWork &w);
    void fillDot3VertexBufferHard_sse(FillVbWork &w);

    // Box extent + sphere from the min/max the kernels produced (tail of skinData): box = [min, max]; sphere centre = (max + min) * 0.5
    // radius = sqrt(extent^2) * 0.5 -- all in the original's x87 evaluation order.
    struct Bounds
    {
        Vector min, max, center;
        float  radius;
    };
    Bounds computeBounds(const float minVector[3], const float maxVector[3]);

    // Soft skinning (all weighted transforms) writing through a VertexBufferWriteIterator.  `boxExtent` is non-null when the appearance asks for
    // its extent to be updated (bit 0 of the appearance byte at +0x10; the caller passes null otherwise): it is reset (setNegative), receives updateMinAndMax
    // for every odd vertex and is finished (calculateCenterAndRadius), all inside this function as in the original.
    void fillVertexBufferSoft(int vertexCount, const SourceVertex *sourceVectors, const TransformData *extraTransformData, const Dot3Vector *sourceDot3Vectors,
                              int dot3TextureCoordinateSetIndex, const PoseModelTransform *transformArray, VertexBufferWriteIterator &destVertexIt, BoxExtent *boxExtent);

    // Bounding box of the soft-skinned mesh without writing a vertex buffer: min / max start at +/-FLT_MAX
    void calculateBoundingBox(int vertexCount, const SourceVertex *sourceVectors, const TransformData *extraTransformData, const PoseModelTransform *transformArray,
                              Vector &minVector, Vector &maxVector);

    // "hard"/"no" skinning mode driver (the hard branch of skinData): runs the right kernel for (useSse, hasDot3) and returns the new box extent values
    Bounds skinHard(int vertexCount, const SourceVertex *sourceVectors, const Dot3Vector *sourceDot3Vectors, const PoseModelTransform *transformArray, int vertexSize,
                    uint8_t *viter, uint8_t *dot3viter, bool useSse);

    // useSSE decision of SoftwareBlendSkeletalShaderPrimitive::install (SseMath::canDoSse)
    bool canDoSse();

    // the data built by the primitive constructor (_initialize / buildIndexBufferAndRenderCommands / fillConstantVertexBufferData)
    struct RenderCommand                                     // 0x18 bytes in the original: +0 render function, +4..+0x14 below
    {
        bool isTriStrip;
        int  minimumVertexIndex;    // +4
        int  vertexCount;           // +8   (max - min + 1)
        int  firstIndex;            // +0xc
        int  primitiveCount;        // +0x10 (triangles of a list, vertices of a strip)
        bool flipCullMode;          // +0x14
    };

    struct TextureCoordinateSet
    {
        int                dimensionality;
        std::vector<float> data;                             // vertexCount * dimensionality
    };

    class Mesh
    {
    public:
        // Builds the skinning data of one shader of a prepared MeshConstructionHelper (mesh.prepareForReading() already called).
        // `useMultiStreamVertexBuffers` only decides which texture coordinate set number the 4D dot3 set gets (0 multi stream, else its own index).
        bool build(const MeshConstructionHelper &mesh, int shaderIndex, bool useMultiStreamVertexBuffers);

        std::string                      shaderTemplateName;
        int                              vertexCount;
        bool                             hasArgb;
        bool                             hasDot3Vector;
        int                              dot3TextureCoordinateSetIndex;
        std::vector<SourceVertex>        sourceVectors;
        std::vector<Dot3Vector>          sourceDot3Vectors;          // empty without dot3
        std::vector<TransformData>       extraTransformData;
        std::vector<uint16_t>            indices;
        std::vector<RenderCommand>       renderCommands;
        std::vector<uint32_t>            diffuseColors;              // ARGB, empty without hasArgb
        std::vector<TextureCoordinateSet> constantTextureCoordinateSets;   // the non-4D sets in order

        // The skinning drivers over this data (SM_softSkinning writes every weighted transform, SM_hardSkinning / SM_noSkinning the first transform only)
        void skinSoft(const PoseModelTransform *transformArray, VertexBufferWriteIterator &destVertexIt, BoxExtent *boxExtent) const;
        Bounds skinHard(const PoseModelTransform *transformArray, int vertexSize, uint8_t *viter, uint8_t *dot3viter, bool useSse) const;
    };
}

#endif
