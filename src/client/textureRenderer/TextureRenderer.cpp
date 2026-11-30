// TextureRenderer.cpp -- see TextureRenderer.h.
#include "TextureRenderer.h"

#include "TextureRendererManager.h"
#include "TextureRendererTemplate.h"

// the last release deletes the renderer through the deleting destructor in slot 5
void TextureRenderer::release() const
{
    --m_referenceCount;
    if (m_referenceCount == 0)
        delete const_cast<TextureRenderer *>(this);
}

TextureRenderer::TextureRenderer(const TextureRendererTemplate &textureRendererTemplate)
    : m_textureRendererTemplate(textureRendererTemplate), m_referenceCount(0)
{
    m_textureRendererTemplate.fetch();
}

TextureRenderer::~TextureRenderer()
{
    m_textureRendererTemplate.release();
}

void TextureRenderer::signalModified()
{
    TextureRendererManager::submitTextureRenderer(this);
}
