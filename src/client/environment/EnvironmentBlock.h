// EnvironmentBlock.h -- one weather/time-of-day environment of a terrain family: sky/cloud shader names, the 256-entry lighting colour ramps,
// fog, ambient sound names and the camera attached object.
//
#ifndef SWG_CLIENT_ENVIRONMENT_ENVIRONMENTBLOCK_H
#define SWG_CLIENT_ENVIRONMENT_ENVIRONMENTBLOCK_H

#include "Colors.h"
#include "Controller.h"
#include "Object.h"
#include "Watcher.h"

#include <cstddef>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CrcString;
class Object;
class PersistentCrcString;
class Texture;

// ---------------------------------------------------------------------------------------------------------------------
// vtable; keeps the owner's orientation equal to the parent's (the camera attached sky object follows the camera rotation)
namespace EnvironmentBlockNamespace
{
    class CameraAttachedController : public Controller
    {
    public:
        explicit CameraAttachedController(Object *owner);
        virtual ~CameraAttachedController();

    protected:
        virtual float realAlter(float time);
    };
}

// ---------------------------------------------------------------------------------------------------------------------
class EnvironmentBlockData
{
public:
    EnvironmentBlockData();

public:
    const char *m_name;                                         // +0x00
    int m_familyId;                                             // +0x04
    int m_weatherIndex;                                         // +0x08
    const char *m_gradientSkyTextureName;                       // +0x0c
    const char *m_cloudLayerBottomShaderTemplateName;           // +0x10
    float m_cloudLayerBottomShaderSize;                         // +0x14
    float m_cloudLayerBottomSpeed;                              // +0x18
    const char *m_cloudLayerTopShaderTemplateName;              // +0x1c
    float m_cloudLayerTopShaderSize;                            // +0x20
    float m_cloudLayerTopSpeed;                                 // +0x24
    const char *m_colorRampFileName;                            // +0x28
    bool m_shadowsEnabled;                                      // +0x2c
    bool m_fogEnabled;                                          // +0x2d
    float m_minimumFogDensity;                                  // +0x30
    float m_maximumFogDensity;                                  // +0x34
    const char *m_cameraAppearanceTemplateName;                 // +0x38
    const char *m_dayEnvironmentTextureName;                    // +0x3c
    const char *m_nightEnvironmentTextureName;                  // +0x40
    const char *m_day1AmbientSoundTemplateName;                 // +0x44
    const char *m_day2AmbientSoundTemplateName;                 // +0x48
    const char *m_night1AmbientSoundTemplateName;               // +0x4c
    const char *m_night2AmbientSoundTemplateName;               // +0x50
    const char *m_firstMusicSoundTemplateName;                  // +0x54
    const char *m_sunriseMusicSoundTemplateName;                // +0x58
    const char *m_sunsetMusicSoundTemplateName;                 // +0x5c
    float m_windSpeedScale;                                     // +0x60
};

SWG_ORIGINAL_LAYOUT(sizeof(EnvironmentBlockData) == 0x64, "EnvironmentBlockData is 25 dwords");

// ---------------------------------------------------------------------------------------------------------------------
class EnvironmentBlock
{
public:
    static const int cms_numberOfRampColors = 256;

    EnvironmentBlock();
    ~EnvironmentBlock();

    void setData(const EnvironmentBlockData &data);

    const char *getName() const { return m_name; }                                                      // +0x00
    int getFamilyId() const { return m_familyId; }                                                      // +0x04
    int getWeatherIndex() const { return m_weatherIndex; }                                              // +0x08
    const char *getGradientSkyTextureName() const { return m_gradientSkyTextureName; }
    const Texture *getGradientSkyTexture() const { return m_gradientSkyTexture; }
    const char *getCloudLayerBottomShaderTemplateName() const { return m_cloudLayerBottomShaderTemplateName; }
    float getCloudLayerBottomShaderSize() const { return m_cloudLayerBottomShaderSize; }
    float getCloudLayerBottomSpeed() const { return m_cloudLayerBottomSpeed; }
    const char *getCloudLayerTopShaderTemplateName() const { return m_cloudLayerTopShaderTemplateName; }
    float getCloudLayerTopShaderSize() const { return m_cloudLayerTopShaderSize; }
    float getCloudLayerTopSpeed() const { return m_cloudLayerTopSpeed; }
    int getNumberOfRampColors() const { return cms_numberOfRampColors; }
    const PackedRgb *getAmbientColorRamp() const { return m_ambientColorRamp; }
    const float *getCelestialAlphaRamp() const { return m_celestialAlphaRamp; }
    const PackedRgb *getMainDiffuseColorRamp() const { return m_mainDiffuseColorRamp; }
    const float *getMainDiffuseColorScale() const { return m_mainDiffuseColorScale; }
    const PackedRgb *getMainSpecularColorRamp() const { return m_mainSpecularColorRamp; }
    const float *getMainSpecularColorScale() const { return m_mainSpecularColorScale; }
    const PackedRgb *getFillColorRamp() const { return m_fillColorRamp; }
    const float *getFillColorScale() const { return m_fillColorScale; }
    const PackedRgb *getBounceColorRamp() const { return m_bounceColorRamp; }
    const float *getBounceColorScale() const { return m_bounceColorScale; }
    const PackedRgb *getClearColorRamp() const { return m_clearColorRamp; }
    const float *getSunMoonAlphaRamp() const { return m_sunMoonAlphaRamp; }
    bool getShadowsEnabled() const { return m_shadowsEnabled; }
    bool getFogEnabled() const { return m_fogEnabled; }
    const PackedRgb *getFogColorRamp() const { return m_fogColorRamp; }
    const float *getStarAlphaRamp() const { return m_starAlphaRamp; }
    float getMinimumFogDensity() const { return m_minimumFogDensity; }
    float getMaximumFogDensity() const { return m_maximumFogDensity; }
    const VectorArgb *getShadowRamp() const { return m_shadowRamp; }
    Object *getCameraAttachedObject() const { return m_cameraAttachedObject.getPointer(); }
    const Texture *getDayEnvironmentTexture() const { return m_dayEnvironmentTexture; }
    const Texture *getNightEnvironmentTexture() const { return m_nightEnvironmentTexture; }
    const CrcString *getDay1AmbientSoundTemplateName() const;
    const CrcString *getDay2AmbientSoundTemplateName() const;
    const CrcString *getNight1AmbientSoundTemplateName() const;
    const CrcString *getNight2AmbientSoundTemplateName() const;
    const CrcString *getFirstMusicSoundTemplateName() const;
    const CrcString *getSunriseMusicSoundTemplateName() const;
    const CrcString *getSunsetMusicSoundTemplateName() const;
    float getWindSpeedScale() const { return m_windSpeedScale; }

    // private in the original; public here so the ramp decode can be tested on its own
    void loadColorRamps(const char *fileName);
    // private in the original
    void clear();

    // compile time check of the binary's offsets (never called)
    static void verifyLayout();

private:
    EnvironmentBlock(const EnvironmentBlock &);
    EnvironmentBlock &operator=(const EnvironmentBlock &);

    char *m_name;                                               // +0x00
    int m_familyId;                                             // +0x04
    int m_weatherIndex;                                         // +0x08
    char *m_gradientSkyTextureName;                             // +0x0c
    const Texture *m_gradientSkyTexture;                        // +0x10
    char *m_cloudLayerBottomShaderTemplateName;                 // +0x14
    float m_cloudLayerBottomShaderSize;                         // +0x18
    float m_cloudLayerBottomSpeed;                              // +0x1c
    char *m_cloudLayerTopShaderTemplateName;                    // +0x20
    float m_cloudLayerTopShaderSize;                            // +0x24
    float m_cloudLayerTopSpeed;                                 // +0x28
    PackedRgb m_ambientColorRamp[256];                          // +0x2c
    float m_celestialAlphaRamp[256];                            // +0x32c
    PackedRgb m_mainDiffuseColorRamp[256];                      // +0x72c
    float m_mainDiffuseColorScale[256];                         // +0xa2c
    PackedRgb m_mainSpecularColorRamp[256];                     // +0xe2c
    float m_mainSpecularColorScale[256];                        // +0x112c
    PackedRgb m_fillColorRamp[256];                             // +0x152c
    float m_fillColorScale[256];                                // +0x182c
    PackedRgb m_bounceColorRamp[256];                           // +0x1c2c
    float m_bounceColorScale[256];                              // +0x1f2c
    PackedRgb m_clearColorRamp[256];                            // +0x232c
    float m_sunMoonAlphaRamp[256];                              // +0x262c
    bool m_shadowsEnabled;                                      // +0x2a2c
    bool m_fogEnabled;                                          // +0x2a2d
    PackedRgb m_fogColorRamp[256];                              // +0x2a2e
    float m_starAlphaRamp[256];                                 // +0x2d30
    float m_minimumFogDensity;                                  // +0x3130
    float m_maximumFogDensity;                                  // +0x3134
    VectorArgb m_shadowRamp[256];                               // +0x3138
    Watcher<Object> m_cameraAttachedObject;                     // 0x4138 (vptr), target +0x413c
    const Texture *m_dayEnvironmentTexture;                     // +0x4140
    const Texture *m_nightEnvironmentTexture;                   // +0x4144
    PersistentCrcString *m_day1AmbientSoundTemplateName;        // +0x4148
    PersistentCrcString *m_day2AmbientSoundTemplateName;        // +0x414c
    PersistentCrcString *m_night1AmbientSoundTemplateName;      // +0x4150
    PersistentCrcString *m_night2AmbientSoundTemplateName;      // +0x4154
    PersistentCrcString *m_firstMusicSoundTemplateName;         // +0x4158
    PersistentCrcString *m_sunriseMusicSoundTemplateName;       // +0x415c
    PersistentCrcString *m_sunsetMusicSoundTemplateName;        // +0x4160
    float m_windSpeedScale;                                     // +0x4164
};

#if defined(_M_IX86)
SWG_ORIGINAL_LAYOUT(sizeof(EnvironmentBlock) == 0x4168, "EnvironmentBlock is 0x4168 bytes (operator new)");
inline void EnvironmentBlock::verifyLayout()
{
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_ambientColorRamp) == 0x2c, "ambient ramp");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_celestialAlphaRamp) == 0x32c, "celestial alpha ramp");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_mainDiffuseColorRamp) == 0x72c, "main diffuse ramp");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_mainDiffuseColorScale) == 0xa2c, "main diffuse scale");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_clearColorRamp) == 0x232c, "clear colour ramp");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_sunMoonAlphaRamp) == 0x262c, "sun/moon alpha ramp");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_shadowsEnabled) == 0x2a2c, "shadows enabled");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_fogColorRamp) == 0x2a2e, "fog colour ramp");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_starAlphaRamp) == 0x2d30, "star alpha ramp");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_minimumFogDensity) == 0x3130, "minimum fog density");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_shadowRamp) == 0x3138, "shadow ramp");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_cameraAttachedObject) == 0x4138, "camera attached object watcher");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_dayEnvironmentTexture) == 0x4140, "day environment texture");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_day1AmbientSoundTemplateName) == 0x4148, "ambient sound names");
    SWG_ORIGINAL_LAYOUT(offsetof(EnvironmentBlock, m_windSpeedScale) == 0x4164, "wind speed scale");
}
#else
inline void EnvironmentBlock::verifyLayout() {}
#endif

#endif
