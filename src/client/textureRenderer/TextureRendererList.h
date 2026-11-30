// TextureRendererList.h -- cache of TextureRendererTemplates keyed by file name, plus the registry of template loaders keyed by the first tag of the file.
//
//
// The retail fetch(CrcString) opens the file through TreeFile (exists + Iff(name)); here that goes through ShaderHost::services() (fileExists / loadFile),
// the same seam the shader system uses for the virtual file system.
#ifndef SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERERLIST_H
#define SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERERLIST_H

#include "Tag.h"

#include <cstddef>

class CrcString;
class Iff;
class TextureRendererTemplate;

class TextureRendererList
{
    friend class TextureRendererTemplate;

public:
    typedef TextureRendererTemplate *(*TemplateLoader)(Iff *iff, const char *name);

    static void install();
    static void remove();
    static bool isInstalled() { return ms_installed; }

    static void registerTemplateLoader(Tag templateIdTag, TemplateLoader templateLoader);
    static void deregisterTemplateLoader(Tag templateIdTag);

    static const TextureRendererTemplate *fetch(const CrcString &filename);
    static const TextureRendererTemplate *fetch(const char *filename);
    static const TextureRendererTemplate *fetch(Iff *iff);

    // reconstruction helpers (tests)
    static size_t getNamedTemplateCount();
    static size_t getLoaderCount();

private:
    static void removeFromList(const TextureRendererTemplate *textureRendererTemplate);

    static bool ms_installed;
};

#endif
