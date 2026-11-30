// ParticleManager.cpp -- see ParticleManager.h.
#include "ParticleManager.h"

#include "DebugFlags.h"
#include "ExitChain.h"

namespace
{
    bool s_installed = false;
    bool s_particlesEnabled = true;
    bool s_texturingEnabled = true;
    bool s_debugAxisEnabled = false;
    bool s_debugExtentsEnabled = false;
    bool s_debugParticleOrientationEnabled = false;
    bool s_debugVelocityEnabled = false;
    bool s_debugWorldTextEnabled = false;
    bool s_debugFlockingCageEnabled = false;
    bool s_debugShowSwooshQuadsEnabled = false;
    bool s_skipDrawForTesting = false;         // reconstruction-only flag (no counterpart in the original) "ClientParticle/skipDrawForTesting" (simulate and submit, but do not issue the draw call)

    const char *const cms_section = "ClientParticle";
}

void ParticleManager::install()
{
    DebugFlags::registerFlag(s_particlesEnabled, cms_section, "particlesEnabled");
    DebugFlags::registerFlag(s_texturingEnabled, cms_section, "texturingEnabled");
    DebugFlags::registerFlag(s_debugAxisEnabled, cms_section, "debugAxisEnabled");
    DebugFlags::registerFlag(s_debugExtentsEnabled, cms_section, "debugExtentsEnabled");
    DebugFlags::registerFlag(s_debugParticleOrientationEnabled, cms_section, "debugParticleOrientationEnabled");
    DebugFlags::registerFlag(s_debugVelocityEnabled, cms_section, "debugVelocityEnabled");
    DebugFlags::registerFlag(s_debugWorldTextEnabled, cms_section, "debugWorldTextEnabled");
    DebugFlags::registerFlag(s_skipDrawForTesting, cms_section, "skipDrawForTesting");   // no original counterpart
    ExitChain::add(&ParticleManager::remove, "ParticleManagerNamespace::remove");
    s_installed = true;
}

// the ExitChain entry: unregisters the seven flags
void ParticleManager::remove()
{
    DebugFlags::unregisterFlag(s_particlesEnabled);
    DebugFlags::unregisterFlag(s_texturingEnabled);
    DebugFlags::unregisterFlag(s_debugAxisEnabled);
    DebugFlags::unregisterFlag(s_debugExtentsEnabled);
    DebugFlags::unregisterFlag(s_debugParticleOrientationEnabled);
    DebugFlags::unregisterFlag(s_debugVelocityEnabled);
    DebugFlags::unregisterFlag(s_debugWorldTextEnabled);
    DebugFlags::unregisterFlag(s_skipDrawForTesting);
    s_installed = false;
}

bool ParticleManager::isInstalled() { return s_installed; }

void ParticleManager::setParticlesEnabled(bool enabled) { s_particlesEnabled = enabled; }
bool ParticleManager::isParticlesEnabled() { return s_particlesEnabled; }
void ParticleManager::setTexturingEnabled(bool enabled) { s_texturingEnabled = enabled; }
bool ParticleManager::isTexturingEnabled() { return s_texturingEnabled; }
void ParticleManager::setDebugAxisEnabled(bool enabled) { s_debugAxisEnabled = enabled; }
bool ParticleManager::isDebugAxisEnabled() { return s_debugAxisEnabled; }
void ParticleManager::setDebugParticleOrientationEnabled(bool enabled) { s_debugParticleOrientationEnabled = enabled; }
bool ParticleManager::isDebugParticleOrientationEnabled() { return s_debugParticleOrientationEnabled; }
void ParticleManager::setDebugVelocityEnabled(bool enabled) { s_debugVelocityEnabled = enabled; }
bool ParticleManager::isDebugVelocityEnabled() { return s_debugVelocityEnabled; }
void ParticleManager::setDebugExtentsEnabled(bool enabled) { s_debugExtentsEnabled = enabled; }
bool ParticleManager::isDebugExtentsEnabled() { return s_debugExtentsEnabled; }
void ParticleManager::setDebugWorldTextEnabled(bool enabled) { s_debugWorldTextEnabled = enabled; }
bool ParticleManager::isDebugWorldTextEnabled() { return s_debugWorldTextEnabled; }
void ParticleManager::setDebugFlockingCageEnabled(bool enabled) { s_debugFlockingCageEnabled = enabled; }
bool ParticleManager::isDebugFlockingCageEnabled() { return s_debugFlockingCageEnabled; }
void ParticleManager::setDebugShowSwooshQuadsEnabled(bool enabled) { s_debugShowSwooshQuadsEnabled = enabled; }
bool ParticleManager::isDebugShowSwooshQuadsEnabled() { return s_debugShowSwooshQuadsEnabled; }

namespace
{
    ParticleManager::DrawStatistics s_drawStatistics = { 0, 0, 0, 0 };
    std::vector<ParticleManager::EffectInfo> s_recentEffects;
}
const ParticleManager::DrawStatistics &ParticleManager::getDrawStatistics() { return s_drawStatistics; }
void ParticleManager::noteEmitterPrimitiveSubmitted() { ++s_drawStatistics.emitterPrimitivesSubmitted; }
void ParticleManager::noteEmitterPrimitiveDrawn() { ++s_drawStatistics.emitterPrimitivesDrawn; }
void ParticleManager::noteParticlesDrawn(int count) { s_drawStatistics.particlesDrawn += count; }
void ParticleManager::noteEffectRendered() { ++s_drawStatistics.effectsRendered; }
void ParticleManager::setSkipDrawForTesting(bool skip) { s_skipDrawForTesting = skip; }
bool ParticleManager::isSkipDrawForTesting() { return s_skipDrawForTesting; }
void ParticleManager::noteEffect(const char *name, float x, float y, float z, int particles)
{
    if (s_recentEffects.size() >= 64)
        return;
    EffectInfo info;
    info.name = name ? name : "";
    info.x = x;
    info.y = y;
    info.z = z;
    info.particles = particles;
    s_recentEffects.push_back(info);
}
void ParticleManager::clearRecentEffects() { s_recentEffects.clear(); }
const std::vector<ParticleManager::EffectInfo> &ParticleManager::getRecentEffects() { return s_recentEffects; }
