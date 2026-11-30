// Nebula.cpp -- see Nebula.h.
#include "Nebula.h"

#include <cstring>

Nebula::Nebula(int id, const std::string &name)
    : m_id(id),
      m_name(name),
      m_sphere(Vector(0.0f, 0.0f, 0.0f), 0.0f),
      m_density(1.0f),
      m_colorFacing(1.0f, 0.0f, 0.0f, 0.0f),
      m_colorOriented(1.0f, 0.0f, 0.0f, 0.0f),
      m_colorRampFacing(1.0f, 0.0f, 0.0f, 0.0f),
      m_colorRampOriented(1.0f, 0.0f, 0.0f, 0.0f),
      m_facingPercent(0.0f),
      m_ambientSound(),
      m_ambientSoundVolume(1.0f),
      m_effectReactor(0.0f),
      m_effectEngine(0.0f),
      m_effectShields(0.0f),
      m_lightningFrequency(0.0f),
      m_lightningDamageMin(0.0f),
      m_lightningDamageMax(0.0f),
      m_lightningDurationMax(0.0f),
      m_lightningAppearance(),
      m_lightningColor(1.0f, 0.0f, 0.0f, 0.0f),
      m_lightningColorRamp(1.0f, 0.0f, 0.0f, 0.0f),
      m_lightningSound(),
      m_lightningSoundLoop(),
      m_lightningClientEffectHitClient(),
      m_lightningClientEffectHitServer(),
      m_environmentalDamageFrequency(0.0f),
      m_environmentalDamage(0.0f),
      m_environmentalDamageClientEffect(),
      m_cameraJitterAngle(0.0f),
      m_shaderIndex(0),
      m_spatialSubdivisionHandle(nullptr)
{
    std::memset(m_styleWeightings, 0, sizeof(m_styleWeightings));
}

Nebula::~Nebula() {}   // destroys the strings

void Nebula::setColor(const VectorArgb &colorFacing, const VectorArgb &colorRampFacing, const VectorArgb &colorOriented, const VectorArgb &colorRampOriented)
{
    m_colorFacing = colorFacing;
    m_colorOriented = colorOriented;
    m_colorRampFacing = colorRampFacing;
    m_colorRampOriented = colorRampOriented;
}

void Nebula::setExtent(const Vector &pos_w, float radius)
{
    m_sphere.set(pos_w, radius);
}

void Nebula::setDensity(float density) { m_density = density; }

void Nebula::setShipEffects(float effectReactor, float effectEngine, float effectShields)
{
    m_effectReactor = effectReactor;
    m_effectEngine = effectEngine;
    m_effectShields = effectShields;
}

void Nebula::setLightningEffects(float lightningFrequency, float lightningDurationMax, const std::string &lightningAppearance, const VectorArgb &colorLightning,
                                 const VectorArgb &colorRampLightning, const std::string &lightningSound, const std::string &lightningSoundLoop,
                                 const std::string &lightningClientEffectHitClient, const std::string &lightningClientEffectHitServer)
{
    m_lightningFrequency = lightningFrequency;
    m_lightningDurationMax = lightningDurationMax;
    if (&lightningAppearance != &m_lightningAppearance)
        m_lightningAppearance = lightningAppearance;
    m_lightningColor = colorLightning;
    m_lightningColorRamp = colorRampLightning;
    if (&lightningSound != &m_lightningSound)
        m_lightningSound = lightningSound;
    if (&lightningSoundLoop != &m_lightningSoundLoop)
        m_lightningSoundLoop = lightningSoundLoop;
    if (&lightningClientEffectHitClient != &m_lightningClientEffectHitClient)
        m_lightningClientEffectHitClient = lightningClientEffectHitClient;
    if (&lightningClientEffectHitServer != &m_lightningClientEffectHitServer)
        m_lightningClientEffectHitServer = lightningClientEffectHitServer;
}

void Nebula::setLightningDamage(float lightningDamageMin, float lightningDamageMax)
{
    m_lightningDamageMin = lightningDamageMin;
    m_lightningDamageMax = lightningDamageMax;
}

void Nebula::setEnvironmentalDamage(float environmentalDamageFrequency, float environmentalDamage, const std::string &environmentalDamageClientEffect)
{
    m_environmentalDamageFrequency = environmentalDamageFrequency;
    m_environmentalDamage = environmentalDamage;
    if (&environmentalDamageClientEffect != &m_environmentalDamageClientEffect)
        m_environmentalDamageClientEffect = environmentalDamageClientEffect;
}

void Nebula::setAmbientSound(const std::string &ambientSound, float ambientSoundVolume)
{
    if (&ambientSound != &m_ambientSound)
        m_ambientSound = ambientSound;
    m_ambientSoundVolume = ambientSoundVolume;
}

void Nebula::setCameraJitterAngle(float cameraJitterAngle) { m_cameraJitterAngle = cameraJitterAngle; }

void Nebula::setShaderInfo(int shaderIndex, const float *styleWeightings, float facingPercent)
{
    m_shaderIndex = shaderIndex;
    for (int i = 0; i < ms_numStyleWeightings; ++i)
        m_styleWeightings[i] = styleWeightings[i];
    m_facingPercent = facingPercent;
}
