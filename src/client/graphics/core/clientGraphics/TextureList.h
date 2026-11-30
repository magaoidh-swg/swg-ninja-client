// TextureList (the std::map / std::vector instantiations in that range are replaced by std types)
// TextureList.h -- the cache of named (file) textures plus factory functions for the anonymous ones.
// Pseudo-ownership: every fetch returns a Texture* whose reference count has been incremented; callers call Texture::release().
// The named map is keyed by the texture's own CrcString (case-insensitive path CRC, CrcString::operator<).
#ifndef SWG_CLIENT_GRAPHICS_CORE_TEXTURELIST_H
#define SWG_CLIENT_GRAPHICS_CORE_TEXTURELIST_H

#include "clientGraphics/TextureFormat.h"

class CrcString;
class Iff;
class Texture;

class TextureList
{
public:
    typedef void (*CleanupCallbackFunction)();

    static void install();
    static void remove();                                                     // ExitChain "TextureList::remove"
    static bool isInstalled();

    static void assignAsynchronousLoaderFunctions();
    static void reloadTextures();                                             // Texture::load on every named texture
    static void setBuildingAsynchronousLoaderData(bool building);
    static const void *asynchronousLoaderFetchNoCreate(const char *fileName);
    static void asynchronousLoaderRelease(const void *texture);

    static const char *getDefaultTextureName();                               // "texture/defaulttexture.dds"
    static const char *getDefaultNormalTextureName();                         // "texture/defaultnormal.dds"
    static const char *getDefaultEnvironmentTextureName();                    // "texture/defaultcubemap.dds"
    static const Texture *fetchDefaultNormalTexture();
    static const Texture *fetchDefaultTexture();
    static const Texture *fetchDefaultEnvironmentTexture();

    static const Texture *fetch(const CrcString &fileName);
    static const Texture *fetch(const CrcString &fileName, bool createTexture);
    static const Texture *fetch(const char *fileName);
    static const Texture *fetch(Iff &iff);                                    // reads a NAME chunk; NULL when the next block is not NAME
    static const Texture *fetch(int alpha, int red, int green, int blue);
    static const Texture *fetch(const void *pixelData, TextureFormat format, int width, int height, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats);
    static Texture *fetch(bool renderTarget, bool cubeMap, int width, int height, int numberOfMipMapLevels, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats);

    static void removeFromList(const Texture *texture);
    // New code: the first half of Texture::release, under the critical section -- the decrement of a named texture's count, and removeFromList
    // when it was the last reference; true when the caller must delete the texture (see Texture.h)
    static bool releaseReference(const Texture &texture);
    static void addCleanupCallbackFunction(CleanupCallbackFunction f);
    static bool hasCleanupCallbackFunction(CleanupCallbackFunction f);        // reconstruction helper: hosts that run the install steps at another place ask first

    static int getNamedTextureCount();                                        // test/diagnostic helper (size of the map)

private:
    static const Texture *create(const CrcString &fileName, bool createTexture);
    TextureList();
};

#endif
