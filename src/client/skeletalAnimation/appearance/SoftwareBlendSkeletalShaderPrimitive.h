// SoftwareBlendSkeletalShaderPrimitive.h -- the ShaderPrimitive that draws one shader's share of a skeletal mesh: CPU-skinned every frame into a system vertex buffer,
// copied into a dynamic vertex buffer and drawn with its render commands (indexed triangle lists / strips).
//
// Improvement, GPU skinning (no original counterpart): with [ClientImprovements] gpuSkinning (default on;
// enabled=0 turns every improvement off) and the GpuSkinningApi of this project's graphics plugin, prepareToDraw draws a soft / hard skinned primitive from a static
// bind pose vertex buffer (plus a weight set and a palette offset set) and hands the bone palette to the vertex shader instead of skinning on the CPU.  The CPU
// path (prepareToDrawOnCpu = the original) stays for everything the GPU path does not cover: the key off, the original plugin, the multi-stream mode,
// meshes with more than 8 influences per vertex or more bones than the palette holds, shaders whose passes can not all be skinned, volumetric skeletal shadows
// (they need the skinned vertices), no skinning (SM_noSkinning) and the batch renderer.  The consumers of the skinned system vertex buffer (collide, the batch
// renderer, the CPU path itself) get exactly the vertices / extent the CPU path would have made: the GPU path records the palette of each skinning and the CPU
// skinning is replayed from it on demand (materializeCpuSkinning).
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SOFTWAREBLENDSKELETALSHADERPRIMITIVE_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SOFTWAREBLENDSKELETALSHADERPRIMITIVE_H

#include "BoxExtent.h"
#include "Colors.h"
#include "SoftwareBlendSkinning.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <string>
#include <vector>

class ConfigFile;
class DynamicVertexBuffer;
struct GpuSkinningApi;
class MeshConstructionHelper;
class Shader;
class SkeletalAppearance2;
class StaticIndexBuffer;
class StaticVertexBuffer;
class SystemVertexBuffer;
class VertexBufferVector;
struct VertexBufferDescriptor;

class SoftwareBlendSkeletalShaderPrimitive : public ShaderPrimitive
{
public:
    static void install();                                       // also binds SkeletalAppearance2::Services to this class
    static void remove();
    static bool isInstalled();
    // Binds MeshAssetServices (the texture renderer cache of SkeletalMeshGeneratorTemplate::addShaderPrimitives and the .mgn load) to TextureRendererList; call after
    // SetupClientTextureRenderer::install.  Unbound, texture renderer templates resolve to null.
    static void bindTextureRenderers();
    static bool getUseMultiStreamVertexBuffers();
    static bool getUseSse();
    static int  getNumberOfDraws();                              // test support: draw() calls since install (no original counterpart)

    // one primitive for shader `shaderIndex` of the prepared MeshConstructionHelper
    SoftwareBlendSkeletalShaderPrimitive(SkeletalAppearance2 &appearance, int lodIndex, const MeshConstructionHelper &mesh, int shaderIndex);
    virtual ~SoftwareBlendSkeletalShaderPrimitive();

    virtual float               alter(float time);
    virtual const StaticShader &prepareToView() const;
    virtual const Vector        getPosition_w() const;
    virtual float               getDepthSquaredSortKey() const;
    virtual int                 getVertexBufferSortKey() const;
    virtual void                prepareToDraw() const;
    virtual void                draw() const;
    virtual void                setCustomizationData(CustomizationData *customizationData);
    virtual void                addCustomizationVariables(CustomizationData &customizationData) const;
    virtual void                calculateSkinnedGeometryNow();
    virtual void                setSkinningMode(SkinningMode skinningMode);
    virtual bool                collide(const Vector &start_o, const Vector &end_o, CollisionInfo &result) const;   // the ray / triangle test over the skinned system vertex buffer
    virtual SoftwareBlendSkeletalShaderPrimitive       *asSoftwareBlendSkeletalShaderPrimitive();
    virtual SoftwareBlendSkeletalShaderPrimitive const *asSoftwareBlendSkeletalShaderPrimitive() const;

    void setEveryOtherFrameSkinningEnabled(bool enabled) { m_everyOtherFrameSkinningEnabled = enabled; }
    bool calculateBoundingBox(Vector &minimum, Vector &maximum) const;
    const BoxExtent &getExtent() const { return m_extent; }
    int  getVertexCount() const { return m_mesh.vertexCount; }
    bool hasBeenSkinned() const { return m_hasBeenSkinned; }
    const Shader &getShader() const { return *m_shader; }

    // ---- the FullGeometrySkeletalAppearanceBatchRenderer side -------------------------------------------------------------------------------------
    // skins the lod's skeleton into the system vertex buffer (skinData, the same call as prepareToDraw) and returns that buffer; NULL in the
    // multi-stream mode, in which a batched appearance therefore draws nothing (the original's behaviour)
    const SystemVertexBuffer *skinIntoSystemVertexBufferForBatch() const;
    // the index buffer of the render commands; NULL in the multi-stream mode
    const StaticIndexBuffer *getIndexBufferForBatch() const;
    // the colour every vertex of this primitive gets in the batch, computed once and cached (+0x4e / +0x50)
    PackedArgb getRepresentativeColor() const;
    // the lowest numbered palette colour of the (owner proxied) customizable shader, else the representative colour of the MAIN texture, else
    // PackedArgb::solidGray; then 9 percent of the way towards VectorArgb::solidBlack
    static PackedArgb computeRepresentativeColor(const Shader &shader);
    // its two parts after the shader queries (public for the differential test): the palette choice over getHueInfo's lists (false: no candidate left after a
    // leading "index_color_0") and the final darkening
    static bool selectHueColor(const std::vector<const std::string *> &names, const std::vector<PackedArgb> &colors, PackedArgb &color);
    static PackedArgb darkenRepresentativeColor(const PackedArgb &color);

    // ---- GPU skinning (improvement, no original counterpart) --------------------------------------------------------------------------------------
    // reads [ClientImprovements] enabled / gpuSkinning (both default on) and, when on, resolves the plugin's Recon_GetSkinningApi; SetupClientSkeletalAnimationFull
    // calls it right after install().  Off (or no extension, or a device without vs_2_0 / 256 constants): every primitive draws through the original code path.
    static void configureGpuSkinning(const ConfigFile *config);
    static bool isGpuSkinningEnabled();
    static const GpuSkinningApi *getGpuSkinningApi();
    // tests: an API of the test's own (NULL: none) and the switch, as configureGpuSkinning would set them
    static void setGpuSkinningForTesting(const GpuSkinningApi *api, bool enabled);
    struct GpuSkinningStatistics
    {
        unsigned framesCounted = 0;      // frames with at least one skinned primitive drawn
        unsigned gpuDraws = 0;           // prepareToDraw calls that skinned on the GPU
        unsigned cpuDraws = 0;           // prepareToDraw calls that skinned on the CPU while GPU skinning was on
        unsigned cpuNoSkinning = 0;      //   of those: SM_noSkinning
        unsigned cpuShadow = 0;          //   volumetric skeletal shadow
        unsigned cpuIneligible = 0;      //   the mesh does not fit (influences, palette, format)
        unsigned cpuShaderRefused = 0;   //   a pass of the shader has no skinned variant
        unsigned cpuKeepFrame = 0;       //   an every-other-frame skip right after CPU skinning (the frame keeps the CPU's vertices)
        unsigned eligiblePrimitives = 0; // primitives evaluated for the GPU path: fit / do not fit
        unsigned ineligiblePrimitives = 0;
        unsigned materializations = 0;   // CPU skinning replayed from the recorded palette for a consumer of the skinned vertices
        unsigned passMisses = 0;         // passes of GPU skinned draws whose selected vertex program had no skinned variant (must stay 0)
        unsigned batchRecords = 0;       // skinnings the batch renderer's GPU path recorded (recordBatchSkinning)
        double skinningMilliseconds = 0.0;   // QueryPerformanceCounter time in prepareToDraw (only with SWG_W31_02_TIMING=1)
    };
    static GpuSkinningStatistics getGpuSkinningStatistics();
    static void resetGpuSkinningStatistics();
    // per primitive, for the tests
    bool wasLastDrawGpuSkinned() const;
    bool isGpuSkinningEligible() const;                                  // evaluates the mesh on first use
    const std::string &getGpuIneligibleReason() const;
    const StaticVertexBuffer *getGpuVertexBuffer() const;               // the bind pose buffer (NULL until evaluated / when not eligible)
    const std::vector<int> &getGpuBones() const;                        // local palette index -> transform index
    const std::vector<float> &getGpuPaletteRows() const;                // the rows of the last GPU skinning (3 float4 per bone)
    unsigned getGpuLayoutKey(bool hard) const;
    const SystemVertexBuffer *getSystemVertexBufferForTesting() const { return m_systemVertexBuffer; }
    void materializeCpuSkinningForTesting() const { materializeCpuSkinning(); }

    // ---- the batch renderer on the GPU skinning path (improvement, no original counterpart) -----------------------------------------------------------
    // FullGeometrySkeletalAppearanceBatchRenderer ([ClientImprovements] gpuBatchSkinning) draws a batched appearance from vertex buffers of its own (bind pose,
    // the primitive's representative colour, the blend sets) with a palette of the appearance's transform times the skinning transforms, instead of skinning into the
    // system vertex buffer here and transforming every vertex into world space on the CPU.  These record the skinning exactly as skinIntoSystemVertexBufferForBatch
    // would have done it, so collide / the extent / a later CPU draw get the same vertices (materializeCpuSkinning replays it).
    struct BatchSkinningDecision
    {
        bool skin = false;               // this frame skins (else the last skinning is kept: every other frame skinning, SM_noSkinning after the first)
        bool hard = false;               // the vertices are (or were) hard skinned: the first transform at full weight
    };
    unsigned getBatchSerial() const;                                                    // unique per primitive (a reused address gets a new one)
    // the mesh fits a palette draw: bones = its transform indices (sorted), influences = the most of a vertex; false: the CPU path
    bool getBatchGpuMesh(const std::vector<int> *&bones, int &influences) const;
    // pure: what this frame's skinIntoSystemVertexBufferForBatch would do; false when the GPU path can not reproduce it (the kept skinning was a CPU one)
    bool decideBatchSkinning(BatchSkinningDecision &decision) const;
    // records the decision (a skinning frame: the palette of the bones, m_hasBeenSkinned) and evaluates the skeleton as skinIntoSystemVertexBufferForBatch does
    void recordBatchSkinning(const BatchSkinningDecision &decision) const;
    // the 16 floats (PoseModelTransform, the matrix stored by columns, translation last) of local bone `localBone` of the last recorded skinning; NULL without one
    const float *getRecordedBone(size_t localBone) const;
    // the batch vertices (format: position, normal, colour 0, texture coordinate sets 0..1 (or 0..3) of four floats): bind pose position / normal, `color`, the
    // weights and the palette offsets 3 * groupIndexOfTransform[transform index]
    void writeBatchVertices(uint8_t *data, const VertexBufferDescriptor &descriptor, const std::vector<int> &groupIndexOfTransform, PackedArgb color, bool eight) const;

private:
    struct GpuSkinning;
    void prepareToDrawOnCpu() const;
    bool prepareToDrawOnGpu() const;
    void drawGpuSkinned() const;
    GpuSkinning &gpuSkinning(bool buildBuffer) const;                    // created and evaluated on first use (the GPU skinning vertex buffer only with buildBuffer)
    void materializeCpuSkinning() const;
    void replayGpuSkinning(bool hard, bool updatesExtent, const std::vector<float> &palette) const;
    SoftwareBlendSkeletalShaderPrimitive(const SoftwareBlendSkeletalShaderPrimitive &);
    SoftwareBlendSkeletalShaderPrimitive &operator=(const SoftwareBlendSkeletalShaderPrimitive &);

    void initialize(const MeshConstructionHelper &mesh, int shaderIndex, bool useMultiStreamVertexBuffers);
    void fillConstantVertexBufferData(const MeshConstructionHelper &mesh, int shaderIndex, uint8_t *data, const VertexBufferDescriptor &descriptor) const;
    void skinData(const PoseModelTransform *transformArray, SystemVertexBuffer &destination) const;
    const PoseModelTransform *getSkinningTransforms() const;     // the display skeleton of the lod: Skeleton::getBindPoseModelToRootTransforms

    Shader                         *m_shader;                    // +4
    SkeletalAppearance2            &m_appearance;                // +8
    int                             m_lodIndex;                  // +0xc
    DynamicVertexBuffer            *m_dynamicVertexBuffer;       // +0x14
    StaticVertexBuffer             *m_staticVertexBuffer;        // +0x18
    SystemVertexBuffer             *m_systemVertexBuffer;        // +0x1c
    VertexBufferVector             *m_vertexBufferVector;        // +0x20
    StaticIndexBuffer              *m_indexBuffer;               // +0x24
    mutable void                   *m_shadowVolume;              // +0x3c ShadowVolume * (animating; created / deleted by prepareToDraw, deleted by the destructor)
    SoftwareBlend::Mesh             m_mesh;                      // +0x10 render commands, +0x28 vertex count, +0x2c..+0x38 source data, +0x48 / +0x4c dot3
    mutable SkinningMode            m_skinningMode;              // +0x40
    mutable bool                    m_hasBeenSkinned;            // +0x44
    bool                            m_everyOtherFrameSkinningEnabled;   // +0x4d
    mutable bool                    m_representativeColorValid;  // +0x4e
    mutable PackedArgb              m_representativeColor;       // +0x50
    mutable BoxExtent               m_extent;                    // +0x54
    mutable GpuSkinning            *m_gpu;                       // GPU skinning (improvement): NULL until the GPU path first looks at this primitive (always NULL with the key off)
};

#endif
