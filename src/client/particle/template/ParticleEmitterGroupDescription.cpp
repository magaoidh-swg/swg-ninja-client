// ParticleEmitterGroupDescription.cpp -- see ParticleEmitterGroupDescription.h.
#include "ParticleEmitterGroupDescription.h"
#include "Fatal.h"
#include "Iff.h"
#include "ParticleIff.h"

namespace
{
    const Tag TAG_EMGP = TAG_STR("EMGP");
    int s_globalCount = 0;
}

int ParticleEmitterGroupDescription::getGlobalCount() { return s_globalCount; }

ParticleEmitterGroupDescription::ParticleEmitterGroupDescription()
    : m_particleEmitterDescriptions(nullptr), m_timing()
{
    ++s_globalCount;
    m_particleEmitterDescriptions = new ParticleEmitterDescriptions;
}

ParticleEmitterGroupDescription::ParticleEmitterGroupDescription(const ParticleEmitterGroupDescription &rhs)
    : m_particleEmitterDescriptions(new ParticleEmitterDescriptions), m_timing(rhs.m_timing)
{
    *m_particleEmitterDescriptions = *rhs.m_particleEmitterDescriptions;
}

ParticleEmitterGroupDescription::~ParticleEmitterGroupDescription()
{
    --s_globalCount;
    delete m_particleEmitterDescriptions;
}

ParticleEmitterGroupDescription &ParticleEmitterGroupDescription::operator=(const ParticleEmitterGroupDescription &rhs)
{
    if (this != &rhs)
    {
        if (m_particleEmitterDescriptions != rhs.m_particleEmitterDescriptions)
            *m_particleEmitterDescriptions = *rhs.m_particleEmitterDescriptions;
        m_timing = rhs.m_timing;
    }
    return *this;
}

void ParticleEmitterGroupDescription::initializeDefault()
{
    m_timing.reset();
    m_particleEmitterDescriptions->clear();
    ParticleEmitterDescription emitter;
    emitter.initializeDefault();
    m_particleEmitterDescriptions->push_back(emitter);
}

// clears the current list and takes the elements of the argument
void ParticleEmitterGroupDescription::setParticleEmitterDescriptions(ParticleEmitterDescriptions &descriptions)
{
    m_particleEmitterDescriptions->clear();
    m_particleEmitterDescriptions->swap(descriptions);
}

void ParticleEmitterGroupDescription::clearParticleEmitterDescriptions()
{
    m_particleEmitterDescriptions->clear();
}

bool ParticleEmitterGroupDescription::isInfiniteLooping() const
{
    bool result = (m_timing.getLoopCountMin() == -1);
    if (!result && m_particleEmitterDescriptions)
    {
        for (ParticleEmitterDescriptions::const_iterator i = m_particleEmitterDescriptions->begin(); i != m_particleEmitterDescriptions->end(); ++i)
            if (i->isInfiniteLooping())
                return true;
    }
    return result;
}

void ParticleEmitterGroupDescription::load(Iff &iff)
{
    ParticleIff::requireForm(iff, TAG_EMGP, "ParticleEmitterGroupDescription::load");
    const Tag version = iff.getCurrentName();
    if (version == ParticleIff::tag0000())
        load_0000(iff);
    else if (version == ParticleIff::tag0001())
        load_0001(iff);
    else
        Fatal("ParticleEmitterGroupDescription::load() - Unsupported data version: %s", ParticleIff::tagName(version).c_str());
    ParticleIff::exitForm(iff);
}

void ParticleEmitterGroupDescription::load_0000(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0000(), "ParticleEmitterGroupDescription::load_0000");
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleEmitterGroupDescription::load_0000");
    int count = iff.read_int32();
    ParticleIff::exitChunk(iff);
    for (; count > 0; --count)
    {
        ParticleEmitterDescription emitter;
        emitter.load(iff);
        m_particleEmitterDescriptions->push_back(emitter);
    }
    ParticleIff::exitForm(iff);
}

void ParticleEmitterGroupDescription::load_0001(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0001(), "ParticleEmitterGroupDescription::load_0001");
    m_timing.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleEmitterGroupDescription::load_0001");
    int count = iff.read_int32();
    ParticleIff::exitChunk(iff);
    for (; count > 0; --count)
    {
        ParticleEmitterDescription emitter;
        emitter.load(iff);
        m_particleEmitterDescriptions->push_back(emitter);
    }
    ParticleIff::exitForm(iff);
}

void ParticleEmitterGroupDescription::write(ParticleIff::Writer &writer) const
{
    writer.insertForm(TAG_EMGP);
    writer.insertForm(ParticleIff::tag0001());
    m_timing.write(writer);
    writer.insertChunk(ParticleIff::tag0000());
    writer.insertChunkData(static_cast<int32_t>(m_particleEmitterDescriptions->size()));
    writer.exitChunk();
    for (ParticleEmitterDescriptions::const_iterator i = m_particleEmitterDescriptions->begin(); i != m_particleEmitterDescriptions->end(); ++i)
        i->write(writer);
    writer.exitForm();
    writer.exitForm();
}
