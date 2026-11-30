// TextureRendererManager.h -- queue of TextureRenderers that need (re)baking; rendered once per frame by alter().
//
#ifndef SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERERMANAGER_H
#define SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERERMANAGER_H

#include <cstddef>
#include <vector>

class TextureRenderer;

class TextureRendererManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled() { return ms_installed; }

    static void submitTextureRenderer(TextureRenderer *textureRenderer);   // a renderer already queued is ignored; a new one is fetched and appended
    static void alter(float deltaTime);                             // render every queued renderer; the ones that report success are released and dropped

    static size_t getQueuedCount() { return ms_textureRenderers ? ms_textureRenderers->size() : 0; }   // reconstruction helper (tests)

private:
    typedef std::vector<TextureRenderer *> TextureRendererVector;

    TextureRendererManager();

    static bool                   ms_installed;
    static TextureRendererVector *ms_textureRenderers;
};

#endif
