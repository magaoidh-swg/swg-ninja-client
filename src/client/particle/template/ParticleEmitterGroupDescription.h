// ParticleEmitterGroupDescription.h -- a timed group of emitters inside a particle effect.
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEMITTERGROUPDESCRIPTION_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEMITTERGROUPDESCRIPTION_H

#include "ParticleEmitterDescription.h"
#include "ParticleTiming.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
namespace ParticleIff { class Writer; }

class ParticleEmitterGroupDescription
{
public:
    typedef std::vector<ParticleEmitterDescription> ParticleEmitterDescriptions;

    ParticleEmitterGroupDescription();
    ParticleEmitterGroupDescription(const ParticleEmitterGroupDescription &rhs);
    ~ParticleEmitterGroupDescription();
    ParticleEmitterGroupDescription &operator=(const ParticleEmitterGroupDescription &rhs);

    void load(Iff &iff);
    void write(ParticleIff::Writer &writer) const;
    void initializeDefault();

    void setParticleEmitterDescriptions(ParticleEmitterDescriptions &descriptions);
    void setTiming(const ParticleTiming &timing) { m_timing = timing; }
    const ParticleEmitterDescriptions &getParticleEmitterDescriptions() const { return *m_particleEmitterDescriptions; }
    ParticleEmitterDescriptions &getParticleEmitterDescriptions() { return *m_particleEmitterDescriptions; }
    const ParticleTiming &getTiming() const { return m_timing; }
    void clearParticleEmitterDescriptions();
    bool isInfiniteLooping() const;

    static int getGlobalCount();

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    ParticleEmitterDescriptions *m_particleEmitterDescriptions;   // +0
    ParticleTiming               m_timing;                        // +4
};

SWG_ORIGINAL_LAYOUT(sizeof(ParticleEmitterGroupDescription) == 0x1c, "ParticleEmitterGroupDescription is 0x1c bytes in the original");

#endif
