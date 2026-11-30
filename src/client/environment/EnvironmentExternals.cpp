// EnvironmentExternals.cpp -- default hook implementations; see EnvironmentExternals.h.
#include "EnvironmentExternals.h"

#include "Fatal.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"
#include "TreeFile.h"

#include <set>
#include <string>

namespace
{
    const TreeFile *s_treeFile = nullptr;
    std::set<std::string> &logged()
    {
        static std::set<std::string> s;
        return s;
    }

    bool defaultReadFile(const char *fileName, std::vector<uint8_t> &out)
    {
        if (!s_treeFile || !fileName)
            return false;
        return s_treeFile->open(fileName, out);
    }

    const Texture *defaultFetchTexture(const char *fileName)
    {
        if (!TextureList::isInstalled())
        {
            EnvironmentExternals::unimplemented("TextureList::fetch (TextureList is not installed; the texture is left null)");
            return nullptr;
        }
        return TextureList::fetch(fileName);
    }

    const Texture *defaultFetchDefaultEnvironmentTexture()
    {
        if (!TextureList::isInstalled())
        {
            EnvironmentExternals::unimplemented("TextureList::fetchDefaultEnvironmentTexture (TextureList is not installed; the texture is left null)");
            return nullptr;
        }
        return TextureList::fetchDefaultEnvironmentTexture();
    }

    void defaultReleaseTexture(const Texture *texture)
    {
        if (texture)
            texture->release();
    }

    void defaultAddObjectNotifications(Object &)
    {
        EnvironmentExternals::unimplemented("RenderWorld::addObjectNotifications (clientGraphics render pipeline)");
    }

    void defaultRemoveObjectNotifications(Object &)
    {
        EnvironmentExternals::unimplemented("RenderWorld::removeObjectNotifications (clientGraphics render pipeline)");
    }

    const Shader *defaultFetchShader(const char *fileName)
    {
        return ShaderTemplateList::fetchShader(fileName);
    }

    void defaultReleaseShader(const Shader *shader)
    {
        if (shader)
            shader->release();
    }

    Appearance *defaultCreateCelestialAppearance(float, float, float, const char *, const VectorArgb &)
    {
        EnvironmentExternals::unimplemented("CelestialAppearance constructor (clientTerrain render): celestial objects get no appearance");
        return nullptr;
    }

    void defaultSetCelestialAppearanceColor(Appearance *, const VectorArgb &)
    {
        EnvironmentExternals::unimplemented("CelestialAppearance::setColor (clientTerrain render)");
    }

    Appearance *defaultCreatePlanetAppearance(const PlanetAppearanceTemplate *)
    {
        EnvironmentExternals::unimplemented("PlanetAppearance constructor (clientTerrain render): PlanetAppearanceTemplate::createAppearance returns null");
        return nullptr;
    }

    EnvironmentExternals::Hooks makeDefaults()
    {
        EnvironmentExternals::Hooks h;
        h.readFile = &defaultReadFile;
        h.fetchTexture = &defaultFetchTexture;
        h.fetchDefaultEnvironmentTexture = &defaultFetchDefaultEnvironmentTexture;
        h.releaseTexture = &defaultReleaseTexture;
        h.addObjectNotifications = &defaultAddObjectNotifications;
        h.removeObjectNotifications = &defaultRemoveObjectNotifications;
        h.fetchShader = &defaultFetchShader;
        h.releaseShader = &defaultReleaseShader;
        h.createCelestialAppearance = &defaultCreateCelestialAppearance;
        h.setCelestialAppearanceColor = &defaultSetCelestialAppearanceColor;
        h.createPlanetAppearance = &defaultCreatePlanetAppearance;
        return h;
    }

    EnvironmentExternals::Hooks &storage()
    {
        static EnvironmentExternals::Hooks h = makeDefaults();
        return h;
    }
}

namespace EnvironmentExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { storage() = makeDefaults(); logged().clear(); }
    void setTreeFile(const TreeFile *treeFile) { s_treeFile = treeFile; }

    void unimplemented(const char *what)
    {
        if (logged().insert(what).second)
            FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
    }

    bool wasUnimplementedLogged(const char *what) { return logged().count(what) != 0; }
}
