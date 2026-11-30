// GroundEnvironment.h -- the time of day, sun / moon / sky / cloud / star objects, the four lights and the fog of one terrain.
//
//
// Differences from the binary (all in the seams, never in the arithmetic): the render world, the sky / cloud / star / celestial appearances and the global render
// state setters are reached through GroundEnvironmentExternals / EnvironmentExternals hooks; the terrain appearance through GroundEnvironmentTerrain.
#ifndef SWG_CLIENT_ENVIRONMENT_GROUNDENVIRONMENT_H
#define SWG_CLIENT_ENVIRONMENT_GROUNDENVIRONMENT_H

#include "Colors.h"
#include "EnvironmentBlock.h"
#include "EnvironmentBlockManager.h"
#include "EnvironmentLight.h"
#include "GroundEnvironmentData.h"
#include "Vector.h"

#include <vector>

class CelestialObject;
class Object;
class Shader;
class Texture;

// what GroundEnvironment reads from the ClientProceduralTerrainAppearance it belongs to
class GroundEnvironmentTerrain
{
public:
    virtual ~GroundEnvironmentTerrain() {}
    // AppearanceTemplate::getName of the terrain template ("terrain/tatooine.trn": the environment files are named after it)
    virtual const char *getTerrainTemplateName() const = 0;
    // ProceduralTerrainAppearanceTemplate::getTerrainGenerator + 0x30: the EnvironmentGroup
    virtual const EnvironmentFamilyLookup *getEnvironmentGroup() const = 0;
    // the environment family id at a world position; false when the position has none
    virtual bool getEnvironmentFamilyId(const Vector &position_w, int &familyId) const = 0;
};

class GroundEnvironment
{
public:
    // GroundEnvironmentNamespace
    static float computeNormalizedTimeRatio(float timeRatio);
    static void install();
    static void remove();
    // the reference camera: the Object and a way to read Camera+0xfc (the far plane)
    static void setReferenceCamera(Object *camera, float (*getFarPlane)(const Object &camera));
    static Object *getReferenceCamera();
    static void setReferenceObject(Object *referenceObject);
    static void setWeatherIndex(int weatherIndex);
    static int getWeatherIndex();
    static void setFogDebug(bool enable);                                   // the fog is applied to Graphics only when true

    GroundEnvironment(const GroundEnvironmentTerrain *terrain, float dayCycleTime);
    ~GroundEnvironment();

    void alter(float elapsedTime);
    void setTime(float time, bool force);
    void setPaused(bool paused) { m_paused = paused; }
    void updateWaterEnvironmentMap();

    PackedRgb getClearColor() const { return m_clearColor; }
    PackedRgb getFogColor() const;
    int getHour() const { return m_hour; }
    int getMinute() const { return m_minute; }
    bool isDay() const { return m_timeRatio < 0.7f; }
    bool isNight() const { return 0.7f <= m_timeRatio; }
    bool getPaused() const { return m_paused; }
    float getCurrentTime() const { return m_currentTime; }
    float getCycleTime() const { return m_cycleTime; }
    float getTimeRatio() const { return m_timeRatio; }
    float getNormalizedTimeRatio() const { return m_normalizedTimeRatio; }
    int getCurrentColorIndex() const { return m_currentColorIndex; }
    bool getFogEnabled() const { return m_fogEnabled; }
    const VectorArgb &getFogColorValue() const { return m_fogColor; }
    float getFogDensity() const { return m_fogDensity; }
    float getBlendDuration() const { return m_blendDuration; }
    float getBlendElapsed() const { return m_blendElapsed; }
    bool isBlending() const { return m_blending; }
    float getCurrentSkyAlpha() const { return m_currentSkyAlpha; }
    float getMainYaw() const { return m_mainYaw; }
    const Shader *getTerrainCloudShader() const { return m_terrainCloudShader; }
    const EnvironmentBlock *getCurrentEnvironmentBlock() const { return m_currentEnvironmentBlock; }
    const EnvironmentBlock *getPreviousEnvironmentBlock() const { return m_previousEnvironmentBlock; }
    const void *getCurrentInteriorEnvironmentBlock() const { return m_currentInteriorEnvironmentBlock; }
    const void *getPreviousInteriorEnvironmentBlock() const { return m_previousInteriorEnvironmentBlock; }
    const EnvironmentBlockManager *getEnvironmentBlockManager() const { return m_environmentBlockManager; }
    const GroundEnvironmentData &getData() const { return *m_data; }

    Object *getPreviousSkyObject() const { return m_previousSkyObject; }
    Object *getCurrentSkyObject() const { return m_currentSkyObject; }
    Object *getStarsObject() const { return m_starsObject; }
    Object *getPreviousBottomCloudsObject() const { return m_previousBottomCloudsObject; }
    Object *getCurrentBottomCloudsObject() const { return m_currentBottomCloudsObject; }
    Object *getPreviousTopCloudsObject() const { return m_previousTopCloudsObject; }
    Object *getCurrentTopCloudsObject() const { return m_currentTopCloudsObject; }
    EnvironmentLight *getAmbientLight() const { return m_ambientLight; }
    EnvironmentLight *getMainLight() const { return m_mainLight; }
    EnvironmentLight *getFillLight() const { return m_fillLight; }
    EnvironmentLight *getBounceLight() const { return m_bounceLight; }
    CelestialObject *getSun() const { return m_sun; }
    CelestialObject *getSupplementalSun() const { return m_supplementalSun; }
    CelestialObject *getMoon() const { return m_moon; }
    CelestialObject *getSupplementalMoon() const { return m_supplementalMoon; }
    int getNumberOfCelestialObjects() const { return static_cast<int>(m_celestialObjects.size()); }
    CelestialObject *getCelestialObject(int index) const { return m_celestialObjects[static_cast<size_t>(index)]; }

    // GroundEnvironment::apply, public so that the lighting interpolation can be exercised on its own
    void blend(float t);

    // test support: put two blocks and a colour index into place without going through the terrain / manager (the differential tests build blocks themselves)
    void setEnvironmentBlocksForTesting(const EnvironmentBlock *current, const EnvironmentBlock *previous) { m_currentEnvironmentBlock = current; m_previousEnvironmentBlock = previous; }
    void setCurrentColorIndexForTesting(int index) { m_currentColorIndex = index; }
    void setBlendingForTesting(bool blending, float duration, float elapsed) { m_blending = blending; m_blendDuration = duration; m_blendElapsed = elapsed; }

private:
    GroundEnvironment(const GroundEnvironment &);
    GroundEnvironment &operator=(const GroundEnvironment &);

    const GroundEnvironmentTerrain *m_terrain;                              // +0x00
    GroundEnvironmentData *m_data;                                          // +0x04
    EnvironmentBlockManager *m_environmentBlockManager;                     // +0x08
    const EnvironmentBlock *m_currentEnvironmentBlock;                      // +0x0c
    const EnvironmentBlock *m_previousEnvironmentBlock;                     // +0x10
    float m_blendDuration;                                                  // +0x14
    float m_blendElapsed;                                                   // +0x18
    bool m_blending;                                                        // +0x1c
    Object *m_previousSkyObject;                                            // +0x20
    Object *m_currentSkyObject;                                             // +0x24
    Object *m_starsObject;                                                  // +0x28
    Object *m_previousBottomCloudsObject;                                   // +0x2c
    Object *m_currentBottomCloudsObject;                                    // +0x30
    Object *m_previousTopCloudsObject;                                      // +0x34
    Object *m_currentTopCloudsObject;                                       // +0x38
    EnvironmentLight *m_ambientLight;                                       // +0x3c
    EnvironmentLight *m_mainLight;                                          // +0x40
    float m_mainYaw;                                                        // +0x44
    EnvironmentLight *m_fillLight;                                          // +0x48
    float m_fillYaw;                                                        // +0x4c
    EnvironmentLight *m_bounceLight;                                        // +0x50
    float m_bounceYaw;                                                      // +0x54
    bool m_fogEnabled;                                                      // +0x58
    VectorArgb m_fogColor;                                                  // +0x5c
    float m_fogDensity;                                                     // +0x6c
    bool m_paused;                                                          // +0x70
    float m_currentTime;                                                    // +0x74
    float m_cycleTime;                                                      // +0x78
    float m_timeRatio;                                                      // +0x7c
    float m_normalizedTimeRatio;                                            // +0x80
    int m_currentColorIndex;                                                // +0x84
    PackedRgb m_clearColor;                                                 // +0x88
    int m_hour;                                                             // +0x8c
    int m_minute;                                                           // +0x90
    const Shader *m_terrainCloudShader;                                     // +0x94
    CelestialObject *m_sun;                                                 // +0x98
    CelestialObject *m_supplementalSun;                                     // +0x9c
    CelestialObject *m_moon;                                                // +0xa0
    CelestialObject *m_supplementalMoon;                                    // +0xa4
    float m_currentSkyAlpha;                                                // +0xa8
    std::vector<CelestialObject *> m_celestialObjects;                      // +0xac (ObjectList)
    const void *m_currentInteriorEnvironmentBlock;                          // +0xb0
    const void *m_previousInteriorEnvironmentBlock;                         // +0xb4
    Texture *m_skyEnvironmentMap;                                           // +0xb8
    Texture *m_clearColorTexture;                                           // +0xbc
};

#endif
