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
// map::end() when the tag is missing (and dereference a null map when the shader has none); here they warn and ignore the call.  setTexture on a
// shader without any textures dereferences null in retail; here it warns.
#ifndef SWG_CLIENT_GRAPHICS_SHADER_STATICSHADER_H
#define SWG_CLIENT_GRAPHICS_SHADER_STATICSHADER_H

#include "Shader.h"
#include "StaticShaderTemplate.h"

#include <vector>

class MemoryBlockManager;
class Texture;

// vtable: the destructor is slot 0, update is slot 1, getTextureSortKey slot 2
class StaticShaderGraphicsData
{
public:
    virtual ~StaticShaderGraphicsData(); virtual void update(const StaticShader &owner) = 0; virtual int getTextureSortKey() const = 0;
};

class StaticShader : public Shader {
    friend StaticShaderTemplate;
public:
    static void install(); static void remove();
    static void *operator new(size_t byteCount); static void operator delete(void *block);

    // Shader virtuals: prepareToView, usesVertexShader, convertToModifiableShader
    //      obeysCustomizationData, getStaticShader (const / mutable)
    virtual const StaticShader &prepareToView() const; virtual bool usesVertexShader() const;
    virtual Shader *convertToModifiableShader() const; virtual bool obeysCustomizationData() const;
    virtual const StaticShader *getStaticShader() const; virtual StaticShader *getStaticShader();

    // ---- identity and sort keys ----
    StaticShader *fetchModifiable() const;
    const StaticShaderTemplate &getStaticShaderTemplate() const
    {
        return static_cast<const StaticShaderTemplate &>(getShaderTemplate());
    }
    bool addedDot3Placeholder() const { return m_addedDot3Placeholder; } bool isValid() const { return m_graphicsData != nullptr; }
    int  getNumberOfPasses() const { return m_numberOfPasses; } int getPhase() const { return m_phase; } void setPhaseTag(Tag phaseTag);
    int  getShaderTemplateSortKey() const; int getShaderImplementationSortKey() const; int getTextureSortKey() const;
    bool obeysLightScale() const { return m_obeysLightScale; } void setObeysLightScale(bool value);
    bool containsPrecalculatedVertexLighting() const;

    // ---- per-use overrides ----
    void setMaterial(Tag key, const Material &value);
    void setTexture(Tag key, const Texture &value);
    void setTextureCoordinateSet(Tag key, uint8_t set);
    void setTextureFactor(Tag key, uint32_t argb);
    void setTextureScroll(Tag key, const StaticShaderTemplate::TextureScroll &scroll);
    void setAlphaTestReferenceValue(Tag key, uint8_t reference);
    void setStencilReferenceValue(Tag key, uint32_t reference);

    bool getMaterial(Tag key, Material &out) const;
    void getTextureTags(std::vector<Tag> &out) const;
    bool getTextureData(Tag key, StaticShaderTemplate::TextureData &out) const;
    bool getTexture(Tag key, const Texture *&out) const;
    bool getTextureCoordinateSet(Tag key, uint8_t &out) const;
    bool getTextureFactor(Tag key, uint32_t &out) const;
    bool getTextureScroll(Tag key, StaticShaderTemplate::TextureScroll &out) const;
    bool getAlphaTestReferenceValue(Tag key, uint8_t &out) const;
    bool getStencilReferenceValue(Tag key, uint32_t &out) const;

    // existence checks: material, texture, texture factor, texture scroll
    bool hasMaterial(Tag key) const; bool hasTexture(Tag key) const; bool hasTextureFactor(Tag key) const; bool hasTextureScroll(Tag key) const;

    // test and plugin support
    const StaticShaderGraphicsData *getGraphicsData() const { return m_graphicsData; } bool isShared() const { return m_shared; }

private:
    enum Modifiable
    {
        modifiable
    };
    explicit StaticShader(const StaticShaderTemplate &source);
    StaticShader(const StaticShaderTemplate &source, Modifiable);
    StaticShader(const StaticShader &original);
    virtual ~StaticShader();
    StaticShader(); StaticShader &operator=(const StaticShader &);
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
    bool m_shared, m_addedDot3Placeholder, m_obeysLightScale; mutable bool m_usesVertexShader;   // +0x10, +0x11, +0x12, +0x13
    mutable int m_phase, m_numberOfPasses, m_textureSortKey; const int m_shaderImplementationSortKey;   // +0x14, +0x18, +0x1c, +0x20
    MaterialMap *m_materialMap; TextureDataMap *m_textureDataMap; TextureCoordinateSetMap *m_textureCoordinateSetMap;   // +0x24, +0x28, +0x2c
    TextureFactorMap *m_textureFactorMap; TextureScrollMap *m_textureScrollMap;                                           // +0x30, +0x34
    AlphaTestReferenceValueMap *m_alphaTestReferenceValueMap; StencilReferenceValueMap *m_stencilReferenceValueMap;       // +0x38, +0x3c
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(StaticShader) == 0x40, "the MemoryBlockManager element size");
#endif

#endif
