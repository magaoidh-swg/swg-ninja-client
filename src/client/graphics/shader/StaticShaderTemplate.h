// StaticShaderTemplate.h -- ShaderTemplate for FORM SSHT: effect + materials + textures + texture-coordinate sets + texture factors /
// scrolls + alpha / stencil reference values.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_STATICSHADERTEMPLATE_H
#define SWG_CLIENT_GRAPHICS_SHADER_STATICSHADERTEMPLATE_H

#include "Material.h"
#include "Shader.h"
#include "Tag.h"

#include <cstdint>
#include <map>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../ClientGraphics/EngineObjectLayout.h"      // the fields the graphics plugin reads, per architecture

class Iff;
class MemoryBlockManager;
class ShaderEffect;
class ShaderImplementation;
class Texture;
class StaticShader;

class StaticShaderTemplate : public ShaderTemplate
{
    friend class StaticShader;
public:
    enum TextureAddress { TA_wrap, TA_mirror, TA_clamp, TA_border, TA_mirrorOnce, TA_invalid };
    enum TextureFilter { TF_none, TF_point, TF_linear, TF_anisotropic, TF_flatCubic, TF_gaussianCubic, TF_invalid };

    // Layout shared with the plugin (StaticShader::getTextureData copies 9 dwords).
    struct TextureData
    {
        bool            placeholder;           // +0x00
        TextureAddress  addressU;              // +0x04
        TextureAddress  addressV;              // +0x08
        TextureAddress  addressW;              // +0x0c
        TextureFilter   mipFilter;             // +0x10
        TextureFilter   minificationFilter;    // +0x14
        TextureFilter   magnificationFilter;   // +0x18
        int             maxAnisotropy;         // +0x1c
        const Texture  *texture;               // +0x20
    };
    struct TextureScroll { float u1, v1, u2, v2; };

    typedef std::map<Tag, Material>       MaterialMap;
    typedef std::map<Tag, TextureData>    TextureDataMap;
    typedef std::map<Tag, uint8_t>        TextureCoordinateSetMap;
    typedef std::map<Tag, uint32_t>       TextureFactorMap;
    typedef std::map<Tag, TextureScroll>  TextureScrollMap;
    typedef std::map<Tag, uint8_t>        AlphaTestReferenceValueMap;
    typedef std::map<Tag, uint32_t>       StencilReferenceValueMap;

    static void install(bool preloadStaticShaderTemplates);
    static void remove();
    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    virtual const Shader *fetchShader() const;
    virtual Shader       *fetchModifiableShader() const;
    virtual bool          isOpaqueSolid() const;
    virtual bool          isCollidable() const;
    virtual bool          castsShadows() const;
    virtual bool          containsPrecalculatedVertexLighting() const;

    const ShaderEffect   &getShaderEffect() const;
    int                   getShaderImplementationSortKey() const;
    bool                  getTextureCoordinateSetTag(Tag tag, uint8_t &index) const;
    uint8_t               getTextureCoordinateSetUsageMask() const;
    bool                  hasTextureData(Tag tag) const;                               // reconstruction helper

    // read access for tests and the plugin side
    const MaterialMap *getMaterialMap() const { return m_materialMap; }
    const TextureDataMap *getTextureDataMap() const { return m_textureDataMap; }
    const TextureCoordinateSetMap *getTextureCoordinateSetMap() const { return m_textureCoordinateSetMap; }
    const TextureFactorMap *getTextureFactorMap() const { return m_textureFactorMap; }
    const TextureScrollMap *getTextureScrollMap() const { return m_textureScrollMap; }
    const AlphaTestReferenceValueMap *getAlphaTestReferenceValueMap() const { return m_alphaTestReferenceValueMap; }
    const StencilReferenceValueMap *getStencilReferenceValueMap() const { return m_stencilReferenceValueMap; }
    bool addedDot3Placeholder() const { return m_addedDot3Placeholder; }

    static ShaderTemplate *create(const CrcString &name, Iff &iff);

private:
    StaticShaderTemplate(const CrcString &name, Iff &iff);
    virtual ~StaticShaderTemplate();
    void destroyStaticShader(const StaticShader &staticShader) const;
    void load(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_texture(Iff &iff);
    void loadTextureVersion(Iff &iff, int version);   // serves load_texture_0000 / _0001 / _0002
    void loadTexturePayload(Iff &iff, Tag tag, TextureData &textureData);   // shared tail of the three texture loaders
    void loadBody(Iff &iff, const ShaderImplementation *implementation, bool hasScrolls);   // MATS..SRVS (0000 without TSNS, 0001 with)
    StaticShaderTemplate(const StaticShaderTemplate &);
    StaticShaderTemplate &operator=(const StaticShaderTemplate &);

    static MemoryBlockManager *ms_memoryBlockManager;

    const ShaderEffect         *m_effect;                       // +0x18
    MaterialMap                *m_materialMap;                  // +0x1c
    TextureDataMap             *m_textureDataMap;               // +0x20
    TextureCoordinateSetMap    *m_textureCoordinateSetMap;      // +0x24
    TextureFactorMap           *m_textureFactorMap;             // +0x28
    TextureScrollMap           *m_textureScrollMap;             // +0x2c
    AlphaTestReferenceValueMap *m_alphaTestReferenceValueMap;   // +0x30
    StencilReferenceValueMap   *m_stencilReferenceValueMap;     // +0x34
    mutable const StaticShader *m_staticShader;                 // +0x38
    bool                        m_addedDot3Placeholder;         // +0x3c

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(StaticShaderTemplate, m_effect) == EngineObjectLayout::StaticShaderTemplate::effect, "StaticShaderTemplate: the effect the plugin reads");
    }
};

SWG_ORIGINAL_LAYOUT(sizeof(StaticShaderTemplate::TextureData) == 0x24, "TextureData is 9 dwords (StaticShader::getTextureData)");
SWG_ORIGINAL_LAYOUT(sizeof(StaticShaderTemplate) == 0x40, "StaticShaderTemplate is 0x40 bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(offsetof(StaticShaderTemplate::TextureData, texture) == 0x20, "TextureData::texture");
// the plugin copies the whole value (StaticShader::getTextureData), so its size and fields are the plugin's on every architecture
SWG_PORTABLE_LAYOUT(sizeof(StaticShaderTemplate::TextureData) == EngineObjectLayout::StaticShaderTemplateTextureData::size &&
                    offsetof(StaticShaderTemplate::TextureData, addressU) == EngineObjectLayout::StaticShaderTemplateTextureData::addressU &&
                    offsetof(StaticShaderTemplate::TextureData, maxAnisotropy) == EngineObjectLayout::StaticShaderTemplateTextureData::maxAnisotropy &&
                    offsetof(StaticShaderTemplate::TextureData, texture) == EngineObjectLayout::StaticShaderTemplateTextureData::texture,
                    "StaticShaderTemplate::TextureData as the plugin reads it");

#endif
