// ClientNebula.cpp -- see ClientNebula.h.  The floating point expressions keep the operation order of the original; every operation rounds to a float (the retail
// x87 precision control is 24 bits), which plain float arithmetic does.  Integer random values converted by fild are scaled through double (exact) before the float rounding.
#include "ClientNebula.h"

#include "AppearanceTemplateList.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "CrcStrings.h"
#include "DebugFlags.h"
#include "Fatal.h"
#include "Light.h"
#include "Nebula.h"
#include "NebulaManager.h"
#include "NebulaManagerClient.h"
#include "NebulaVisualQuad.h"
#include "NebulaVisualQuadShaderGroup.h"
#include "Random.h"
#include "RandomGenerator.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "SoundTemplate.h"
#include "SoundTemplateList.h"
#include "SpaceVisualsExternals.h"
#include "SpaceVisualsX87.h"

#include <cmath>
#include <string>

namespace
{
    bool s_printClientNebulaPopulate = false;
    bool s_flagsInstalled = false;

    const float cs_oneOverTwoToThe31 = 4.656613e-10f;   // 2^-31 exactly
    const float cs_twoPi = 3.1415927f + 3.1415927f;     // written by the static initialiser (fadd st(0), st(0) of the float)

    // fild r ; fmul scale ; fmul 2^-31 : the integer is exact on the x87 stack, the first product rounds once to 24 bits (SpaceVisualsX87.h), the power of two
    // scale is exact
    inline float scaledRandom(int32_t r, float scale)
    {
        return static_cast<float>(static_cast<double>(SpaceVisualsX87::multiplyIntByFloat(r, scale)) * static_cast<double>(cs_oneOverTwoToThe31));
    }

    // fild r ; fmul 2^-31 ; fstp float
    inline float unitRandom(int32_t r)
    {
        return static_cast<float>(static_cast<double>(r) * static_cast<double>(cs_oneOverTwoToThe31));
    }

    // the colour interpolation of the generator: ((ramp - color) * t) + color per channel, channels a, r, g, b
    inline VectorArgb lerpColor(const VectorArgb &color, const VectorArgb &ramp, float t)
    {
        return VectorArgb((ramp.a - color.a) * t + color.a, (ramp.r - color.r) * t + color.r, (ramp.g - color.g) * t + color.g, (ramp.b - color.b) * t + color.b);
    }

    // NebulaManagerClient::Config::getOrientedPercent etc. are used through the class
}

void ClientNebula::setPrintClientNebulaPopulate(bool value)
{
    s_printClientNebulaPopulate = value;
}

void ClientNebula::modifyColors(const Vector &vectorToNebulaCenter, float distanceRatioFromNebulaCenter, const VectorArgb *colors, VectorArgb *modifiedColors,
                                const std::vector<const Light *> &parallelLights)
{
    Vector lightDirection(0.0f, 0.0f, 0.0f);
    float maxIntensity = 0.0f;
    for (std::vector<const Light *>::const_iterator i = parallelLights.begin(); i != parallelLights.end(); ++i)
    {
        const Light *const light = *i;
        if (!light || light->getType() != Light::T_parallel)
            continue;

        const VectorArgb &diffuse = light->getDiffuseColor();
        // b| * 0.11 + |g| * 0.59 + |r| * 0.3, summed in that order
        const float intensity = std::fabs(diffuse.b) * 0.11f + std::fabs(diffuse.g) * 0.59f + std::fabs(diffuse.r) * 0.3f;
        if (intensity < maxIntensity)
            continue;
        maxIntensity = intensity;
        const Transform &o2w = light->getTransform_o2w();
        lightDirection = Vector(o2w.matrix[0][2], o2w.matrix[1][2], o2w.matrix[2][2]);
    }

    float darkFactor = -(lightDirection.z * vectorToNebulaCenter.z + lightDirection.y * vectorToNebulaCenter.y + lightDirection.x * vectorToNebulaCenter.x);
    // copy when darkFactor < 0; the clamp to 1 only when darkFactor > 1 (ordered); copy when !(darkFactor > 0), so an unordered (NaN) factor copies
    bool darken = false;
    if (!(darkFactor < 0.0f))
    {
        if (darkFactor > 1.0f)
        {
            darkFactor = 1.0f;
            darken = true;
        }
        else if (darkFactor > 0.0f)
            darken = true;
    }

    if (darken)
    {
        darkFactor = darkFactor * distanceRatioFromNebulaCenter;
        for (int i = 0; i < 4; ++i)
        {
            const VectorArgb &black = VectorArgb::solidBlack;
            const VectorArgb &c = colors[i];
            modifiedColors[i] = VectorArgb((black.a - c.a) * darkFactor + c.a, (black.r - c.r) * darkFactor + c.r, (black.g - c.g) * darkFactor + c.g, (black.b - c.b) * darkFactor + c.b);
        }
    }
    else
    {
        for (int i = 0; i < 4; ++i)
            modifiedColors[i] = colors[i];
    }
}

// preloads the nebula's assets
ClientNebula::ClientNebula(int nebulaId) :
    m_nebulaVisualQuadShaderGroup(nullptr),
    m_nebulaId(nebulaId),
    m_isPopulated(false),
    m_lightningAppearanceTemplate(nullptr),
    m_lightningSoundTemplate(nullptr),
    m_clientHitLightningClientEffectTemplate(nullptr),
    m_serverHitLightningClientEffectTemplate(nullptr),
    m_environmentalDamageClientEffectTemplate(nullptr)
{
    if (!s_flagsInstalled)
    {
        DebugFlags::registerFlag(s_printClientNebulaPopulate, "ClientGame/NebulaManagerClient", "printClientNebulaPopulate");
        s_flagsInstalled = true;
    }

    const Nebula *const nebula = NebulaManager::getNebulaById(nebulaId);
    if (nebula)
    {
        const std::string &lightningAppearance = nebula->getLightningAppearance();
        if (!lightningAppearance.empty() && AppearanceTemplateList::fileExists(lightningAppearance.c_str()))
            m_lightningAppearanceTemplate = AppearanceTemplateList::fetch(lightningAppearance.c_str());

        const std::string &lightningSound = nebula->getLightningSound();
        if (!lightningSound.empty() && AppearanceTemplateList::fileExists(lightningSound.c_str()))
            m_lightningSoundTemplate = SoundTemplateList::fetch(lightningSound.c_str(), nullptr, nullptr);

        const std::string &clientHit = nebula->getLightningClientEffectHitClient();
        if (!clientHit.empty() && AppearanceTemplateList::fileExists(clientHit.c_str()))
            m_clientHitLightningClientEffectTemplate = ClientEffectTemplateList::fetch(CrcLowerString(clientHit.c_str()));

        const std::string &serverHit = nebula->getLightningClientEffectHitServer();
        if (!serverHit.empty() && AppearanceTemplateList::fileExists(serverHit.c_str()))
            m_serverHitLightningClientEffectTemplate = ClientEffectTemplateList::fetch(CrcLowerString(serverHit.c_str()));

        const std::string &environmentalDamage = nebula->getEnvironmentalDamageClientEffect();
        if (!environmentalDamage.empty() && AppearanceTemplateList::fileExists(environmentalDamage.c_str()))
            m_environmentalDamageClientEffectTemplate = ClientEffectTemplateList::fetch(CrcLowerString(environmentalDamage.c_str()));
    }
}

ClientNebula::~ClientNebula()
{
    clear();
    delete m_nebulaVisualQuadShaderGroup;
    m_nebulaVisualQuadShaderGroup = nullptr;

    if (m_lightningAppearanceTemplate)
    {
        AppearanceTemplateList::release(m_lightningAppearanceTemplate);
        m_lightningAppearanceTemplate = nullptr;
    }
    if (m_lightningSoundTemplate)
    {
        SoundTemplateList::release(m_lightningSoundTemplate);
        m_lightningSoundTemplate = nullptr;
    }
    if (m_clientHitLightningClientEffectTemplate)
    {
        m_clientHitLightningClientEffectTemplate->release();
        m_clientHitLightningClientEffectTemplate = nullptr;
    }
    if (m_serverHitLightningClientEffectTemplate)
    {
        m_serverHitLightningClientEffectTemplate->release();
        m_serverHitLightningClientEffectTemplate = nullptr;
    }
    if (m_environmentalDamageClientEffectTemplate)
    {
        m_environmentalDamageClientEffectTemplate->release();
        m_environmentalDamageClientEffectTemplate = nullptr;
    }
}

void ClientNebula::setPopulated(bool populated)
{
    m_isPopulated = populated;
}

void ClientNebula::clear()
{
    if (!m_isPopulated)
        return;
    delete m_nebulaVisualQuadShaderGroup;
    m_nebulaVisualQuadShaderGroup = nullptr;
    setPopulated(false);
}

// Only the space terrain populates (the original does nothing at all without a ClientSpaceTerrainAppearance).
void ClientNebula::populate()
{
    if (m_isPopulated)
        return;

    const SpaceVisualsExternals::SpaceTerrain terrain = SpaceVisualsExternals::hooks().querySpaceTerrain();
    if (!terrain.hasTerrainObject || !terrain.hasSpaceAppearance)
        return;
    static const std::vector<const Light *> s_noLights;
    const std::vector<const Light *> *const lightsPointer = SpaceVisualsExternals::hooks().getSpaceEnvironmentParallelLights();
    const std::vector<const Light *> &parallelLights = lightsPointer ? *lightsPointer : s_noLights;

    setPopulated(true);

    const Nebula *const nebula = NebulaManager::getNebulaById(m_nebulaId);
    if (!nebula)
    {
        Warning("ClientNebula::populate with no nebula [%d]", m_nebulaId);
        return;
    }

    const float density = nebula->getDensity();
    if (density <= 0.0f)
        return;

    const int randomSeedOffset = NebulaManagerClient::Config::getRandomSeedOffset();
    if (randomSeedOffset >= 0)
        Random::setSeed(static_cast<uint32_t>(nebula->getId() + randomSeedOffset));

    const Sphere &sphere = nebula->getSphere();
    const float radius = sphere.getRadius();
    const Vector &center = sphere.getCenter();

    // clamp(1, ftol((globalDensity * density) * density), 100)
    const float quadCountValue = (SpaceVisualsExternals::hooks().getGlobalNebulaDensity() * density) * density;
    int numQuads = static_cast<int>(quadCountValue);
    if (numQuads < 1)
        numQuads = 1;
    else if (numQuads > 100)
        numQuads = 100;

    const Shader *const shader = ShaderTemplateList::fetchShader(nebula->getShaderIndex() != 0 ? "shader/pt_nebulae_gas_4_alpha_2.sht" : "shader/pt_nebulae_gas_4_2.sht");
    m_nebulaVisualQuadShaderGroup = new NebulaVisualQuadShaderGroup(*shader, numQuads, true);

    VectorArgb colors[4];
    VectorArgb modifiedColors[4];

    // facingPercent - (orientedPercent * facingPercent)
    const float facingPercent = nebula->getFacingPercent();
    const float facingThreshold = facingPercent - NebulaManagerClient::Config::getOrientedPercent() * facingPercent;
    // std::max(0.1f, quadGenerationRadius): the configured value when 0.1 < value (an unordered compare falls back to 0.1)
    const float configuredRadius = NebulaManagerClient::Config::getQuadGenerationRadius();
    const float generationRadius = (0.1f < configuredRadius) ? configuredRadius : 0.1f;

    for (int i = 0; i < numQuads; ++i)
    {
        const int style = Random::random() % 4;

        const float quadDistanceFactor = scaledRandom(Random::random(), generationRadius);
        const float quadDistance = quadDistanceFactor * radius;
        const Vector unit = Vector::randomUnit();
        const Vector quadCenter(unit.x * quadDistance + center.x, unit.y * quadDistance + center.y, unit.z * quadDistance + center.z);

        if (m_nebulaVisualQuadShaderGroup->hasQuadWithinRangeSquared(quadCenter, 10.0f))
            continue;

        const float low = (radius - quadDistance) * 0.05f;
        const float lowTimesTwenty = low * 20.0f;
        const float lowPlusOne = low + 1.0f;
        const float high = (lowPlusOne < lowTimesTwenty) ? lowTimesTwenty : lowPlusOne;
        const float quadRadius = scaledRandom(Random::random(), high - low) + low;

        Vector vectorToNebulaCenter(center.x - quadCenter.x, center.y - quadCenter.y, center.z - quadCenter.z);
        vectorToNebulaCenter.approximateNormalize();

        // fild r; fmul 2^-31; fcomp facingThreshold: the product is rounded to 24 bits on the x87 stack before the compare
        const float facingDraw = unitRandom(Random::random());
        if (facingDraw < facingThreshold)
        {
            // camera facing quads: two crossed quads
            for (int c = 0; c < 4; ++c)
                colors[c] = lerpColor(nebula->getColorFacing(), nebula->getColorRampFacing(), unitRandom(Random::random()));
            ClientNebula::modifyColors(vectorToNebulaCenter, quadDistanceFactor / generationRadius, colors, modifiedColors, parallelLights);
            m_nebulaVisualQuadShaderGroup->addQuad(new NebulaVisualQuad(quadCenter, quadRadius, modifiedColors, style, Vector::unitY, false));
            m_nebulaVisualQuadShaderGroup->addQuad(new NebulaVisualQuad(quadCenter, quadRadius, modifiedColors, style, Vector::unitX, false));
        }
        else
        {
            // world oriented quads
            const float rotationMagnitude = scaledRandom(Random::random(), cs_twoPi);
            const Vector rotationUnit = Vector::randomUnit();
            const Vector rotation(rotationUnit.x * rotationMagnitude, rotationUnit.y * rotationMagnitude, rotationUnit.z * rotationMagnitude);
            for (int c = 0; c < 4; ++c)
                colors[c] = lerpColor(nebula->getColorOriented(), nebula->getColorRampOriented(), unitRandom(Random::random()));
            ClientNebula::modifyColors(vectorToNebulaCenter, quadDistanceFactor / generationRadius, colors, modifiedColors, parallelLights);
            m_nebulaVisualQuadShaderGroup->addQuad(new NebulaVisualQuad(quadCenter, quadRadius, modifiedColors, style, rotation, true));
        }
    }

    shader->release();
}
