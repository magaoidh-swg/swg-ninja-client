// SkyHooks.cpp -- see SkyHooks.h.
#include "SkyHooks.h"

#include "CelestialAppearance.h"
#include "CloudLayerAppearance.h"
#include "EnvironmentExternals.h"
#include "GradientSkyAppearance.h"
#include "GroundEnvironmentExternals.h"
#include "Graphics.h"
#include "PlanetAppearance.h"
#include "SkyBoxAppearance.h"
#include "StarAppearance.h"
#include "WeatherManager.h"

namespace
{
    Appearance *createStar(const char *colorRampFileName, int numberOfStars, bool space)
    {
        return new StarAppearance(colorRampFileName, numberOfStars, space);
    }

    Appearance *createGradientSky(const char *textureName, const Texture *skyEnvironmentMap, int shaderCapability)
    {
        if (shaderCapability >= 0x101)
            return new GradientSkyAppearance(textureName);
        return new SkyBoxAppearance(skyEnvironmentMap, 0.0f);
    }

    Appearance *createCloudLayer(const char *shaderTemplateName, float size, float speed)
    {
        return new CloudLayerAppearance(shaderTemplateName, size, speed);
    }

    bool setGradientSkyTime(Appearance *appearance, float time)
    {
        GradientSkyAppearance *const gradientSky = dynamic_cast<GradientSkyAppearance *>(appearance);   // the RTTI test of the original's caller
        if (!gradientSky)
            return false;
        gradientSky->setTime(time);
        return true;
    }

    Appearance *createCelestial(float width, float height, float roll, const char *shaderTemplateName, const VectorArgb &color)
    {
        return new CelestialAppearance(width, height, roll, shaderTemplateName, color);
    }

    void setCelestialColor(Appearance *appearance, const VectorArgb &color)
    {
        if (CelestialAppearance *const celestial = dynamic_cast<CelestialAppearance *>(appearance))
            celestial->setColor(color);
    }

    Appearance *createPlanet(const PlanetAppearanceTemplate *planetAppearanceTemplate)
    {
        return new PlanetAppearance(planetAppearanceTemplate);
    }

    int getShaderCapability() { return Graphics::getShaderCapability(); }
    void setPlanetDay(bool day) { CloudLayerAppearance::setDay(day); }
    void setWindSpeedScale(float scale) { WeatherManager::setWindScale(scale); }
}

void SkyHooks::install()
{
    GroundEnvironmentExternals::Hooks &ground = GroundEnvironmentExternals::hooks();
    ground.createStarAppearance = &createStar;
    ground.createGradientSkyAppearance = &createGradientSky;
    ground.createCloudLayerAppearance = &createCloudLayer;
    ground.setGradientSkyTime = &setGradientSkyTime;
    ground.getShaderCapability = &getShaderCapability;
    ground.setPlanetDay = &setPlanetDay;
    ground.setWindSpeedScale = &setWindSpeedScale;

    EnvironmentExternals::Hooks &environment = EnvironmentExternals::hooks();
    environment.createCelestialAppearance = &createCelestial;
    environment.setCelestialAppearanceColor = &setCelestialColor;
    environment.createPlanetAppearance = &createPlanet;
}
