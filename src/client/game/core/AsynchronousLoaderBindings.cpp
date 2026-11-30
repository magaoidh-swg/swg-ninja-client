// AsynchronousLoaderBindings.cpp -- see AsynchronousLoaderBindings.h.
#include "AsynchronousLoaderBindings.h"
#include "AsynchronousLoader.h"
#include "ClientObjectServices.h"
#include "MeshGeneratorTemplate.h"
#include "ObjectExternals.h"
#include "PaletteArgbList.h"
#include "Shader.h"
#include "ShaderEffect.h"
#include "ShaderEffectList.h"
#include "ShaderImplementation.h"
#include "ShaderTemplateList.h"
#include "TextureList.h"

#include <cstdio>

namespace
{
    // ---- the fetch (worker thread) / release (main thread) functions of the graphics lists ----
    const void *vertexShaderFetchNoCreate(const char *fileName) { return ShaderImplementationPassVertexShader::fetchNoCreate(fileName); }
    void vertexShaderRelease(const void *resource) { static_cast<const ShaderImplementationPassVertexShader *>(resource)->release(); }
    const void *pixelShaderProgramFetchNoCreate(const char *fileName) { return ShaderImplementationPassPixelShaderProgram::fetchNoCreate(fileName); }
    void pixelShaderProgramRelease(const void *resource) { static_cast<const ShaderImplementationPassPixelShaderProgram *>(resource)->release(); }
    const void *shaderEffectFetchNoCreate(const char *fileName) { return ShaderEffectList::fetchNoCreate(fileName); }
    void shaderEffectRelease(const void *resource) { static_cast<const ShaderEffect *>(resource)->release(); }
    const void *shaderTemplateFetchNoCreate(const char *fileName) { return ShaderTemplateList::fetchNoCreate(fileName); }
    void shaderTemplateRelease(const void *resource) { static_cast<const ShaderTemplate *>(resource)->release(); }

    // PaletteArgbList hands its typed handlers to the register function; the loader's table takes untyped ones
    PaletteArgbList::FetchHandler s_paletteFetch;
    PaletteArgbList::ReleaseHandler s_paletteRelease;
    const void *paletteFetchNoCreate(const char *fileName) { return s_paletteFetch(fileName); }
    void paletteRelease(const void *resource) { s_paletteRelease(const_cast<PaletteArgb *>(static_cast<const PaletteArgb *>(resource))); }
    void registerPaletteHandlers(const char *extension, PaletteArgbList::FetchHandler fetch, PaletteArgbList::ReleaseHandler release)
    {
        s_paletteFetch = fetch;
        s_paletteRelease = release;
        AsynchronousLoader::bindFetchReleaseFunctions(extension, &paletteFetchNoCreate, &paletteRelease);
    }

    // ---- the seams ----
    bool loaderIsInstalled() { return AsynchronousLoader::isInstalled(); }
    bool loaderIsEnabled() { return AsynchronousLoader::isEnabled(); }
    void loaderDisable() { AsynchronousLoader::disable(); }
    void loaderEnable() { AsynchronousLoader::enable(); }
    void loaderAdd(const char *fileName, void (*callback)(void *), void *data) { AsynchronousLoader::add(fileName, callback, data); }
    void loaderRemove(void (*callback)(void *), void *data) { AsynchronousLoader::remove(callback, data); }
    void loaderBind(const char *extension, MeshAsynchronousLoader::FetchNoCreate fetch, MeshAsynchronousLoader::Release release)
    {
        AsynchronousLoader::bindFetchReleaseFunctions(extension, fetch, release);
    }
}

void AsynchronousLoaderBindings::bindHooks()
{
    ClientObjectHost host = ClientObjectHost::get();
    host.asynchronousLoaderIsEnabled = &loaderIsEnabled;
    host.asynchronousLoaderDisable = &loaderDisable;
    host.asynchronousLoaderEnable = &loaderEnable;
    host.asynchronousLoaderAdd = &loaderAdd;
    host.asynchronousLoaderRemove = &loaderRemove;
    ClientObjectHost::set(host);

    ObjectExternals::hooks().asynchronousLoaderIsEnabled = &loaderIsEnabled;

    MeshAsynchronousLoader::isInstalled = &loaderIsInstalled;
    MeshAsynchronousLoader::isEnabled = &loaderIsEnabled;
    MeshAsynchronousLoader::add = &loaderAdd;
    MeshAsynchronousLoader::remove = &loaderRemove;
    MeshAsynchronousLoader::bindFetchReleaseFunctions = &loaderBind;
}

std::string AsynchronousLoaderBindings::getDataFileName(int shaderCapability)
{
    char buffer[64];   // the 64 byte stack buffer
    std::snprintf(buffer, sizeof(buffer), "misc/asynchronous_loader_data_%d.iff", (shaderCapability >> 8) & 0xff);   // xor edx, edx; mov dl, ah
    return buffer;
}

void AsynchronousLoaderBindings::assignVertexShaderFunctions()
{
    if (AsynchronousLoader::isInstalled())
        AsynchronousLoader::bindFetchReleaseFunctions("vsh", &vertexShaderFetchNoCreate, &vertexShaderRelease);
}

void AsynchronousLoaderBindings::assignPixelShaderProgramFunctions()
{
    if (AsynchronousLoader::isInstalled())
        AsynchronousLoader::bindFetchReleaseFunctions("psh", &pixelShaderProgramFetchNoCreate, &pixelShaderProgramRelease);
}

void AsynchronousLoaderBindings::assignShaderEffectListFunctions()
{
    if (AsynchronousLoader::isInstalled())
        AsynchronousLoader::bindFetchReleaseFunctions("eft", &shaderEffectFetchNoCreate, &shaderEffectRelease);
}

void AsynchronousLoaderBindings::assignShaderTemplateListFunctions()
{
    if (AsynchronousLoader::isInstalled())
        AsynchronousLoader::bindFetchReleaseFunctions("sht", &shaderTemplateFetchNoCreate, &shaderTemplateRelease);
}

void AsynchronousLoaderBindings::assignPaletteArgbListFunctions()
{
    PaletteArgbList::registerAssetHandlers(AsynchronousLoader::isInstalled(), &registerPaletteHandlers);
}

void AsynchronousLoaderBindings::install(int shaderCapability)
{
    bindHooks();
    AsynchronousLoader::install(getDataFileName(shaderCapability).c_str());
    MeshGeneratorTemplateList::assignAsynchronousLoaderFunctions();
    assignPaletteArgbListFunctions();
    TextureList::assignAsynchronousLoaderFunctions();                          // one body, the graphics library's; final
    assignVertexShaderFunctions();
    assignPixelShaderProgramFunctions();
    assignShaderEffectListFunctions();
    assignShaderTemplateListFunctions();
}
