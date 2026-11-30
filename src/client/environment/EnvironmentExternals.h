// EnvironmentExternals.h -- the seams between clientTerrain's environment classes (this library) and the neighbouring libraries they call.
//
#ifndef SWG_CLIENT_ENVIRONMENT_ENVIRONMENTEXTERNALS_H
#define SWG_CLIENT_ENVIRONMENT_ENVIRONMENTEXTERNALS_H

#include "Colors.h"

#include <cstdint>
#include <vector>

class Appearance;
class Object;
class PlanetAppearanceTemplate;
class Shader;
class Texture;
class TreeFile;

namespace EnvironmentExternals
{
    struct Hooks
    {
        // the default reads through the TreeFile given to setTreeFile(), false when there is none
        bool (*readFile)(const char *fileName, std::vector<uint8_t> &out);
        // TextureList::fetch(char const *) -- the default calls it when TextureList is installed, else logs UNIMPLEMENTED and returns null
        const Texture *(*fetchTexture)(const char *fileName);
        // TextureList::fetchDefaultEnvironmentTexture (EnvironmentBlock::setData uses it for an empty day / night environment map name)
        const Texture *(*fetchDefaultEnvironmentTexture)();
        // Texture::release
        void (*releaseTexture)(const Texture *texture);
        // RenderWorld::addObjectNotifications -- clientGraphics render pipeline; the default logs UNIMPLEMENTED
        void (*addObjectNotifications)(Object &object);
        // RenderWorld::removePreSceneObject (GroundEnvironment destructor): takes a sky object out of the lists that are drawn before the scene
        void (*removePreSceneObject)(Object &object);
        // ShaderTemplateList::fetchShader(char const *) / Shader::release -- the default calls the reconstructed shader system
        const Shader *(*fetchShader)(const char *fileName);
        void (*releaseShader)(const Shader *shader);
        // CelestialAppearance::CelestialAppearance(width, height, rotation, shaderTemplateName, color) (0x5c bytes; sky/CelestialAppearance)
        Appearance *(*createCelestialAppearance)(float width, float height, float rotation, const char *shaderTemplateName, const VectorArgb &color);
        // CelestialAppearance::setColor (forwarded to the shader primitive's setColor)
        void (*setCelestialAppearanceColor)(Appearance *appearance, const VectorArgb &color);
        // PlanetAppearanceTemplate::createAppearance: new PlanetAppearance(this) (0xf0 bytes; sky/PlanetAppearance)
        Appearance *(*createPlanetAppearance)(const PlanetAppearanceTemplate *planetAppearanceTemplate);
    };

    Hooks &hooks();
    void resetHooks();
    // the TreeFile the default readFile hook reads from (not owned); nullptr clears
    void setTreeFile(const TreeFile *treeFile);
    // log "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    bool wasUnimplementedLogged(const char *what);
}

#endif
