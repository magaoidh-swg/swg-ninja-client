// ParticleTiming.cpp -- see ParticleTiming.h.
#include "ParticleTiming.h"
#include "Iff.h"
#include "ParticleIff.h"
#include "Random.h"
#include "X87Precision.h"

namespace
{
    const Tag TAG_PTIM = TAG_STR("PTIM");
    const double kOneOverRandMax = 4.656612873077393e-10;   // 2^-31 (float constant)

    // a random value in the range: ((max - min) * r) * 2^-31 + min on the x87 stack
    inline float randomRange(float min, float max)
    {
        const X87::Rounder rnd;   // every x87 operation is rounded to the precision control (24 bits in the retail client): X87Precision.h
        const double r = static_cast<double>(Random::random());
        return static_cast<float>(rnd(rnd(rnd(r * rnd(static_cast<double>(max) - static_cast<double>(min))) * kOneOverRandMax) + static_cast<double>(min)));
    }
}

ParticleTiming::ParticleTiming()
    : m_startDelayMin(0.0f), m_startDelayMax(0.0f), m_loopDelayMin(0.0f), m_loopDelayMax(0.0f), m_loopCountMin(-1), m_loopCountMax(-1)
{
}

void ParticleTiming::reset()
{
    m_startDelayMin = 0.0f;
    m_startDelayMax = 0.0f;
    m_loopDelayMin = 0.0f;
    m_loopDelayMax = 0.0f;
    m_loopCountMin = -1;
    m_loopCountMax = -1;
}

void ParticleTiming::setStartDelay(float min, float max)
{
    m_startDelayMin = min;
    m_startDelayMax = max;
}

void ParticleTiming::setLoopDelay(float min, float max)
{
    m_loopDelayMin = min;
    m_loopDelayMax = max;
}

void ParticleTiming::setLoopCount(int min, int max)
{
    m_loopCountMin = min;
    m_loopCountMax = max;
}

float ParticleTiming::getRandomStartDelay() const { return randomRange(m_startDelayMin, m_startDelayMax); }

float ParticleTiming::getRandomLoopDelay() const { return randomRange(m_loopDelayMin, m_loopDelayMax); }

// random % ((max - min) + 1) + min with the signed idiv of the original
int ParticleTiming::getRandomLoopCount() const
{
    const int r = Random::random();
    return r % ((m_loopCountMax - m_loopCountMin) + 1) + m_loopCountMin;
}

// an unknown version or a missing FORM PTIM resets the timing (no Fatal in this client)
bool ParticleTiming::load(Iff &iff)
{
    bool result = true;
    if (!iff.enterForm(TAG_PTIM))
    {
        reset();
        return false;
    }
    const Tag version = iff.getCurrentName();
    if (version == ParticleIff::tag0000())
        load_0000(iff);
    else if (version == ParticleIff::tag0001())
        load_0001(iff);
    else
        result = false;
    ParticleIff::exitForm(iff);
    if (!result)
        reset();
    return result;
}

void ParticleTiming::load_0000(Iff &iff)
{
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleTiming::load_0000");
    m_startDelayMin = iff.read_float();
    m_startDelayMax = iff.read_float();
    m_loopDelayMin = iff.read_float();
    m_loopDelayMax = iff.read_float();
    m_loopCountMin = iff.read_int32();
    m_loopCountMax = iff.read_int32();
    ParticleIff::exitChunk(iff);
    // there was a bug in the data of this version: a negative minimum means "loop forever"
    if (m_loopCountMin < 0)
        m_loopCountMax = -1;
}

void ParticleTiming::load_0001(Iff &iff)
{
    ParticleIff::requireChunk(iff, ParticleIff::tag0001(), "ParticleTiming::load_0001");
    m_startDelayMin = iff.read_float();
    m_startDelayMax = iff.read_float();
    m_loopDelayMin = iff.read_float();
    m_loopDelayMax = iff.read_float();
    m_loopCountMin = iff.read_int32();
    m_loopCountMax = iff.read_int32();
    ParticleIff::exitChunk(iff);
}

void ParticleTiming::write(ParticleIff::Writer &writer) const
{
    writer.insertForm(TAG_PTIM);
    writer.insertChunk(ParticleIff::tag0001());
    writer.insertChunkData(m_startDelayMin);
    writer.insertChunkData(m_startDelayMax);
    writer.insertChunkData(m_loopDelayMin);
    writer.insertChunkData(m_loopDelayMax);
    writer.insertChunkData(static_cast<int32_t>(m_loopCountMin));
    writer.insertChunkData(static_cast<int32_t>(m_loopCountMax));
    writer.exitChunk();
    writer.exitForm();
}
