// ParticleQuad.h -- a camera facing / velocity oriented quad particle.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEQUAD_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEQUAD_H

#include "Particle.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ParticleQuad : public Particle
{
    friend class ParticleEmitter;
    friend struct ParticleTestAccess;

public:
    static void install();
    static void remove();
    static bool isParticlePoolFull(bool priority);
    static int  getGlobalCount();
    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    ParticleQuad();
    virtual ~ParticleQuad();

    const Vector &getUpVector() const { return m_upVector; }
    const Vector &getSideVector() const { return m_sideVector; }
    float getInitialRotation() const { return m_initialRotation; }

protected:
    Vector                    m_upVector;           // +0x74
    Vector                    m_sideVector;         // +0x80
    float                     m_initialRotation;    // +0x8c
    WaveFormControlPointIter  m_iterLength;         // +0x90
    WaveFormControlPointIter  m_iterRotation;       // +0x98
    WaveFormControlPointIter  m_iterWidth;          // +0xa0
};

#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL == 0
SWG_ORIGINAL_LAYOUT(sizeof(ParticleQuad) == 0xa8, "ParticleQuad is 0xa8 bytes (memory block element size)");
#endif

#endif
