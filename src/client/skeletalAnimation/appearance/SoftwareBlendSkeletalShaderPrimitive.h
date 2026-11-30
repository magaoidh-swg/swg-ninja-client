// SoftwareBlendSkeletalShaderPrimitive.h -- the ShaderPrimitive that draws one shader's share of a skeletal mesh: CPU-skinned every frame into a system vertex buffer,
// copied into a dynamic vertex buffer and drawn with its render commands (indexed triangle lists / strips).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SOFTWAREBLENDSKELETALSHADERPRIMITIVE_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SOFTWAREBLENDSKELETALSHADERPRIMITIVE_H

#include "BoxExtent.h"
#include "Colors.h"
#include "SoftwareBlendSkinning.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <string>
#include <vector>

class DynamicVertexBuffer;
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
    // binds MeshAssetServices (the texture renderer cache of the .mgn load) to TextureRendererList; call after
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

    // the FullGeometrySkeletalAppearanceBatchRenderer side -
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

private:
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
};

#endif
