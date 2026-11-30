// SwitchShader.cpp -- see SwitchShader.h.
#include "SwitchShader.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "ShaderHost.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Switcher.h"

namespace
{
    const Tag TAG_SWSH = TAG_STR("SWSH");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void SwitchShaderTemplate::install()
{
    ShaderTemplateList::registerShaderTemplateType(TAG_SWSH, create);
    s_installed = true;
    ExitChain::add(remove, "SwitchShaderTemplate");
}

void SwitchShaderTemplate::remove()
{
    s_installed = false;
    ShaderTemplateList::deregisterShaderTemplateType(TAG_SWSH);
}

ShaderTemplate *SwitchShaderTemplate::create(const CrcString &name, Iff &iff) { return new SwitchShaderTemplate(name, iff); }

SwitchShaderTemplate::SwitchShaderTemplate(const CrcString &name, Iff &iff)
    : ShaderTemplate(name), m_switcherTemplate(nullptr), m_shaderTemplate(new ShaderTemplates)
{
    load(iff);
}

SwitchShaderTemplate::~SwitchShaderTemplate()
{
    delete m_switcherTemplate;
    for (size_t i = 0; i < m_shaderTemplate->size(); ++i)
        (*m_shaderTemplate)[i]->release();
    delete m_shaderTemplate;
}

const Shader *SwitchShaderTemplate::fetchShader() const
{
    Shader *shader = new SwitchShader(*this);
    shader->fetch();
    return shader;
}

Shader *SwitchShaderTemplate::fetchModifiableShader() const
{
    Shader *shader = new SwitchShader(*this);
    shader->fetch();
    return shader;
}

void SwitchShaderTemplate::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_SWSH, "SwitchShaderTemplate::load");
    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_0000)
        load_0000(iff);
    iff.exitForm();      // unknown version: skipped silently (retail)
}

void SwitchShaderTemplate::load_0000(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0000, "SwitchShaderTemplate::load_0000");
    m_switcherTemplate = SwitcherTemplate::create(iff);
    const int numberOfChildren = static_cast<int>(iff.getNumberOfBlocksLeft());
    m_shaderTemplate->reserve(static_cast<size_t>(numberOfChildren));
    for (int i = 0; i < numberOfChildren; ++i)
        m_shaderTemplate->push_back(ShaderTemplateList::fetch(iff));
    iff.exitForm();
}

bool SwitchShaderTemplate::isOpaqueSolid() const
{
    for (size_t i = 0; i < m_shaderTemplate->size(); ++i)
        if (!(*m_shaderTemplate)[i]->isOpaqueSolid())
            return false;
    return true;
}

bool SwitchShaderTemplate::isCollidable() const
{
    for (size_t i = 0; i < m_shaderTemplate->size(); ++i)
        if (!(*m_shaderTemplate)[i]->isCollidable())
            return false;
    return true;
}

bool SwitchShaderTemplate::castsShadows() const
{
    for (size_t i = 0; i < m_shaderTemplate->size(); ++i)
        if (!(*m_shaderTemplate)[i]->castsShadows())
            return false;
    return true;
}

// =================================================================================================================================
SwitchShader::SwitchShader(const SwitchShaderTemplate &shaderTemplate)
    : Shader(shaderTemplate), m_switcher(shaderTemplate.m_switcherTemplate ? shaderTemplate.m_switcherTemplate->create() : nullptr), m_shader(new Shaders)
{
    m_shader->reserve(shaderTemplate.m_shaderTemplate->size());
    for (size_t i = 0; i < shaderTemplate.m_shaderTemplate->size(); ++i)
        m_shader->push_back((*shaderTemplate.m_shaderTemplate)[i]->fetchShader());
}

SwitchShader::~SwitchShader()
{
    delete m_switcher;
    for (size_t i = 0; i < m_shader->size(); ++i)
        (*m_shader)[i]->release();
    delete m_shader;
}

Shader *SwitchShader::convertToModifiableShader() const { return const_cast<SwitchShader *>(this); }

bool SwitchShader::obeysCustomizationData() const
{
    for (size_t i = 0; i < m_shader->size(); ++i)
    {
        const Shader *shader = (*m_shader)[i];
        if (shader && shader->obeysCustomizationData())
            return true;
    }
    return false;
}

void SwitchShader::setCustomizationData(CustomizationData *customizationData)
{
    for (size_t i = 0; i < m_shader->size(); ++i)
        if (Shader *shader = const_cast<Shader *>((*m_shader)[i]))
            shader->setCustomizationData(customizationData);
}

void SwitchShader::addCustomizationVariables(CustomizationData &customizationData) const
{
    for (size_t i = 0; i < m_shader->size(); ++i)
        if (const Shader *shader = (*m_shader)[i])
            shader->addCustomizationVariables(customizationData);
}

float SwitchShader::alter(float time) const
{
    if (m_switcher)
        m_switcher->alter(time);
    return 0.0f;        // AlterResult::cms_alterNextFrame
}

int SwitchShader::getCurrentState() const { return m_switcher ? m_switcher->getState() : 0; }

const StaticShader &SwitchShader::prepareToView() const
{
    const int state = m_switcher->getState();
    return (*m_shader)[static_cast<size_t>(state)]->prepareToView();
}

bool SwitchShader::usesVertexShader() const
{
    const int state = m_switcher->getState();
    return (*m_shader)[static_cast<size_t>(state)]->usesVertexShader();
}

const StaticShader *SwitchShader::getStaticShader() const { return nullptr; }       // more than one underlying shader
StaticShader *SwitchShader::getStaticShader() { return nullptr; }
