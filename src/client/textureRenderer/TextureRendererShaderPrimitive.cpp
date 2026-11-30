// TextureRendererShaderPrimitive.cpp -- see TextureRendererShaderPrimitive.h.
#include "TextureRendererShaderPrimitive.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "ShaderHost.h"
#include "StaticShader.h"
#include "TextureRenderer.h"

bool                TextureRendererShaderPrimitive::ms_installed = false;
MemoryBlockManager *TextureRendererShaderPrimitive::ms_memoryBlockManager = nullptr;

void TextureRendererShaderPrimitive::install()
{
    ms_memoryBlockManager = new MemoryBlockManager("TextureRendererShaderPrimitive", true, static_cast<int>(sizeof(TextureRendererShaderPrimitive)), 0, 0, 0);
    ms_installed = true;
    ExitChain::add(remove, "TextureRendererShaderPrimitive");
}

void TextureRendererShaderPrimitive::remove()
{
    delete ms_memoryBlockManager;
    ms_memoryBlockManager = nullptr;
    ms_installed = false;
}

void *TextureRendererShaderPrimitive::operator new(size_t)
{
    if (!ms_memoryBlockManager)
        Fatal("TextureRendererShaderPrimitive::operator new: TextureRendererShaderPrimitive::install has not been called");
    return ms_memoryBlockManager->allocate();
}

void TextureRendererShaderPrimitive::operator delete(void *data)
{
    if (!data)
        return;
    if (!ms_memoryBlockManager)
        Fatal("TextureRendererShaderPrimitive::operator delete: TextureRendererShaderPrimitive::install has not been called");
    ms_memoryBlockManager->free(data);
}

TextureRendererShaderPrimitive::TextureRendererShaderPrimitive(ShaderPrimitive *shaderPrimitive)
    : ShaderPrimitive(), m_shaderPrimitive(shaderPrimitive), m_textureRendererInfoVector(new TextureRendererInfoVector())
{
}

TextureRendererShaderPrimitive::TextureRendererShaderPrimitive(ShaderPrimitive *shaderPrimitive, const TextureRendererVector &textureRenderers, const TagVector &textureTags)
    : ShaderPrimitive(), m_shaderPrimitive(shaderPrimitive), m_textureRendererInfoVector(new TextureRendererInfoVector())
{
    //-- the static shader tells which texture tags exist; a renderer for a tag the shader does not have is dropped (its result would never be used)
    const StaticShader &shader = m_shaderPrimitive->prepareToView();

    m_textureRendererInfoVector->reserve(textureRenderers.size());

    const size_t entryCount = textureRenderers.size();
    for (size_t i = 0; i < entryCount; ++i)
    {
        if (!shader.hasTexture(textureTags[i]))
            continue;

        TextureRenderer *const tr = textureRenderers[i];
        tr->fetch();
        m_textureRendererInfoVector->push_back(TextureRendererInfo(tr, textureTags[i]));
    }
}

// release the renderers, then delete the wrapped primitive (this class owns it)
TextureRendererShaderPrimitive::~TextureRendererShaderPrimitive()
{
    for (TextureRendererInfoVector::iterator i = m_textureRendererInfoVector->begin(); i != m_textureRendererInfoVector->end(); ++i)
        i->m_textureRenderer->release();
    delete m_textureRendererInfoVector;
    delete m_shaderPrimitive;
}

void TextureRendererShaderPrimitive::addTextureRenderer(TextureRenderer &textureRenderer, Tag textureTag)
{
    textureRenderer.fetch();
    m_textureRendererInfoVector->push_back(TextureRendererInfo(&textureRenderer, textureTag));
}

void TextureRendererShaderPrimitive::getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const
{
    m_shaderPrimitive->getCostEstimate(numberOfVertices, numberOfTriangles, complexity);
}

float TextureRendererShaderPrimitive::alter(float deltaTime) { return m_shaderPrimitive->alter(deltaTime); }

// bake results become the shader's textures just before the primitive is viewed
const StaticShader &TextureRendererShaderPrimitive::prepareToView() const
{
    StaticShader *const modifiableShader = const_cast<StaticShader *>(&m_shaderPrimitive->prepareToView());
    for (TextureRendererInfoVector::const_iterator i = m_textureRendererInfoVector->begin(); i != m_textureRendererInfoVector->end(); ++i)
    {
        const Texture *const texture = i->m_textureRenderer->fetchTexture();
        modifiableShader->setTexture(i->m_textureTag, *texture);
        ShaderHost::services().textureRelease(texture);                                      // Texture::release
    }
    return *modifiableShader;
}

const Vector TextureRendererShaderPrimitive::getPosition_w() const { return m_shaderPrimitive->getPosition_w(); }
float TextureRendererShaderPrimitive::getDepthSquaredSortKey() const { return m_shaderPrimitive->getDepthSquaredSortKey(); }
int TextureRendererShaderPrimitive::getVertexBufferSortKey() const { return m_shaderPrimitive->getVertexBufferSortKey(); }
void TextureRendererShaderPrimitive::prepareToDraw() const { m_shaderPrimitive->prepareToDraw(); }
void TextureRendererShaderPrimitive::draw() const { m_shaderPrimitive->draw(); }

// every renderer first, then the wrapped primitive
void TextureRendererShaderPrimitive::setCustomizationData(CustomizationData *customizationData)
{
    for (TextureRendererInfoVector::iterator i = m_textureRendererInfoVector->begin(); i != m_textureRendererInfoVector->end(); ++i)
        i->m_textureRenderer->setCustomizationData(customizationData);
    m_shaderPrimitive->setCustomizationData(customizationData);
}

void TextureRendererShaderPrimitive::addCustomizationVariables(CustomizationData &customizationData) const
{
    for (TextureRendererInfoVector::const_iterator i = m_textureRendererInfoVector->begin(); i != m_textureRendererInfoVector->end(); ++i)
        i->m_textureRenderer->addCustomizationVariables(customizationData);
    m_shaderPrimitive->addCustomizationVariables(customizationData);
}

void TextureRendererShaderPrimitive::calculateSkinnedGeometryNow() { m_shaderPrimitive->calculateSkinnedGeometryNow(); }
void TextureRendererShaderPrimitive::setSkinningMode(SkinningMode skinningMode) { m_shaderPrimitive->setSkinningMode(skinningMode); }

// ready when the wrapped primitive is and every renderer's texture is
bool TextureRendererShaderPrimitive::isReady() const
{
    if (!m_shaderPrimitive->isReady())
        return false;
    for (TextureRendererInfoVector::const_iterator i = m_textureRendererInfoVector->begin(); i != m_textureRendererInfoVector->end(); ++i)
        if (!i->m_textureRenderer->isTextureReady())
            return false;
    return true;
}

bool TextureRendererShaderPrimitive::collide(const Vector &start_o, const Vector &end_o, CollisionInfo &result) const
{
    return m_shaderPrimitive->collide(start_o, end_o, result);
}

// both forward to the wrapped primitive's non-const slot
SoftwareBlendSkeletalShaderPrimitive *TextureRendererShaderPrimitive::asSoftwareBlendSkeletalShaderPrimitive()
{
    return m_shaderPrimitive->asSoftwareBlendSkeletalShaderPrimitive();
}
SoftwareBlendSkeletalShaderPrimitive const *TextureRendererShaderPrimitive::asSoftwareBlendSkeletalShaderPrimitive() const
{
    return m_shaderPrimitive->asSoftwareBlendSkeletalShaderPrimitive();
}

TextureRendererShaderPrimitive *TextureRendererShaderPrimitive::asTextureRendererShaderPrimitive() { return this; }
TextureRendererShaderPrimitive const *TextureRendererShaderPrimitive::asTextureRendererShaderPrimitive() const { return this; }
