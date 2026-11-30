// StaticShaderTemplate.cpp -- see StaticShaderTemplate.h.
#include "StaticShaderTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "ShaderEffect.h"
#include "ShaderEffectList.h"
#include "ShaderHost.h"
#include "ShaderImplementation.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"

#include <algorithm>
#include <utility>

namespace
{
    const Tag TAG_SSHT = TAG_STR("SSHT");
    const Tag TAG_TAG  = TAG_STR("TAG ");
    const Tag TAG_TXM  = TAG_STR("TXM ");
    const Tag TAG_ARVS = TAG_STR("ARVS");
    const Tag TAG_DOT3 = TAG_STR("DOT3");
    const Tag TAG_ENVM = TAG_STR("ENVM");
    const Tag TAG_MATS = TAG_STR("MATS");
    const Tag TAG_NRML = TAG_STR("NRML");
    const Tag TAG_SRVS = TAG_STR("SRVS");
    const Tag TAG_TCSS = TAG_STR("TCSS");
    const Tag TAG_TFNS = TAG_STR("TFNS");
    const Tag TAG_TSNS = TAG_STR("TSNS");
    const Tag TAG_TXMS = TAG_STR("TXMS");
    const Tag TAG_DATA = TAG_STR("DATA");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");

    // the implementation that is active on this machine, or null when the effect has none
    const ShaderImplementation *
    activeImplementationOf(const ShaderEffect *effect)
    {
        return effect->getActiveShaderImplementation();
    }

    // deletes every map it is given (null ones are fine)
    template <class... Maps>
    void
    deleteMaps(Maps *... maps)
    {
        (delete maps, ...);
    }

    // skipOptionalForm: steps over one FORM if the stream is at it
    void
    skipOptionalForm(Iff &iff, Tag formName)
    {
        if (iff.enterForm(formName))
            iff.exitForm();
    }

    // The optional forms MATS .. SRVS share one shape: FORM tag { chunk 0000 { (key, value)* } }.  readValue pulls one value from the chunk, isUsed says
    // whether the active implementation wants the key, and used pairs go into the lazily created map.
    template <class Map, class ReadValue, class IsUsed>
    void
    collectKeyedValues(Iff &iff, Tag formName, const char *context, Map *&target, ReadValue readValue, IsUsed isUsed)
    {
        if (!iff.enterForm(formName))
            return;
        ShaderHost::requireChunk(iff, TAG_0000, context);
        while (iff.getChunkLengthLeft())
        {
            const Tag key = iff.read_uint32();
            const typename Map::mapped_type value = readValue(iff);
            if (!isUsed(key))
                continue;
            if (target == nullptr)
                target = new Map;
            target->insert(std::make_pair(key, value));
        }
        iff.exitChunk();
        iff.exitForm();
    }
}

MemoryBlockManager *StaticShaderTemplate::ms_memoryBlockManager = nullptr;

// ---- life cycle -------------------------------------------------------------------------------------------------------------------------
void
StaticShaderTemplate::install(bool preloadStaticShaderTemplates)
{
    ms_memoryBlockManager = new MemoryBlockManager("StaticShaderTemplate", true, static_cast<int>(sizeof(StaticShaderTemplate)), 0, 0, 0);
    ShaderTemplateList::registerShaderTemplateType(TAG_SSHT, create);
    if (preloadStaticShaderTemplates)
        ShaderTemplateList::preloadVertexColorShaderTemplates();
    ExitChain::add(remove, "StaticShaderTemplate::remove()");
}

void
StaticShaderTemplate::remove()
{
    ShaderTemplateList::releaseVertexColorShaderTemplates();
    delete ms_memoryBlockManager;
    ms_memoryBlockManager = nullptr;
    ShaderTemplateList::deregisterShaderTemplateType(TAG_SSHT);
}

void *
StaticShaderTemplate::operator new(size_t)
{
    if (ms_memoryBlockManager == nullptr)
        Fatal("StaticShaderTemplate::operator new: StaticShaderTemplate::install has not been called");
    return ms_memoryBlockManager->allocate();
}

void
StaticShaderTemplate::operator delete(void *block)
{
    if (ms_memoryBlockManager == nullptr)
        Fatal("StaticShaderTemplate::operator delete: StaticShaderTemplate::install has not been called");
    ms_memoryBlockManager->free(block);
}

// `allocate; if (p) ctor(p, name, iff)`
ShaderTemplate *
StaticShaderTemplate::create(const CrcString &name, Iff &iff)
{
    return new StaticShaderTemplate(name, iff);
}

// Old art that has a NRML coordinate set but no DOT3 one gets a DOT3 placeholder on set 1.
StaticShaderTemplate::StaticShaderTemplate(const CrcString &name, Iff &iff)
    : ShaderTemplate(name), m_effect(nullptr), m_materialMap(nullptr), m_textureDataMap(nullptr), m_textureCoordinateSetMap(nullptr),
      m_textureFactorMap(nullptr), m_textureScrollMap(nullptr), m_alphaTestReferenceValueMap(nullptr), m_stencilReferenceValueMap(nullptr),
      m_staticShader(nullptr), m_addedDot3Placeholder(false)
{
    load(iff);

    if (m_textureCoordinateSetMap != nullptr)
    {
        const bool hasNormal = m_textureCoordinateSetMap->count(TAG_NRML) != 0;
        const bool hasDot3 = m_textureCoordinateSetMap->count(TAG_DOT3) != 0;
        if (hasNormal && !hasDot3)
        {
            m_addedDot3Placeholder = true;
            m_textureCoordinateSetMap->insert(std::make_pair(TAG_DOT3, static_cast<uint8_t>(1)));
        }
    }
}

// textures are returned to the texture list, the maps deleted, the effect released
StaticShaderTemplate::~StaticShaderTemplate()
{
    if (m_textureDataMap != nullptr)
    {
        for (auto &entry : *m_textureDataMap)
            if (entry.second.texture != nullptr)
                ShaderHost::services().textureRelease(entry.second.texture);
    }
    deleteMaps(m_materialMap, m_textureDataMap, m_textureCoordinateSetMap, m_textureFactorMap, m_textureScrollMap,
               m_alphaTestReferenceValueMap, m_stencilReferenceValueMap);
    if (m_effect != nullptr)
        m_effect->release();
    m_effect = nullptr;
}

// ---- shaders and queries ----------------------------------------------------------------------------------------------------------------
void
StaticShaderTemplate::destroyStaticShader(const StaticShader &) const
{
    m_staticShader = nullptr;
}

// the template keeps one shared shader, made on first use
const Shader *
StaticShaderTemplate::fetchShader() const
{
    if (m_staticShader == nullptr)
        m_staticShader = new StaticShader(*this);
    m_staticShader->fetch();
    return m_staticShader;
}

// every call makes a private, modifiable shader
Shader *
StaticShaderTemplate::fetchModifiableShader() const
{
    StaticShader *fresh = new StaticShader(*this, StaticShader::modifiable);
    fresh->fetch();
    return fresh;
}

const ShaderEffect &
StaticShaderTemplate::getShaderEffect() const
{
    return *m_effect;
}

int
StaticShaderTemplate::getShaderImplementationSortKey() const
{
    return m_effect->getShaderImplementationSortKey();
}

// These three queries return false when the effect has no active implementation.
bool
StaticShaderTemplate::isOpaqueSolid() const
{
    const ShaderImplementation *active = activeImplementationOf(m_effect);
    return active != nullptr && active->isOpaqueSolid();
}

bool
StaticShaderTemplate::isCollidable() const
{
    const ShaderImplementation *active = activeImplementationOf(m_effect);
    return active != nullptr && active->isCollidable();
}

bool
StaticShaderTemplate::castsShadows() const
{
    const ShaderImplementation *active = activeImplementationOf(m_effect);
    return active != nullptr && active->castsShadows();
}

bool
StaticShaderTemplate::containsPrecalculatedVertexLighting() const
{
    return m_effect->containsPrecalculatedVertexLighting();
}

bool
StaticShaderTemplate::getTextureCoordinateSetTag(Tag tag, uint8_t &index) const
{
    if (m_textureCoordinateSetMap == nullptr)
        return false;
    const auto found = m_textureCoordinateSetMap->find(tag);
    if (found == m_textureCoordinateSetMap->end())
        return false;
    index = found->second;
    return true;
}

// one bit per coordinate set that some tag maps to
uint8_t
StaticShaderTemplate::getTextureCoordinateSetUsageMask() const
{
    unsigned mask = 0;
    if (m_textureCoordinateSetMap != nullptr)
        for (const auto &entry : *m_textureCoordinateSetMap)
            mask |= 1u << entry.second;
    return static_cast<uint8_t>(mask);
}

// helper (no original counterpart)
bool
StaticShaderTemplate::hasTextureData(Tag tag) const
{
    return m_textureDataMap != nullptr && m_textureDataMap->count(tag) != 0;
}

// ---- load -------------------------------------------------------------------------------------------------------------------------------
// an unknown version is skipped silently (retail)
void
StaticShaderTemplate::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_SSHT, "StaticShaderTemplate::load");
    const Tag version = iff.atEndOfForm() ? 0 : iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    iff.exitForm();
}

// MATS .. SRVS, in file order.  Version 0000 has no TSNS (texture scroll) form between TFNS and ARVS, version 0001 has.
void
StaticShaderTemplate::loadBody(Iff &iff, const ShaderImplementation *implementation, bool hasScrolls)
{
    // materials: FORM MATS { FORM 0000 { (chunk TAG, material)* } }
    if (iff.enterForm(TAG_MATS))
    {
        ShaderHost::requireForm(iff, TAG_0000, "SSHT MATS");
        while (!iff.atEndOfForm())
        {
            ShaderHost::requireChunk(iff, TAG_TAG, "SSHT MATS");
            const Tag key = iff.read_uint32();
            iff.exitChunk();
            Material material(iff);
            if (implementation != nullptr && implementation->usesMaterial(key))
            {
                if (m_materialMap == nullptr)
                    m_materialMap = new MaterialMap;
                m_materialMap->insert(std::make_pair(key, material));
            }
        }
        iff.exitForm();
        iff.exitForm();
    }

    // textures: FORM TXMS { FORM TXM versions }
    if (iff.enterForm(TAG_TXMS))
    {
        while (!iff.atEndOfForm())
            load_texture(iff);
        iff.exitForm();
    }

    // texture coordinate sets.  A DOT3 set that collides with a set another tag uses is moved behind the highest other set.
    if (iff.enterForm(TAG_TCSS))
    {
        int dot3Set = -1;
        uint8_t highestOtherSet = 0;
        bool setTaken[8] = {};
        ShaderHost::requireChunk(iff, TAG_0000, "SSHT TCSS");
        while (iff.getChunkLengthLeft())
        {
            const Tag key = iff.read_uint32();
            const uint8_t set = iff.read_uint8();
            if (implementation == nullptr || !implementation->usesTextureCoordinateSet(key))
                continue;
            if (key == TAG_DOT3)
            {
                dot3Set = set;
            }
            else
            {
                if (set < 8)
                    setTaken[set] = true;
                highestOtherSet = std::max(highestOtherSet, set);
            }
            if (m_textureCoordinateSetMap == nullptr)
                m_textureCoordinateSetMap = new TextureCoordinateSetMap;
            m_textureCoordinateSetMap->insert(std::make_pair(key, set));
        }
        const bool dot3Collides = dot3Set > 0 && dot3Set < 8 && setTaken[dot3Set];
        if (m_textureCoordinateSetMap != nullptr && dot3Collides)
        {
            (*m_textureCoordinateSetMap)[TAG_DOT3] = static_cast<uint8_t>(highestOtherSet + 1);
            m_addedDot3Placeholder = true;
        }
        iff.exitChunk();
        iff.exitForm();
    }

    // texture factors, texture scrolls, alpha test reference values, stencil reference values
    collectKeyedValues(iff, TAG_TFNS, "SSHT TFNS", m_textureFactorMap,
                       [](Iff &in) { return in.read_uint32(); },
                       [&](Tag key) { return implementation != nullptr && implementation->usesTextureFactor(key); });
    if (hasScrolls)
    {
        collectKeyedValues(iff, TAG_TSNS, "SSHT TSNS", m_textureScrollMap,
                           [](Iff &in) {
                               TextureScroll scroll;
                               scroll.u1 = in.read_float();
                               scroll.v1 = in.read_float();
                               scroll.u2 = in.read_float();
                               scroll.v2 = in.read_float();
                               return scroll;
                           },
                           [&](Tag key) { return implementation != nullptr && implementation->usesTextureScroll(key); });
    }
    collectKeyedValues(iff, TAG_ARVS, "SSHT ARVS", m_alphaTestReferenceValueMap,
                       [](Iff &in) { return in.read_uint8(); },
                       [&](Tag key) { return implementation != nullptr && implementation->usesAlphaReference(key); });
    collectKeyedValues(iff, TAG_SRVS, "SSHT SRVS", m_stencilReferenceValueMap,
                       [](Iff &in) { return in.read_uint32(); },
                       [&](Tag key) { return implementation != nullptr && implementation->usesStencilReference(key); });
}

// In the old data the effect FORM / NAME trails the optional forms.  Retail steps over the six optional forms, fetches the effect, goes
// back to the top of the form and parses the optional forms against the now known implementation.  This Iff cannot rewind, so a snapshot copy is parsed.
void
StaticShaderTemplate::load_0000(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0000, "StaticShaderTemplate::load_0000");

    Iff snapshot(iff);
    for (Tag optional : { TAG_MATS, TAG_TXMS, TAG_TCSS, TAG_TFNS, TAG_ARVS, TAG_SRVS })
        skipOptionalForm(iff, optional);
    m_effect = ShaderEffectList::fetch(iff);
    if (m_effect == nullptr)
        Fatal("StaticShaderTemplate %s: no shader effect (NAME or EFCT) found", getName().getString());

    loadBody(snapshot, activeImplementationOf(m_effect), false);
    iff.exitForm();         // the effect FORM that is in the data is ignored
}

// the effect comes first, so the body can be parsed in place
void
StaticShaderTemplate::load_0001(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0001, "StaticShaderTemplate::load_0001");
    m_effect = ShaderEffectList::fetch(iff);
    if (m_effect == nullptr)
        Fatal("StaticShaderTemplate %s: no shader effect (NAME or EFCT) found", getName().getString());
    loadBody(iff, activeImplementationOf(m_effect), true);
    iff.exitForm();
}

// ---- textures ---------------------------------------------------------------------------------------------------------------------------
// FORM TXM, then one of the three version forms
void
StaticShaderTemplate::load_texture(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_TXM, "StaticShaderTemplate::load_texture");
    const Tag found = iff.atEndOfForm() ? 0 : iff.getCurrentName();
    if (found == TAG_0000)
        loadTextureVersion(iff, 0);
    else if (found == TAG_0001)
        loadTextureVersion(iff, 1);
    else if (found == TAG_0002)
        loadTextureVersion(iff, 2);
    iff.exitForm();
}

// The tail the three versions share: the texture is kept when the active implementation uses its tag, or when every asset is to be loaded no matter
// what the machine supports.  A placeholder entry keeps its slot but carries no texture.
void
StaticShaderTemplate::loadTexturePayload(Iff &iff, Tag tag, TextureData &textureData)
{
    const ShaderImplementation *active = activeImplementationOf(m_effect);
    const bool wanted = (active != nullptr && active->usesTexture(tag)) || ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability;
    if (!wanted)
        return;
    if (m_textureDataMap == nullptr)
        m_textureDataMap = new TextureDataMap;
    textureData.texture = textureData.placeholder ? nullptr : ShaderHost::services().fetchTextureFromIff(iff);
    m_textureDataMap->insert(std::make_pair(tag, textureData));
}

//   0000  placeholder byte, tag; no sampler state (address / filter modes are "invalid", anisotropy 1)
//   0001  tag, placeholder byte, three address modes, three filters (anisotropy 1)
//   0002  as 0001 plus the maximum anisotropy byte
// A texture tagged ENVM is always a placeholder.  The texture name chunk behind the DATA chunk may be left unread (placeholder shaders carry names).
void
StaticShaderTemplate::loadTextureVersion(Iff &iff, int version)
{
    static const Tag kVersionForm[3] = { TAG_0000, TAG_0001, TAG_0002 };
    const char *const context = "StaticShaderTemplate::load_texture_00NN";
    ShaderHost::requireForm(iff, kVersionForm[version], context);
    ShaderHost::requireChunk(iff, TAG_DATA, context);

    TextureData entry = {};
    Tag tag = 0;
    if (version == 0)
    {
        entry.placeholder = iff.read_uint8() != 0;
        tag = iff.read_uint32();
    }
    else
    {
        tag = iff.read_uint32();
        entry.placeholder = iff.read_uint8() != 0;
    }
    if (tag == TAG_ENVM)
        entry.placeholder = true;

    if (version == 0)
    {
        entry.addressU = entry.addressV = entry.addressW = TA_invalid;
        entry.mipFilter = entry.minificationFilter = entry.magnificationFilter = TF_invalid;
        entry.maxAnisotropy = 1;
    }
    else
    {
        entry.addressU = static_cast<TextureAddress>(iff.read_uint8());
        entry.addressV = static_cast<TextureAddress>(iff.read_uint8());
        entry.addressW = static_cast<TextureAddress>(iff.read_uint8());
        entry.mipFilter = static_cast<TextureFilter>(iff.read_uint8());
        entry.minificationFilter = static_cast<TextureFilter>(iff.read_uint8());
        entry.magnificationFilter = static_cast<TextureFilter>(iff.read_uint8());
        entry.maxAnisotropy = (version == 2) ? iff.read_uint8() : 1;
    }
    entry.texture = nullptr;
    iff.exitChunk();

    loadTexturePayload(iff, tag, entry);
    iff.exitForm();
}
