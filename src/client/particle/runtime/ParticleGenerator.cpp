// ParticleGenerator.cpp -- see ParticleGenerator.h.
#include "ParticleGenerator.h"

ParticleGenerator::ParticleGenerator(const ParticleEffectAppearance *parentParticleEffectAppearance)
: m_extent_w()
, m_parentParticleEffectAppearance(parentParticleEffectAppearance)
{
}

ParticleGenerator::~ParticleGenerator() {}

const ParticleEffectAppearance &ParticleGenerator::getParentParticleEffectAppearance() const { return *m_parentParticleEffectAppearance; }
