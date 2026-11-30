// ShaderHost.cpp -- see ShaderHost.h.  Glue code (no single original function); the default phase table is the one built by
// Graphics::install.
#include "ShaderHost.h"

#include "Fatal.h"
#include "Iff.h"
#include "Log.h"
#include "TreeFile.h"

#include <cstring>
#include <map>
#include <mutex>

namespace
{
    const TreeFile *s_tree = nullptr;
    std::vector<std::string> s_unimplemented;
    std::mutex s_logMutex;

    // ---- placeholder texture (name + users); the pointer handed out is a Texture* only by type erasure --------------------
    struct PlaceholderTexture
    {
        uint32_t magic;
        int      users;
        std::string name;
    };
    const uint32_t kPlaceholderMagic = 0x504c4854u;   // 'PLHT'
    int s_placeholderLive = 0;
    std::mutex s_placeholderMutex;

    PlaceholderTexture *asPlaceholder(const Texture *t)
    {
        if (!t) return nullptr;
        const PlaceholderTexture *p = reinterpret_cast<const PlaceholderTexture *>(t);
        return p->magic == kPlaceholderMagic ? const_cast<PlaceholderTexture *>(p) : nullptr;
    }

    const Texture *newPlaceholder(const char *name)
    {
        ShaderHost::unimplemented("TextureList::fetch / Texture (client-graphics-core): using name-only placeholder textures");
        std::lock_guard<std::mutex> lock(s_placeholderMutex);
        PlaceholderTexture *p = new PlaceholderTexture();
        p->magic = kPlaceholderMagic;
        p->users = 1;
        p->name = name ? name : "";
        ++s_placeholderLive;
        return reinterpret_cast<const Texture *>(p);
    }

    // TextureList::fetch(Iff*) consumes the NAME chunk that follows the texture's DATA chunk inside a TXM version form.
    const Texture *defaultFetchTextureFromIff(Iff &iff)
    {
        if (iff.atEndOfForm() || iff.isCurrentForm() || iff.getCurrentName() != TAG_STR("NAME"))
        {
            ShaderHost::unimplemented("TextureList::fetch(Iff*) for an inline (non-NAME) texture");
            return nullptr;
        }
        iff.enterChunk(TAG_STR("NAME"));
        const std::string name = iff.read_string();
        iff.exitChunk();
        return newPlaceholder(name.c_str());
    }
    const Texture *defaultFetchTextureByName(const char *name) { return newPlaceholder(name); }
    void defaultTextureFetch(const Texture *t) { if (PlaceholderTexture *p = asPlaceholder(t)) { std::lock_guard<std::mutex> l(s_placeholderMutex); ++p->users; } }
    void defaultTextureRelease(const Texture *t)
    {
        PlaceholderTexture *p = asPlaceholder(t);
        if (!p) return;
        std::lock_guard<std::mutex> l(s_placeholderMutex);
        if (--p->users <= 0)
        {
            p->magic = 0;
            delete p;
            --s_placeholderLive;
        }
    }

    bool defaultLoadFile(const char *path, std::vector<uint8_t> &out)
    {
        if (!s_tree)
        {
            ShaderHost::unimplemented("ShaderHost::loadFile: no TreeFile registered (ShaderHost::setTreeFile)");
            return false;
        }
        return s_tree->open(path, out);
    }
    bool defaultFileExists(const char *path)
    {
        if (!s_tree)
        {
            ShaderHost::unimplemented("ShaderHost::fileExists: no TreeFile registered (ShaderHost::setTreeFile)");
            return false;
        }
        return s_tree->exists(path);
    }
    int defaultGetShaderCapability() { ShaderHost::unimplemented("Graphics::getShaderCapability (no Gl_api bound): returning 0"); return 0; }
    ShaderImplementationGraphicsData *defaultCreateImplementationGd(const ShaderImplementation &)
    { ShaderHost::unimplemented("Graphics::createShaderImplementationGraphicsData (no Gl_api bound)"); return nullptr; }
    StaticShaderGraphicsData *defaultCreateStaticShaderGd(const StaticShader &)
    { ShaderHost::unimplemented("Graphics::createStaticShaderGraphicsData (no Gl_api bound)"); return nullptr; }
    ShaderImplementationPassVertexShaderGraphicsData *defaultCreateVertexShaderGd(const ShaderImplementationPassVertexShader &)
    { ShaderHost::unimplemented("Graphics::createVertexShaderData (no Gl_api bound)"); return nullptr; }
    ShaderImplementationPassPixelShaderProgramGraphicsData *defaultCreatePixelProgramGd(const ShaderImplementationPassPixelShaderProgram &)
    { ShaderHost::unimplemented("Graphics::createPixelShaderProgramData (no Gl_api bound)"); return nullptr; }

    ShaderHost::Services makeDefaults()
    {
        ShaderHost::Services s;
        s.loadFile = defaultLoadFile;
        s.fileExists = defaultFileExists;
        s.getShaderCapability = defaultGetShaderCapability;
        s.createShaderImplementationGraphicsData = defaultCreateImplementationGd;
        s.createStaticShaderGraphicsData = defaultCreateStaticShaderGd;
        s.createVertexShaderData = defaultCreateVertexShaderGd;
        s.createPixelShaderProgramData = defaultCreatePixelProgramGd;
        s.getPhase = ShaderHost::defaultGetPhase;
        s.fetchTextureFromIff = defaultFetchTextureFromIff;
        s.fetchTextureByName = defaultFetchTextureByName;
        s.textureFetch = defaultTextureFetch;
        s.textureRelease = defaultTextureRelease;
        s.loadAllAssetsRegardlessOfShaderCapability = false;
        s.enableLightScaling = false;
        return s;
    }
    ShaderHost::Services &live()
    {
        static ShaderHost::Services s = makeDefaults();
        return s;
    }
}

namespace ShaderHost
{
    Services &services() { return live(); }
    void resetToDefaults() { live() = makeDefaults(); }
    void setTreeFile(const TreeFile *tree) { s_tree = tree; }

    int defaultGetPhase(Tag phaseTag)
    {
        switch (phaseTag)
        {
            case TAG_STR("ENV "): return 0;
            case TAG_STR("TERR"): return 1;
            case TAG_STR("MAIN"): return 2;
            case TAG_STR("BLOB"): return 3;
            case TAG_STR("PREA"): return 4;
            case TAG_STR("ALPH"): return 5;
            case TAG_STR("BLND"): return 5;
            case TAG_STR("WBLW"): return 6;
            case TAG_STR("WATR"): return 7;
            case TAG_STR("WABV"): return 8;
            case TAG_STR("PSTA"): return 9;
            case TAG_STR("SHDW"): return 10;
            case TAG_STR("LAST"): return 11;
            default: return 0;
        }
    }

    void unimplemented(const char *what)
    {
        std::lock_guard<std::mutex> lock(s_logMutex);
        for (size_t i = 0; i < s_unimplemented.size(); ++i)
            if (s_unimplemented[i] == what) return;
        s_unimplemented.push_back(what);
        Log::write("UNIMPLEMENTED %s", what);
    }
    const std::vector<std::string> &unimplementedLog() { return s_unimplemented; }

    const char *placeholderTextureName(const Texture *texture) { const PlaceholderTexture *p = asPlaceholder(texture); return p ? p->name.c_str() : nullptr; }
    int placeholderTextureUsers(const Texture *texture) { const PlaceholderTexture *p = asPlaceholder(texture); return p ? p->users : -1; }
    int placeholderTextureLiveCount() { return s_placeholderLive; }

    void requireForm(Iff &iff, Tag tag, const char *where)
    {
        if (!iff.enterForm(tag))
            Fatal("%s: expected FORM %s", where, tagToString(tag).c_str());
    }
    void requireChunk(Iff &iff, Tag tag, const char *where)
    {
        if (!iff.enterChunk(tag))
            Fatal("%s: expected chunk %s", where, tagToString(tag).c_str());
    }
}
