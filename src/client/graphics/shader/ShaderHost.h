// ShaderHost.h -- the seam between the clientGraphics shader system (this package) and the rest of the client.
//
// Every call that leaves this package goes through ONE table of function pointers.  The table can be bound to the real Gl_api
// (ShaderHostGl.cpp: bindGlApi) and to the real TreeFile (setTreeFile).  Anything left unbound is NOT faked as success: it logs
// "UNIMPLEMENTED ..." once and returns the documented neutral value (nullptr / false).
//
// The services behind the table:
//   Graphics::getShaderCapability  (filled by Graphics::install from Gl_api slot 4)
//   Graphics::createShaderImplementationGraphicsData  (ms_api slot 40, +0xa0)
//   Graphics::createStaticShaderGraphicsData  (ms_api slot 41, +0xa4)
//   Graphics::createVertexShaderData  (ms_api slot 70, +0x118)
//   Graphics::createPixelShaderProgramData  (ms_api slot 71, +0x11c)
//   ConfigClientGraphics::getLoadAllAssetsRegardlessOfShaderCapability
//   ConfigClientGraphics::getEnableLightScaling
//   ShaderPrimitiveSorter::getPhase(Tag)
//   GraphicsOptionTags::get/set (client-graphics-core clientGraphics/GraphicsOptionTags.h)
//   TextureList::fetch(Iff*)/fetch(const char*), Texture::fetch/release (client-graphics-core)
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SHADERHOST_H
#define SWG_CLIENT_GRAPHICS_SHADER_SHADERHOST_H

#include "Tag.h"

#include <cstdint>
#include <string>
#include <vector>

class Iff;
class Texture;                                      // owned by client-graphics-core
class ShaderImplementation;                         class ShaderImplementationGraphicsData;
class StaticShader;                                 class StaticShaderGraphicsData;
class ShaderImplementationPassVertexShader;         class ShaderImplementationPassVertexShaderGraphicsData;
class ShaderImplementationPassPixelShaderProgram;   class ShaderImplementationPassPixelShaderProgramGraphicsData;
class TreeFile;
struct Gl_api;

namespace ShaderHost
{
    struct Services
    {
        // ---- sharedFile ---------------------------------------------------------------------------------------------------
        // Loads the whole file at a logical path (TreeFile::open + read). Returns false if it does not exist.
        bool (*loadFile)(const char *path, std::vector<uint8_t> &out);
        // TreeFile::exists (used by ShaderEffectList::fetch to detect bad full-path effect names)
        bool (*fileExists)(const char *path);

        // ---- clientGraphics Graphics wrappers (ms_api slots) -----------------------------------------------------------------
        int  (*getShaderCapability)();
        ShaderImplementationGraphicsData *(*createShaderImplementationGraphicsData)(const ShaderImplementation &);       // slot 40
        StaticShaderGraphicsData         *(*createStaticShaderGraphicsData)(const StaticShader &);                       // slot 41
        ShaderImplementationPassVertexShaderGraphicsData       *(*createVertexShaderData)(const ShaderImplementationPassVertexShader &);       // slot 70
        ShaderImplementationPassPixelShaderProgramGraphicsData *(*createPixelShaderProgramData)(const ShaderImplementationPassPixelShaderProgram &); // slot 71

        // ---- ShaderPrimitiveSorter -------------------------------------------------------------------------------------------
        int  (*getPhase)(Tag phaseTag);

        // ---- TextureList / Texture (client-graphics-core) --------------------------------------------------------------------
        const Texture *(*fetchTextureFromIff)(Iff &iff);                          // TextureList::fetch(Iff*)  (consumes the texture name chunk)
        const Texture *(*fetchTextureByName)(const char *name);                   // TextureList::fetch(const char*)
        void (*textureFetch)(const Texture *);                                    // Texture::fetch
        void (*textureRelease)(const Texture *);                                  // Texture::release

        // ---- ConfigClientGraphics ---------------------------------------------------------------------------------------------
        bool loadAllAssetsRegardlessOfShaderCapability;
        bool enableLightScaling;                                                  // default false; feeds StaticShader::m_obeysLightScale
    };

    // The live table. Defaults: file layer reads from the registered TreeFile (setTreeFile), Graphics hooks log UNIMPLEMENTED and return
    // nullptr, getShaderCapability returns 0, getPhase uses the ShaderPrimitiveSorter table that Graphics::install builds, and the
    // texture hooks use a name-only placeholder texture (UNIMPLEMENTED once).
    Services &services();
    void resetToDefaults();

    // Registers the VFS used by the default loadFile hook (not owned).
    void setTreeFile(const TreeFile *tree);

    // Binds the four Graphics wrappers and getShaderCapability to a live Gl_api table (what Graphics::install does with ms_api).
    // The table must outlive the shader system. Defined in ShaderHostGl.cpp.
    void bindGlApi(const Gl_api *api);

    // ShaderPrimitiveSorter phase table recovered from Graphics::install:  ENV=0 TERR=1 MAIN=2 BLOB=3 PREA=4 ALPH=5 BLND=5
    // WBLW=6 WATR=7 WABV=8 PSTA=9 SHDW=10 LAST=11. An unknown tag returns the map header node value, which is 0 here.
    int defaultGetPhase(Tag phaseTag);

    // Logs "UNIMPLEMENTED <what>" the first time it is called for a given text (via Log).
    void unimplemented(const char *what);
    // Number of distinct UNIMPLEMENTED messages logged so far, and the list (for tests / accounting).
    const std::vector<std::string> &unimplementedLog();

    // Placeholder texture used by the default texture hooks: only carries the name and a reference count.
    const char *placeholderTextureName(const Texture *texture);   // nullptr if `texture` is not a placeholder created by the default hooks
    int         placeholderTextureUsers(const Texture *texture);  // -1 if not a placeholder
    int         placeholderTextureLiveCount();                    // live placeholder objects (leak check)

    // Helpers shared by the loaders: Iff operations the retail build performs without validation fail loudly here.
    // (The original's retail Iff::enterForm/enterChunk with `optional=false` return false on a tag mismatch and the loader carries on
    // reading garbage; our Iff throws on reads past the chunk. Loaders use these wrappers so a mismatch is a Fatal with the tags.)
    void requireForm(Iff &iff, Tag tag, const char *where);
    void requireChunk(Iff &iff, Tag tag, const char *where);
}

#endif
