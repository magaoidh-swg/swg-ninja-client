// Light (vtable, sizeof 0x128, derives from sharedObject Object)
// Light.h
//
#ifndef SWG_CLIENT_GRAPHICS_RENDERWORLD_LIGHT_H
#define SWG_CLIENT_GRAPHICS_RENDERWORLD_LIGHT_H

#include "Colors.h"
#include "Object.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../ClientGraphics/EngineObjectLayout.h"      // the fields the graphics plugin reads, per architecture

namespace DPVS { class RegionOfInfluence; }

#pragma pack(push, 4)
class Light : public Object
{
public:
    enum Type
    {
        T_ambient  = 0,   // whole-world region of influence
        T_parallel = 1,   // whole-world region of influence
        T_point    = 3,   // sphere of radius `range` around the light
        T_spot     = 4    // sphere of radius range/2 centred range/2 along +z
    };

public:
    Light(Type type, const VectorArgb &color);
    virtual ~Light();

    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void setRegionOfInfluenceEnabled(bool enabled) const;

    void setRange(float range);

    // Light::setDiffuseColor (no out-of-line function in the binary: GameLight::alter, ClientDataFile createLight and
    // GameLight::createLight all inline it).  colorA0 = color; intensityB0 = |b|*0.11 + |g|*0.59 + |r|*0.3 (blue first)
    // colorA1 = colorA0 * the +0xb8 scale (1.0 unless changed); intensityB1 = the same weighted sum of colorA1.
    void setDiffuseColor(const VectorArgb &color);
    // the inline updates of GroundEnvironment::blend (the original writes the Light fields directly): the scale at +0xb8 and the colour scaled by it
    // (+0xbc, luminance +0xcc), the specular colour (+0xd0, luminance +0xe0) and its scale at +0xe4 with the scaled colour (+0xe8, luminance +0xf8)
    void setDiffuseIntensity(float intensity);
    void setSpecularColor(const VectorArgb &color);
    void setSpecularIntensity(float intensity);
    // the same specular stores are inlined by the CUI 3D object widgets
    float getSpecularScale() const { return m_specularScale; }

    // the three attenuation floats at +0x100 (constant, linear, quadratic; the plugin reads them as three floats).  ClientDataFile createLight
    // stores the LightObject values straight into them; there is no out-of-line setter in the binary.
    void setAttenuation(float constant, float linear, float quadratic) { m_attenuation[0] = constant; m_attenuation[1] = linear; m_attenuation[2] = quadratic; }
    float getConstantAttenuation() const { return m_attenuation[0]; }
    float getLinearAttenuation() const { return m_attenuation[1]; }
    float getQuadraticAttenuation() const { return m_attenuation[2]; }

    // the two bytes the ShaderPrimitiveSorter reads (+0x11c / +0x11d, see the layout above).  No out-of-line setter exists in the binary: CellObject::endBaselines
    // writes them directly (+0x11d := 0 on the first light of a cell light, +0x11c := 0 on its specular companion)
    void setAffectsShadersWithoutPrecalculatedVertexLighting(bool affects) { m_affectsShadersWithoutPrecalculatedVertexLighting = affects; }
    void setAffectsShadersWithPrecalculatedVertexLighting(bool affects) { m_affectsShadersWithPrecalculatedVertexLighting = affects; }

    Type getType() const { return static_cast<Type>(m_type); }
    const VectorArgb &getDiffuseColor() const { return m_colorA0; }
    float getDiffuseIntensity() const { return m_intensityB0; }
    float getRange() const { return m_range; }
    const VectorArgb &getSpecularColor() const { return m_colorB0; }                // +0xd0
    float getSpecularIntensity() const { return m_intensityA0; }                    // +0xe0
    const VectorArgb &getSpecularColorScaled() const { return m_colorB1; }          // +0xe8
    float getSpecularIntensityScaled() const { return m_intensityA1; }              // +0xf8
    const VectorArgb &getDiffuseColorScaled() const { return m_colorA1; }           // +0xbc
    float getDiffuseIntensityScaled() const { return m_intensityB1; }               // +0xcc
    DPVS::RegionOfInfluence *getRegionOfInfluence() const { return m_regionOfInfluence; }
    bool getAffectsShadersWithoutPrecalculatedVertexLighting() const { return m_affectsShadersWithoutPrecalculatedVertexLighting; }
    bool getAffectsShadersWithPrecalculatedVertexLighting() const { return m_affectsShadersWithPrecalculatedVertexLighting; }
    int getSorterListIndex() const { return m_sorterListIndex; }

    static void verifyLayout();                      // compile time checks of the field offsets against the binary (Light.cpp)

    // Raw field offsets (shared with the plugin / ShaderPrimitiveSorter / ClientEffect, which read them without the class).  They are the values of
    // EngineObjectLayout.h -- on x86 the original's (0xa0, 0xa4, 0xb4, 0xbc, 0xcc, 0xd0, 0xe0, 0xe8, 0xf8, 0xfc, 0x100, 0x118), on x64 the x64 layout's
    static const int OffsetType = EngineObjectLayout::Light::type;
    static const int OffsetColorA0 = EngineObjectLayout::Light::colorA0;
    static const int OffsetIntensityB0 = EngineObjectLayout::Light::intensityB0;
    static const int OffsetColorA1 = EngineObjectLayout::Light::colorA1;
    static const int OffsetIntensityB1 = EngineObjectLayout::Light::intensityB1;
    static const int OffsetColorB0 = EngineObjectLayout::Light::colorB0;
    static const int OffsetIntensityA0 = EngineObjectLayout::Light::intensityA0;
    static const int OffsetColorB1 = EngineObjectLayout::Light::colorB1;
    static const int OffsetIntensityA1 = EngineObjectLayout::Light::intensityA1;
    static const int OffsetRange = EngineObjectLayout::Light::range;
    static const int OffsetAttenuation = EngineObjectLayout::Light::attenuation;
    static const int OffsetRegionOfInfluence = EngineObjectLayout::Light::regionOfInfluence;

protected:
    // derived classes (GameLight) own the members from +0x128; the constructor's tail is shared
private:
    Light(const Light &);
    Light &operator=(const Light &);

    int m_type;                                      // +0xa0
    VectorArgb m_colorA0;                            // +0xa4
    float m_intensityB0;                             // +0xb4
    float m_diffuseScale;                            // +0xb8
    VectorArgb m_colorA1;                            // +0xbc
    float m_intensityB1;                             // +0xcc
    VectorArgb m_colorB0;                            // +0xd0
    float m_intensityA0;                             // +0xe0
    float m_specularScale;                           // +0xe4
    VectorArgb m_colorB1;                            // +0xe8
    float m_intensityA1;                             // +0xf8
    float m_range;                                   // +0xfc
    float m_attenuation[3];                          // +0x100
    float m_reserved10c[3];                          // +0x10c
    DPVS::RegionOfInfluence *m_regionOfInfluence;    // +0x118
    bool m_affectsShadersWithoutPrecalculatedVertexLighting;   // +0x11c
    bool m_affectsShadersWithPrecalculatedVertexLighting;      // +0x11d
    mutable int m_sorterListIndex;                   // +0x120
    uint32_t m_reserved124;                          // +0x124
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(Light) == 0x128, "Light is 0x128 bytes (allocation; GameLight starts at +0x128)");

#endif
