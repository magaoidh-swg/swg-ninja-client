// Particle.h -- one live particle (base of ParticleQuad / ParticleMesh).  The emitter owns the particles and modifies the members directly.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLE_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLE_H

#include "ColorRamp.h"
#include "ParticleAttachment.h"
#include "Vector.h"
#include "WaveForm.h"
#include "Watcher.h"

#include <cstddef>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ParticleEmitter;

class Particle
{
    friend class ParticleEmitter;
    friend struct ParticleTestAccess;

public:
    Particle();
    virtual ~Particle();

    void kill() { m_age = m_lifeTime; }
    bool isAlive() const { return m_age < m_lifeTime; }
    float getAgePercent() const { return m_agePercent; }
    void calculateAgePercent() { m_agePercent = m_age / m_lifeTime; }

    // read access for tests and for the renderer (the emitter writes these directly in the original)
    float getAge() const { return m_age; }
    float getLifeTime() const { return m_lifeTime; }
    float getDistanceZ() const { return m_distanceZ; }
    const Vector &getVelocity() const { return m_velocity; }
    const Vector &getPosition() const { return m_position; }
    const Vector &getPositionPrevious() const { return m_positionPrevious; }
    float getWeight() const { return m_weight; }
    ParticleAttachment *getParticleAttachment() const { return m_particleAttachment.getPointer(); }

protected:
    float                       m_age;                               // +4
    float                       m_distanceZ;                         // +8
    Vector                      m_velocity;                          // +0xc
    WaveFormControlPointIter    m_iterAlpha;                         // +0x18
    ColorRampControlPointIter   m_iterColor;                         // +0x20
    WaveFormControlPointIter    m_iterSpeedScale;                    // +0x28
    WaveFormControlPointIter    m_iterParticleRelativeRotationX;     // +0x30
    WaveFormControlPointIter    m_iterParticleRelativeRotationY;     // +0x38
    WaveFormControlPointIter    m_iterParticleRelativeRotationZ;     // +0x40
    float                       m_lifeTime;                          // +0x48
    Vector                      m_position;                          // +0x4c
    Vector                      m_positionPrevious;                  // +0x58
    float                       m_weight;                            // +0x64
    Watcher<ParticleAttachment> m_particleAttachment;                // +0x68
    float                       m_agePercent;                        // +0x70

private:
    Particle(const Particle &);
    Particle &operator=(const Particle &);
};

#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL == 0
SWG_ORIGINAL_LAYOUT(sizeof(Particle) == 0x74, "Particle is 0x74 bytes (constructor)");
#endif

#endif
