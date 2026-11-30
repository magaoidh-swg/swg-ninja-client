// BlueprintSharedTextureRenderer.cpp -- see BlueprintSharedTextureRenderer.h.
#include "BlueprintSharedTextureRenderer.h"

#include "BlueprintTextureRendererTemplate.h"
#include "TextureRendererManager.h"
#include "clientGraphics/Texture.h"
#include "Shader.h"
#include "ShaderTemplateList.h"

BlueprintSharedTextureRenderer::BlueprintSharedTextureRenderer(const BlueprintTextureRendererTemplate &textureRendererTemplate, const IntVector &intValues)
    : TextureRenderer(textureRendererTemplate),
      m_intValues(new IntVector(intValues)),
      m_texture(textureRendererTemplate.fetchCompatibleTexture()),
      m_shaders(new ShaderVector),
      m_isBakingComplete(false)
{
    // one modifiable shader per shader template (ShaderTemplate vtable slot 9)
    const BlueprintTextureRendererTemplate::ShaderTemplateContainer &shaderTemplates = textureRendererTemplate.getShaderTemplates();
    m_shaders->reserve(shaderTemplates.size());
    for (BlueprintTextureRendererTemplate::ShaderTemplateContainer::const_iterator i = shaderTemplates.begin(); i != shaderTemplates.end(); ++i)
        m_shaders->push_back((*i)->fetchModifiableShader());

    // queue for the initial bake
    TextureRendererManager::submitTextureRenderer(this);
}

// bind the values into the shaders, draw; the texture counts as baked when the draw succeeded
bool BlueprintSharedTextureRenderer::render()
{
    const BlueprintTextureRendererTemplate &trTemplate = static_cast<const BlueprintTextureRendererTemplate &>(getTextureRendererTemplate());
    trTemplate.prepareShaders(*m_intValues, *m_shaders);
    const bool result = trTemplate.render(m_texture, *m_intValues, *m_shaders);
    if (result)
        m_isBakingComplete = true;
    return result;
}

// "this should never be called for the BlueprintSharedTextureRenderer class" -- the DEBUG_FATAL is compiled out of the retail build
void BlueprintSharedTextureRenderer::setCustomizationData(CustomizationData *) {}
void BlueprintSharedTextureRenderer::addCustomizationVariables(CustomizationData &) const {}

const Texture *BlueprintSharedTextureRenderer::fetchTexture() const
{
    m_texture->fetch();
    return m_texture;
}

bool BlueprintSharedTextureRenderer::isTextureReady() const { return m_isBakingComplete; }

// tell the template, release the shaders / texture, free the vectors
BlueprintSharedTextureRenderer::~BlueprintSharedTextureRenderer()
{
    static_cast<const BlueprintTextureRendererTemplate &>(getTextureRendererTemplate()).notifySharedTextureDestruction(this);
    for (ShaderVector::iterator i = m_shaders->begin(); i != m_shaders->end(); ++i)
        (*i)->release();
    delete m_shaders;
    delete m_intValues;
    m_texture->release();
}
