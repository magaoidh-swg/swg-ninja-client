// SwitchTextureShader.cpp -- see SwitchTextureShader.h.
#include "SwitchTextureShader.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "ShaderHost.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Switcher.h"

namespace
{
    const Tag TAG_SWTS = TAG_STR("SWTS");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void SwitchTextureShaderTemplate::install()
{
    ShaderTemplateList::registerShaderTemplateType(TAG_SWTS, create);
    s_installed = true;
    ExitChain::add(remove, "SwitchTextureShaderTemplate");
}

void SwitchTextureShaderTemplate::remove()
{
    s_installed = false;
    ShaderTemplateList::deregisterShaderTemplateType(TAG_SWTS);
}

ShaderTemplate *SwitchTextureShaderTemplate::create(const CrcString &name, Iff &iff) { return new SwitchTextureShaderTemplate(name, iff); }

SwitchTextureShaderTemplate::SwitchTextureShaderTemplate(const CrcString &name, Iff &iff)
    : ShaderTemplate(name), m_switcherTemplate(nullptr), m_shaderTemplate(nullptr), m_shaders(new Shaders)
{
    load(iff);
}

SwitchTextureShaderTemplate::~SwitchTextureShaderTemplate()
{
    delete m_switcherTemplate;
    for (size_t i = 0; i < m_shaders->size(); ++i)
        (*m_shaders)[i]->release();
    delete m_shaders;
    if (m_shaderTemplate)
        m_shaderTemplate->release();
    m_shaderTemplate = nullptr;
}

const Shader *SwitchTextureShaderTemplate::fetchShader() const
{
    Shader *shader = new SwitchTextureShader(*this);
    shader->fetch();
    return shader;
}

Shader *SwitchTextureShaderTemplate::fetchModifiableShader() const
{
    Shader *shader = new SwitchTextureShader(*this);
    shader->fetch();
    return shader;
}

void SwitchTextureShaderTemplate::load(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_SWTS, "SwitchTextureShaderTemplate::load");
    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_0000)
        load_0000(iff);
    iff.exitForm();      // unknown version: skipped silently (retail)
}

void SwitchTextureShaderTemplate::load_0000(Iff &iff)
{
    ShaderHost::requireForm(iff, TAG_0000, "SwitchTextureShaderTemplate::load_0000");
    m_shaderTemplate = ShaderTemplateList::fetch(iff);
    m_switcherTemplate = SwitcherTemplate::create(iff);

    const int numberOfChildren = static_cast<int>(iff.getNumberOfBlocksLeft());
    m_shaders->reserve(static_cast<size_t>(numberOfChildren));
    for (int i = 0; i < numberOfChildren; ++i)
    {
        iff.enterChunk();
        Shader *const shader = m_shaderTemplate->fetchModifiableShader();
        if (shader->getStaticShader())
        {
            const Tag textureTag = static_cast<Tag>(iff.read_int32());
            const std::string textureFilename = iff.read_string();
            const Texture *const texture = ShaderHost::services().fetchTextureByName(textureFilename.c_str());
            if (shader->getStaticShader()->hasTexture(textureTag))
            {
                if (texture)
                    shader->getStaticShader()->setTexture(textureTag, *texture);
            }
            if (texture)
                ShaderHost::services().textureRelease(texture);
            m_shaders->push_back(shader);
        }
        else
        {
            // retail: DEBUG_FATAL("SwitchTextureShader's shader must be a StaticShader") is compiled out and the shader is dropped without being
            // released (a leak); we release it.
            shader->release();
        }
        iff.exitChunk();
    }
    iff.exitForm();
}

bool SwitchTextureShaderTemplate::isOpaqueSolid() const
{
    for (size_t i = 0; i < m_shaders->size(); ++i)
        if (!(*m_shaders)[i]->getShaderTemplate().isOpaqueSolid())
            return false;
    return true;
}

bool SwitchTextureShaderTemplate::isCollidable() const
{
    for (size_t i = 0; i < m_shaders->size(); ++i)
        if (!(*m_shaders)[i]->getShaderTemplate().isCollidable())
            return false;
    return true;
}

bool SwitchTextureShaderTemplate::castsShadows() const
{
    for (size_t i = 0; i < m_shaders->size(); ++i)
        if (!(*m_shaders)[i]->getShaderTemplate().castsShadows())
            return false;
    return true;
}

// =================================================================================================================================
SwitchTextureShader::SwitchTextureShader(const SwitchTextureShaderTemplate &shaderTemplate)
    : Shader(shaderTemplate), m_switcher(shaderTemplate.m_switcherTemplate ? shaderTemplate.m_switcherTemplate->create() : nullptr),
      m_shaders(shaderTemplate.m_shaders)
{
}

SwitchTextureShader::~SwitchTextureShader() { delete m_switcher; }

Shader *SwitchTextureShader::convertToModifiableShader() const { return const_cast<SwitchTextureShader *>(this); }
bool SwitchTextureShader::obeysCustomizationData() const { return false; }

float SwitchTextureShader::alter(float time) const
{
    if (m_switcher)
        m_switcher->alter(time);
    return 0.0f;        // AlterResult::cms_alterNextFrame
}

int SwitchTextureShader::getCurrentState() const { return m_switcher ? m_switcher->getState() : 0; }

const StaticShader &SwitchTextureShader::prepareToView() const
{
    const int state = m_switcher->getState();
    return (*m_shaders)[static_cast<size_t>(state)]->prepareToView();
}

bool SwitchTextureShader::usesVertexShader() const
{
    const int state = m_switcher->getState();
    return (*m_shaders)[static_cast<size_t>(state)]->usesVertexShader();
}

const StaticShader *SwitchTextureShader::getStaticShader() const { return nullptr; }
StaticShader *SwitchTextureShader::getStaticShader() { return nullptr; }
