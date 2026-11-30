// EnvironmentLight.h -- the data half of clientGraphics' Light (the ambient / main / fill / bounce lights GroundEnvironment owns).
//
#ifndef SWG_CLIENT_ENVIRONMENT_ENVIRONMENTLIGHT_H
#define SWG_CLIENT_ENVIRONMENT_ENVIRONMENTLIGHT_H

#include "Colors.h"
#include "Object.h"

#include <cstddef>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class EnvironmentLight : public Object
{
public:
    enum Type
    {
        T_ambient = 0,
        T_parallel = 1,
        T_point = 3,
        T_sphere = 4
    };

    EnvironmentLight(int type, const VectorArgb &diffuseColor);
    virtual ~EnvironmentLight();

    static float luminance(const VectorArgb &color);
    // out = intensity * in (per component)
    static VectorArgb scale(const VectorArgb &color, float intensity);

    int getType() const { return m_type; }
    const VectorArgb &getDiffuseColor() const { return m_diffuseColor; }
    float getDiffuseLuminance() const { return m_diffuseLuminance; }
    float getDiffuseIntensity() const { return m_diffuseIntensity; }
    const VectorArgb &getScaledDiffuseColor() const { return m_scaledDiffuseColor; }
    float getScaledDiffuseLuminance() const { return m_scaledDiffuseLuminance; }
    const VectorArgb &getSpecularColor() const { return m_specularColor; }
    float getSpecularLuminance() const { return m_specularLuminance; }
    float getSpecularIntensity() const { return m_specularIntensity; }
    const VectorArgb &getScaledSpecularColor() const { return m_scaledSpecularColor; }
    float getScaledSpecularLuminance() const { return m_scaledSpecularLuminance; }
    float getRange() const { return m_range; }

    // The two update sequences of GroundEnvironment.  setDiffuseColor stores the colour, its luminance and refreshes the scaled colour with the
    // CURRENT intensity; setDiffuseIntensity stores the intensity and recomputes the scaled colour from the stored colour (intensity * component).
    void setDiffuseColor(const VectorArgb &color);                    // +0xa4 .. +0xcc
    void setDiffuseIntensity(float intensity);                        // +0xb8, +0xbc .. +0xcc
    void setSpecularColor(const VectorArgb &color);                   // +0xd0 .. +0xf8
    void setSpecularIntensity(float intensity);                       // +0xe4, +0xe8 .. +0xf8

private:
    EnvironmentLight(const EnvironmentLight &);
    EnvironmentLight &operator=(const EnvironmentLight &);

    int m_type;                                                       // +0xa0
    VectorArgb m_diffuseColor;                                        // +0xa4
    float m_diffuseLuminance;                                         // +0xb4
    float m_diffuseIntensity;                                         // +0xb8
    VectorArgb m_scaledDiffuseColor;                                  // +0xbc
    float m_scaledDiffuseLuminance;                                   // +0xcc
    VectorArgb m_specularColor;                                       // +0xd0
    float m_specularLuminance;                                        // +0xe0
    float m_specularIntensity;                                        // +0xe4
    VectorArgb m_scaledSpecularColor;                                 // +0xe8
    float m_scaledSpecularLuminance;                                  // +0xf8
    float m_range;                                                    // +0xfc
    float m_unknown100;                                               // +0x100 (1.0)
    float m_unknown104[5];                                            // +0x104 .. +0x118 (0)
    void *m_regionOfInfluence;                                        // +0x118 (not reconstructed)
    bool m_flag11c;                                                   // +0x11c (true)
    bool m_flag11d;                                                   // +0x11d (true)
    int m_unknown120;                                                 // +0x120 (-1)
    int m_tail;                                                       // +0x124 (allocation 0x128)

public:
    // compile time check of the binary's offsets (never called)
    static void verifyLayout();
};

SWG_ORIGINAL_LAYOUT(sizeof(EnvironmentLight) == 0x128, "Light is 0x128 bytes (operator new)");

#endif
