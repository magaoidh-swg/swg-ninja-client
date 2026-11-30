// TextureRendererManager.cpp -- see TextureRendererManager.h.
#include "TextureRendererManager.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "TextureRenderer.h"

bool                                           TextureRendererManager::ms_installed = false;
TextureRendererManager::TextureRendererVector *TextureRendererManager::ms_textureRenderers = nullptr;

void TextureRendererManager::install()
{
    ms_textureRenderers = new TextureRendererVector();
    ms_installed = true;
    ExitChain::add(remove, "TextureRendererManager");
}

// release the references of everything still queued, delete the vector
void TextureRendererManager::remove()
{
    if (ms_textureRenderers)
    {
        for (TextureRendererVector::iterator i = ms_textureRenderers->begin(); i != ms_textureRenderers->end(); ++i)
            (*i)->release();
        delete ms_textureRenderers;
    }
    ms_textureRenderers = nullptr;
    ms_installed = false;
}

void TextureRendererManager::submitTextureRenderer(TextureRenderer *textureRenderer)
{
    if (!ms_textureRenderers)
        Fatal("TextureRendererManager::submitTextureRenderer: TextureRendererManager not installed");

    for (TextureRendererVector::const_iterator i = ms_textureRenderers->begin(); i != ms_textureRenderers->end(); ++i)
        if (*i == textureRenderer)
            return;                       // already submitted and not yet processed

    textureRenderer->fetch();
    ms_textureRenderers->push_back(textureRenderer);
}

void TextureRendererManager::alter(float)
{
    if (!ms_textureRenderers)
        Fatal("TextureRendererManager::alter: TextureRendererManager not installed");

    size_t index = 0;
    while (index < ms_textureRenderers->size())
    {
        TextureRenderer *const textureRenderer = (*ms_textureRenderers)[index];
        if (!textureRenderer->render())
        {
            ++index;                      // try again next frame
            continue;
        }
        textureRenderer->release();
        ms_textureRenderers->erase(ms_textureRenderers->begin() + static_cast<std::ptrdiff_t>(index));
    }
}
