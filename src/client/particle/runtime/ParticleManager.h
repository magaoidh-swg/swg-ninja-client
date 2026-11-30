// ParticleManager.h -- the global switches of the particle system (ClientParticle debug flags).
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEMANAGER_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEMANAGER_H

#include <string>
#include <vector>

class ParticleManager
{
public:
    static void install();
    static void remove();

    static void setParticlesEnabled(bool enabled);
    static bool isParticlesEnabled();
    static void setTexturingEnabled(bool enabled);
    static bool isTexturingEnabled();
    static void setDebugAxisEnabled(bool enabled);
    static bool isDebugAxisEnabled();
    static void setDebugParticleOrientationEnabled(bool enabled);
    static bool isDebugParticleOrientationEnabled();
    static void setDebugVelocityEnabled(bool enabled);
    static bool isDebugVelocityEnabled();
    static void setDebugExtentsEnabled(bool enabled);
    static bool isDebugExtentsEnabled();
    static void setDebugWorldTextEnabled(bool enabled);
    static bool isDebugWorldTextEnabled();
    static void setDebugFlockingCageEnabled(bool enabled);
    static bool isDebugFlockingCageEnabled();
    static void setDebugShowSwooshQuadsEnabled(bool enabled);
    static bool isDebugShowSwooshQuadsEnabled();

    static bool isInstalled();

    // test support (no original counterpart): the frame statistics of the draw path, cumulative since the process start
    struct DrawStatistics
    {
        int emitterPrimitivesSubmitted;   // ParticleEmitter::addToCameraScene -> ShaderPrimitiveSorter::add
        int emitterPrimitivesDrawn;       // LocalShaderPrimitive::draw with alive particles
        int particlesDrawn;               // the alive particles of the emitters whose LocalShaderPrimitive::draw ran (ParticleEmitter::getParticleCount)
        int effectsRendered;              // ParticleEffectAppearance::render calls that submitted
    };
    static const DrawStatistics &getDrawStatistics();
    static void setSkipDrawForTesting(bool skip);
    static bool isSkipDrawForTesting();                            // debug flag ClientParticle/skipDrawForTesting: the emitter primitives are submitted but not drawn
    static void noteEmitterPrimitiveSubmitted();
    static void noteEmitterPrimitiveDrawn();
    static void noteParticlesDrawn(int count);
    static void noteEffectRendered();
    // the effects submitted since clearRecentEffects (at most 64): the template name, the world position of the owner and the particles alive
    struct EffectInfo
    {
        std::string name;
        float x, y, z;
        int particles;
    };
    static void noteEffect(const char *name, float x, float y, float z, int particles);
    static void clearRecentEffects();
    static const std::vector<EffectInfo> &getRecentEffects();

private:
    ParticleManager();
};

#endif
