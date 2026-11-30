// GroundEnvironmentData.h -- GroundEnvironment::Data: the contents of terrain/environment/<terrain>.iff (FORM ENVM / 0000): night sky, stars, sun,
// supplemental sun, moon, supplemental moon and the extra celestials.
//
#ifndef SWG_CLIENT_ENVIRONMENT_GROUNDENVIRONMENTDATA_H
#define SWG_CLIENT_ENVIRONMENT_GROUNDENVIRONMENTDATA_H

#include <string>
#include <vector>

class Iff;

class GroundEnvironmentData
{
public:
    class CelestialData
    {
    public:
        CelestialData();

        std::string m_shaderTemplateName;
        float m_size;
        std::string m_glowShaderTemplateName;
        float m_glowSize;
        float m_yaw;                               // radians
        float m_pitch;                             // radians
        float m_pitchDirection;
        float m_cycleTime;
        mutable float m_currentTime;               // runtime state (0xc: updated by GroundEnvironment::alter)
    };

public:
    GroundEnvironmentData();

    // false when the file is absent / not an ENVM form (the original ignores both silently)
    bool load(const char *fileName);

    std::string m_nightShaderTemplateName;                      // +0x00
    std::string m_starColorRampFileName;                        // +0x0c
    int m_numberOfStars;                                        // +0x18
    std::string m_sunShaderTemplateName;                        // +0x1c
    float m_sunSize;                                            // +0x28
    std::string m_sunGlowShaderTemplateName;                    // +0x2c
    float m_sunGlowSize;                                        // +0x38
    std::string m_supplementalSunShaderTemplateName;            // +0x3c
    float m_supplementalSunSize;                                // +0x48
    std::string m_supplementalSunGlowShaderTemplateName;        // +0x4c
    float m_supplementalSunGlowSize;                            // +0x58
    float m_supplementalSunYaw;                                 // +0x5c
    float m_supplementalSunPitch;                               // +0x60
    std::string m_moonShaderTemplateName;                       // +0x64
    float m_moonSize;                                           // +0x70
    std::string m_moonGlowShaderTemplateName;                   // +0x74
    float m_moonGlowSize;                                       // +0x80
    std::string m_supplementalMoonShaderTemplateName;           // +0x84
    float m_supplementalMoonSize;                               // +0x90
    std::string m_supplementalMoonGlowShaderTemplateName;       // +0x94
    float m_supplementalMoonGlowSize;                           // +0xa0
    float m_supplementalMoonYaw;                                // +0xa4
    float m_supplementalMoonPitch;                              // +0xa8
    std::vector<CelestialData> m_celestialDataList;             // +0xac

private:
    void load_0000(Iff &iff);
};

#endif
