// ParticleDescriptionQuad.cpp -- see ParticleDescriptionQuad.h.
#include "ParticleDescriptionQuad.h"
#include "Iff.h"
#include "ParticleIff.h"

namespace
{
    const Tag TAG_PTQD = TAG_STR("PTQD");
}

ParticleDescriptionQuad::ParticleDescriptionQuad()
    : ParticleDescription(), m_rotation(), m_length(), m_width(), m_lengthAndWidthLinked(false), m_particleTexture()
{
}

ParticleDescriptionQuad::ParticleDescriptionQuad(const ParticleDescriptionQuad &rhs)
    : ParticleDescription(rhs), m_rotation(rhs.m_rotation), m_length(rhs.m_length), m_width(rhs.m_width),
      m_lengthAndWidthLinked(rhs.m_lengthAndWidthLinked), m_particleTexture(rhs.m_particleTexture)
{
}

ParticleDescriptionQuad::~ParticleDescriptionQuad() {}

ParticleDescription *ParticleDescriptionQuad::clone() const { return new ParticleDescriptionQuad(*this); }

ParticleDescription::ParticleType ParticleDescriptionQuad::getParticleType() const { return PT_quad; }

void ParticleDescriptionQuad::initializeDefault()
{
    ParticleDescription::initializeDefault();
    setDefaultRotation(m_rotation);
    setDefaultLength(m_length);
    setDefaultWidth(m_width);
    m_lengthAndWidthLinked = false;
    m_particleTexture = ParticleTexture();
}

void ParticleDescriptionQuad::setDefaultRotation(WaveForm &waveForm)
{
    waveForm.clear();
    waveForm.setValueMax(4096.0f);
    waveForm.setValueMin(-4096.0f);
    waveForm.insert(WaveFormControlPoint(0.0f, 0.0f));
    waveForm.insert(WaveFormControlPoint(1.0f, 0.0f));
}

void ParticleDescriptionQuad::setDefaultLength(WaveForm &waveForm)
{
    waveForm.clear();
    waveForm.setValueMax(4096.0f);
    waveForm.setValueMin(-4096.0f);
    waveForm.insert(WaveFormControlPoint(0.0f, 0.25f));
    waveForm.insert(WaveFormControlPoint(1.0f, 0.25f));
}

void ParticleDescriptionQuad::setDefaultWidth(WaveForm &waveForm)
{
    waveForm.clear();
    waveForm.setValueMax(4096.0f);
    waveForm.setValueMin(-4096.0f);
    waveForm.insert(WaveFormControlPoint(0.0f, 0.25f));
    waveForm.insert(WaveFormControlPoint(1.0f, 0.25f));
}

// FORM PTQD (current format) or FORM PTCL (old format); anything else leaves the default description
bool ParticleDescriptionQuad::load(Iff &iff)
{
    bool result = true;
    if (iff.enterForm(TAG_PTQD))
    {
        ParticleDescription::load(iff);
        const Tag version = iff.getCurrentName();
        if (version == ParticleIff::tag0000())
            load_0000(iff);
        else if (version == ParticleIff::tag0001())
            load_0001(iff);
        else
            result = false;
    }
    else if (iff.enterForm(ParticleDescription::getTag()))
    {
        const Tag version = iff.getCurrentName();
        if (version == ParticleIff::tag0000())
            load_old_0000(iff);
        else if (version == ParticleIff::tag0001())
            load_old_0001(iff);
        else
            result = false;
    }
    else
    {
        initializeDefault();
        return false;
    }
    ParticleIff::exitForm(iff);
    if (!result)
        initializeDefault();
    return result;
}

// The second string of the chunk (the "shader path") overwrites the name; the shader of the texture is the empty string.
void ParticleDescriptionQuad::load_old_0000(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0000(), "ParticleDescriptionQuad::load_old_0000");
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleDescriptionQuad::load_old_0000");
    setName(iff.read_string().c_str());
    setName(iff.read_string().c_str());
    setRandomRotationDirection(iff.read_uint8() != 0);
    ParticleIff::exitChunk(iff);
    m_rotation.load(iff);
    m_length.load(iff);
    m_width.load(iff);
    m_color.load(iff);
    m_alpha.load(iff);
    m_speedScale.load(iff);
    m_particleTexture = ParticleTexture("", 1, 0, 0, -1.0f, true);
    ParticleIff::exitForm(iff);
}

void ParticleDescriptionQuad::load_old_0001(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0001(), "ParticleDescriptionQuad::load_old_0001");
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleDescriptionQuad::load_old_0001");
    setName(iff.read_string().c_str());
    setRandomRotationDirection(iff.read_uint8() != 0);
    ParticleIff::exitChunk(iff);
    m_rotation.load(iff);
    m_length.load(iff);
    m_width.load(iff);
    m_color.load(iff);
    m_alpha.load(iff);
    m_speedScale.load(iff);
    m_particleTexture.load(iff);
    ParticleIff::exitForm(iff);
}

void ParticleDescriptionQuad::load_0000(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0000(), "ParticleDescriptionQuad::load_0000");
    m_rotation.load(iff);
    m_length.load(iff);
    m_width.load(iff);
    m_particleTexture.load(iff);
    ParticleIff::exitForm(iff);
}

void ParticleDescriptionQuad::load_0001(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0001(), "ParticleDescriptionQuad::load_0001");
    m_rotation.load(iff);
    m_length.load(iff);
    m_width.load(iff);
    m_particleTexture.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleDescriptionQuad::load_0001");
    setLengthAndWidthLinked(iff.read_uint8() != 0);
    ParticleIff::exitChunk(iff);
    ParticleIff::exitForm(iff);
}

void ParticleDescriptionQuad::write(ParticleIff::Writer &writer) const
{
    writer.insertForm(TAG_PTQD);
    ParticleDescription::write(writer);
    writer.insertForm(ParticleIff::tag0001());
    std::vector<uint8_t> block;
    m_rotation.write(block);
    writer.insertBlock(block);
    m_length.write(block);
    writer.insertBlock(block);
    m_width.write(block);
    writer.insertBlock(block);
    m_particleTexture.write(writer);
    writer.insertChunk(ParticleIff::tag0000());
    writer.insertChunkData(static_cast<uint8_t>(m_lengthAndWidthLinked ? 1 : 0));
    writer.exitChunk();
    writer.exitForm();
    writer.exitForm();
}
