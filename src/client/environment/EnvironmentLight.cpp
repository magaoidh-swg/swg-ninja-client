// EnvironmentLight.cpp -- see EnvironmentLight.h.
#include "EnvironmentLight.h"

#include "EnvironmentExternals.h"

#include <cmath>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const float ms_rangeDefault = 5000.0f;      // 0x459c4000
}

EnvironmentLight::EnvironmentLight(int type, const VectorArgb &diffuseColor) :
    Object(),
    m_type(type),
    m_diffuseColor(diffuseColor),
    m_diffuseLuminance(luminance(diffuseColor)),
    m_diffuseIntensity(1.0f),
    m_scaledDiffuseColor(diffuseColor),
    m_scaledDiffuseLuminance(luminance(diffuseColor)),
    m_specularColor(VectorArgb::solidBlack),
    m_specularLuminance(0.0f),
    m_specularIntensity(1.0f),
    m_scaledSpecularColor(VectorArgb::solidBlack),
    m_scaledSpecularLuminance(0.0f),
    m_range(ms_rangeDefault),
    m_unknown100(1.0f),
    m_regionOfInfluence(nullptr),
    m_flag11c(true),
    m_flag11d(true),
    m_unknown120(-1),
    m_tail(0)
{
    for (int i = 0; i < 5; ++i)
        m_unknown104[i] = 0.0f;
    // the original now creates the DPVS RegionOfInfluence for its type: not reconstructed
}

EnvironmentLight::~EnvironmentLight()
{
}

// x87 evaluation order (|b| * 0.11 + |g| * 0.59) + |r| * 0.3
float EnvironmentLight::luminance(const VectorArgb &color)
{
    const float b = std::fabs(color.b) * 0.11f;
    const float g = std::fabs(color.g) * 0.59f;
    const float r = std::fabs(color.r) * 0.3f;
    return (b + g) + r;
}

VectorArgb EnvironmentLight::scale(const VectorArgb &color, float intensity)
{
    return VectorArgb(intensity * color.a, intensity * color.r, intensity * color.g, intensity * color.b);
}

void EnvironmentLight::setDiffuseColor(const VectorArgb &color)
{
    m_diffuseColor = color;
    m_diffuseLuminance = luminance(color);
    m_scaledDiffuseColor = scale(color, m_diffuseIntensity);
    m_scaledDiffuseLuminance = luminance(m_scaledDiffuseColor);
}

void EnvironmentLight::setDiffuseIntensity(float intensity)
{
    m_diffuseIntensity = intensity;
    m_scaledDiffuseColor = VectorArgb(intensity * m_diffuseColor.a, intensity * m_diffuseColor.r, intensity * m_diffuseColor.g, intensity * m_diffuseColor.b);
    m_scaledDiffuseLuminance = luminance(m_scaledDiffuseColor);
}

void EnvironmentLight::setSpecularColor(const VectorArgb &color)
{
    m_specularColor = color;
    m_specularLuminance = luminance(color);
    m_scaledSpecularColor = scale(color, m_specularIntensity);
    m_scaledSpecularLuminance = luminance(m_scaledSpecularColor);
}

void EnvironmentLight::setSpecularIntensity(float intensity)
{
    m_specularIntensity = intensity;
    m_scaledSpecularColor = VectorArgb(intensity * m_specularColor.a, intensity * m_specularColor.r, intensity * m_specularColor.g, intensity * m_specularColor.b);
    m_scaledSpecularLuminance = luminance(m_scaledSpecularColor);
}

#if defined(_M_IX86)
void EnvironmentLight::verifyLayout()
{
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_type) == 0xa0, "type");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_diffuseColor) == 0xa4, "diffuse colour");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_diffuseLuminance) == 0xb4, "diffuse luminance");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_diffuseIntensity) == 0xb8, "diffuse intensity");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_scaledDiffuseColor) == 0xbc, "scaled diffuse colour");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_scaledDiffuseLuminance) == 0xcc, "scaled diffuse luminance");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_specularColor) == 0xd0, "specular colour");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_specularLuminance) == 0xe0, "specular luminance");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_specularIntensity) == 0xe4, "specular intensity");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_scaledSpecularColor) == 0xe8, "scaled specular colour");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_scaledSpecularLuminance) == 0xf8, "scaled specular luminance");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_range) == 0xfc, "range");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_regionOfInfluence) == 0x118, "region of influence");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_flag11c) == 0x11c, "flags");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentLight, m_unknown120) == 0x120, "unknown 120");
}
#else
void EnvironmentLight::verifyLayout() {}
#endif
