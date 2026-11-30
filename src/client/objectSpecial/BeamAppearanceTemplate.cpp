// BeamAppearanceTemplate.cpp -- see BeamAppearanceTemplate.h.
#include "BeamAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "BeamAppearance.h"
#include "ClientObjectIff.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "Shader.h"
#include "ShaderTemplateList.h"

namespace
{
    const Tag TAG_BEAM = TAG(B, E, A, M);
    const Tag TAG_0000 = TAG(0, 0, 0, 0);
}

void BeamAppearanceTemplate::install()
{
    AppearanceTemplateList::assignBinding(TAG_BEAM, &BeamAppearanceTemplate::create);
    ExitChain::add(&BeamAppearanceTemplate::remove, "BeamAppearanceTemplate::remove", 0, false);
}

void BeamAppearanceTemplate::remove() { AppearanceTemplateList::removeBinding(TAG_BEAM); }

AppearanceTemplate *BeamAppearanceTemplate::create(const char *fileName, Iff *iff) { return new BeamAppearanceTemplate(fileName, iff); }

BeamAppearanceTemplate::BeamAppearanceTemplate(const char *fileName, Iff *iff)
: AppearanceTemplate(fileName),
  m_length(0.0f),
  m_width(0.0f),
  m_color(VectorArgb::solidWhite),
  m_shaderTemplate(nullptr)
{
    load(iff);
}

BeamAppearanceTemplate::~BeamAppearanceTemplate()
{
    if (m_shaderTemplate)
    {
        m_shaderTemplate->release();
        m_shaderTemplate = nullptr;
    }
}

Appearance *BeamAppearanceTemplate::createAppearance() const
{
    return new BeamAppearance(m_length, m_width, m_shaderTemplate->fetchModifiableShader(), m_color);
}

void BeamAppearanceTemplate::load(Iff *iff)
{
    ClientObjectIff::requireForm(*iff, TAG_BEAM);
    if (iff->getCurrentName() != TAG_0000)
    {
        const std::string version = ClientObjectIff::tagName(iff->getCurrentName());
        Fatal("BeamAppearanceTemplate::load - unsupported version %s/%s", "(iff)", version.c_str());
    }
    else
        load_0000(iff);
    iff->exitForm();
}

void BeamAppearanceTemplate::load_0000(Iff *iff)
{
    ClientObjectIff::requireChunk(*iff, TAG_0000);
    m_length = iff->read_float();
    m_width = iff->read_float();
    const float a = iff->read_float();
    const float r = iff->read_float();
    const float g = iff->read_float();
    const float b = iff->read_float();
    m_color = VectorArgb(a, r, g, b);
    const std::string shaderName = iff->read_string();
    m_shaderTemplate = ShaderTemplateList::fetch(shaderName.c_str());
    iff->exitChunk();
}
