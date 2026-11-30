// PlanetAppearanceTemplate.h -- the "PLNT" appearance template of a planet seen from space (surface + cloud + halo shaders, radii, rotation).
//
#ifndef SWG_CLIENT_ENVIRONMENT_PLANETAPPEARANCETEMPLATE_H
#define SWG_CLIENT_ENVIRONMENT_PLANETAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Sphere.h"
#include "Tag.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
class Shader;

class PlanetAppearanceTemplate : public AppearanceTemplate
{
public:
    static const Tag cms_planetAppearanceTemplateTag;           // 'PLNT'

    static void install();
    static void remove();
    static AppearanceTemplate *create(const char *filename, Iff *iff);

public:
    PlanetAppearanceTemplate(const char *filename, Iff *iff);
    virtual ~PlanetAppearanceTemplate();

    virtual Appearance *createAppearance() const;

    int getNumberOfLatitudeLines() const { return m_numberOfLatitudeLines; }
    int getNumberOfLongitudeLines() const { return m_numberOfLongitudeLines; }          // +0x24 (inlined at its callers, no standalone function)
    float getSurfaceRotationRate() const { return m_surfaceRotationRate; }
    const Shader *fetchSurfaceShader() const;
    float getSurfaceRadius() const { return m_surfaceRadius; }
    float getSurfaceUScaleMAIN() const { return m_surfaceUScaleMAIN; }
    float getSurfaceVScaleMAIN() const { return m_surfaceVScaleMAIN; }
    float getSurfaceUScaleDETA() const { return m_surfaceUScaleDETA; }
    float getSurfaceVScaleDETA() const { return m_surfaceVScaleDETA; }
    float getCloudRotationRate() const { return m_cloudRotationRate; }
    const Shader *fetchCloudShader() const;
    float getCloudRadius() const { return m_cloudRadius; }
    float getCloudUScaleMAIN() const { return m_cloudUScaleMAIN; }
    float getCloudVScaleMAIN() const { return m_cloudVScaleMAIN; }
    const Shader *fetchHaloShader() const;
    float getHaloScale() const { return m_haloScale; }
    Sphere getSphere() const;

private:
    PlanetAppearanceTemplate();
    PlanetAppearanceTemplate(const PlanetAppearanceTemplate &);
    PlanetAppearanceTemplate &operator=(const PlanetAppearanceTemplate &);

    void load(Iff &iff);
    void load_0000(Iff &iff);

    int m_numberOfLatitudeLines;                                // +0x20
    int m_numberOfLongitudeLines;                               // +0x24
    float m_surfaceRotationRate;                                // +0x28
    const Shader *m_surfaceShader;                              // +0x2c
    float m_surfaceRadius;                                      // +0x30
    float m_surfaceUScaleMAIN;                                  // +0x34
    float m_surfaceVScaleMAIN;                                  // +0x38
    float m_surfaceUScaleDETA;                                  // +0x3c
    float m_surfaceVScaleDETA;                                  // +0x40
    float m_cloudRotationRate;                                  // +0x44
    const Shader *m_cloudShader;                                // +0x48
    float m_cloudRadius;                                        // +0x4c
    float m_cloudUScaleMAIN;                                    // +0x50
    float m_cloudVScaleMAIN;                                    // +0x54
    const Shader *m_haloShader;                                 // +0x58
    float m_haloScale;                                          // +0x5c
};

SWG_ORIGINAL_LAYOUT(sizeof(PlanetAppearanceTemplate) == 0x60, "PlanetAppearanceTemplate is 0x60 bytes (operator new)");

#endif
