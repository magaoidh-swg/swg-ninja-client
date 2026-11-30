#include "clientGraphics/TextureList.h"
#include "AsynchronousLoader.h"
#include "LessPointerComparator.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/GraphicsHost.h"
#include "clientGraphics/Texture.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "FrameStutter.h"
#include "Iff.h"

#include <map>
#include <mutex>
#include <vector>

namespace
{
    const Tag TAG_NAME = 0x4e414d45;   // 'NAME'

    // std::map<CrcString const *, Texture *, LessPointerComparator> (exe: STLport rb-tree, 0x18-byte nodes)
    typedef LessPointerComparator LessPointer;   // CrcString::operator< on the pointees (src/shared/foundation/LessPointerComparator.h)
    typedef std::map<const CrcString *, Texture *, LessPointer> NamedContainer;

    bool                     ms_installed;
    bool                     ms_buildingAsynchronousLoaderData;
    std::recursive_mutex     ms_criticalSection;                   // CRITICAL_SECTION
    NamedContainer          *ms_namedTextures;
    std::vector<TextureList::CleanupCallbackFunction> ms_cleanupCallbackFunctionList;
}

bool TextureList::isInstalled() { return ms_installed; }
int TextureList::getNamedTextureCount() { return ms_namedTextures ? static_cast<int>(ms_namedTextures->size()) : 0; }

void TextureList::install()
{
    ExitChain::add(&TextureList::remove, "TextureList::remove", 0, false);
    if (GraphicsFileSources::get().isLoggingFiles && GraphicsFileSources::get().isLoggingFiles())      // TreeFile::isLoggingFiles (always false)
    {
        // delete TreeFile::open(getDefaultTextureName(), PriorityData, true): opens (and logs) the default texture
        std::vector<uint8_t> ignored;
        GraphicsFileSources::openFile(getDefaultTextureName(), ignored);
    }
    ms_namedTextures = new NamedContainer();
    ms_installed = true;
}

void TextureList::remove()
{
    for (size_t i = 0; i < ms_cleanupCallbackFunctionList.size(); ++i)
        ms_cleanupCallbackFunctionList[i]();
    Graphics::releaseAllGlobalTextures();

    // every named texture is destroyed (~Texture + free), regardless of its reference count
    for (NamedContainer::iterator i = ms_namedTextures->begin(); i != ms_namedTextures->end(); ++i)
        delete i->second;
    delete ms_namedTextures;
    ms_namedTextures = nullptr;
    ms_installed = false;
}

// if (AsynchronousLoader::isInstalled) bindFetchReleaseFunctions("dds").
// The loader library (swg_shared_asynchronous_loader) depends only on foundation core, so the graphics library links it and calls it directly.
void TextureList::assignAsynchronousLoaderFunctions()
{
    if (AsynchronousLoader::isInstalled())
        AsynchronousLoader::bindFetchReleaseFunctions("dds", &asynchronousLoaderFetchNoCreate, &asynchronousLoaderRelease);
}

void TextureList::reloadTextures()
{
    for (NamedContainer::iterator i = ms_namedTextures->begin(); i != ms_namedTextures->end(); ++i)
        i->second->load(i->first->getString());
}

void TextureList::setBuildingAsynchronousLoaderData(bool building) { ms_buildingAsynchronousLoaderData = building; }

// fetch without creating (NULL when the texture is not loaded)
const void *TextureList::asynchronousLoaderFetchNoCreate(const char *fileName)
{
    TemporaryCrcString crcName(fileName, true);
    return fetch(crcName, false);
}

void TextureList::asynchronousLoaderRelease(const void *texture)
{
    static_cast<const Texture *>(texture)->release();
}

const char *TextureList::getDefaultTextureName() { return "texture/defaulttexture.dds"; }
const char *TextureList::getDefaultNormalTextureName() { return "texture/defaultnormal.dds"; }
const char *TextureList::getDefaultEnvironmentTextureName() { return "texture/defaultcubemap.dds"; }
const Texture *TextureList::fetchDefaultNormalTexture() { return fetch(getDefaultNormalTextureName()); }
const Texture *TextureList::fetchDefaultTexture() { return fetch(getDefaultTextureName()); }
const Texture *TextureList::fetchDefaultEnvironmentTexture() { return fetch(getDefaultEnvironmentTextureName()); }

const Texture *TextureList::fetch(const CrcString &fileName) { return fetch(fileName, true); }

const Texture *TextureList::fetch(const CrcString &fileName, bool createTexture)
{
    if (ms_buildingAsynchronousLoaderData)
    {
        ConstCharCrcString defaultName(getDefaultTextureName());
        return create(defaultName, true);
    }
    if (fileName.isEmpty())                                                                 // the exe's DEBUG_WARNING is compiled out
    {
        ConstCharCrcString defaultName(getDefaultTextureName());
        return create(defaultName, true);
    }
    return create(fileName, createTexture);
}

const Texture *TextureList::create(const CrcString &fileName, bool createTexture)
{
    std::lock_guard<std::recursive_mutex> lock(ms_criticalSection);
    NamedContainer::iterator it = ms_namedTextures->find(&fileName);
    if (it == ms_namedTextures->end())
    {
        if (!createTexture)
            return nullptr;
        FrameStutter::Scope stutterScope("texture", fileName.getString());                  // diagnostics only: names a texture loaded in a long frame
        Texture *const texture = new Texture(fileName);                                     // loads the DDS
        it = ms_namedTextures->insert(NamedContainer::value_type(&texture->getCrcString(), texture)).first;
    }
    Texture *const texture = it->second;
    texture->fetch();
    return texture;
}

const Texture *TextureList::fetch(const char *fileName)
{
    TemporaryCrcString crcName(fileName, true);
    return fetch(crcName, true);
}

const Texture *TextureList::fetch(Iff &iff)
{
    if (iff.getCurrentName() == TAG_NAME)
    {
        iff.enterChunk(TAG_NAME);
        const std::string name = iff.read_string();
        iff.exitChunk();
        return fetch(name.c_str());
    }
    return nullptr;
}

const Texture *TextureList::fetch(int alpha, int red, int green, int blue)
{
    Texture *texture = new Texture(alpha, red, green, blue);
    texture->fetch();
    return texture;
}

const Texture *TextureList::fetch(const void *pixelData, TextureFormat format, int width, int height, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats)
{
    Texture *texture = new Texture(pixelData, format, width, height, runtimeFormats, numberOfRuntimeFormats);
    texture->fetch();
    return texture;
}

Texture *TextureList::fetch(bool renderTarget, bool cubeMap, int width, int height, int numberOfMipMapLevels, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats)
{
    Texture *texture = new Texture(renderTarget, cubeMap, width, height, numberOfMipMapLevels, runtimeFormats, numberOfRuntimeFormats);
    texture->fetch();
    return texture;
}

// unnamed textures (empty CrcString) are not in the map
void TextureList::removeFromList(const Texture *texture)
{
    const CrcString &name = texture->getCrcString();
    if (!name.isEmpty())
    {
        std::lock_guard<std::recursive_mutex> lock(ms_criticalSection);
        NamedContainer::iterator it = ms_namedTextures->find(&name);
        if (it != ms_namedTextures->end())
            ms_namedTextures->erase(it);
    }
}

// New code (see Texture.h): Texture::release's decrement and removeFromList under the section, so the asynchronous loader's worker (create, which
// finds the texture and counts its reference under the same section) can neither lose an update against the decrement nor pin a texture that is being released.
bool TextureList::releaseReference(const Texture &texture)
{
    std::lock_guard<std::recursive_mutex> lock(ms_criticalSection);
    if (texture.m_referenceCount.fetch_sub(1) - 1 >= 1)                                     // still referenced while the count stays >= 1
        return false;
    removeFromList(&texture);                                                               // takes the recursive section again
    return true;
}

bool TextureList::hasCleanupCallbackFunction(CleanupCallbackFunction f)
{
    for (size_t i = 0; i < ms_cleanupCallbackFunctionList.size(); ++i)
        if (ms_cleanupCallbackFunctionList[i] == f)
            return true;
    return false;
}

void TextureList::addCleanupCallbackFunction(CleanupCallbackFunction f)
{
    ms_cleanupCallbackFunctionList.push_back(f);
}
