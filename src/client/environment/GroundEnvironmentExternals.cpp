// GroundEnvironmentExternals.cpp -- default hooks of GroundEnvironment: they log UNIMPLEMENTED once and otherwise do nothing.
#include "GroundEnvironmentExternals.h"

#include "EnvironmentExternals.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/TextureFormat.h"
#include "clientGraphics/TextureList.h"

namespace
{
    using EnvironmentExternals::unimplemented;

    void addObject(Object &) { unimplemented("RenderWorld::addObject (clientGraphics render pipeline)"); }
    void removeObject(Object &) { unimplemented("RenderWorld::removeObject (clientGraphics render pipeline)"); }
    void addLight(Object &) { unimplemented("RenderWorld::addLight (clientGraphics render pipeline)"); }
    void removeLight(Object &) { unimplemented("RenderWorld::removeLight (clientGraphics render pipeline)"); }
    void setEnvironmentActive(bool) { unimplemented("RenderWorld (environment active flag)"); }
    void setSkyEnvironmentTexture(const Texture *) { unimplemented("sky environment cube map setter"); }
    void setGlobalTexture(uint32_t tag, const Texture &texture)
    {
        if (Graphics::getApi())
            Graphics::setGlobalTexture(tag, texture);
        else
            unimplemented("Graphics::setGlobalTexture (no graphics API is installed)");
    }
    Appearance *createStar(const char *, int, bool) { unimplemented("StarAppearance render half (vertex buffers, primitives)"); return nullptr; }
    Appearance *createGradientSky(const char *, const Texture *, int) { unimplemented("GradientSkyAppearance"); return nullptr; }
    Appearance *createCloudLayer(const char *, float, float) { unimplemented("CloudLayerAppearance"); return nullptr; }
    bool setGradientSkyTime(Appearance *, float) { unimplemented("GradientSkyAppearance::setTime"); return false; }
    int getShaderCapability() { return 0; }
    bool supportsTerrainClouds() { return false; }

    Texture *createCubeTexture(int size)
    {
        if (!TextureList::isInstalled())
        {
            unimplemented("TextureList::fetch(cube map) (TextureList is not installed; the environment cube maps stay null)");
            return nullptr;
        }
        const TextureFormat format = TF_ARGB_8888;
        return TextureList::fetch(false, true, size, size, 1, &format, 1);
    }

    const void *defaultInterior() { return nullptr; }
    bool findInterior(const Object *, const void *&) { return false; }

    void setFlareColor(const VectorArgb &) { unimplemented("lens flare colour"); }
    void setFlareEnabled(bool) { unimplemented("lens flare enable"); }
    void setShadowColor(const VectorArgb &) { unimplemented("shadow colour"); }
    void setSunDirection(const Vector &, bool) { unimplemented("sun direction"); }
    void setTerrainSunDirection(const Vector &) { unimplemented("terrain sun direction"); }
    void setPlanetDay(bool) { unimplemented("planet day flag"); }
    void setWindSpeedScale(float) { unimplemented("wind speed scale"); }
    void applyFog(bool, const VectorArgb &, float) { unimplemented("Graphics fog"); }

    GroundEnvironmentExternals::Hooks makeDefaults()
    {
        GroundEnvironmentExternals::Hooks h;
        h.renderWorldAddObject = &addObject;
        h.renderWorldRemoveObject = &removeObject;
        h.renderWorldAddLight = &addLight;
        h.renderWorldRemoveLight = &removeLight;
        h.renderWorldSetEnvironmentActive = &setEnvironmentActive;
        h.setSkyEnvironmentTexture = &setSkyEnvironmentTexture;
        h.setGlobalTexture = &setGlobalTexture;
        h.createStarAppearance = &createStar;
        h.createGradientSkyAppearance = &createGradientSky;
        h.createCloudLayerAppearance = &createCloudLayer;
        h.setGradientSkyTime = &setGradientSkyTime;
        h.getShaderCapability = &getShaderCapability;
        h.supportsTerrainClouds = &supportsTerrainClouds;
        h.createCubeTexture = &createCubeTexture;
        h.getDefaultInteriorEnvironmentBlock = &defaultInterior;
        h.findInteriorEnvironmentBlock = &findInterior;
        h.setFlareColor = &setFlareColor;
        h.setFlareEnabled = &setFlareEnabled;
        h.setShadowColor = &setShadowColor;
        h.setSunDirection = &setSunDirection;
        h.setTerrainSunDirection = &setTerrainSunDirection;
        h.setPlanetDay = &setPlanetDay;
        h.setWindSpeedScale = &setWindSpeedScale;
        h.applyFog = &applyFog;
        return h;
    }

    GroundEnvironmentExternals::Hooks &storage()
    {
        static GroundEnvironmentExternals::Hooks h = makeDefaults();
        return h;
    }
}

namespace GroundEnvironmentExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { storage() = makeDefaults(); }
}
