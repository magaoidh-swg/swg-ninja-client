// ParticleDescription.cpp -- see ParticleDescription.h.
#include "ParticleDescription.h"
#include "Iff.h"
#include "ParticleDescriptionMesh.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleIff.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace
{
    const Tag TAG_PTCL = TAG_STR("PTCL");
    const char *const kDefaultName = "Default";     // the string that the static initialiser stores in m_defaultName
    const int kVersionCount = 4;                    // PTCL versions 0000 .. 0003

    // A curve bounded to +-4096 that holds `level` from 0 to 1 (speed scale and the three relative rotations).
    void
    boundedHold(WaveForm &curve, float level)
    {
        curve.clear();
        curve.setValueMax(4096.0f);
        curve.setValueMin(-4096.0f);
        curve.insert(WaveFormControlPoint(0.0f, level));
        curve.insert(WaveFormControlPoint(1.0f, level));
    }

    // the attachment list is owned through a plain pointer: drop it, or drop it and start a new empty one
    void
    eraseList(ParticleDescription::ParticleAttachmentDescriptions *&list)
    {
        delete list;
        list = nullptr;
    }

    void
    renewList(ParticleDescription::ParticleAttachmentDescriptions *&list)
    {
        eraseList(list);
        list = new ParticleDescription::ParticleAttachmentDescriptions;
    }

    // writes a curve as a complete block of the stream
    void
    putCurve(ParticleIff::Writer &sink, const WaveForm &curve)
    {
        std::vector<uint8_t> image;
        curve.write(image);
        sink.insertBlock(image);
    }
}

// ---- construction -----------------------------------------------------------------------------------------------------------------------
ParticleDescription::ParticleDescription()
    : m_particleUsesRelativeRotation(false), m_name(kDefaultName), m_randomRotationDirection(false),
      m_particleAttachmentDescriptions(new ParticleAttachmentDescriptions) {}

// the attachment list is copied into a list of its own
ParticleDescription::ParticleDescription(const ParticleDescription &other)
    : m_color(other.m_color), m_alpha(other.m_alpha), m_speedScale(other.m_speedScale),
      m_particleRelativeRotationX(other.m_particleRelativeRotationX), m_particleRelativeRotationY(other.m_particleRelativeRotationY),
      m_particleRelativeRotationZ(other.m_particleRelativeRotationZ), m_particleUsesRelativeRotation(other.m_particleUsesRelativeRotation),
      m_name(other.m_name), m_randomRotationDirection(other.m_randomRotationDirection),
      m_particleAttachmentDescriptions(new ParticleAttachmentDescriptions(*other.m_particleAttachmentDescriptions)) {}

ParticleDescription::~ParticleDescription() { eraseList(m_particleAttachmentDescriptions); }

// 0 is a quad, 1 a mesh, anything else gives no description
ParticleDescription *
ParticleDescription::createDescription(int particleType)
{
    switch (particleType)
    {
    case PT_quad:
        return new ParticleDescriptionQuad;
    case PT_mesh:
        return new ParticleDescriptionMesh;
    default:
        return nullptr;
    }
}

Tag
ParticleDescription::getTag()
{
    return TAG_PTCL;
}

void
ParticleDescription::resetAttachments()
{
    renewList(m_particleAttachmentDescriptions);
}

// ---- defaults ---------------------------------------------------------------------------------------------------------------------------
// the flag at +0x94 (uses relative rotation) is not touched
void
ParticleDescription::initializeDefault()
{
    m_name = kDefaultName;
    m_randomRotationDirection = false;
    setDefaultColor(m_color);
    setDefaultAlpha(m_alpha);
    setDefaultSpeedScale(m_speedScale);
    for (WaveForm *rotation : { &m_particleRelativeRotationX, &m_particleRelativeRotationY, &m_particleRelativeRotationZ })
        boundedHold(*rotation, 0.0f);
    resetAttachments();
}

// opaque red at the start, green at the end
void
ParticleDescription::setDefaultColor(ColorRamp &ramp)
{
    ramp.clear();
    ramp.insert(ColorRampControlPoint(0.0f, 1.0f, 0.0f, 0.0f));
    ramp.insert(ColorRampControlPoint(1.0f, 0.0f, 1.0f, 0.0f));
}

// fades in over the first fifth, out over the last fifth
void
ParticleDescription::setDefaultAlpha(WaveForm &curve)
{
    curve.clear();
    curve.setValueMax(1.0f);
    curve.setValueMin(0.0f);
    const float stops[][2] = { { 0.0f, 0.0f }, { 0.2f, 1.0f }, { 0.8f, 1.0f }, { 1.0f, 0.0f } };
    for (const auto &stop : stops)
        curve.insert(WaveFormControlPoint(stop[0], stop[1]));
}

void ParticleDescription::setDefaultSpeedScale(WaveForm &curve)                  { boundedHold(curve, 1.0f); }
void ParticleDescription::setDefaultParticleRelativeRotationX(WaveForm &curve)   { boundedHold(curve, 0.0f); }
void ParticleDescription::setDefaultParticleRelativeRotationY(WaveForm &curve)   { boundedHold(curve, 0.0f); }
void ParticleDescription::setDefaultParticleRelativeRotationZ(WaveForm &curve)   { boundedHold(curve, 0.0f); }

// ---- setters and queries ----------------------------------------------------------------------------------------------------------------
// a null name empties the string
void
ParticleDescription::setName(const char *text)
{
    if (text != nullptr)
        m_name = text;
    else
        m_name.clear();
}

// the current list is cleared (running the element destructors) and then takes over the argument's elements, which keeps the old storage
void
ParticleDescription::setParticleAttachmentDescriptions(ParticleAttachmentDescriptions &replacement)
{
    m_particleAttachmentDescriptions->clear();
    m_particleAttachmentDescriptions->swap(replacement);
}

void
ParticleDescription::clearParticleAttachmentDescriptions()
{
    m_particleAttachmentDescriptions->clear();
}

bool
ParticleDescription::isInfiniteLooping() const
{
    if (m_particleAttachmentDescriptions == nullptr)
        return false;
    return std::any_of(m_particleAttachmentDescriptions->begin(), m_particleAttachmentDescriptions->end(),
                       [](const ParticleAttachmentDescription &attachment) { return attachment.isInfiniteLooping(); });
}

// ---- load -------------------------------------------------------------------------------------------------------------------------------
// a missing PTCL form or an unknown version replaces the description by the default one; the alpha curve is clamped to [0,1] in every case
bool
ParticleDescription::load(Iff &iff)
{
    bool loaded = iff.enterForm(TAG_PTCL);
    if (loaded)
    {
        const Tag found = iff.getCurrentName();
        int version = 0;
        while (version < kVersionCount && found != ParticleIff::tagNumber(version))
            ++version;
        if (version < kVersionCount)
            loadVersion(iff, version);
        else
            loaded = false;
        ParticleIff::exitForm(iff);
    }
    if (!loaded)
        initializeDefault();
    m_alpha.clampAll(0.0f, 1.0f);
    return loaded;
}

// The four PTCL loaders read the same chunk with growing content
//   0000  name, randomRotationDirection              0001  plus a second string that is dropped
//   0002  name, randomRotationDirection, attachment count; the attachments follow the three curves
//   0003  as 0002, and the three relative rotation curves between the curves and the attachments
void
ParticleDescription::loadVersion(Iff &iff, int version)
{
    const char *const where = "ParticleDescription::load_00NN";
    resetAttachments();
    ParticleIff::requireForm(iff, ParticleIff::tagNumber(version), where);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), where);
    const std::string storedName = iff.read_string();
    setName(storedName.c_str());
    const bool randomDirection = iff.read_uint8() != 0;
    setRandomRotationDirection(randomDirection);
    if (version == 1)
        iff.read_string();                       // a second string that is read and thrown away
    const int attachmentCount = (version >= 2) ? iff.read_int32() : 0;
    ParticleIff::exitChunk(iff);

    m_color.load(iff);
    m_alpha.load(iff);
    m_speedScale.load(iff);
    if (version == 3)
    {
        m_particleRelativeRotationX.load(iff);
        m_particleRelativeRotationY.load(iff);
        m_particleRelativeRotationZ.load(iff);
    }
    for (int n = 0; n < attachmentCount; ++n)
    {
        ParticleAttachmentDescription attachment;
        attachment.load(iff);
        m_particleAttachmentDescriptions->push_back(attachment);
    }
    ParticleIff::exitForm(iff);

    if (version < 3)
    {
        // versions without rotation curves: back to flat zero curves, and the rotation is unused
        for (WaveForm *rotation : { &m_particleRelativeRotationX, &m_particleRelativeRotationY, &m_particleRelativeRotationZ })
            boundedHold(*rotation, 0.0f);
        m_particleUsesRelativeRotation = false;
    }
    else
    {
        const bool allZero = m_particleRelativeRotationX.isConstantValue(0.0f) && m_particleRelativeRotationY.isConstantValue(0.0f) &&
                             m_particleRelativeRotationZ.isConstantValue(0.0f);
        m_particleUsesRelativeRotation = !allZero;
    }
}

// ---- write ------------------------------------------------------------------------------------------------------------------------------
// always version 0003
void
ParticleDescription::write(ParticleIff::Writer &sink) const
{
    sink.insertForm(TAG_PTCL);
    sink.insertForm(ParticleIff::tag0003());

    sink.insertChunk(ParticleIff::tag0000());
    sink.insertChunkString(m_name.c_str());
    sink.insertChunkData(static_cast<uint8_t>(m_randomRotationDirection ? 1 : 0));
    sink.insertChunkData(static_cast<int32_t>(m_particleAttachmentDescriptions->size()));
    sink.exitChunk();

    m_color.write(sink);
    for (const WaveForm *curve : { &m_alpha, &m_speedScale, &m_particleRelativeRotationX, &m_particleRelativeRotationY, &m_particleRelativeRotationZ })
        putCurve(sink, *curve);
    for (const ParticleAttachmentDescription &attachment : *m_particleAttachmentDescriptions)
        attachment.write(sink);

    sink.exitForm();
    sink.exitForm();
}
