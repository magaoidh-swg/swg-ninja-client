// StaticShader.cpp -- see StaticShader.h.
#include "StaticShader.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "ShaderEffect.h"
#include "ShaderHost.h"
#include "ShaderImplementation.h"

namespace
{
    const Tag TAG_DOT3 = TAG_STR("DOT3");

    // Calls StaticShaderGraphicsData::update (vtable slot 1). The retail code dereferences the pointer unconditionally; an invalid shader (no
    // graphics data because no implementation is supported) would crash there, we skip the call.
    template <class Data, class S> void updateGraphicsData(Data *data, const S &shader) { if (data) data->update(shader); }

    template <class Map> Map *copyMapIfShared(Map *current, Map *templateMap)
    {
        if (current == templateMap)
            return new Map(*templateMap);
        return current;
    }
}

MemoryBlockManager *StaticShader::ms_memoryBlockManager = nullptr;

StaticShaderGraphicsData::~StaticShaderGraphicsData() {}

void StaticShader::install()
{
    ms_memoryBlockManager = new MemoryBlockManager("StaticShader", true, static_cast<int>(sizeof(StaticShader)), 0, 0, 0);
    ExitChain::add(remove, "StaticShader::remove()");
}

void StaticShader::remove()
{
    delete ms_memoryBlockManager;
    ms_memoryBlockManager = nullptr;
}

void *StaticShader::operator new(size_t)
{
    if (!ms_memoryBlockManager)
        Fatal("StaticShader::operator new: StaticShader::install has not been called");
    return ms_memoryBlockManager->allocate();
}

void StaticShader::operator delete(void *pointer)
{
    if (!ms_memoryBlockManager)
        Fatal("StaticShader::operator delete: StaticShader::install has not been called");
    ms_memoryBlockManager->free(pointer);
}

// ---------------------------------------------------------------------------------------------------------------------------------
StaticShader::StaticShader(const StaticShaderTemplate &t)
    : Shader(t), m_graphicsData(nullptr), m_shared(true), m_addedDot3Placeholder(t.m_addedDot3Placeholder),
      m_obeysLightScale(ShaderHost::services().enableLightScaling), m_usesVertexShader(false), m_phase(-1), m_numberOfPasses(0), m_textureSortKey(0),
      m_shaderImplementationSortKey(t.getShaderImplementationSortKey()),
      m_materialMap(t.m_materialMap), m_textureDataMap(t.m_textureDataMap), m_textureCoordinateSetMap(t.m_textureCoordinateSetMap),
      m_textureFactorMap(t.m_textureFactorMap), m_textureScrollMap(t.m_textureScrollMap),
      m_alphaTestReferenceValueMap(t.m_alphaTestReferenceValueMap), m_stencilReferenceValueMap(t.m_stencilReferenceValueMap)
{
    initFromTemplate(t, true);
}

StaticShader::StaticShader(const StaticShaderTemplate &t, Modifiable)
    : Shader(t), m_graphicsData(nullptr), m_shared(false), m_addedDot3Placeholder(t.m_addedDot3Placeholder),
      m_obeysLightScale(ShaderHost::services().enableLightScaling), m_usesVertexShader(false), m_phase(-1), m_numberOfPasses(0), m_textureSortKey(0),
      m_shaderImplementationSortKey(t.getShaderImplementationSortKey()),
      m_materialMap(t.m_materialMap), m_textureDataMap(t.m_textureDataMap), m_textureCoordinateSetMap(t.m_textureCoordinateSetMap),
      m_textureFactorMap(t.m_textureFactorMap), m_textureScrollMap(t.m_textureScrollMap),
      m_alphaTestReferenceValueMap(t.m_alphaTestReferenceValueMap), m_stencilReferenceValueMap(t.m_stencilReferenceValueMap)
{
    initFromTemplate(t, false);
}

void StaticShader::initFromTemplate(const StaticShaderTemplate &t, bool)
{
    const ShaderImplementation *shaderImplementation = t.getShaderEffect().getActiveShaderImplementation();
    if (shaderImplementation)
    {
        m_phase = shaderImplementation->getPhase();
        m_numberOfPasses = shaderImplementation->getNumberOfPasses();
        createGlData();
    }
}

StaticShader::StaticShader(const StaticShader &s)
    : Shader(s), m_graphicsData(nullptr), m_shared(false), m_addedDot3Placeholder(s.m_addedDot3Placeholder), m_obeysLightScale(s.m_obeysLightScale),
      m_usesVertexShader(s.m_usesVertexShader), m_phase(s.m_phase), m_numberOfPasses(s.m_numberOfPasses), m_textureSortKey(s.m_textureSortKey),
      m_shaderImplementationSortKey(s.m_shaderImplementationSortKey),
      m_materialMap(s.m_materialMap), m_textureDataMap(s.m_textureDataMap), m_textureCoordinateSetMap(s.m_textureCoordinateSetMap),
      m_textureFactorMap(s.m_textureFactorMap), m_textureScrollMap(s.m_textureScrollMap),
      m_alphaTestReferenceValueMap(s.m_alphaTestReferenceValueMap), m_stencilReferenceValueMap(s.m_stencilReferenceValueMap)
{
    // copy everything that has been changed right away, because the data might change underneath us without us knowing
    const StaticShaderTemplate &t = getStaticShaderTemplate();
    if (m_materialMap != t.m_materialMap)
        m_materialMap = new StaticShaderTemplate::MaterialMap(*s.m_materialMap);
    if (m_textureDataMap != t.m_textureDataMap)
    {
        m_textureDataMap = new StaticShaderTemplate::TextureDataMap(*s.m_textureDataMap);
        for (StaticShaderTemplate::TextureDataMap::iterator i = m_textureDataMap->begin(); i != m_textureDataMap->end(); ++i)
            if (i->second.texture)
                ShaderHost::services().textureFetch(i->second.texture);
    }
    if (m_textureCoordinateSetMap != t.m_textureCoordinateSetMap)
        m_textureCoordinateSetMap = new StaticShaderTemplate::TextureCoordinateSetMap(*s.m_textureCoordinateSetMap);
    if (m_textureFactorMap != t.m_textureFactorMap)
        m_textureFactorMap = new StaticShaderTemplate::TextureFactorMap(*s.m_textureFactorMap);
    if (m_textureScrollMap != t.m_textureScrollMap)
        m_textureScrollMap = new StaticShaderTemplate::TextureScrollMap(*s.m_textureScrollMap);
    if (m_alphaTestReferenceValueMap != t.m_alphaTestReferenceValueMap)
        m_alphaTestReferenceValueMap = new StaticShaderTemplate::AlphaTestReferenceValueMap(*s.m_alphaTestReferenceValueMap);
    if (m_stencilReferenceValueMap != t.m_stencilReferenceValueMap)
        m_stencilReferenceValueMap = new StaticShaderTemplate::StencilReferenceValueMap(*s.m_stencilReferenceValueMap);
    createGlData();
}

StaticShader::~StaticShader()
{
    const StaticShaderTemplate &t = getStaticShaderTemplate();
    if (m_shared)
        t.destroyStaticShader(*this);
    delete m_graphicsData;
    if (m_materialMap != t.m_materialMap)
        delete m_materialMap;
    m_materialMap = nullptr;
    if (m_textureDataMap != t.m_textureDataMap)
    {
        if (m_textureDataMap)
            for (StaticShaderTemplate::TextureDataMap::iterator i = m_textureDataMap->begin(); i != m_textureDataMap->end(); ++i)
                if (i->second.texture)
                    ShaderHost::services().textureRelease(i->second.texture);
        delete m_textureDataMap;
    }
    m_textureDataMap = nullptr;
    if (m_textureCoordinateSetMap != t.m_textureCoordinateSetMap)
        delete m_textureCoordinateSetMap;
    m_textureCoordinateSetMap = nullptr;
    if (m_textureFactorMap != t.m_textureFactorMap)
        delete m_textureFactorMap;
    m_textureFactorMap = nullptr;
    if (m_textureScrollMap != t.m_textureScrollMap)
        delete m_textureScrollMap;
    m_textureScrollMap = nullptr;
    if (m_alphaTestReferenceValueMap != t.m_alphaTestReferenceValueMap)
        delete m_alphaTestReferenceValueMap;
    m_alphaTestReferenceValueMap = nullptr;
    if (m_stencilReferenceValueMap != t.m_stencilReferenceValueMap)
        delete m_stencilReferenceValueMap;
    m_stencilReferenceValueMap = nullptr;
}

StaticShader *StaticShader::fetchModifiable() const
{
    StaticShader *newShader = new StaticShader(*this);
    newShader->fetch();
    return newShader;
}

Shader *StaticShader::convertToModifiableShader() const
{
    Shader *result = fetchModifiable();
    release();
    return result;
}

bool StaticShader::obeysCustomizationData() const { return false; }
const StaticShader &StaticShader::prepareToView() const { return *this; }
bool StaticShader::usesVertexShader() const { return m_usesVertexShader; }
const StaticShader *StaticShader::getStaticShader() const { return this; }
StaticShader *StaticShader::getStaticShader() { return this; }

void StaticShader::createGlData() const
{
    m_graphicsData = ShaderHost::services().createStaticShaderGraphicsData(*this);
    if (m_graphicsData)
        m_textureSortKey = m_graphicsData->getTextureSortKey();
}

int StaticShader::getTextureSortKey() const { return m_textureSortKey; }
int StaticShader::getShaderTemplateSortKey() const { return static_cast<int>(reinterpret_cast<intptr_t>(&getStaticShaderTemplate())); }
int StaticShader::getShaderImplementationSortKey() const { return m_shaderImplementationSortKey; }
void StaticShader::setPhaseTag(Tag tag) { m_phase = ShaderHost::services().getPhase(tag); }
bool StaticShader::containsPrecalculatedVertexLighting() const { return getStaticShaderTemplate().containsPrecalculatedVertexLighting(); }
void StaticShader::setObeysLightScale(bool obeysLightScale) { m_obeysLightScale = obeysLightScale; }

// ---------------------------------------------------------------------------------------------------------------------------------
void StaticShader::setMaterial(Tag tag, const Material &material)
{
    if (!m_materialMap)
    {
        Warning("Shader has no materials to set");
        return;
    }
    m_materialMap = copyMapIfShared(m_materialMap, getStaticShaderTemplate().m_materialMap);
    StaticShaderTemplate::MaterialMap::iterator i = m_materialMap->find(tag);
    // has no not-found check: a missing tag stores into the end node (the STLport header, allocated node sized, never read back)
    // and the graphics data is updated all the same. No Warning (the retail exe has no string for it).
    if (i != m_materialMap->end())
        i->second = material;
    updateGraphicsData(m_graphicsData, *this);
}

void StaticShader::setTexture(Tag tag, const Texture &texture)
{
    if (!m_textureDataMap)
    {
        Warning("StaticShader::setTexture -- Shader has no textures to set");
        return;
    }
    if (m_textureDataMap == getStaticShaderTemplate().m_textureDataMap)
    {
        m_textureDataMap = new StaticShaderTemplate::TextureDataMap(*getStaticShaderTemplate().m_textureDataMap);
        // add a reference to all of these textures: the copy owns its own references
        for (StaticShaderTemplate::TextureDataMap::iterator i = m_textureDataMap->begin(); i != m_textureDataMap->end(); ++i)
            if (i->second.texture)
                ShaderHost::services().textureFetch(i->second.texture);
    }
    StaticShaderTemplate::TextureDataMap::iterator i = m_textureDataMap->find(tag);
    if (i == m_textureDataMap->end())
        return;          // retail builds the tag string for a DEBUG_FATAL that is compiled out
    // replace the old texture
    if (i->second.texture)
        ShaderHost::services().textureRelease(i->second.texture);
    i->second.placeholder = false;
    i->second.texture = &texture;
    ShaderHost::services().textureFetch(i->second.texture);
    updateGraphicsData(m_graphicsData, *this);
    if (m_graphicsData)
        m_textureSortKey = m_graphicsData->getTextureSortKey();
}

void StaticShader::setTextureCoordinateSet(Tag tag, uint8_t textureCoordinateSet)
{
    // hack to support old art
    if (tag == TAG_DOT3)
        m_addedDot3Placeholder = false;
    if (!m_textureCoordinateSetMap)
    {
        Warning("Shader has no texture coordinate sets to set");
        return;
    }
    m_textureCoordinateSetMap = copyMapIfShared(m_textureCoordinateSetMap, getStaticShaderTemplate().m_textureCoordinateSetMap);
    StaticShaderTemplate::TextureCoordinateSetMap::iterator i = m_textureCoordinateSetMap->find(tag);
    if (i != m_textureCoordinateSetMap->end())       // no not-found check / Warning (see setMaterial), update regardless
        i->second = textureCoordinateSet;
    updateGraphicsData(m_graphicsData, *this);
}

void StaticShader::setAlphaTestReferenceValue(Tag tag, uint8_t alphaReferenceValue)
{
    if (!m_alphaTestReferenceValueMap)
    {
        Warning("Shader has no alpha test reference values to set");
        return;
    }
    m_alphaTestReferenceValueMap = copyMapIfShared(m_alphaTestReferenceValueMap, getStaticShaderTemplate().m_alphaTestReferenceValueMap);
    StaticShaderTemplate::AlphaTestReferenceValueMap::iterator i = m_alphaTestReferenceValueMap->find(tag);
    if (i != m_alphaTestReferenceValueMap->end())    // no not-found check / Warning (see setMaterial), update regardless
        i->second = alphaReferenceValue;
    updateGraphicsData(m_graphicsData, *this);
}

void StaticShader::setStencilReferenceValue(Tag tag, uint32_t stencilReferenceValue)
{
    if (!m_stencilReferenceValueMap)
    {
        Warning("Shader has no stencil reference values to set");
        return;
    }
    m_stencilReferenceValueMap = copyMapIfShared(m_stencilReferenceValueMap, getStaticShaderTemplate().m_stencilReferenceValueMap);
    StaticShaderTemplate::StencilReferenceValueMap::iterator i = m_stencilReferenceValueMap->find(tag);
    if (i != m_stencilReferenceValueMap->end())      // no not-found check / Warning (see setMaterial), update regardless
        i->second = stencilReferenceValue;
    updateGraphicsData(m_graphicsData, *this);
}

void StaticShader::setTextureFactor(Tag tag, uint32_t textureFactor)
{
    if (!m_textureFactorMap)
    {
        Warning("Shader has no texture factors to set");
        return;
    }
    m_textureFactorMap = copyMapIfShared(m_textureFactorMap, getStaticShaderTemplate().m_textureFactorMap);
    StaticShaderTemplate::TextureFactorMap::iterator i = m_textureFactorMap->find(tag);
    if (i == m_textureFactorMap->end())
    {
        Warning("Setting non-existant texture factor");
        return;
    }
    i->second = textureFactor;
    updateGraphicsData(m_graphicsData, *this);
}

void StaticShader::setTextureScroll(Tag tag, const StaticShaderTemplate::TextureScroll &textureScroll)
{
    if (!m_textureScrollMap)
    {
        Warning("Shader has no texture scrolls to set");
        return;
    }
    m_textureScrollMap = copyMapIfShared(m_textureScrollMap, getStaticShaderTemplate().m_textureScrollMap);
    StaticShaderTemplate::TextureScrollMap::iterator i = m_textureScrollMap->find(tag);
    if (i == m_textureScrollMap->end())
    {
        Warning("Setting non-existant texture scroll");
        return;
    }
    i->second = textureScroll;
    updateGraphicsData(m_graphicsData, *this);
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool StaticShader::getMaterial(Tag tag, Material &material) const
{
    if (!m_materialMap)
        return false;
    StaticShaderTemplate::MaterialMap::const_iterator i = m_materialMap->find(tag);
    if (i == m_materialMap->end())
        return false;
    material = i->second;
    return true;
}

void StaticShader::getTextureTags(std::vector<Tag> &textureTags) const
{
    if (m_textureDataMap)
        for (StaticShaderTemplate::TextureDataMap::const_iterator i = m_textureDataMap->begin(); i != m_textureDataMap->end(); ++i)
            textureTags.push_back(i->first);
}

bool StaticShader::getTextureData(Tag tag, StaticShaderTemplate::TextureData &textureData) const
{
    if (!m_textureDataMap)
        return false;
    StaticShaderTemplate::TextureDataMap::const_iterator i = m_textureDataMap->find(tag);
    if (i == m_textureDataMap->end())
        return false;
    textureData = i->second;
    return true;
}

bool StaticShader::getTexture(Tag tag, const Texture *&texture) const
{
    if (!m_textureDataMap)
        return false;
    StaticShaderTemplate::TextureDataMap::const_iterator i = m_textureDataMap->find(tag);
    if (i == m_textureDataMap->end())
        return false;
    texture = i->second.texture;
    return true;
}

bool StaticShader::getTextureCoordinateSet(Tag tag, uint8_t &textureCoordinateSet) const
{
    if (!m_textureCoordinateSetMap)
        return false;
    StaticShaderTemplate::TextureCoordinateSetMap::const_iterator i = m_textureCoordinateSetMap->find(tag);
    if (i == m_textureCoordinateSetMap->end())
        return false;
    textureCoordinateSet = i->second;
    return true;
}

bool StaticShader::getTextureFactor(Tag tag, uint32_t &textureFactor) const
{
    if (!m_textureFactorMap)
        return false;
    StaticShaderTemplate::TextureFactorMap::const_iterator i = m_textureFactorMap->find(tag);
    if (i == m_textureFactorMap->end())
        return false;
    textureFactor = i->second;
    return true;
}

bool StaticShader::getTextureScroll(Tag tag, StaticShaderTemplate::TextureScroll &textureScroll) const
{
    if (!m_textureScrollMap)
        return false;
    StaticShaderTemplate::TextureScrollMap::const_iterator i = m_textureScrollMap->find(tag);
    if (i == m_textureScrollMap->end())
        return false;
    textureScroll = i->second;
    return true;
}

bool StaticShader::getAlphaTestReferenceValue(Tag tag, uint8_t &alphaReferenceValue) const
{
    if (!m_alphaTestReferenceValueMap)
        return false;
    StaticShaderTemplate::AlphaTestReferenceValueMap::const_iterator i = m_alphaTestReferenceValueMap->find(tag);
    if (i == m_alphaTestReferenceValueMap->end())
        return false;
    alphaReferenceValue = i->second;
    return true;
}

bool StaticShader::getStencilReferenceValue(Tag tag, uint32_t &stencilReferenceValue) const
{
    if (!m_stencilReferenceValueMap)
        return false;
    StaticShaderTemplate::StencilReferenceValueMap::const_iterator i = m_stencilReferenceValueMap->find(tag);
    if (i == m_stencilReferenceValueMap->end())
        return false;
    stencilReferenceValue = i->second;
    return true;
}

bool StaticShader::hasMaterial(Tag tag) const { return m_materialMap && m_materialMap->find(tag) != m_materialMap->end(); }
bool StaticShader::hasTexture(Tag tag) const { return m_textureDataMap && m_textureDataMap->find(tag) != m_textureDataMap->end(); }
bool StaticShader::hasTextureFactor(Tag tag) const { return m_textureFactorMap && m_textureFactorMap->find(tag) != m_textureFactorMap->end(); }
bool StaticShader::hasTextureScroll(Tag tag) const { return m_textureScrollMap && m_textureScrollMap->find(tag) != m_textureScrollMap->end(); }
