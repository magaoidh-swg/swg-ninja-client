// ParticleMesh.h -- a particle drawn as a mesh object.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEMESH_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEMESH_H

#include "MemoryBlockManagedObject.h"
#include "Particle.h"

class ParticleMesh : public Particle
{
    friend class ParticleEmitter;
    friend struct ParticleTestAccess;

public:
    static void install();
    static void remove();
    static bool isParticlePoolFull();
    static int  getGlobalCount();
    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    ParticleMesh();
    virtual ~ParticleMesh();

    MemoryBlockManagedObject *getObject() const { return m_object.getPointer(); }
    const Vector &getRotationInitial() const { return m_rotationInitial; }

protected:
    WaveFormControlPointIter            m_iterScale;          // +0x74
    WaveFormControlPointIter            m_iterRotationX;      // +0x7c
    WaveFormControlPointIter            m_iterRotationY;      // +0x84
    WaveFormControlPointIter            m_iterRotationZ;      // +0x8c
    Vector                              m_rotationInitial;    // +0x94
    Watcher<MemoryBlockManagedObject>   m_object;             // +0xa0
};

#if defined(_M_IX86) && defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL == 0
static_assert(sizeof(ParticleMesh) == 0xa8, "ParticleMesh is 0xa8 bytes (memory block element size)");
#endif

#endif
