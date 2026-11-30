// GroundEnvironment.cpp -- see GroundEnvironment.h.  The float expressions follow the x87 sequences of the binary operation by operation (the
// retail process runs the FPU in 24 bit precision, so every x87 result is a single precision value; plain float arithmetic reproduces it).
#include "GroundEnvironment.h"

#include "Appearance.h"
#include "CelestialObject.h"
#include "EnvironmentBlock.h"
#include "EnvironmentExternals.h"
#include "EnvironmentMath.h"
#include "ExitChain.h"
#include "FileName.h"
#include "GroundEnvironmentExternals.h"
#include "MathCommon.h"
#include "StarField.h"
#include "TerrainEnvironmentConfig.h"
#include "Transform.h"
#include "WaterEnvironmentMap.h"
#include "clientGraphics/Texture.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    // static initialisers (fld PI; fmul / fadd) -> single precision values
    const float ms_pi = SharedMath::PI;
    const float ms_twoPi = SharedMath::PI + SharedMath::PI;
    const float ms_halfPi = SharedMath::PI * 0.5f;
    const float ms_pi3 = SharedMath::PI * 0.33333334f;
    const float ms_quarterPi = SharedMath::PI * 0.25f;

    const float ms_dayNightSplit = 0.7f;
    const float ms_blendDuration = 5.0f;                                    // 0x40a00000

    int s_weatherIndex = 0;
    Object *s_referenceObject = nullptr;
    Object *s_referenceCamera = nullptr;
    float (*s_cameraFarPlane)(const Object &) = nullptr;                    // Camera+0xfc
    bool s_fogDebug = true;

    float lerp(float current, float previous, float t)
    {
        return (current - previous) * t + previous;
    }

    float cameraFarPlane()
    {
        return s_referenceCamera && s_cameraFarPlane ? s_cameraFarPlane(*s_referenceCamera) : 0.0f;
    }

    // clamp used by the lens flare colour: 0.0 <= v ? (v <= 1.0 ? v : 1.0) : 0.0
    float clamp01(float v)
    {
        if (v < 0.0f)
            return 0.0f;
        if (v > 1.0f)
            return 1.0f;
        return v;
    }

    VectorArgb lerpColor(const PackedRgb *currentRamp, const PackedRgb *previousRamp, int index, float t)
    {
        const VectorArgb c = currentRamp[index].convert(1.0f);
        const VectorArgb p = previousRamp[index].convert(1.0f);
        return VectorArgb(lerp(c.a, p.a, t), lerp(c.r, p.r, t), lerp(c.g, p.g, t), lerp(c.b, p.b, t));
    }

    void setAppearanceAlpha(Object *object, float alpha)
    {
        if (!object)
            return;
        Appearance *appearance = object->getAppearance();
        if (appearance)
            appearance->setAlpha(true, alpha, true, alpha);                 // vtable +0x24
    }

    void destroyObject(Object *&object)
    {
        if (!object)
            return;
        GroundEnvironmentExternals::hooks().renderWorldRemoveObject(*object);
        delete object;
        object = nullptr;
    }

    void destroyLight(EnvironmentLight *&light)
    {
        if (!light)
            return;
        GroundEnvironmentExternals::hooks().renderWorldRemoveLight(*light);
        light->removeFromWorld();                                                   // vtable +0xc
        delete light;
        light = nullptr;
    }

    Object *makeNamedObject(const char *name)
    {
        Object *object = new Object();
        object->setDebugName(name);
        return object;
    }

    EnvironmentLight *makeLight(int type, const char *name)
    {
        EnvironmentLight *light = new EnvironmentLight(type, VectorArgb::solidBlack);
        light->setDebugName(name);
        light->addToWorld();                                                        // vtable +8
        GroundEnvironmentExternals::hooks().renderWorldAddLight(*light);
        return light;
    }
}

// ======================================================================
// GroundEnvironmentNamespace
// ======================================================================

float GroundEnvironment::computeNormalizedTimeRatio(float timeRatio)
{
    if (timeRatio < ms_dayNightSplit)
        return (0.5f / ms_dayNightSplit) * timeRatio;
    return ((timeRatio - ms_dayNightSplit) / (1.0f - ms_dayNightSplit) + 1.0f) * 0.5f;
}

void GroundEnvironment::install()
{
    s_weatherIndex = 0;
    ExitChain::add(&GroundEnvironment::remove, "GroundEnvironmentNamespace::remove");
}

void GroundEnvironment::remove() {}

void GroundEnvironment::setReferenceCamera(Object *camera, float (*getFarPlane)(const Object &camera))
{
    s_referenceCamera = camera;
    s_cameraFarPlane = getFarPlane;
}

Object *GroundEnvironment::getReferenceCamera() { return s_referenceCamera; }

void GroundEnvironment::setReferenceObject(Object *referenceObject) { s_referenceObject = referenceObject; }

void GroundEnvironment::setWeatherIndex(int weatherIndex) { s_weatherIndex = weatherIndex; }
int GroundEnvironment::getWeatherIndex() { return s_weatherIndex; }

void GroundEnvironment::setFogDebug(bool enable) { s_fogDebug = enable; }

// ======================================================================
// GroundEnvironment
// ======================================================================

GroundEnvironment::GroundEnvironment(const GroundEnvironmentTerrain *terrain, float dayCycleTime) :
    m_terrain(terrain),
    m_data(new GroundEnvironmentData()),
    m_environmentBlockManager(nullptr),
    m_currentEnvironmentBlock(nullptr),
    m_previousEnvironmentBlock(nullptr),
    m_blendDuration(1.0f),
    m_blendElapsed(0.0f),
    m_blending(false),
    m_previousSkyObject(nullptr),
    m_currentSkyObject(nullptr),
    m_starsObject(nullptr),
    m_previousBottomCloudsObject(nullptr),
    m_currentBottomCloudsObject(nullptr),
    m_previousTopCloudsObject(nullptr),
    m_currentTopCloudsObject(nullptr),
    m_ambientLight(nullptr),
    m_mainLight(nullptr),
    m_mainYaw(0.0f),
    m_fillLight(nullptr),
    m_fillYaw(ms_pi),
    m_bounceLight(nullptr),
    m_bounceYaw(ms_halfPi),
    m_fogEnabled(false),
    m_fogColor(VectorArgb::solidWhite),
    m_fogDensity(0.0f),
    m_paused(TerrainEnvironmentConfig::get().disableTimeOfDay),
    m_currentTime(0.0f),
    m_cycleTime(dayCycleTime),
    m_timeRatio(0.0f),
    m_normalizedTimeRatio(0.0f),
    m_currentColorIndex(0),
    m_clearColor(),
    m_hour(0),
    m_minute(0),
    m_terrainCloudShader(nullptr),
    m_sun(nullptr),
    m_supplementalSun(nullptr),
    m_moon(nullptr),
    m_supplementalMoon(nullptr),
    m_currentSkyAlpha(0.0f),
    m_celestialObjects(),
    m_currentInteriorEnvironmentBlock(nullptr),
    m_previousInteriorEnvironmentBlock(nullptr),
    m_skyEnvironmentMap(nullptr),
    m_clearColorTexture(nullptr)
{
    GroundEnvironmentExternals::Hooks &hooks = GroundEnvironmentExternals::hooks();

    hooks.renderWorldSetEnvironmentActive(false);
    install();

    // the environment files are named after the terrain: terrain/tatooine.trn -> tatooine
    std::string baseName;
    {
        FileName fileName(terrain->getTerrainTemplateName());
        fileName.stripPathAndExt();
        baseName = fileName.getString();
    }
    char path[1024];
    std::snprintf(path, sizeof(path), "terrain/environment/%s.iff", baseName.c_str());
    m_data->load(path);

    std::snprintf(path, sizeof(path), "datatables/environment/%s.iff", baseName.c_str());
    m_environmentBlockManager = new EnvironmentBlockManager(terrain->getEnvironmentGroup(), path);
    m_currentEnvironmentBlock = m_previousEnvironmentBlock = m_environmentBlockManager->getDefaultEnvironmentBlock();
    m_currentInteriorEnvironmentBlock = m_previousInteriorEnvironmentBlock = hooks.getDefaultInteriorEnvironmentBlock();

    // sky objects
    m_previousSkyObject = makeNamedObject("previous sky");
    m_previousSkyObject->setScale(Vector(Vector::xyz111.x * 10.0f, Vector::xyz111.y * 10.0f, Vector::xyz111.z * 10.0f));
    hooks.renderWorldAddObject(*m_previousSkyObject);
    m_currentSkyObject = makeNamedObject("current sky");
    m_previousSkyObject->setScale(Vector(Vector::xyz111.x * 10.0f, Vector::xyz111.y * 10.0f, Vector::xyz111.z * 10.0f));   // sic: the binary scales the previous sky again
    hooks.renderWorldAddObject(*m_currentSkyObject);

    // stars
    if (0 < m_data->m_numberOfStars)
    {
        m_starsObject = makeNamedObject("stars");
        m_starsObject->setAppearance(hooks.createStarAppearance(m_data->m_starColorRampFileName.c_str(), m_data->m_numberOfStars, true));
        hooks.renderWorldAddObject(*m_starsObject);
    }

    // extra celestials
    for (size_t i = 0; i < m_data->m_celestialDataList.size(); ++i)
    {
        const GroundEnvironmentData::CelestialData &d = m_data->m_celestialDataList[i];
        CelestialObject *celestial = new CelestialObject(d.m_shaderTemplateName.c_str(), d.m_size, d.m_glowShaderTemplateName.c_str(), d.m_glowSize, false);
        hooks.renderWorldAddObject(*celestial);
        m_celestialObjects.push_back(celestial);
    }

    // sun and supplemental sun
    m_sun = new CelestialObject(m_data->m_sunShaderTemplateName.c_str(), m_data->m_sunSize, m_data->m_sunGlowShaderTemplateName.c_str(), m_data->m_sunGlowSize, false);
    hooks.renderWorldAddObject(*m_sun);
    if (!m_data->m_supplementalSunShaderTemplateName.empty())
    {
        m_supplementalSun = new CelestialObject(m_data->m_supplementalSunShaderTemplateName.c_str(), m_data->m_supplementalSunSize,
                                                m_data->m_supplementalSunGlowShaderTemplateName.c_str(), m_data->m_supplementalSunGlowSize, false);
        if (m_data->m_supplementalSunYaw != 0.0f)
            m_supplementalSun->yaw_o(m_data->m_supplementalSunYaw);                                  // rotation counter
        if (m_data->m_supplementalSunPitch != 0.0f)
            m_supplementalSun->pitch_o(m_data->m_supplementalSunPitch);
        m_supplementalSun->attachToObject_p(m_sun, false);
        hooks.renderWorldAddObject(*m_supplementalSun);
    }

    // moon and supplemental moon
    m_moon = new CelestialObject(m_data->m_moonShaderTemplateName.c_str(), m_data->m_moonSize, m_data->m_moonGlowShaderTemplateName.c_str(), m_data->m_moonGlowSize, false);
    hooks.renderWorldAddObject(*m_moon);
    if (!m_data->m_supplementalMoonShaderTemplateName.empty())
    {
        m_supplementalMoon = new CelestialObject(m_data->m_supplementalMoonShaderTemplateName.c_str(), m_data->m_supplementalMoonSize,
                                                 m_data->m_supplementalMoonGlowShaderTemplateName.c_str(), m_data->m_supplementalMoonGlowSize, false);
        if (m_data->m_supplementalMoonYaw != 0.0f)
            m_supplementalMoon->yaw_o(m_data->m_supplementalMoonYaw);
        if (m_data->m_supplementalMoonPitch != 0.0f)
            m_supplementalMoon->pitch_o(m_data->m_supplementalMoonPitch);
        m_supplementalMoon->attachToObject_p(m_moon, false);
        hooks.renderWorldAddObject(*m_supplementalMoon);
    }

    // clouds
    m_previousTopCloudsObject = makeNamedObject("previous top clouds");
    hooks.renderWorldAddObject(*m_previousTopCloudsObject);
    m_currentTopCloudsObject = makeNamedObject("current top clouds");
    hooks.renderWorldAddObject(*m_currentTopCloudsObject);
    m_previousBottomCloudsObject = makeNamedObject("previous bottom clouds");
    hooks.renderWorldAddObject(*m_previousBottomCloudsObject);
    m_currentBottomCloudsObject = makeNamedObject("current bottom clouds");
    hooks.renderWorldAddObject(*m_currentBottomCloudsObject);

    // lights
    m_ambientLight = makeLight(EnvironmentLight::T_ambient, "ambient light");
    m_mainLight = makeLight(EnvironmentLight::T_parallel, "main light");
    m_fillLight = makeLight(EnvironmentLight::T_parallel, "fill light");
    m_bounceLight = makeLight(EnvironmentLight::T_parallel, "bounce light");

    // the cloud tile shader of the terrain (needs the DOT3 capable hardware)
    if (0x100 < hooks.getShaderCapability() && hooks.supportsTerrainClouds() && !TerrainEnvironmentConfig::get().disableTerrainClouds)
        m_terrainCloudShader = EnvironmentExternals::hooks().fetchShader("shader/terrain_cloudtile.sht");

    m_skyEnvironmentMap = hooks.createCubeTexture(32);
    m_clearColorTexture = hooks.createCubeTexture(1);
}

GroundEnvironment::~GroundEnvironment()
{
    GroundEnvironmentExternals::Hooks &hooks = GroundEnvironmentExternals::hooks();

    hooks.renderWorldSetEnvironmentActive(false);
    hooks.setSkyEnvironmentTexture(nullptr);

    delete m_environmentBlockManager;
    m_environmentBlockManager = nullptr;

    for (size_t i = 0; i < m_celestialObjects.size(); ++i)
        hooks.renderWorldRemoveObject(*m_celestialObjects[i]);
    for (size_t i = 0; i < m_celestialObjects.size(); ++i)
        delete m_celestialObjects[i];
    m_celestialObjects.clear();

    Object *object;
    object = m_supplementalSun;
    destroyObject(object);
    m_supplementalSun = nullptr;
    object = m_sun;
    destroyObject(object);
    m_sun = nullptr;
    object = m_supplementalMoon;
    destroyObject(object);
    m_supplementalMoon = nullptr;
    object = m_moon;
    destroyObject(object);
    m_moon = nullptr;

    destroyObject(m_previousSkyObject);
    destroyObject(m_currentSkyObject);
    destroyObject(m_starsObject);
    destroyObject(m_previousBottomCloudsObject);
    destroyObject(m_currentBottomCloudsObject);
    destroyObject(m_previousTopCloudsObject);
    destroyObject(m_currentTopCloudsObject);

    destroyLight(m_ambientLight);
    destroyLight(m_mainLight);
    destroyLight(m_fillLight);
    destroyLight(m_bounceLight);

    if (m_terrainCloudShader)
    {
        EnvironmentExternals::hooks().releaseShader(m_terrainCloudShader);
        m_terrainCloudShader = nullptr;
    }

    delete m_data;
    m_data = nullptr;

    if (m_skyEnvironmentMap)
        EnvironmentExternals::hooks().releaseTexture(m_skyEnvironmentMap);
    m_skyEnvironmentMap = nullptr;
    if (m_clearColorTexture)
        EnvironmentExternals::hooks().releaseTexture(m_clearColorTexture);
    m_clearColorTexture = nullptr;

    m_currentEnvironmentBlock = nullptr;
    m_previousEnvironmentBlock = nullptr;
    m_currentInteriorEnvironmentBlock = nullptr;
    m_previousInteriorEnvironmentBlock = nullptr;
}

PackedRgb GroundEnvironment::getFogColor() const
{
    PackedRgb result;
    result.convert(m_fogColor);                                                   // alpha is not used
    return result;
}

// the time is a fraction of the day cycle
void GroundEnvironment::setTime(float time, bool force)
{
    if (!m_paused || force)
        m_currentTime = time * m_cycleTime;
    for (size_t i = 0; i < m_celestialObjects.size(); ++i)
    {
        const GroundEnvironmentData::CelestialData &d = m_data->m_celestialDataList[i];
        if (0.0f < d.m_cycleTime)
            d.m_currentTime = std::fmod(m_currentTime, d.m_cycleTime);
    }
}

// GroundEnvironment::updateWaterEnvironmentMap (no caller in the retail exe: nothing paints the water shaders' '_SKY' cube map in the 2005 client).  The body is
// WaterEnvironmentMap::paint (WaterEnvironmentMap.h), a template over the texture class so that the differential test can run it on texture doubles.
// Deviations: a missing cube map (no TextureList in a hermetic test) is skipped; the original does not test it.  Without a current environment block the clear colour branch runs; the original
// reads the gradient sky texture through the null block.
void GroundEnvironment::updateWaterEnvironmentMap()
{
    struct Publish
    {
        static void setGlobalTexture(uint32_t tag, const Texture &texture) { GroundEnvironmentExternals::hooks().setGlobalTexture(tag, texture); }
    };
    const Texture *const gradientSkyTexture = m_currentEnvironmentBlock ? m_currentEnvironmentBlock->getGradientSkyTexture() : nullptr;
    WaterEnvironmentMap::paint<Texture>(gradientSkyTexture, m_normalizedTimeRatio, m_clearColor, m_skyEnvironmentMap, m_clearColorTexture, &Publish::setGlobalTexture);
}

void GroundEnvironment::blend(float t)
{
    GroundEnvironmentExternals::Hooks &hooks = GroundEnvironmentExternals::hooks();
    const EnvironmentBlock &cur = *m_currentEnvironmentBlock;
    const EnvironmentBlock &prev = *m_previousEnvironmentBlock;
    const int index = m_currentColorIndex;

    // ambient light
    m_ambientLight->setDiffuseColor(lerpColor(cur.getAmbientColorRamp(), prev.getAmbientColorRamp(), index, t));

    // sun / moon alpha
    {
        const float alpha = lerp(cur.getSunMoonAlphaRamp()[index], prev.getSunMoonAlphaRamp()[index], t);
        if (m_sun)
            m_sun->setAlpha(alpha);
        if (m_supplementalSun)
            m_supplementalSun->setAlpha(alpha);
        if (m_moon)
            m_moon->setAlpha(alpha);
        if (m_supplementalMoon)
            m_supplementalMoon->setAlpha(alpha);
    }

    // main light: diffuse + specular colour and intensity
    m_mainLight->setDiffuseColor(lerpColor(cur.getMainDiffuseColorRamp(), prev.getMainDiffuseColorRamp(), index, t));
    m_mainLight->setDiffuseIntensity(lerp(cur.getMainDiffuseColorScale()[index], prev.getMainDiffuseColorScale()[index], t));
    m_mainLight->setSpecularColor(lerpColor(cur.getMainSpecularColorRamp(), prev.getMainSpecularColorRamp(), index, t));
    m_mainLight->setSpecularIntensity(lerp(cur.getMainSpecularColorScale()[index], prev.getMainSpecularColorScale()[index], t));

    // fill light and bounce light: diffuse only
    m_fillLight->setDiffuseColor(lerpColor(cur.getFillColorRamp(), prev.getFillColorRamp(), index, t));
    m_fillLight->setDiffuseIntensity(lerp(cur.getFillColorScale()[index], prev.getFillColorScale()[index], t));
    m_bounceLight->setDiffuseColor(lerpColor(cur.getBounceColorRamp(), prev.getBounceColorRamp(), index, t));
    m_bounceLight->setDiffuseIntensity(lerp(cur.getBounceColorScale()[index], prev.getBounceColorScale()[index], t));

    // fog
    m_fogEnabled = prev.getFogEnabled() || cur.getFogEnabled();
    m_fogColor = lerpColor(cur.getFogColorRamp(), prev.getFogColorRamp(), index, t);
    {
        const float curMin = cur.getFogEnabled() ? cur.getMinimumFogDensity() : 0.0f;
        const float prevMin = prev.getFogEnabled() ? prev.getMinimumFogDensity() : 0.0f;
        const float minimum = lerp(curMin, prevMin, t);
        const float curMax = cur.getFogEnabled() ? cur.getMaximumFogDensity() : 0.0f;
        const float prevMax = prev.getFogEnabled() ? prev.getMaximumFogDensity() : 0.0f;
        const float maximum = lerp(curMax, prevMax, t);
        float k = (cameraFarPlane() - 512.0f) * 0.0006510417f;
        if (k < 0.0f)
            k = 0.0f;
        else if (k > 1.0f)
            k = 1.0f;
        m_fogDensity = (maximum - minimum) * k + minimum;
    }

    // clear colour: PackedRgb::linearInterpolate(previous, current, t)
    m_clearColor = PackedRgb::linearInterpolate(prev.getClearColorRamp()[index], cur.getClearColorRamp()[index], t);

    // the extra celestial objects
    {
        const float curFlag = cur.getGradientSkyTexture() != nullptr ? 1.0f : 0.0f;
        const float prevFlag = prev.getGradientSkyTexture() != nullptr ? 1.0f : 0.0f;
        const float celestialAlpha = lerp(cur.getCelestialAlphaRamp()[index], prev.getCelestialAlphaRamp()[index], t);
        const float alpha = celestialAlpha * lerp(curFlag, prevFlag, t);
        for (size_t i = 0; i < m_celestialObjects.size(); ++i)
            m_celestialObjects[i]->setAlpha(alpha);
    }

    // stars, sky layers, cloud layers
    {
        const float starAlpha = lerp(cur.getStarAlphaRamp()[index], prev.getStarAlphaRamp()[index], t);
        setAppearanceAlpha(m_starsObject, starAlpha);
        const float fadeOut = 1.0f - t;
        setAppearanceAlpha(m_previousSkyObject, fadeOut);
        setAppearanceAlpha(m_currentSkyObject, t);
        setAppearanceAlpha(m_previousTopCloudsObject, fadeOut);
        setAppearanceAlpha(m_currentTopCloudsObject, t);
        setAppearanceAlpha(m_previousBottomCloudsObject, fadeOut);
        setAppearanceAlpha(m_currentBottomCloudsObject, t);
    }

    // shadow colour: a block without shadows contributes alpha 0 (its colour stays)
    {
        VectorArgb previous = prev.getShadowRamp()[index];
        if (!prev.getShadowsEnabled())
            previous.a = 0.0f;
        VectorArgb current = cur.getShadowRamp()[index];
        const float currentAlpha = cur.getShadowsEnabled() ? current.a : 0.0f;
        const VectorArgb shadow(lerp(currentAlpha, previous.a, t), lerp(current.r, previous.r, t), lerp(current.g, previous.g, t), lerp(current.b, previous.b, t));
        hooks.setShadowColor(shadow);
    }

    hooks.setWindSpeedScale(lerp(cur.getWindSpeedScale(), prev.getWindSpeedScale(), t));
}

void GroundEnvironment::alter(float elapsedTime)
{
    GroundEnvironmentExternals::Hooks &hooks = GroundEnvironmentExternals::hooks();

    //-- time
    if (!m_paused)
        m_currentTime = elapsedTime + m_currentTime;
    if (m_cycleTime < m_currentTime)
        m_currentTime = std::fmod(m_currentTime, m_cycleTime);
    float ratio = m_currentTime / m_cycleTime;
    if (ratio < 0.0f)
        ratio = 0.0f;
    else if (ratio > 1.0f)
        ratio = 1.0f;
    m_timeRatio = ratio;
    m_normalizedTimeRatio = computeNormalizedTimeRatio(ratio);

    {
        // hour = 6 - trunc(trunc(ratio * -1440) / 60)   (the day starts at 06:00), minute = trunc(fmod(ratio * 1440, 60))
        const int minutes = static_cast<int>(ratio * -1440.0f);
        const int quotient = minutes / 60;
        int hour = 6 - quotient;
        m_hour = hour;
        if (hour >= 24)
            m_hour = hour - 24;
        const float scaled = ratio * 1440.0f;
        m_minute = static_cast<int>(std::fmod(static_cast<double>(scaled), 60.0));
    }

    const float tilt = ms_quarterPi * 0.25f;

    //-- gradient sky appearances follow the normalized time
    if (m_previousSkyObject->getAppearance())
        hooks.setGradientSkyTime(m_previousSkyObject->getAppearance(), m_normalizedTimeRatio);            // RTTI test inside
    if (m_currentSkyObject->getAppearance())
        hooks.setGradientSkyTime(m_currentSkyObject->getAppearance(), m_normalizedTimeRatio);

    //-- main light: yaw by the time of day, pitched by the planet tilt
    const bool day = isDay();
    m_mainYaw = day ? ms_twoPi * m_normalizedTimeRatio - ms_halfPi : ms_twoPi * m_normalizedTimeRatio - (ms_pi + ms_halfPi);

    Transform mainTransform;
    mainTransform.pitch_l(ms_halfPi - tilt);
    mainTransform.yaw_l(m_mainYaw);
    {
        const float kx = mainTransform.matrix[0][2], ky = mainTransform.matrix[1][2], kz = mainTransform.matrix[2][2];
        const float ux = Vector::unitZ.x, uy = Vector::unitZ.y, uz = Vector::unitZ.z;
        const float jz = kx * uy - ux * ky;
        const float jy = ux * kz - kx * uz;
        const float jx = uz * ky - uy * kz;
        const float a = ky * jx - kx * jy;
        const float b = kx * jz - jx * kz;
        const float c = jy * kz - jz * ky;
        mainTransform.matrix[0][0] = c;
        mainTransform.matrix[1][0] = b;
        mainTransform.matrix[2][0] = a;
        mainTransform.matrix[0][1] = jx;
        mainTransform.matrix[1][1] = jy;
        mainTransform.matrix[2][1] = jz;
        mainTransform.reorthonormalize();
    }
    m_mainLight->setTransform_o2p(mainTransform);

    //-- direction of the light
    const Transform &mainWorld = m_mainLight->getTransform_o2w();
    Vector lightDirection(-mainWorld.matrix[0][2], -mainWorld.matrix[1][2], -mainWorld.matrix[2][2]);
    if (hooks.supportsTerrainClouds())
        hooks.setTerrainSunDirection(lightDirection);

    //-- bounce light: the main light turned around
    mainTransform.yaw_l(ms_pi);
    m_bounceLight->setTransform_o2p(mainTransform);

    //-- fill light
    {
        Transform fillTransform;
        fillTransform.yaw_l(m_mainYaw);
        fillTransform.pitch_l(ms_pi3 * 0.5f);
        m_fillLight->setTransform_o2p(fillTransform);
    }

    hooks.setPlanetDay(isDay());
    hooks.setSunDirection(lightDirection, false);

    //-- stars turn once per day
    {
        Transform starsTransform;
        starsTransform.roll_l(ms_twoPi * m_normalizedTimeRatio);
        m_currentSkyAlpha = 0.0f;
        if (isDay())
            m_currentSkyAlpha = 1.0f;
        else
        {
            float distance = 0.0f;
            bool fading = true;
            if (m_normalizedTimeRatio < 0.55f)
                distance = m_normalizedTimeRatio - 0.5f;
            else if (m_normalizedTimeRatio > 0.95f)
                distance = 1.0f - m_normalizedTimeRatio;
            else
                fading = false;
            if (fading)
                m_currentSkyAlpha = 1.0f - distance * 20.0f;
        }
        if (m_starsObject)
            m_starsObject->setTransform_o2p(starsTransform);
    }

    //-- extra celestial objects
    for (size_t i = 0; i < m_celestialObjects.size(); ++i)
    {
        CelestialObject *celestial = m_celestialObjects[i];
        const GroundEnvironmentData::CelestialData &d = m_data->m_celestialDataList[i];
        Transform celestialTransform;
        celestialTransform.yaw_l(d.m_yaw);
        celestialTransform.pitch_l(d.m_pitch);
        if (0.0f < d.m_cycleTime)
        {
            d.m_currentTime = std::fmod(m_currentTime, d.m_cycleTime);
            const float angle = ((d.m_currentTime / d.m_cycleTime) * d.m_pitchDirection) * ms_twoPi;
            celestialTransform.pitch_l(angle);
        }
        celestial->setTransform_o2p(celestialTransform);
        celestial->setActive(true);
        celestial->update(elapsedTime, *s_referenceCamera, cameraFarPlane());
    }

    //-- sun and moon: the sun shines by day, the moon by night; both sit where the main light points
    if (isDay())
    {
        if (m_sun)
        {
            if (!m_sun->isActive())
                m_sun->setActive(true);
            m_sun->setTransform_o2p(m_mainLight->getTransform_o2p());
            m_sun->update(elapsedTime, *s_referenceCamera, cameraFarPlane());
        }
        if (m_supplementalSun)
        {
            if (!m_supplementalSun->isActive())
                m_supplementalSun->setActive(true);
            m_supplementalSun->update(elapsedTime, *s_referenceCamera, cameraFarPlane());
        }
        if (m_moon && m_moon->isActive())
            m_moon->setActive(false);
        if (m_supplementalMoon && m_supplementalMoon->isActive())
            m_supplementalMoon->setActive(false);
    }
    else
    {
        if (m_sun && m_sun->isActive())
            m_sun->setActive(false);
        if (m_supplementalSun && m_supplementalSun->isActive())
            m_supplementalSun->setActive(false);
        if (m_moon)
        {
            if (!m_moon->isActive())
                m_moon->setActive(true);
            m_moon->setTransform_o2p(m_mainLight->getTransform_o2p());
            m_moon->update(elapsedTime, *s_referenceCamera, cameraFarPlane());
        }
        if (m_supplementalMoon)
        {
            if (!m_supplementalMoon->isActive())
                m_supplementalMoon->setActive(true);
            m_supplementalMoon->update(elapsedTime, *s_referenceCamera, cameraFarPlane());
        }
    }

    //-- lens flare: the angle between the camera view and the light
    {
        const Transform &cameraTransform = s_referenceCamera->getTransform_o2w();
        const float cameraKx = cameraTransform.matrix[0][2], cameraKy = cameraTransform.matrix[1][2], cameraKz = cameraTransform.matrix[2][2];
        const float dot = (lightDirection.z * cameraKz + lightDirection.y * cameraKy) + cameraKx * lightDirection.x;
        const float angle = static_cast<float>(EnvironmentMath::retailAcos(dot));              // 24 bit control word, see EnvironmentMath.h
        const bool cameraInside = !s_referenceCamera->isInWorldCell();
        hooks.setFlareEnabled(isNight() || cameraInside);

        if (angle < ms_quarterPi)
        {
            const VectorArgb &mainColor = m_mainLight->getDiffuseColor();
            VectorArgb flare;
            flare.a = mainColor.a;
            flare.r = clamp01(mainColor.r + mainColor.r);
            flare.g = clamp01(mainColor.g + mainColor.g);
            flare.b = clamp01(mainColor.b + mainColor.b);
            const CelestialObject *shining = isDay() ? m_sun : m_moon;
            const float glowAlpha = shining->getGlowAlpha();
            const float up = (lightDirection.z * Vector::unitY.z + lightDirection.y * Vector::unitY.y) + lightDirection.x * Vector::unitY.x;
            flare.a = (up * (1.0f - angle / ms_quarterPi)) * glowAlpha;
            hooks.setFlareColor(flare);
        }
        else
            hooks.setFlareColor(VectorArgb(0.0f, 0.0f, 0.0f, 0.0f));
    }

    m_currentColorIndex = static_cast<int>(m_normalizedTimeRatio * 255.0f);

    //-- the cloud layers move on their own
    if (m_previousTopCloudsObject)
        m_previousTopCloudsObject->alter(elapsedTime);
    if (m_currentTopCloudsObject)
        m_currentTopCloudsObject->alter(elapsedTime);
    if (m_previousBottomCloudsObject)
        m_previousBottomCloudsObject->alter(elapsedTime);
    if (m_currentBottomCloudsObject)
        m_currentBottomCloudsObject->alter(elapsedTime);

    //-- blending between two environment blocks
    if (m_blending)
    {
        m_blendElapsed = elapsedTime + m_blendElapsed;
        if (m_blendDuration <= m_blendElapsed)
        {
            m_blendElapsed = 0.0f;
            m_blending = false;
            return;
        }
        if (m_blendDuration != 0.0f)
            blend(m_blendElapsed / m_blendDuration);
        else
            blend(0.0f);
        return;
    }

    blend(1.0f);

    //-- the interior block of the cell the reference object is in
    if (s_referenceObject)
    {
        const void *interior = nullptr;
        if (hooks.findInteriorEnvironmentBlock(s_referenceObject, interior))
        {
            if (interior != m_currentInteriorEnvironmentBlock)
            {
                m_previousInteriorEnvironmentBlock = m_currentInteriorEnvironmentBlock;
                m_currentInteriorEnvironmentBlock = interior;
            }
        }
    }

    //-- which environment block is at the reference object
    int familyId = 0;
    const Vector position = s_referenceObject->getTransform_o2w().getPosition_p();
    if (!m_terrain->getEnvironmentFamilyId(position, familyId))
        return;

    const EnvironmentBlock *newBlock = m_environmentBlockManager->getEnvironmentBlock(familyId, s_weatherIndex);
    if (newBlock != m_currentEnvironmentBlock)
    {
        m_previousEnvironmentBlock = m_currentEnvironmentBlock;
        m_currentEnvironmentBlock = newBlock;

        hooks.setSkyEnvironmentTexture(isDay() ? newBlock->getDayEnvironmentTexture() : newBlock->getNightEnvironmentTexture());

        //-- sky: the old current sky becomes the previous sky, a new current sky is built from the new block
        {
            Appearance *old = m_previousSkyObject->stealAppearance();
            delete old;
            m_previousSkyObject->setAppearance(m_currentSkyObject->stealAppearance());
            Appearance *created = nullptr;
            if (m_currentEnvironmentBlock->getGradientSkyTexture())
                created = hooks.createGradientSkyAppearance(m_currentEnvironmentBlock->getGradientSkyTextureName(), m_skyEnvironmentMap, hooks.getShaderCapability());
            m_currentSkyObject->setAppearance(created);
        }

        //-- bottom clouds
        {
            Appearance *old = m_previousBottomCloudsObject->stealAppearance();
            delete old;
            m_previousBottomCloudsObject->setAppearance(m_currentBottomCloudsObject->stealAppearance());
            Appearance *created = nullptr;
            const char *name = m_currentEnvironmentBlock->getCloudLayerBottomShaderTemplateName();
            if (name && *name)
                created = hooks.createCloudLayerAppearance(name, m_currentEnvironmentBlock->getCloudLayerBottomShaderSize(), m_currentEnvironmentBlock->getCloudLayerBottomSpeed());
            m_currentBottomCloudsObject->setAppearance(created);
        }

        //-- top clouds
        {
            Appearance *old = m_previousTopCloudsObject->stealAppearance();
            delete old;
            m_previousTopCloudsObject->setAppearance(m_currentTopCloudsObject->stealAppearance());
            Appearance *created = nullptr;
            const char *name = m_currentEnvironmentBlock->getCloudLayerTopShaderTemplateName();
            if (name && *name)
                created = hooks.createCloudLayerAppearance(name, m_currentEnvironmentBlock->getCloudLayerTopShaderSize(), m_currentEnvironmentBlock->getCloudLayerTopSpeed());
            m_currentTopCloudsObject->setAppearance(created);
        }

        //-- the previous block's camera attached object leaves the scene
        Object *previousCamera = m_previousEnvironmentBlock->getCameraAttachedObject();
        if (previousCamera && previousCamera->getAttachedTo())
        {
            previousCamera->detachFromObjectKeepCell();                                            // vtable +0x38
            if (previousCamera->isInWorld())
                previousCamera->removeFromWorld();                                                 // vtable +0xc
        }

        m_blendDuration = ms_blendDuration;
        m_blending = true;
    }

    //-- the current block's camera attached object follows the camera while it is in the world cell
    Object *cameraObject = m_currentEnvironmentBlock->getCameraAttachedObject();
    if (cameraObject)
    {
        if (s_referenceCamera->isInWorldCell())
        {
            if (!cameraObject->getAttachedTo())
            {
                cameraObject->setTransform_o2p(Transform::identity);                               // copy + positionAndRotationChanged
                cameraObject->attachToObject_p(s_referenceCamera, true);
            }
        }
        else if (cameraObject->getAttachedTo())
        {
            cameraObject->detachFromObjectKeepCell();
            if (cameraObject->isInWorld())
                cameraObject->removeFromWorld();
        }
    }
}
