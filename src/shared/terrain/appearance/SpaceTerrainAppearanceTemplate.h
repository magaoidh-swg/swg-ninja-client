// SpaceTerrainAppearanceTemplate (RTTI vtable, abstract, sizeof 0x8c), the FORM STAT space zone description
// SpaceTerrainAppearanceTemplate.h
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_SPACETERRAINAPPEARANCETEMPLATE_H
#define SWG_SHARED_TERRAIN_APPEARANCE_SPACETERRAINAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "ChunkData.h"
#include "Colors.h"
#include "CrcStrings.h"
#include "Tag.h"
#include "Vector.h"

#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;

class SpaceTerrainAppearanceTemplate : public AppearanceTemplate
{
public:
    struct LightData                                                        // 0x30 bytes
    {
        bool m_dot3;                                                        // +0x00 (read, never used by the client)
        VectorArgb m_diffuseColor;                                          // +0x04
        VectorArgb m_specularColor;                                         // +0x14
        Vector m_direction_w;                                               // +0x24
    };

    struct CelestialData                                                    // 0x34 bytes
    {
        PersistentCrcString m_backShaderTemplateName;                       // +0x00
        float m_backSize;                                                   // +0x10
        PersistentCrcString m_frontShaderTemplateName;                      // +0x14
        float m_frontSize;                                                  // +0x24
        Vector m_direction_w;                                               // +0x28
    };

    struct DistantAppearanceData                                            // 0x30 bytes
    {
        PersistentCrcString m_appearanceTemplateName;                       // +0x00
        Vector m_direction_w;                                               // +0x10
        Vector m_orientation_w;                                             // +0x1c (yaw, pitch, roll in radians)
        float m_haloRoll;                                                   // +0x28 (radians; 0 for DIST)
        float m_haloScale;                                                  // +0x2c (1 for DIST)
    };

    static const Tag cms_spaceTerrainAppearanceTemplateTag;                // 'STAT' 0x53544154

    SpaceTerrainAppearanceTemplate(const char *name, Iff *iff);
    virtual ~SpaceTerrainAppearanceTemplate() = 0;

    const swg::terrain::PackedRgb &getClearColor() const { return m_clearColor; }
    const VectorArgb &getAmbientColor() const { return m_ambientColor; }
    int getNumberOfParallelLights() const { return static_cast<int>(m_lightDataList->size()); }
    const VectorArgb &getParallelLightDiffuseColor(int index) const { return (*m_lightDataList)[static_cast<size_t>(index)].m_diffuseColor; }
    const VectorArgb &getParallelLightSpecularColor(int index) const { return (*m_lightDataList)[static_cast<size_t>(index)].m_specularColor; }
    const Vector &getParallelLightDirection_w(int index) const { return (*m_lightDataList)[static_cast<size_t>(index)].m_direction_w; }
    bool getParallelLightDot3(int index) const { return (*m_lightDataList)[static_cast<size_t>(index)].m_dot3; }
    const CrcString &getEnvironmentTextureName() const { return m_environmentTextureName; }
    bool getFogEnabled() const { return m_fogEnabled; }
    const PackedArgb &getFogColor() const { return m_fogColor; }
    float getFogDensity() const { return m_fogDensity; }
    int getNumberOfStars() const { return m_numberOfStars; }
    const CrcString &getStarColorRampName() const { return m_starColorRampName; }
    int getNumberOfDust() const { return m_numberOfDust; }
    float getDustRadius() const { return m_dustRadius; }
    bool getSkyBoxCubeMap() const { return m_skyBoxCubeMap; }
    const CrcString &getSkyBoxTextureNameMask() const { return m_skyBoxTextureNameMask; }
    int getNumberOfDistantAppearances() const { return static_cast<int>(m_distantAppearanceDataList->size()); }
    const CrcString &getDistantAppearanceTemplateName(int index) const { return (*m_distantAppearanceDataList)[static_cast<size_t>(index)].m_appearanceTemplateName; }
    const Vector &getDistantAppearanceDirection_w(int index) const { return (*m_distantAppearanceDataList)[static_cast<size_t>(index)].m_direction_w; }
    const Vector &getDistantAppearanceOrientation_w(int index) const { return (*m_distantAppearanceDataList)[static_cast<size_t>(index)].m_orientation_w; }
    float getPlanetHaloRoll(int index) const { return (*m_distantAppearanceDataList)[static_cast<size_t>(index)].m_haloRoll; }
    float getPlanetHaloScale(int index) const { return (*m_distantAppearanceDataList)[static_cast<size_t>(index)].m_haloScale; }
    int getNumberOfCelestials() const { return static_cast<int>(m_celestialDataList->size()); }
    const CrcString &getCelestialBackShaderTemplateName(int index) const { return (*m_celestialDataList)[static_cast<size_t>(index)].m_backShaderTemplateName; }
    float getCelestialBackSize(int index) const { return (*m_celestialDataList)[static_cast<size_t>(index)].m_backSize; }
    const CrcString &getCelestialFrontShaderTemplateName(int index) const { return (*m_celestialDataList)[static_cast<size_t>(index)].m_frontShaderTemplateName; }
    float getCelestialFrontSize(int index) const { return (*m_celestialDataList)[static_cast<size_t>(index)].m_frontSize; }
    const Vector &getCelestialDirection_w(int index) const { return (*m_celestialDataList)[static_cast<size_t>(index)].m_direction_w; }

    // the degree to radian conversion of DIST / PLAN (load_0000: fld degrees; fmul PI (3.1415927f); fmul 1/180 (0.0055555557f); fstp)
    // every product rounded to the x87 precision control
    static float convertDegreesToRadians(float degrees);
    // the clear colour channel of CLEA: clamp to [0, 1] (the fcomp chain lets a NaN through), * 255.0f, __ftol, the low byte
    static uint8_t convertClearColorChannel(float value);

private:
    SpaceTerrainAppearanceTemplate();
    SpaceTerrainAppearanceTemplate(const SpaceTerrainAppearanceTemplate &);
    SpaceTerrainAppearanceTemplate &operator=(const SpaceTerrainAppearanceTemplate &);

    void load(Iff &iff);
    void load_0000(Iff &iff);

    typedef std::vector<LightData> LightDataList;
    typedef std::vector<CelestialData> CelestialDataList;
    typedef std::vector<DistantAppearanceData> DistantAppearanceDataList;

    swg::terrain::PackedRgb m_clearColor;                                   // +0x20 (zero)
    VectorArgb m_ambientColor;                                              // +0x24 (1, 0, 0, 0)
    LightDataList *const m_lightDataList;                                   // +0x34
    PersistentCrcString m_environmentTextureName;                           // +0x38
    bool m_fogEnabled;                                                      // +0x48
    PackedArgb m_fogColor;                                                  // +0x4c
    float m_fogDensity;                                                     // +0x50
    int m_numberOfStars;                                                    // +0x54
    PersistentCrcString m_starColorRampName;                                // +0x58
    int m_numberOfDust;                                                     // +0x68
    float m_dustRadius;                                                     // +0x6c
    bool m_skyBoxCubeMap;                                                   // +0x70
    PersistentCrcString m_skyBoxTextureNameMask;                            // +0x74
    CelestialDataList *const m_celestialDataList;                           // +0x84
    DistantAppearanceDataList *const m_distantAppearanceDataList;           // +0x88
};

SWG_ORIGINAL_LAYOUT(sizeof(SpaceTerrainAppearanceTemplate::LightData) == 0x30, "LightData is 0x30 bytes (the stride)");
SWG_ORIGINAL_LAYOUT(sizeof(SpaceTerrainAppearanceTemplate::CelestialData) == 0x34, "CelestialData is 0x34 bytes (the stride)");
SWG_ORIGINAL_LAYOUT(sizeof(SpaceTerrainAppearanceTemplate::DistantAppearanceData) == 0x30, "DistantAppearanceData is 0x30 bytes (the stride)");
SWG_ORIGINAL_LAYOUT(sizeof(SpaceTerrainAppearanceTemplate) == 0x8c, "SpaceTerrainAppearanceTemplate is 0x8c bytes (operator new)");

#endif
