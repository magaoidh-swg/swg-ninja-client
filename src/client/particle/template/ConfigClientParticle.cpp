// ConfigClientParticle.cpp -- see ConfigClientParticle.h.
#include "ConfigClientParticle.h"
#include "ConfigFile.h"

namespace
{
    const float kMinLodLowerBound = 0.0f;
    const float kMinLodUpperBound = 4096.0f;
    const float kMaxLodLowerBound = 10.0f;
    const float kMaxLodUpperBound = 4096.0f;
    const float kMinLodDefault = 20.0f;
    const float kMaxLodDefault = 200.0f;

    int   s_maxQuadParticles = 2048;
    int   s_maxMeshParticles = 512;
    int   s_maxParticleAttachments = 1024;
    float s_swooshCullDistance = 256.0f;
    float s_minGlobalLodDistance = kMinLodDefault;
    float s_maxGlobalLodDistance = kMaxLodDefault;
    ConfigClientParticle::SetParticlesEnabledFunction s_setParticlesEnabled = nullptr;

    // clamp(0, value, limit) written the way the original compares: below zero -> 0, within the limit -> value, else the limit stays
    int clampToLimit(int value, int limit)
    {
        if (value < 0)
            return 0;
        if (value <= limit)
            return value;
        return limit;
    }
}

void ConfigClientParticle::setParticlesEnabledHook(SetParticlesEnabledFunction hook) { s_setParticlesEnabled = hook; }

void ConfigClientParticle::install(const ConfigFile *config)
{
    bool disable = false;
    int quad = s_maxQuadParticles;
    int mesh = s_maxMeshParticles;
    int attachments = s_maxParticleAttachments;
    float minLod = kMinLodDefault;
    float maxLod = kMaxLodDefault;
    float swoosh = s_swooshCullDistance;
    if (config)
    {
        disable = config->getKeyBool("ClientParticle", "disable", 0, false);
        quad = config->getKeyInt("ClientParticle", "maxQuadParticles", 0, s_maxQuadParticles);
        mesh = config->getKeyInt("ClientParticle", "maxMeshParticles", 0, s_maxMeshParticles);
        attachments = config->getKeyInt("ClientParticle", "maxParticleAttachments", 0, s_maxParticleAttachments);
        minLod = config->getKeyFloat("ClientParticle", "minGlobalLodDistance", 0, kMinLodDefault);
        maxLod = config->getKeyFloat("ClientParticle", "maxGlobalLodDistance", 0, kMaxLodDefault);
        swoosh = config->getKeyFloat("ClientParticle", "swooshCullDistance", 0, s_swooshCullDistance);
    }

    if (s_setParticlesEnabled)
        s_setParticlesEnabled(!disable);
    s_maxQuadParticles = clampToLimit(quad, s_maxQuadParticles);
    s_maxMeshParticles = clampToLimit(mesh, s_maxMeshParticles);
    s_maxParticleAttachments = clampToLimit(attachments, s_maxParticleAttachments);
    setMinGlobalLodDistance(minLod);
    setMaxGlobalLodDistance(maxLod);
    s_swooshCullDistance = swoosh;
}

int ConfigClientParticle::getMaxQuadParticles() { return s_maxQuadParticles; }
int ConfigClientParticle::getMaxMeshParticles() { return s_maxMeshParticles; }
int ConfigClientParticle::getMaxParticleAttachments() { return s_maxParticleAttachments; }

void ConfigClientParticle::setMinGlobalLodDistance(float distance)
{
    float min;
    if (kMinLodLowerBound <= distance)
        min = (distance <= kMinLodUpperBound) ? distance : kMinLodUpperBound;
    else
        min = kMinLodLowerBound;
    s_minGlobalLodDistance = min;
    if (s_maxGlobalLodDistance < s_minGlobalLodDistance)
    {
        const float oldMax = s_maxGlobalLodDistance;
        s_maxGlobalLodDistance = s_minGlobalLodDistance;
        s_minGlobalLodDistance = oldMax;
    }
}

float ConfigClientParticle::getMinGlobalLodDistance() { return s_minGlobalLodDistance; }

void ConfigClientParticle::setMaxGlobalLodDistance(float distance)
{
    float max;
    if (kMaxLodLowerBound <= distance)
        max = (distance <= kMaxLodUpperBound) ? distance : kMaxLodUpperBound;
    else
        max = kMaxLodLowerBound;
    s_maxGlobalLodDistance = max;
    if (s_maxGlobalLodDistance < s_minGlobalLodDistance)
    {
        const float newMin = s_maxGlobalLodDistance;
        s_maxGlobalLodDistance = s_minGlobalLodDistance;
        s_minGlobalLodDistance = newMin;
    }
}

float ConfigClientParticle::getMaxGlobalLodDistance() { return s_maxGlobalLodDistance; }
float ConfigClientParticle::getSwooshCullDistance() { return s_swooshCullDistance; }

void ConfigClientParticle::resetForTest()
{
    s_maxQuadParticles = 2048;
    s_maxMeshParticles = 512;
    s_maxParticleAttachments = 1024;
    s_swooshCullDistance = 256.0f;
    s_minGlobalLodDistance = kMinLodDefault;
    s_maxGlobalLodDistance = kMaxLodDefault;
    s_setParticlesEnabled = nullptr;
}
