// ParticleAttachmentDescription.cpp -- see ParticleAttachmentDescription.h.
#include "ParticleAttachmentDescription.h"
#include "AppearanceTemplateList.h"
#include "Iff.h"
#include "ParticleIff.h"

namespace
{
    const Tag TAG_PATT = TAG_STR("PATT");
}

ParticleAttachmentDescription::ParticleAttachmentDescription()
    : m_cachedAppearanceTemplate(nullptr), m_attachmentPath(), m_startPercentMin(0.0f), m_startPercentMax(0.0f),
      m_killAttachmentWhenParticleDies(true), m_spawn(S_atPercent)
{
}

ParticleAttachmentDescription::~ParticleAttachmentDescription()
{
    if (m_cachedAppearanceTemplate)
    {
        AppearanceTemplateList::release(m_cachedAppearanceTemplate);
        m_cachedAppearanceTemplate = nullptr;
    }
}

// copies through the setters, so the appearance template is fetched again
ParticleAttachmentDescription::ParticleAttachmentDescription(const ParticleAttachmentDescription &rhs)
    : m_cachedAppearanceTemplate(nullptr), m_attachmentPath(), m_startPercentMin(0.0f), m_startPercentMax(0.0f),
      m_killAttachmentWhenParticleDies(true), m_spawn(S_atPercent)
{
    setAttachmentPath(rhs.getAttachmentPath());
    setStartPercent(rhs.getStartPercentMin(), rhs.getStartPercentMax());
    setKillAttachmentWhenParticleDies(rhs.isKillAttachmentWhenParticleDies());
    setSpawn(rhs.getSpawn());
}

ParticleAttachmentDescription &ParticleAttachmentDescription::operator=(const ParticleAttachmentDescription &rhs)
{
    if (this != &rhs)
    {
        setAttachmentPath(rhs.getAttachmentPath());
        setStartPercent(rhs.getStartPercentMin(), rhs.getStartPercentMax());
        setKillAttachmentWhenParticleDies(rhs.isKillAttachmentWhenParticleDies());
        setSpawn(rhs.getSpawn());
    }
    return *this;
}

void ParticleAttachmentDescription::initializeDefault()
{
    setAttachmentPath(std::string());
    setStartPercent(0.0f, 0.0f);
    setKillAttachmentWhenParticleDies(true);
}

void ParticleAttachmentDescription::setAttachmentPath(const std::string &path)
{
    if (m_attachmentPath == path)
        return;
    if (m_cachedAppearanceTemplate)
    {
        AppearanceTemplateList::release(m_cachedAppearanceTemplate);
        m_cachedAppearanceTemplate = nullptr;
    }
    m_attachmentPath = path;
    if (!path.empty())
        m_cachedAppearanceTemplate = AppearanceTemplateList::fetch(path.c_str());
}

void ParticleAttachmentDescription::setStartPercent(float min, float max)
{
    m_startPercentMin = min;
    m_startPercentMax = max;
    if (max < min)
    {
        m_startPercentMin = max;
        m_startPercentMax = min;
    }
}

bool ParticleAttachmentDescription::isInfiniteLooping() const
{
    return false;
}

// a bad FORM PATT / version leaves the description in its default state
bool ParticleAttachmentDescription::load(Iff &iff)
{
    bool result = true;
    if (!iff.enterForm(TAG_PATT))
    {
        initializeDefault();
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
        initializeDefault();
    return result;
}

void ParticleAttachmentDescription::load_0000(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0000(), "ParticleAttachmentDescription::load_0000");
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleAttachmentDescription::load_0000");
    setAttachmentPath(iff.read_string());
    const float first = iff.read_float();
    const float second = iff.read_float();
    setStartPercent(second, first);   // right to left argument evaluation in the original
    iff.read_int32();
    iff.read_int32();
    iff.read_int32();
    iff.read_int32();
    iff.read_int32();
    setKillAttachmentWhenParticleDies(iff.read_uint8() != 0);
    setSpawn(S_atPercent);
    ParticleIff::exitChunk(iff);
    ParticleIff::exitForm(iff);
}

void ParticleAttachmentDescription::load_0001(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0001(), "ParticleAttachmentDescription::load_0001");
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleAttachmentDescription::load_0001");
    setAttachmentPath(iff.read_string());
    const float first = iff.read_float();
    const float second = iff.read_float();
    setStartPercent(second, first);
    setKillAttachmentWhenParticleDies(iff.read_uint8() != 0);
    setSpawn(static_cast<Spawn>(iff.read_uint32()));
    ParticleIff::exitChunk(iff);
    ParticleIff::exitForm(iff);
}

void ParticleAttachmentDescription::write(ParticleIff::Writer &writer) const
{
    writer.insertForm(TAG_PATT);
    writer.insertForm(ParticleIff::tag0001());
    writer.insertChunk(ParticleIff::tag0000());
    writer.insertChunkString(m_attachmentPath.c_str());
    writer.insertChunkData(m_startPercentMin);
    writer.insertChunkData(m_startPercentMax);
    writer.insertChunkData(static_cast<uint8_t>(m_killAttachmentWhenParticleDies ? 1 : 0));
    writer.insertChunkData(static_cast<uint32_t>(m_spawn));
    writer.exitChunk();
    writer.exitForm();
    writer.exitForm();
}
