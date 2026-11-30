// LightsaberAppearanceTemplate.cpp -- see LightsaberAppearanceTemplate.h.
#include "LightsaberAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "LightsaberAppearance.h"
#include "LightsaberExternals.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "Tag.h"

#include <cstring>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

#if !defined(_DEBUG)
SWG_ORIGINAL_LAYOUT(sizeof(LightsaberAppearanceTemplate) == 0x6c, "LightsaberAppearanceTemplate is 0x6c bytes (MemoryBlockManager element size)");
#endif

namespace
{
    const Tag TAG_LSAT = TAG_STR("LSAT");   // 0x4c534154
    const Tag TAG_0000 = TAG_STR("0000");   // 0x30303030
    const Tag TAG_BASE = TAG_STR("BASE");   // 0x42415345
    const Tag TAG_ASND = TAG_STR("ASND");   // 0x41534e44
    const Tag TAG_LGHT = TAG_STR("LGHT");   // 0x4c474854
    const Tag TAG_BLAD = TAG_STR("BLAD");   // 0x424c4144
    const Tag TAG_COLR = TAG_STR("COLR");   // 0x434c4f52
    const Tag TAG_RANG = TAG_STR("RANG");   // 0x52414e47
    const Tag TAG_TIME = TAG_STR("TIME");   // 0x54494d45
    const Tag TAG_DAYN = TAG_STR("DAYN");   // 0x4441594e
    const Tag TAG_SHDR = TAG_STR("SHDR");   // 0x53484452
    const Tag TAG_LGTH = TAG_STR("LGTH");   // 0x4c475448
    const Tag TAG_WDTH = TAG_STR("WDTH");   // 0x57445448
    const Tag TAG_OPEN = TAG_STR("OPEN");   // 0x4f50454e
    const Tag TAG_CLOS = TAG_STR("CLOS");   // 0x434c4f53

    bool s_installed = false;

    // 4 raw bytes of a chunk read as a float (the original copies them with integer moves).  The bytes go straight into the
    // destination; a float return value passes through the x87 stack on x86, which turns a signalling NaN into a quiet one where the call is not inlined (Debug builds)
    void readFloat(Iff &iff, float &out)
    {
        const uint32_t bits = iff.read_uint32();
        std::memcpy(&out, &bits, 4);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// BladeTemplate

LightsaberAppearanceTemplate::BladeTemplate::BladeTemplate(int index, const char *shaderName, float length, float width, float extendRate, float retractRate)
: m_index(index), m_shaderName(shaderName, true), m_length(length), m_width(width), m_extendRate(extendRate), m_retractRate(retractRate)
{
}

// ---------------------------------------------------------------------------------------------------------------------------------
// install

void LightsaberAppearanceTemplate::install()
{
    // creates the MemoryBlockManager the templates are allocated from; plain operator new here (the placement does not change any behaviour)
    AppearanceTemplateList::assignBinding(TAG_LSAT, &LightsaberAppearanceTemplate::create);
    s_installed = true;
    ExitChain::add(&LightsaberAppearanceTemplate::remove, "LightsaberAppearanceTemplate", 0, false);
}

void LightsaberAppearanceTemplate::remove()
{
    AppearanceTemplateList::removeBinding(TAG_LSAT);
    s_installed = false;
}

bool LightsaberAppearanceTemplate::isInstalled() { return s_installed; }

AppearanceTemplate *LightsaberAppearanceTemplate::create(const char *name, Iff *iff)
{
    return new LightsaberAppearanceTemplate(name, *iff);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// construction

LightsaberAppearanceTemplate::LightsaberAppearanceTemplate(const char *name, Iff &iff)
: AppearanceTemplate(name),
  m_baseAppearanceName(),
  m_ambientSoundName(),
  m_hasLight(false),
  m_lightColor(0xff202020u),
  m_lightRangeMin(1.0f),
  m_lightRangeMax(2.0f),
  m_lightFadeInTime(0.02f),    // 0x3ca3d70a
  m_lightFadeOutTime(0.1f),    // 0x3dcccccd
  m_lightOnlyAtDay(false),
  m_blades(),
  m_cache(nullptr)
{
    iff.enterForm(TAG_LSAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        Fatal("Unsupported LightsaberAppearance version [%s].", tagToString(version).c_str());
    iff.exitForm();
}

LightsaberAppearanceTemplate::~LightsaberAppearanceTemplate()
{
    for (size_t i = 0; i < m_blades.size(); ++i)
        delete m_blades[i];
    m_blades.clear();
    // deviation: the original destructor never calls garbageCollect: the preload cache, its hilt template and its blade shader templates
    // stay referenced forever.  Released here; nothing but the reference counts / memory can observe the difference.
    garbageCollect();
}

void LightsaberAppearanceTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    int bladeCount = 0;
    while (!iff.atEndOfForm())
    {
        const Tag tag = iff.getCurrentName();
        if (tag == TAG_BLAD)
        {
            float length = 1.8f;      // 0x3fe66666
            float width = 0.15f;      // 0x3e19999a
            float extendRate = 0.5f;  // 0x3f000000
            float retractRate = 0.5f; // 0x3f000000
            std::string shader;
            iff.enterForm(TAG_BLAD);
            while (!iff.atEndOfForm())
            {
                const Tag bladeTag = iff.getCurrentName();
                if (bladeTag == TAG_OPEN)
                {
                    iff.enterChunk(TAG_OPEN);
                    readFloat(iff, extendRate);
                }
                else if (bladeTag == TAG_CLOS)
                {
                    iff.enterChunk(TAG_CLOS);
                    readFloat(iff, retractRate);
                }
                else if (bladeTag == TAG_LGTH)
                {
                    iff.enterChunk(TAG_LGTH);
                    readFloat(iff, length);
                }
                else if (bladeTag == TAG_SHDR)
                {
                    iff.enterChunk(TAG_SHDR);
                    shader = iff.read_string();
                }
                else if (bladeTag == TAG_WDTH)
                {
                    iff.enterChunk(TAG_WDTH);
                    readFloat(iff, width);
                }
                else
                {
                    Fatal("LightsaberAppearanceTemplate: version 0: unsupported blade data tag [%s].", tagToString(bladeTag).c_str());
                    return;
                }
                iff.exitChunk();
            }
            iff.exitForm();
            m_blades.push_back(new BladeTemplate(bladeCount, shader.c_str(), length, width, extendRate, retractRate));
            ++bladeCount;
        }
        else if (tag == TAG_ASND)
        {
            iff.enterChunk(TAG_ASND);
            const std::string name = iff.read_string();
            m_ambientSoundName.set(name.c_str(), true);
            iff.exitChunk();
        }
        else if (tag == TAG_BASE)
        {
            iff.enterChunk(TAG_BASE);
            const std::string name = iff.read_string();
            m_baseAppearanceName.set(name.c_str(), true);
            iff.exitChunk();
        }
        else if (tag == TAG_LGHT)
        {
            iff.enterForm(TAG_LGHT);
            m_hasLight = true;
            while (!iff.atEndOfForm())
            {
                const Tag lightTag = iff.getCurrentName();
                if (lightTag == TAG_RANG)
                {
                    iff.enterChunk(TAG_RANG);
                    readFloat(iff, m_lightRangeMin);
                    readFloat(iff, m_lightRangeMax);
                }
                else if (lightTag == TAG_COLR)
                {
                    iff.enterChunk(TAG_COLR);
                    const uint32_t r = iff.read_uint8();
                    const uint32_t g = iff.read_uint8();
                    const uint32_t b = iff.read_uint8();
                    const uint32_t a = iff.read_uint8();
                    // the channel bytes are merged into the ARGB word one at a time (r << 16, g << 8, b, a << 24)
                    m_lightColor = (a << 24) | (r << 16) | (g << 8) | b;
                }
                else if (lightTag == TAG_DAYN)
                {
                    iff.enterChunk(TAG_DAYN);
                    m_lightOnlyAtDay = iff.read_uint8() != 0;
                }
                else if (lightTag == TAG_TIME)
                {
                    iff.enterChunk(TAG_TIME);
                    readFloat(iff, m_lightFadeInTime);
                    readFloat(iff, m_lightFadeOutTime);
                }
                else
                {
                    Fatal("LightsaberAppearanceTemplate: version 0: unsupported light data tag [%s].", tagToString(lightTag).c_str());
                    return;
                }
                iff.exitChunk();
            }
            iff.exitForm();
        }
        else
        {
            Fatal("LightsaberAppearanceTemplate: version 0: found unsupported data, tag=[%s].", tagToString(tag).c_str());
            return;
        }
    }
    iff.exitForm();
}

// ---------------------------------------------------------------------------------------------------------------------------------
// appearance creation / asset cache

Appearance *LightsaberAppearanceTemplate::createAppearance() const
{
    return new LightsaberAppearance(this);   // LightsaberAppearance::operator new takes the 0x2e8 byte block
}

void LightsaberAppearanceTemplate::preloadAssets() const
{
    if (m_cache)
        return;
    Cache *const cache = new Cache();
    cache->coreTemplate = AppearanceTemplateList::fetch(m_baseAppearanceName.getString());
    cache->shaderTemplates.resize(m_blades.size(), nullptr);
    for (size_t i = 0; i < m_blades.size(); ++i)
        cache->shaderTemplates[i] = ShaderTemplateList::fetch(m_blades[i]->getShaderName());
    m_cache = cache;
}

void LightsaberAppearanceTemplate::garbageCollect() const
{
    Cache *const cache = m_cache;
    if (!cache)
        return;
    if (cache->coreTemplate)
    {
        AppearanceTemplateList::release(cache->coreTemplate);
        cache->coreTemplate = nullptr;
    }
    for (size_t i = 0; i < cache->shaderTemplates.size(); ++i)
        if (cache->shaderTemplates[i])
        {
            cache->shaderTemplates[i]->release();
            cache->shaderTemplates[i] = nullptr;
        }
    delete cache;
    m_cache = nullptr;
}

// the hilt appearance
Appearance *LightsaberAppearanceTemplate::createCoreAppearance() const
{
    if (m_cache)
        return m_cache->coreTemplate ? m_cache->coreTemplate->createAppearance() : nullptr;
    return AppearanceTemplateList::createAppearance(m_baseAppearanceName.getString());
}

Appearance *LightsaberAppearanceTemplate::createBladeAppearance(int bladeIndex) const
{
    const BladeTemplate &blade = getBladeTemplate(bladeIndex);
    Shader *shader;
    if (!m_cache)
        shader = ShaderTemplateList::fetchModifiableShader(blade.getShaderName());
    else
        shader = m_cache->shaderTemplates[static_cast<size_t>(blade.getIndex())]->fetchModifiableShader();
    return LightsaberExternals::hooks().createBladeAppearance(blade.getWidth(), shader);
}
