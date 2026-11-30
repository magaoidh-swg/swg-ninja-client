// TextureRendererShaderPrimitive.h -- pass-through ShaderPrimitive that carries TextureRenderers on top of another ShaderPrimitive: before the primitive is
// drawn the renderers' baked textures are assigned to the shader's texture slots.
//
#ifndef SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERERSHADERPRIMITIVE_H
#define SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERERSHADERPRIMITIVE_H

#include "Tag.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <cstddef>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MemoryBlockManager;
class TextureRenderer;

class TextureRendererShaderPrimitive : public ShaderPrimitive
{
public:
    typedef std::vector<TextureRenderer *> TextureRendererVector;
    typedef std::vector<Tag>               TagVector;

    static void install();
    static void remove();
    static bool isInstalled() { return ms_installed; }

    static void *operator new(size_t size);
    static void  operator delete(void *data);

    explicit TextureRendererShaderPrimitive(ShaderPrimitive *shaderPrimitive);
    TextureRendererShaderPrimitive(ShaderPrimitive *shaderPrimitive, const TextureRendererVector &textureRenderers, const TagVector &textureTags);
    virtual ~TextureRendererShaderPrimitive();

    void                   addTextureRenderer(TextureRenderer &textureRenderer, Tag textureTag);

    ShaderPrimitive       &getRealShaderPrimitive() { return *m_shaderPrimitive; }
    const ShaderPrimitive &getRealShaderPrimitive() const { return *m_shaderPrimitive; }

    virtual void                 getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const;   // slot 1
    virtual float                alter(float deltaTime);                                            // slot 2
    virtual const StaticShader  &prepareToView() const;                                             // slot 3
    virtual const Vector         getPosition_w() const;                                             // slot 4
    virtual float                getDepthSquaredSortKey() const;                                    // slot 5
    virtual int                  getVertexBufferSortKey() const;                                    // slot 6
    virtual void                 prepareToDraw() const;                                             // slot 7
    virtual void                 draw() const;                                                      // slot 8
    virtual void                 setCustomizationData(CustomizationData *customizationData);        // slot 9
    virtual void                 addCustomizationVariables(CustomizationData &customizationData) const;   // slot 10
    virtual void                 calculateSkinnedGeometryNow();                                     // slot 11
    virtual void                 setSkinningMode(SkinningMode skinningMode);                        // slot 12
    virtual bool                 isReady() const;                                                   // slot 13
    virtual bool                 collide(const Vector &start_o, const Vector &end_o, CollisionInfo &result) const;   // slot 14

    virtual SoftwareBlendSkeletalShaderPrimitive       *asSoftwareBlendSkeletalShaderPrimitive();          // slot 16
    virtual SoftwareBlendSkeletalShaderPrimitive const *asSoftwareBlendSkeletalShaderPrimitive() const;   // slot 15
    virtual TextureRendererShaderPrimitive             *asTextureRendererShaderPrimitive();               // slot 18
    virtual TextureRendererShaderPrimitive const       *asTextureRendererShaderPrimitive() const;         // slot 17

    // reconstruction helpers (tests)
    size_t                       getTextureRendererCount() const { return m_textureRendererInfoVector->size(); }
    TextureRenderer             *getTextureRenderer(size_t i) const { return (*m_textureRendererInfoVector)[i].m_textureRenderer; }
    Tag                          getTextureTag(size_t i) const { return (*m_textureRendererInfoVector)[i].m_textureTag; }

private:
    struct TextureRendererInfo
    {
        TextureRendererInfo(TextureRenderer *textureRenderer, Tag textureTag) : m_textureRenderer(textureRenderer), m_textureTag(textureTag) {}
        TextureRenderer *m_textureRenderer;    // +0
        Tag              m_textureTag;         // +4
    };
    typedef std::vector<TextureRendererInfo> TextureRendererInfoVector;

    TextureRendererShaderPrimitive();
    TextureRendererShaderPrimitive(const TextureRendererShaderPrimitive &);
    TextureRendererShaderPrimitive &operator=(const TextureRendererShaderPrimitive &);

    static bool                ms_installed;
    static MemoryBlockManager *ms_memoryBlockManager;

    ShaderPrimitive           *m_shaderPrimitive;           // +4
    TextureRendererInfoVector *m_textureRendererInfoVector; // +8
};

SWG_ORIGINAL_LAYOUT(sizeof(TextureRendererShaderPrimitive) == 0xc, "TextureRendererShaderPrimitive is 0xc bytes (MemoryBlockManager element size)");

#endif
