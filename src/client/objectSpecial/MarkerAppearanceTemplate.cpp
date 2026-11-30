// MarkerAppearanceTemplate.cpp -- see MarkerAppearanceTemplate.h.
#include "MarkerAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "ClientObjectIff.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Iff.h"
#include "MarkerAppearance.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "SpecialPool.h"
#include "SpecialSupport.h"

namespace
{
    const Tag TAG_MKAT = TAG(M, K, A, T);
    const Tag TAG_0000 = TAG(0, 0, 0, 0);
    const Tag TAG_INFO = TAG(I, N, F, O);

    SpecialPool s_pool;       // "MarkerAppearanceTemplate memoryBlockManager" (0x4c)
    bool s_installed;
}

void MarkerAppearanceTemplate::install()
{
    s_pool.install("MarkerAppearanceTemplate memoryBlockManager", memoryBlockElementSize<MarkerAppearanceTemplate>(0x4c));
    s_installed = true;
    AppearanceTemplateList::assignBinding(TAG_MKAT, &MarkerAppearanceTemplate::create);
    ExitChain::add(&MarkerAppearanceTemplate::remove, "MarkerAppearanceTemplate", 0, false);
}

void MarkerAppearanceTemplate::remove()
{
    s_installed = false;
    AppearanceTemplateList::removeBinding(TAG_MKAT);
    s_pool.remove();
}

bool MarkerAppearanceTemplate::isInstalled() { return s_installed; }

void *MarkerAppearanceTemplate::operator new(size_t) { return s_pool.allocate("MarkerAppearanceTemplate"); }
void *MarkerAppearanceTemplate::operator new(size_t, void *place) { return place; }
void MarkerAppearanceTemplate::operator delete(void *pointer) { s_pool.free(pointer); }
void MarkerAppearanceTemplate::operator delete(void *, void *) {}

AppearanceTemplate *MarkerAppearanceTemplate::create(const char *name, Iff *iff) { return new MarkerAppearanceTemplate(name, *iff); }

MarkerAppearanceTemplate::MarkerAppearanceTemplate(const char *name, Iff &iff)
: AppearanceTemplate(name),
  m_parentRadiusMultiplier(1.1f),                 // 0x3f8ccccd
  m_parentRadiusAddition(0.0f),
  m_shaderTemplate(nullptr),
  m_xTextureCount(1),
  m_yTextureCount(1),
  m_uTextureInterval(1.0f),
  m_vTextureInterval(1.0f),
  m_textureStartIndex(0),
  m_textureStopIndex(0),
  m_textureAnimationMode(AM_none),
  m_texturesPerSecond(1.0f)
{
    ClientObjectIff::requireForm(iff, TAG_MKAT);
    if (iff.getCurrentName() == TAG_0000)
        load_0000(iff);
    // any other version is skipped silently (the shipped code only formats the tag text for its compiled out fatal)
    iff.exitForm();
}

MarkerAppearanceTemplate::~MarkerAppearanceTemplate()
{
    if (m_shaderTemplate)
    {
        m_shaderTemplate->release();
        m_shaderTemplate = nullptr;
    }
}

Appearance *MarkerAppearanceTemplate::createAppearance() const { return new MarkerAppearance(*this); }

// the shader template's fetchShader (ShaderTemplate slot 8), NULL without a template
const Shader *MarkerAppearanceTemplate::fetchShader() const
{
    return m_shaderTemplate ? m_shaderTemplate->fetchShader() : nullptr;
}

// the sub-texture rectangle of an index in the sheet (row major)
void MarkerAppearanceTemplate::getUvCoordinates(int textureIndex, float &left, float &top, float &right, float &bottom) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    const int column = textureIndex % m_xTextureCount;       // idiv (an x count of zero traps in the original)
    const int row = textureIndex / m_xTextureCount;
    left = f(rd(static_cast<double>(column) * m_uTextureInterval));
    top = f(rd(static_cast<double>(row) * m_vTextureInterval));
    right = f(rd(d(left) + m_uTextureInterval));
    bottom = f(rd(d(m_vTextureInterval) + top));
}

void MarkerAppearanceTemplate::load_0000(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0000);
    ClientObjectIff::requireChunk(iff, TAG_INFO);
    m_parentRadiusMultiplier = iff.read_float();
    m_parentRadiusAddition = iff.read_float();
    const std::string shaderName = iff.read_string();
    const TemporaryCrcString shaderCrcName(shaderName.c_str(), true);
    m_shaderTemplate = ShaderTemplateList::fetch(shaderCrcName);
    m_xTextureCount = iff.read_uint8();
    m_yTextureCount = iff.read_uint8();
    const X87::Rounder rd;
    m_uTextureInterval = SpecialSupport::f(rd(1.0 / static_cast<double>(m_xTextureCount)));       // fld1; fidiv
    m_vTextureInterval = SpecialSupport::f(rd(1.0 / static_cast<double>(m_yTextureCount)));
    const int start = iff.read_uint8();
    const int stop = iff.read_uint8();
    m_textureStartIndex = start - 1;                // the file is 1 based
    m_textureStopIndex = stop - 1;
    m_textureAnimationMode = static_cast<AnimationMode>(iff.read_uint8());
    m_texturesPerSecond = iff.read_float();
    iff.exitChunk();
    iff.exitForm();
}
