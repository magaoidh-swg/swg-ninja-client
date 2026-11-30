// Particle.cpp -- Particle / ParticleQuad / ParticleMesh.  See Particle.h, ParticleQuad.h and ParticleMesh.h.
#include "Particle.h"

#include "ConfigClientParticle.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "ParticleMesh.h"
#include "ParticleQuad.h"
#include "Ftol.h"

#include <algorithm>

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Particle

// Every member the constructor does not write explicitly is default-constructed like the original (iterators).
Particle::Particle()
: m_age(0.0f)
, m_distanceZ(0.0f)
, m_velocity(Vector::zero)
, m_iterAlpha()
, m_iterColor()
, m_iterSpeedScale()
, m_iterParticleRelativeRotationX()
, m_iterParticleRelativeRotationY()
, m_iterParticleRelativeRotationZ()
, m_lifeTime(1.0f)
, m_position(Vector::zero)
, m_positionPrevious(Vector::zero)
, m_weight(0.0f)
, m_particleAttachment()
, m_agePercent(0.0f)
{
}

Particle::~Particle()
{
    if (m_particleAttachment.getPointer())
    {
        if (m_particleAttachment->getKillWhenParticleDies())
            m_particleAttachment->kill();                   // vtable slot 6 -> ParticleAttachment::kill
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ParticleQuad

namespace
{
    MemoryBlockManager *s_quadManager = nullptr;
    int s_maxQuadParticles = 0;
    int s_maxPriorityQuadParticles = 0;
    MemoryBlockManager *s_meshManager = nullptr;

    // (x + ((x >> 31) & 0x1ff)) >> 9: the signed divide by 512 of the original
    int signedDivide512(int x) { return (x + ((x >> 31) & 0x1ff)) >> 9; }
}

ParticleQuad::ParticleQuad()
: Particle()
, m_upVector(Vector::unitY)
, m_sideVector(Vector::unitX)
, m_initialRotation(0.0f)
, m_iterLength()
, m_iterRotation()
, m_iterWidth()
{
}

ParticleQuad::~ParticleQuad() {}

void ParticleQuad::install()
{
    s_maxQuadParticles = ConfigClientParticle::getMaxQuadParticles();
    s_maxPriorityQuadParticles = SharedMath::ftolLow32(static_cast<double>(static_cast<float>(s_maxQuadParticles) * 2.0f));
    const int elementSize = static_cast<int>(std::max<size_t>(sizeof(ParticleQuad), 0xa8));
    s_quadManager = new MemoryBlockManager("ParticleQuad::install() m_memoryBlockManager", false, elementSize, 0x200, 1, signedDivide512(s_maxPriorityQuadParticles));
    ExitChain::add(&ParticleQuad::remove, "ParticleQuad::remove()");
}

void ParticleQuad::remove()
{
    delete s_quadManager;
    s_quadManager = nullptr;
}

void *ParticleQuad::operator new(size_t) { return s_quadManager->allocate(false); }
void ParticleQuad::operator delete(void *pointer) { s_quadManager->free(pointer); }

int ParticleQuad::getGlobalCount() { return s_quadManager ? s_quadManager->getAllocatedCount() : 0; }

bool ParticleQuad::isParticlePoolFull(bool priority)
{
    if (s_quadManager->isFull())
        return true;
    if (!priority)
        return s_maxQuadParticles <= getGlobalCount();
    return s_maxPriorityQuadParticles <= getGlobalCount();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ParticleMesh

ParticleMesh::ParticleMesh()
: Particle()
, m_iterScale()
, m_iterRotationX()
, m_iterRotationY()
, m_iterRotationZ()
, m_rotationInitial(Vector::zero)
, m_object()
{
}

ParticleMesh::~ParticleMesh()
{
    // the mesh object is owned by the particle: vtable slot 0 with flag 1 (deleting destructor), the watcher then reads null
    delete m_object.getPointer();
}

void ParticleMesh::install()
{
    const int elementSize = static_cast<int>(std::max<size_t>(sizeof(ParticleMesh), 0xa8));
    s_meshManager = new MemoryBlockManager("ParticleMesh::install() m_memoryBlockManager", false, elementSize, 0x200, 1,
                                           signedDivide512(ConfigClientParticle::getMaxMeshParticles()));
    ExitChain::add(&ParticleMesh::remove, "ParticleMesh::remove()");
}

void ParticleMesh::remove()
{
    delete s_meshManager;
    s_meshManager = nullptr;
}

void *ParticleMesh::operator new(size_t) { return s_meshManager->allocate(false); }
void ParticleMesh::operator delete(void *pointer) { s_meshManager->free(pointer); }

bool ParticleMesh::isParticlePoolFull() { return s_meshManager->isFull(); }

int ParticleMesh::getGlobalCount() { return s_meshManager ? s_meshManager->getAllocatedCount() : 0; }
