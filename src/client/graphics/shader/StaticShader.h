// StaticShader.h -- the per-use instance of a StaticShaderTemplate.  It overrides, copy-on-write, the template's materials, textures,
// texture-coordinate sets, texture factors / scrolls and alpha / stencil reference values, and owns the plugin side StaticShaderGraphicsData.
//
//
// Function addresses
//   life cycle install (a MemoryBlockManager of 0x40 byte elements) operator new operator delete
//                StaticShader(const StaticShaderTemplate &) StaticShader(const StaticShaderTemplate &, Modifiable)
//                StaticShader(const StaticShader &) ~StaticShader (deleting form, vtable slot 9)
//   virtuals convertToModifiableShader (slot 0) obeysCustomizationData (false) prepareToView (returns *this)
//                usesVertexShader (returns +0x13) getStaticShader (this)
//   queries fetchModifiable createGlData getTextureSortKey getShaderTemplateSortKey
//                getShaderImplementationSortKey setPhaseTag containsPrecalculatedVertexLighting
//                setObeysLightScale
//   setters setMaterial setTexture setTextureCoordinateSet setAlphaTestReferenceValue
//                setStencilReferenceValue setTextureFactor setTextureScroll
//   getters getMaterial getTextureTags getTextureData getTexture getTextureCoordinateSet
//                getTextureFactor getTextureScroll getAlphaTestReferenceValue getStencilReferenceValue
//                hasMaterial hasTexture hasTextureFactor hasTextureScroll
//   graphics data  vtable: slot 0 destructor, slot 1 update(const StaticShader &), slot 2 getTextureSortKey
//
// Where this differs from retail: setMaterial / setTextureCoordinateSet / setAlphaTestReferenceValue / setStencilReferenceValue write through
// map::end() when the tag is missing (and dereference a null map when the shader has none); here a missing tag is not written (the graphics data is
// still updated) and a shader without the map warns and ignores the call.  setTexture on a shader without any textures dereferences null in retail;
// here it warns.
#ifndef SWG_CLIENT_GRAPHICS_SHADER_STATICSHADER_H
#define SWG_CLIENT_GRAPHICS_SHADER_STATICSHADER_H

#include "Shader.h"
#include "StaticShaderTemplate.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../ClientGraphics/EngineObjectLayout.h"      // the fields the graphics plugin reads, per architecture

class MemoryBlockManager;
class Texture;

// vtable: the destructor is, update is slot 1, getTextureSortKey slot 2
class StaticShaderGraphicsData
{
public:
    virtual ~StaticShaderGraphicsData();
    virtual void update(const StaticShader &owner) = 0;
    virtual int getTextureSortKey() const = 0;
};

class StaticShader : public Shader {
    friend StaticShaderTemplate;
public:
    static void install();
    static void remove();
    static void *operator new(size_t byteCount);
    static void operator delete(void *block);

    // Shader virtuals: prepareToView, usesVertexShader, convertToModifiableShader
    //      obeysCustomizationData, getStaticShader (const / mutable)
    virtual const StaticShader &prepareToView() const;
    virtual bool usesVertexShader() const;
    virtual Shader *convertToModifiableShader() const;
    virtual bool obeysCustomizationData() const;
    virtual const StaticShader *getStaticShader() const;
    virtual StaticShader *getStaticShader();

    // ---- identity and sort keys ----
    StaticShader *fetchModifiable() const;
    const StaticShaderTemplate &getStaticShaderTemplate() const
    {
        return static_cast<const StaticShaderTemplate &>(getShaderTemplate());
    }
    bool addedDot3Placeholder() const { return m_addedDot3Placeholder; }
    bool isValid() const { return m_graphicsData != nullptr; }
    int  getNumberOfPasses() const { return m_numberOfPasses; }
    int  getPhase() const { return m_phase; }
    void setPhaseTag(Tag phaseTag);
    int  getShaderTemplateSortKey() const;
    int  getShaderImplementationSortKey() const;
    int  getTextureSortKey() const;
    bool obeysLightScale() const { return m_obeysLightScale; }
    void setObeysLightScale(bool obeysLightScale);
    bool containsPrecalculatedVertexLighting() const;

    // ---- per-use overrides ----
    void setMaterial(Tag tag, const Material &material);
    void setTexture(Tag tag, const Texture &texture);
    void setTextureCoordinateSet(Tag tag, uint8_t textureCoordinateSet);
    void setTextureFactor(Tag tag, uint32_t textureFactor);
    void setTextureScroll(Tag tag, const StaticShaderTemplate::TextureScroll &textureScroll);
    void setAlphaTestReferenceValue(Tag tag, uint8_t alphaReferenceValue);
    void setStencilReferenceValue(Tag tag, uint32_t stencilReferenceValue);

    bool getMaterial(Tag tag, Material &out) const;
    void getTextureTags(std::vector<Tag> &out) const;
    bool getTextureData(Tag tag, StaticShaderTemplate::TextureData &out) const;
    bool getTexture(Tag tag, const Texture *&out) const;
    bool getTextureCoordinateSet(Tag tag, uint8_t &out) const;
    bool getTextureFactor(Tag tag, uint32_t &out) const;
    bool getTextureScroll(Tag tag, StaticShaderTemplate::TextureScroll &out) const;
    bool getAlphaTestReferenceValue(Tag tag, uint8_t &out) const;
    bool getStencilReferenceValue(Tag tag, uint32_t &out) const;

    // existence checks: material, texture, texture factor, texture scroll
    bool hasMaterial(Tag tag) const;
    bool hasTexture(Tag tag) const;
    bool hasTextureFactor(Tag tag) const;
    bool hasTextureScroll(Tag tag) const;

    // test and plugin support
    const StaticShaderGraphicsData *getGraphicsData() const { return m_graphicsData; }
    bool isShared() const { return m_shared; }

private:
    enum Modifiable
    {
        modifiable
    };
    explicit StaticShader(const StaticShaderTemplate &source);
    StaticShader(const StaticShaderTemplate &source, Modifiable);
    StaticShader(const StaticShader &original);
    virtual ~StaticShader();
    StaticShader();
    StaticShader &operator=(const StaticShader &);
    void createGlData() const;
    void initFromTemplate(const StaticShaderTemplate &source, bool sharesMaps); // the body both template constructors share

    static MemoryBlockManager *ms_memoryBlockManager;

    // short names for the template's map types
    using MaterialMap = StaticShaderTemplate::MaterialMap;
    using TextureDataMap = StaticShaderTemplate::TextureDataMap;
    using TextureCoordinateSetMap = StaticShaderTemplate::TextureCoordinateSetMap;
    using TextureFactorMap = StaticShaderTemplate::TextureFactorMap;
    using TextureScrollMap = StaticShaderTemplate::TextureScrollMap;
    using AlphaTestReferenceValueMap = StaticShaderTemplate::AlphaTestReferenceValueMap;
    using StencilReferenceValueMap = StaticShaderTemplate::StencilReferenceValueMap;

    // data members in object order (offsets in the header comment; the total size is pinned by the assert below)
    mutable StaticShaderGraphicsData *m_graphicsData;                          // +0x0c
    bool m_shared, m_addedDot3Placeholder, m_obeysLightScale;                  // +0x10, +0x11, +0x12
    mutable bool m_usesVertexShader;                                           // +0x13
    mutable int m_phase, m_numberOfPasses, m_textureSortKey;                   // +0x14, +0x18, +0x1c
    const int m_shaderImplementationSortKey;                                   // +0x20
    MaterialMap *m_materialMap;                                                // +0x24
    TextureDataMap *m_textureDataMap;                                          // +0x28
    TextureCoordinateSetMap *m_textureCoordinateSetMap;                        // +0x2c
    TextureFactorMap *m_textureFactorMap;                                      // +0x30
    TextureScrollMap *m_textureScrollMap;                                      // +0x34
    AlphaTestReferenceValueMap *m_alphaTestReferenceValueMap;                  // +0x38
    StencilReferenceValueMap *m_stencilReferenceValueMap;                      // +0x3c

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(StaticShader, m_graphicsData) == EngineObjectLayout::StaticShader::graphicsData &&
                            offsetof(StaticShader, m_obeysLightScale) == EngineObjectLayout::StaticShader::obeysLightScale, "StaticShader: the fields the plugin reads");
    }
};

SWG_ORIGINAL_LAYOUT(sizeof(StaticShader) == 0x40, "the MemoryBlockManager element size");

#endif
