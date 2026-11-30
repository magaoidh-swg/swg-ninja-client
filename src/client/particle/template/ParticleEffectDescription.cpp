// ParticleEffectDescription.cpp -- see ParticleEffectDescription.h.
#include "ParticleEffectDescription.h"
#include "Fatal.h"
#include "Iff.h"
#include "ParticleIff.h"

namespace
{
    const Tag TAG_PEFT = TAG_STR("PEFT");   // ParticleEffectAppearanceTemplate::getTag
}

ParticleEffectDescription::ParticleEffectDescription()
    : m_name(), m_timing(), m_particleEmitterGroupDescriptions(new ParticleEmitterGroupDescriptions), m_initialPlayBackRate(1.0f),
      m_initialPlayBackRateTime(0.0f), m_playBackRate(1.0f), m_scale(1.0f)
{
}

ParticleEffectDescription::ParticleEffectDescription(const ParticleEffectDescription &rhs)
    : m_name(rhs.m_name), m_timing(rhs.m_timing), m_particleEmitterGroupDescriptions(new ParticleEmitterGroupDescriptions),
      m_initialPlayBackRate(rhs.m_initialPlayBackRate), m_initialPlayBackRateTime(rhs.m_initialPlayBackRateTime), m_playBackRate(rhs.m_playBackRate),
      m_scale(rhs.m_scale)
{
    *m_particleEmitterGroupDescriptions = *rhs.m_particleEmitterGroupDescriptions;
}

ParticleEffectDescription::~ParticleEffectDescription()
{
    delete m_particleEmitterGroupDescriptions;
}

ParticleEffectDescription &ParticleEffectDescription::operator=(const ParticleEffectDescription &rhs)
{
    if (this != &rhs)
    {
        m_name = rhs.m_name;
        m_timing = rhs.m_timing;
        m_initialPlayBackRate = rhs.m_initialPlayBackRate;
        m_initialPlayBackRateTime = rhs.m_initialPlayBackRateTime;
        m_playBackRate = rhs.m_playBackRate;
        m_scale = rhs.m_scale;
        *m_particleEmitterGroupDescriptions = *rhs.m_particleEmitterGroupDescriptions;
    }
    return *this;
}

void ParticleEffectDescription::initializeDefault()
{
    m_name.clear();
    m_timing.reset();
    m_initialPlayBackRate = 1.0f;
    m_initialPlayBackRateTime = 0.0f;
    m_playBackRate = 1.0f;
    m_scale = 1.0f;
    m_particleEmitterGroupDescriptions->clear();
    ParticleEmitterGroupDescription group;
    group.initializeDefault();
    m_particleEmitterGroupDescriptions->push_back(group);
}

// a null name empties the string
void ParticleEffectDescription::setName(const char *name)
{
    if (name)
        m_name = name;
    else
        m_name.clear();
}

void ParticleEffectDescription::setParticleEmitterGroupDescriptions(ParticleEmitterGroupDescriptions &groups)
{
    m_particleEmitterGroupDescriptions->clear();
    m_particleEmitterGroupDescriptions->swap(groups);
}

void ParticleEffectDescription::clearParticleEmitterGroupDescriptions()
{
    m_particleEmitterGroupDescriptions->clear();
}

bool ParticleEffectDescription::isInfiniteLooping() const
{
    if (m_particleEmitterGroupDescriptions)
    {
        for (ParticleEmitterGroupDescriptions::const_iterator i = m_particleEmitterGroupDescriptions->begin(); i != m_particleEmitterGroupDescriptions->end(); ++i)
            if (i->isInfiniteLooping())
                return true;
    }
    return false;
}

// The original finishes with Iff::allowNonlinearFunctions + goToTopOfForm, which the read-only Iff does not need.
void ParticleEffectDescription::load(Iff &iff, const char *fileName)
{
    setName(fileName);
    ParticleIff::requireForm(iff, TAG_PEFT, "ParticleEffectDescription::load");
    const Tag version = iff.getCurrentName();
    if (version == ParticleIff::tag0000())
        load_0000(iff);
    else if (version == ParticleIff::tag0001())
        load_0001(iff);
    else if (version == ParticleIff::tag0002())
        load_0002(iff);
    else
        Fatal("Unsupported data version: %s", ParticleIff::tagName(version).c_str());
    ParticleIff::exitForm(iff);
}

void ParticleEffectDescription::load_0000(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0000(), "ParticleEffectDescription::load_0000");
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleEffectDescription::load_0000");
    int count = iff.read_int32();
    ParticleIff::exitChunk(iff);
    for (; count > 0; --count)
    {
        ParticleEmitterGroupDescription group;
        group.load(iff);
        m_particleEmitterGroupDescriptions->push_back(group);
    }
    ParticleIff::exitForm(iff);
}

void ParticleEffectDescription::load_0001(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0001(), "ParticleEffectDescription::load_0001");
    m_timing.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleEffectDescription::load_0001");
    int count = iff.read_int32();
    ParticleIff::exitChunk(iff);
    for (; count > 0; --count)
    {
        ParticleEmitterGroupDescription group;
        group.load(iff);
        m_particleEmitterGroupDescriptions->push_back(group);
    }
    ParticleIff::exitForm(iff);
}

void ParticleEffectDescription::load_0002(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0002(), "ParticleEffectDescription::load_0002");
    m_timing.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleEffectDescription::load_0002");
    int count = iff.read_int32();
    m_initialPlayBackRate = iff.read_float();
    m_initialPlayBackRateTime = iff.read_float();
    m_playBackRate = iff.read_float();
    m_scale = iff.read_float();
    ParticleIff::exitChunk(iff);
    for (; count > 0; --count)
    {
        ParticleEmitterGroupDescription group;
        group.load(iff);
        m_particleEmitterGroupDescriptions->push_back(group);
    }
    ParticleIff::exitForm(iff);
}

void ParticleEffectDescription::write(ParticleIff::Writer &writer) const
{
    writer.insertForm(TAG_PEFT);
    writer.insertForm(ParticleIff::tag0002());
    m_timing.write(writer);
    writer.insertChunk(ParticleIff::tag0000());
    writer.insertChunkData(static_cast<int32_t>(m_particleEmitterGroupDescriptions->size()));
    writer.insertChunkData(m_initialPlayBackRate);
    writer.insertChunkData(m_initialPlayBackRateTime);
    writer.insertChunkData(m_playBackRate);
    writer.insertChunkData(m_scale);
    writer.exitChunk();
    for (ParticleEmitterGroupDescriptions::const_iterator i = m_particleEmitterGroupDescriptions->begin(); i != m_particleEmitterGroupDescriptions->end(); ++i)
        i->write(writer);
    writer.exitForm();
    writer.exitForm();
}
