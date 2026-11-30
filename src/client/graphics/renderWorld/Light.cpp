// see Light.h
// Light.cpp -- floating point follows the x87 operation order of the original; every
// intermediate that stays on the x87 stack is modelled in double (the PC_53 convention).
#include "Light.h"

#include "DPVS.h"
#include "Fatal.h"
#include "RenderWorld.h"
#include "Sphere.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <cmath>
#include <cstddef>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT


namespace
{
    // The three colour weights are float constants in .rdata (0.3f, 0.59f and 0.11f); the sum is built
    // blue first, then green, then red, each product is formed on the x87 stack before the add.
    float colorIntensity(const VectorArgb &c)
    {
        const double blue = static_cast<double>(std::fabs(c.b)) * static_cast<double>(0.11f);
        const double green = static_cast<double>(std::fabs(c.g)) * static_cast<double>(0.59f);
        const double red = static_cast<double>(std::fabs(c.r)) * static_cast<double>(0.3f);
        return static_cast<float>((blue + green) + red);
    }
}

// the field offsets are fixed by the original (the plugin and the sorter read them by offset)
// The readers (Direct3d9Draw.cpp, ShaderPrimitiveSorter.cpp, ClientEffect.cpp) use the offsets as numbers (EngineObjectLayout.h), so the
// portable checks below tie the same fields to those numbers on every architecture
void Light::verifyLayout()
{
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_type) == Light::OffsetType, "type");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_colorA0) == Light::OffsetColorA0, "colorA0");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_intensityB0) == Light::OffsetIntensityB0, "intensityB0");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_colorA1) == Light::OffsetColorA1, "colorA1");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_intensityB1) == Light::OffsetIntensityB1, "intensityB1");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_colorB0) == Light::OffsetColorB0, "colorB0");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_intensityA0) == Light::OffsetIntensityA0, "intensityA0");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_colorB1) == Light::OffsetColorB1, "colorB1");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_intensityA1) == Light::OffsetIntensityA1, "intensityA1");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_range) == Light::OffsetRange, "range");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_attenuation) == Light::OffsetAttenuation, "attenuation");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_regionOfInfluence) == Light::OffsetRegionOfInfluence, "regionOfInfluence");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_affectsShadersWithoutPrecalculatedVertexLighting) == LightSortFields::OffsetAffectsWithoutPrecalculated, "sorter field +0x11c");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_affectsShadersWithPrecalculatedVertexLighting) == LightSortFields::OffsetAffectsWithPrecalculated, "sorter field +0x11d");
    SWG_ORIGINAL_LAYOUT(offsetof(Light, m_sorterListIndex) == LightSortFields::OffsetListIndex, "sorter field +0x120");
    // the same fields on every architecture -- the constants are EngineObjectLayout.h's (the original's values on x86)
    SWG_PORTABLE_LAYOUT(offsetof(Light, m_type) == Light::OffsetType && offsetof(Light, m_colorA0) == Light::OffsetColorA0 &&
                        offsetof(Light, m_intensityB0) == Light::OffsetIntensityB0 && offsetof(Light, m_colorA1) == Light::OffsetColorA1 &&
                        offsetof(Light, m_intensityB1) == Light::OffsetIntensityB1 && offsetof(Light, m_colorB0) == Light::OffsetColorB0 &&
                        offsetof(Light, m_intensityA0) == Light::OffsetIntensityA0 && offsetof(Light, m_colorB1) == Light::OffsetColorB1 &&
                        offsetof(Light, m_intensityA1) == Light::OffsetIntensityA1 && offsetof(Light, m_range) == Light::OffsetRange &&
                        offsetof(Light, m_attenuation) == Light::OffsetAttenuation && offsetof(Light, m_regionOfInfluence) == Light::OffsetRegionOfInfluence,
                        "Light: the fields the plugin and ClientEffect read");
    SWG_PORTABLE_LAYOUT(offsetof(Light, m_affectsShadersWithoutPrecalculatedVertexLighting) == LightSortFields::OffsetAffectsWithoutPrecalculated &&
                        offsetof(Light, m_affectsShadersWithPrecalculatedVertexLighting) == LightSortFields::OffsetAffectsWithPrecalculated &&
                        offsetof(Light, m_sorterListIndex) == LightSortFields::OffsetListIndex, "Light: the fields ShaderPrimitiveSorter reads");
}

Light::Light(Type type, const VectorArgb &color)
: Object(),
  m_type(type),
  m_colorA0(color),
  m_intensityB0(colorIntensity(color)),
  m_diffuseScale(1.0f),
  m_colorA1(color),
  m_intensityB1(colorIntensity(color)),
  m_colorB0(VectorArgb::solidWhite),
  m_intensityA0(0.0f),
  m_specularScale(1.0f),
  m_colorB1(VectorArgb::solidWhite),
  m_intensityA1(0.0f),
  m_range(5000.0f),                            // 0x459c4000
  m_regionOfInfluence(nullptr),
  m_affectsShadersWithoutPrecalculatedVertexLighting(true),
  m_affectsShadersWithPrecalculatedVertexLighting(true),
  m_sorterListIndex(-1),
  m_reserved124(0)
{
    m_attenuation[0] = 1.0f;
    m_attenuation[1] = 0.0f;
    m_attenuation[2] = 0.0f;
    m_reserved10c[0] = m_reserved10c[1] = m_reserved10c[2] = 0.0f;

    RenderWorld::addObjectNotifications(*this);

    switch (m_type)
    {
    case T_ambient:
    case T_parallel:
        m_regionOfInfluence = RenderWorld::createRegionOfInfluence(this);                 // the whole world
        break;

    case T_point:
        m_regionOfInfluence = RenderWorld::createRegionOfInfluence(this, m_range);
        break;

    case T_spot:
    {
        const float half = static_cast<float>(static_cast<double>(m_range) * 0.5);
        if (half < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");                            // the inlined Sphere constructor check
        const Sphere sphere(Vector(0.0f, 0.0f, half), half);
        DPVS::Model *model = RenderWorld::createSphereModel(sphere);
        m_regionOfInfluence = RenderWorld::createRegionOfInfluence(this, model);
        model->release();
        break;
    }

    default:
        break;
    }
}

Light::~Light()
{
    if (isInWorld())
        Light::removeFromWorld();                  // a direct call
    if (m_regionOfInfluence)
        m_regionOfInfluence->release();
    // the Object destructor body runs next
}

void Light::addToWorld()
{
    addDpvsObject(m_regionOfInfluence);
    Object::addToWorld();
}

void Light::removeFromWorld()
{
    removeDpvsObject(m_regionOfInfluence);
    Object::removeFromWorld();
}

void Light::setRegionOfInfluenceEnabled(bool enabled) const
{
    if (!isActive())
        return;
    if (enabled)
        ShaderPrimitiveSorter::enableLight(*this);
    else
        ShaderPrimitiveSorter::disableLight(*this);
}

// the inlined Light::setDiffuseColor (see Light.h)
void Light::setDiffuseColor(const VectorArgb &color)
{
    m_colorA0 = color;
    m_intensityB0 = colorIntensity(color);
    const float scale = m_diffuseScale;                        // every channel is scale * channel
    m_colorA1 = VectorArgb(scale * m_colorA0.a, scale * m_colorA0.r, scale * m_colorA0.g, scale * m_colorA0.b);
    m_intensityB1 = colorIntensity(m_colorA1);
}

void Light::setDiffuseIntensity(float intensity)
{
    m_diffuseScale = intensity;
    m_colorA1 = VectorArgb(intensity * m_colorA0.a, intensity * m_colorA0.r, intensity * m_colorA0.g, intensity * m_colorA0.b);
    m_intensityB1 = colorIntensity(m_colorA1);
}

void Light::setSpecularColor(const VectorArgb &color)
{
    m_colorB0 = color;
    m_intensityA0 = colorIntensity(color);
    const float scale = m_specularScale;
    m_colorB1 = VectorArgb(scale * m_colorB0.a, scale * m_colorB0.r, scale * m_colorB0.g, scale * m_colorB0.b);
    m_intensityA1 = colorIntensity(m_colorB1);
}

void Light::setSpecularIntensity(float intensity)
{
    m_specularScale = intensity;
    m_colorB1 = VectorArgb(intensity * m_colorB0.a, intensity * m_colorB0.r, intensity * m_colorB0.g, intensity * m_colorB0.b);
    m_intensityA1 = colorIntensity(m_colorB1);
}

void Light::setRange(float range)
{
    m_range = range;
    if (m_type == T_point || m_type == T_spot)
    {
        DPVS::Model *model = RenderWorld::createSphereModel(range);
        m_regionOfInfluence->setTestModel(model);
        model->release();
    }
}
