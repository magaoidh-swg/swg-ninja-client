// ParticleTiming.h -- start delay / loop delay / loop count ranges of an emitter, an emitter group or an effect.
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLETIMING_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLETIMING_H
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
namespace ParticleIff { class Writer; }

class ParticleTiming
{
public:
    ParticleTiming();
    ParticleTiming(const ParticleTiming &rhs) = default;
    ParticleTiming &operator=(const ParticleTiming &rhs) = default;

    void reset();
    void setStartDelay(float min, float max);
    void setLoopDelay(float min, float max);
    void setLoopCount(int min, int max);

    float getStartDelayMin() const { return m_startDelayMin; }
    float getStartDelayMax() const { return m_startDelayMax; }
    float getLoopDelayMin() const { return m_loopDelayMin; }
    float getLoopDelayMax() const { return m_loopDelayMax; }
    int   getLoopCountMin() const { return m_loopCountMin; }
    int   getLoopCountMax() const { return m_loopCountMax; }

    float getRandomStartDelay() const;
    float getRandomLoopDelay() const;
    int   getRandomLoopCount() const;

    bool load(Iff &iff);
    void write(ParticleIff::Writer &writer) const;

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    float m_startDelayMin;   // +0
    float m_startDelayMax;   // +4
    float m_loopDelayMin;    // +8
    float m_loopDelayMax;    // +0xc
    int   m_loopCountMin;    // +0x10
    int   m_loopCountMax;    // +0x14
};

SWG_ORIGINAL_LAYOUT(sizeof(ParticleTiming) == 0x18, "ParticleTiming is 0x18 bytes in the original");

#endif
