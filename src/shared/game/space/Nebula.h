// Nebula.h -- one nebula of a space scene: a sphere with the colour / sound / lightning / damage parameters read from the scene's nebula
// data table (datatables/space/nebula/<scene>.iff).
//
#ifndef SWG_SHARED_GAME_SPACE_NEBULA_H
#define SWG_SHARED_GAME_SPACE_NEBULA_H

#include "Colors.h"
#include "Sphere.h"
#include "SpatialSubdivisionHandle.h"
#include "Vector.h"

#include <string>

class Nebula
{
public:
    static const int ms_numStyleWeightings = 16;

    Nebula(int id, const std::string &name);
    ~Nebula();

    void setColor(const VectorArgb &colorFacing, const VectorArgb &colorRampFacing, const VectorArgb &colorOriented, const VectorArgb &colorRampOriented);
    void setExtent(const Vector &pos_w, float radius);
    void setDensity(float density);
    void setShipEffects(float effectReactor, float effectEngine, float effectShields);
    void setLightningEffects(float lightningFrequency, float lightningDurationMax, const std::string &lightningAppearance, const VectorArgb &colorLightning,
                             const VectorArgb &colorRampLightning, const std::string &lightningSound, const std::string &lightningSoundLoop,
                             const std::string &lightningClientEffectHitClient, const std::string &lightningClientEffectHitServer);
    void setLightningDamage(float lightningDamageMin, float lightningDamageMax);
    void setEnvironmentalDamage(float environmentalDamageFrequency, float environmentalDamage, const std::string &environmentalDamageClientEffect);
    void setAmbientSound(const std::string &ambientSound, float ambientSoundVolume);
    void setCameraJitterAngle(float cameraJitterAngle);
    void setShaderInfo(int shaderIndex, const float *styleWeightings, float facingPercent);

    const Sphere &getSphere() const { return m_sphere; }
    float getDensity() const { return m_density; }
    const VectorArgb &getColor() const { return m_colorFacing; }
    const VectorArgb &getColorFacing() const { return m_colorFacing; }
    const VectorArgb &getColorOriented() const { return m_colorOriented; }
    const VectorArgb &getColorRampFacing() const { return m_colorRampFacing; }
    const VectorArgb &getColorRampOriented() const { return m_colorRampOriented; }
    float getFacingPercent() const { return m_facingPercent; }
    int getId() const { return m_id; }
    const std::string &getAmbientSound() const { return m_ambientSound; }
    float getAmbientSoundVolume() const { return m_ambientSoundVolume; }
    const std::string &getLightningAppearance() const { return m_lightningAppearance; }
    const VectorArgb &getLightningColor() const { return m_lightningColor; }
    const VectorArgb &getLightningColorRamp() const { return m_lightningColorRamp; }
    const std::string &getLightningSound() const { return m_lightningSound; }
    const std::string &getLightningSoundLoop() const { return m_lightningSoundLoop; }
    const std::string &getLightningClientEffectHitClient() const { return m_lightningClientEffectHitClient; }
    const std::string &getLightningClientEffectHitServer() const { return m_lightningClientEffectHitServer; }
    float getLightningFrequency() const { return m_lightningFrequency; }
    float getLightningDamageMin() const { return m_lightningDamageMin; }
    float getLightningDamageMax() const { return m_lightningDamageMax; }
    float getLightningDurationMax() const { return m_lightningDurationMax; }
    float getEffectEngine() const { return m_effectEngine; }
    float getEffectReactor() const { return m_effectReactor; }
    float getEffectShields() const { return m_effectShields; }
    float getCameraJitterAngle() const { return m_cameraJitterAngle; }
    float getEnvironmentalDamageFrequency() const { return m_environmentalDamageFrequency; }
    float getEnvironmentalDamage() const { return m_environmentalDamage; }
    const std::string &getEnvironmentalDamageClientEffect() const { return m_environmentalDamageClientEffect; }
    int getShaderIndex() const { return m_shaderIndex; }
    const std::string &getName() const { return m_name; }
    const float *getStyleWeightings() const { return m_styleWeightings; }

    SpatialSubdivisionHandle *getSpatialSubdivisionHandle() const { return m_spatialSubdivisionHandle; }
    void setSpatialSubdivisionHandle(SpatialSubdivisionHandle *handle) const { m_spatialSubdivisionHandle = handle; }

private:
    Nebula &operator=(const Nebula &);
    Nebula(const Nebula &);

    int m_id;
    std::string m_name;
    Sphere m_sphere;
    float m_density;
    VectorArgb m_colorFacing;
    VectorArgb m_colorOriented;
    VectorArgb m_colorRampFacing;
    VectorArgb m_colorRampOriented;
    float m_facingPercent;
    std::string m_ambientSound;
    float m_ambientSoundVolume;
    float m_effectReactor;
    float m_effectEngine;
    float m_effectShields;
    float m_lightningFrequency;
    float m_lightningDamageMin;
    float m_lightningDamageMax;
    float m_lightningDurationMax;
    std::string m_lightningAppearance;
    VectorArgb m_lightningColor;
    VectorArgb m_lightningColorRamp;
    std::string m_lightningSound;
    std::string m_lightningSoundLoop;
    std::string m_lightningClientEffectHitClient;
    std::string m_lightningClientEffectHitServer;
    float m_environmentalDamageFrequency;
    float m_environmentalDamage;
    std::string m_environmentalDamageClientEffect;
    float m_cameraJitterAngle;
    int m_shaderIndex;
    float m_styleWeightings[ms_numStyleWeightings];
    mutable SpatialSubdivisionHandle *m_spatialSubdivisionHandle;
};

#endif
