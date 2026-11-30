// sky_render_unit_test -- behaviour tests of the drawable sky (src/client/environment/sky) that need no client install.
//
// The expected values are derived independently of the implementation (arithmetic on the documented behaviour):
//   * WeatherManager: scaled wind velocity, normalisation, the callback list (including the original's reversed std::find, which only ever
//     lets the first function in)
//   * SkyBoxAppearance's no-render debug flag
//   * SkyHooks::install replaces exactly the hooks of the seams it serves
#include "EnvironmentExternals.h"
#include "GroundEnvironmentExternals.h"
#include "SkyBoxAppearance.h"
#include "SkyHooks.h"
#include "WeatherManager.h"

#include <cmath>
#include <cstdio>

namespace
{
    int g_failures = 0;
    int g_checks = 0;
    const char *g_section = "";

    void report(const char *file, int line, const char *expr)
    {
        ++g_failures;
        std::printf("FAIL [%s] %s:%d: %s\n", g_section, file, line, expr);
    }
#define CHECK(cond) do { ++g_checks; if (!(cond)) report(__FILE__, __LINE__, #cond); } while (0)
#define CHECK_NEAR(a, b, eps) do { ++g_checks; if (!(std::fabs(static_cast<double>(a) - static_cast<double>(b)) <= (eps))) { report(__FILE__, __LINE__, #a " ~= " #b); std::printf("      %.9g vs %.9g\n", static_cast<double>(a), static_cast<double>(b)); } } while (0)

    Vector g_lastVelocity(0.0f, 0.0f, 0.0f);
    int g_callbackCount = 0;
    void weatherChanged(const Vector &velocity_w)
    {
        g_lastVelocity = velocity_w;
        ++g_callbackCount;
    }
    int g_secondCount = 0;
    void secondWeatherChanged(const Vector &) { ++g_secondCount; }

    void testWeatherManager()
    {
        g_section = "WeatherManager";
        WeatherManager::reset();

        // the static initialiser: direction (1, 0, 0), scale 0
        Vector v = WeatherManager::getScaledWindVelocity_w();
        CHECK(v.x == 0.0f && v.y == 0.0f && v.z == 0.0f);

        // setWindScale multiplies the unit direction
        WeatherManager::setWindScale(2.5f);
        v = WeatherManager::getScaledWindVelocity_w();
        CHECK(v.x == 2.5f && v.y == 0.0f && v.z == 0.0f);

        // the direction is normalised: (0, 3, 4) -> (0, 0.6, 0.8) scaled by 2.5
        WeatherManager::setNormalizedWindVelocity_w(Vector(0.0f, 3.0f, 4.0f));
        v = WeatherManager::getScaledWindVelocity_w();
        CHECK_NEAR(v.x, 0.0, 1e-6);
        CHECK_NEAR(v.y, 1.5, 1e-5);
        CHECK_NEAR(v.z, 2.0, 1e-5);

        // adding a function calls it at once with the current velocity
        g_callbackCount = 0;
        WeatherManager::addWeatherChangedFunction(&weatherChanged);
        CHECK(g_callbackCount == 1);
        CHECK_NEAR(g_lastVelocity.y, 1.5, 1e-5);
        CHECK(WeatherManager::getNumberOfFunctions() == 1);

        // every change calls the functions
        WeatherManager::setWindScale(4.0f);
        CHECK(g_callbackCount == 2);
        CHECK_NEAR(g_lastVelocity.z, 3.2, 1e-5);
        WeatherManager::setNormalizedWindVelocity_w(Vector(1.0f, 0.0f, 0.0f));
        CHECK(g_callbackCount == 3);
        CHECK_NEAR(g_lastVelocity.x, 4.0, 1e-6);

        // the original's std::find(end, begin, f) never finds a function once storage exists, but it only inserts while the vector has never had storage: a second function
        // is NOT added (the quirk of the original is kept, see WeatherManager.h)
        g_secondCount = 0;
        WeatherManager::addWeatherChangedFunction(&secondWeatherChanged);
        CHECK(WeatherManager::getNumberOfFunctions() == 1);
        CHECK(g_secondCount == 0);

        // a null function is ignored
        WeatherManager::addWeatherChangedFunction(nullptr);
        CHECK(WeatherManager::getNumberOfFunctions() == 1);

        // removing erases every occurrence and stops the callbacks
        WeatherManager::removeWeatherChangedFunction(&weatherChanged);
        CHECK(WeatherManager::getNumberOfFunctions() == 0);
        const int before = g_callbackCount;
        WeatherManager::setWindScale(1.0f);
        CHECK(g_callbackCount == before);
        WeatherManager::removeWeatherChangedFunction(&weatherChanged);   // removing an unknown function is harmless
        WeatherManager::reset();
    }

    void testSkyBoxFlag()
    {
        g_section = "SkyBoxAppearance";
        CHECK(!SkyBoxAppearance::getNoRenderSkyBox());
        SkyBoxAppearance::setNoRenderSkyBox(true);
        CHECK(SkyBoxAppearance::getNoRenderSkyBox());
        SkyBoxAppearance::setNoRenderSkyBox(false);
        CHECK(!SkyBoxAppearance::getNoRenderSkyBox());
    }

    void testHooks()
    {
        g_section = "SkyHooks";
        // the defaults of the two seams (UNIMPLEMENTED stubs) are non-null: install must REPLACE them, and leave the hooks it does not serve alone
        const GroundEnvironmentExternals::Hooks groundBefore = GroundEnvironmentExternals::hooks();
        const EnvironmentExternals::Hooks environmentBefore = EnvironmentExternals::hooks();
        SkyHooks::install();
        const GroundEnvironmentExternals::Hooks &ground = GroundEnvironmentExternals::hooks();
        CHECK(ground.createStarAppearance != nullptr && ground.createStarAppearance != groundBefore.createStarAppearance);
        CHECK(ground.createGradientSkyAppearance != nullptr && ground.createGradientSkyAppearance != groundBefore.createGradientSkyAppearance);
        CHECK(ground.createCloudLayerAppearance != nullptr && ground.createCloudLayerAppearance != groundBefore.createCloudLayerAppearance);
        CHECK(ground.setGradientSkyTime != nullptr && ground.setGradientSkyTime != groundBefore.setGradientSkyTime);
        CHECK(ground.getShaderCapability != nullptr && ground.getShaderCapability != groundBefore.getShaderCapability);
        CHECK(ground.setPlanetDay != nullptr && ground.setPlanetDay != groundBefore.setPlanetDay);
        CHECK(ground.setWindSpeedScale != nullptr && ground.setWindSpeedScale != groundBefore.setWindSpeedScale);
        CHECK(ground.supportsTerrainClouds == groundBefore.supportsTerrainClouds);
        CHECK(ground.applyFog == groundBefore.applyFog);
        const EnvironmentExternals::Hooks &environment = EnvironmentExternals::hooks();
        CHECK(environment.createCelestialAppearance != nullptr && environment.createCelestialAppearance != environmentBefore.createCelestialAppearance);
        CHECK(environment.setCelestialAppearanceColor != nullptr && environment.setCelestialAppearanceColor != environmentBefore.setCelestialAppearanceColor);
        CHECK(environment.createPlanetAppearance != nullptr && environment.createPlanetAppearance != environmentBefore.createPlanetAppearance);
        CHECK(environment.fetchShader == environmentBefore.fetchShader);

        // setGradientSkyTime only accepts a GradientSkyAppearance (the RTTI test in front of GradientSkyAppearance::setTime): anything else is refused
        CHECK(!ground.setGradientSkyTime(nullptr, 0.5f));

        // the wind speed hook is WeatherManager::setWindScale
        WeatherManager::reset();
        ground.setWindSpeedScale(3.0f);
        CHECK_NEAR(WeatherManager::getScaledWindVelocity_w().x, 3.0, 1e-6);
        WeatherManager::reset();
    }
}

int main()
{
    testWeatherManager();
    testSkyBoxFlag();
    testHooks();
    std::printf("sky_render_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
