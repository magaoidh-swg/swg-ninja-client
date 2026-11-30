// ParticleEffectDescription.h -- the whole content of a .prt particle effect file: name, timing, playback rates, scale and the emitter groups.
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEFFECTDESCRIPTION_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEFFECTDESCRIPTION_H

#include "ParticleEmitterGroupDescription.h"
#include "ParticleTiming.h"

#include <string>
#include <vector>

class Iff;
namespace ParticleIff { class Writer; }

class ParticleEffectDescription
{
public:
    typedef std::vector<ParticleEmitterGroupDescription> ParticleEmitterGroupDescriptions;

    ParticleEffectDescription();
    ParticleEffectDescription(const ParticleEffectDescription &rhs);
    ~ParticleEffectDescription();
    ParticleEffectDescription &operator=(const ParticleEffectDescription &rhs);

    // The original takes the file name from the Iff object (m_name = iff.getFileName or ""); the reconstructed Iff has none.
    void load(Iff &iff, const char *fileName);
    void write(ParticleIff::Writer &writer) const;
    void initializeDefault();

    void setName(const char *name);
    void setParticleEmitterGroupDescriptions(ParticleEmitterGroupDescriptions &groups);
    void setParticleTiming(const ParticleTiming &timing) { m_timing = timing; }
    const std::string &getName() const { return m_name; }
    const ParticleEmitterGroupDescriptions &getParticleEmitterGroupDescriptions() const { return *m_particleEmitterGroupDescriptions; }
    const ParticleTiming &getParticleTiming() const { return m_timing; }
    void clearParticleEmitterGroupDescriptions();
    bool isInfiniteLooping() const;

    void  setInitialPlayBackRate(float v) { m_initialPlayBackRate = v; }
    float getInitialPlayBackRate() const { return m_initialPlayBackRate; }
    void  setInitialPlayBackRateTime(float v) { m_initialPlayBackRateTime = v; }
    float getInitialPlayBackRateTime() const { return m_initialPlayBackRateTime; }
    void  setPlayBackRate(float v) { m_playBackRate = v; }
    float getPlayBackRate() const { return m_playBackRate; }
    void  setScale(float v) { m_scale = v; }
    float getScale() const { return m_scale; }

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);

    std::string                       m_name;                             // +0
    ParticleTiming                    m_timing;                           // +0xc
    ParticleEmitterGroupDescriptions *m_particleEmitterGroupDescriptions; // +0x24
    float                             m_initialPlayBackRate;              // +0x28
    float                             m_initialPlayBackRateTime;          // +0x2c
    float                             m_playBackRate;                     // +0x30
    float                             m_scale;                            // +0x34
};

// (no sizeof static_assert: the original members are STLport containers; the offsets above are the original layout, read from the stores of the original ctors / loaders; the diff test does not compare these objects)

#endif
