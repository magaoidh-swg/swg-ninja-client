// ParticleDescriptionMesh.cpp -- see ParticleDescriptionMesh.h.
#include "ParticleDescriptionMesh.h"
#include "AppearanceTemplateList.h"
#include "Iff.h"
#include "ParticleIff.h"

#include <cstdint>
#include <vector>

namespace
{
    const Tag TAG_PTMH = TAG_STR("PTMH");

    // A curve bounded to +-4096 that holds `level` from 0 to 1: the shape of all four default mesh curves.
    void
    boundedHold(WaveForm &curve, float level)
    {
        curve.clear();
        curve.setValueMax(4096.0f);
        curve.setValueMin(-4096.0f);
        curve.insert(WaveFormControlPoint(0.0f, level));
        curve.insert(WaveFormControlPoint(1.0f, level));
    }

    // gives the reference on the cached mesh appearance template back and forgets the pointer
    void
    dropMesh(const AppearanceTemplate *&slot)
    {
        if (slot == nullptr)
            return;
        AppearanceTemplateList::release(slot);
        slot = nullptr;
    }

    void
    putCurve(ParticleIff::Writer &sink, const WaveForm &curve)
    {
        std::vector<uint8_t> image;
        curve.write(image);
        sink.insertBlock(image);
    }
}

// the three relative rotation curves of the base start out as flat zero (they are the same bounded curves as the setDefault* functions build)
ParticleDescriptionMesh::ParticleDescriptionMesh() : m_cachedMeshAppearanceTemplate(nullptr) {
    for (WaveForm *rotation : { &m_particleRelativeRotationX, &m_particleRelativeRotationY, &m_particleRelativeRotationZ })
        boundedHold(*rotation, 0.0f);
}

// the copy sets the mesh path again, so it fetches a reference to the appearance template of its own
ParticleDescriptionMesh::ParticleDescriptionMesh(const ParticleDescriptionMesh &other)
    : ParticleDescription(other), m_scale(other.m_scale), m_rotationX(other.m_rotationX), m_rotationY(other.m_rotationY),
      m_rotationZ(other.m_rotationZ), m_cachedMeshAppearanceTemplate(nullptr) {
    for (WaveForm *rotation : { &m_particleRelativeRotationX, &m_particleRelativeRotationY, &m_particleRelativeRotationZ })
        boundedHold(*rotation, 0.0f);
    const char *const inheritedPath = other.getMeshPath().getString();
    setMeshPath(inheritedPath);
}

ParticleDescriptionMesh::~ParticleDescriptionMesh() { dropMesh(m_cachedMeshAppearanceTemplate); }

ParticleDescription *
ParticleDescriptionMesh::clone() const
{
    ParticleDescriptionMesh *duplicate = new ParticleDescriptionMesh(*this);
    return duplicate;
}

ParticleDescription::ParticleType
ParticleDescriptionMesh::getParticleType() const
{
    return PT_mesh;
}

void
ParticleDescriptionMesh::initializeDefault()
{
    this->ParticleDescription::initializeDefault();
    setDefaultScale(m_scale);
    setDefaultRotationX(m_rotationX);
    setDefaultRotationY(m_rotationY);
    setDefaultRotationZ(m_rotationZ);
    setMeshPath("");
}

void ParticleDescriptionMesh::setDefaultScale(WaveForm &curve)       { boundedHold(curve, 1.0f); }
void ParticleDescriptionMesh::setDefaultRotationX(WaveForm &curve)   { boundedHold(curve, 0.0f); }
void ParticleDescriptionMesh::setDefaultRotationY(WaveForm &curve)   { boundedHold(curve, 0.0f); }
void ParticleDescriptionMesh::setDefaultRotationZ(WaveForm &curve)   { boundedHold(curve, 0.0f); }

// a new path drops the cached appearance template and fetches the one of the new path (an empty path fetches nothing)
void
ParticleDescriptionMesh::setMeshPath(const char *path)
{
    const TemporaryCrcString probe(path, false);
    if (m_meshPath != probe)
    {
        dropMesh(m_cachedMeshAppearanceTemplate);
        m_meshPath.set(path, false);
        if (!m_meshPath.isEmpty())
            m_cachedMeshAppearanceTemplate = AppearanceTemplateList::fetch(path);
    }
}

// FORM PTMH around the base description FORM and one chunk 0000; anything unexpected restores the defaults
bool
ParticleDescriptionMesh::load(Iff &iff)
{
    if (!iff.enterForm(TAG_PTMH))
    {
        initializeDefault();
        return false;
    }
    static_cast<void>(ParticleDescription::load(iff));
    const bool known = (iff.getCurrentName() == ParticleIff::tag0000());
    if (known)
        load_0000(iff);
    ParticleIff::exitForm(iff);
    if (!known)
        initializeDefault();
    return known;
}

// the mesh path, then scale and the three rotation curves
void
ParticleDescriptionMesh::load_0000(Iff &iff)
{
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleDescriptionMesh::load_0000");
    setMeshPath(iff.read_string().c_str());
    ParticleIff::exitChunk(iff);
    for (WaveForm *curve : { &m_scale, &m_rotationX, &m_rotationY, &m_rotationZ })
        curve->load(iff);
}

void
ParticleDescriptionMesh::write(ParticleIff::Writer &sink) const
{
    sink.insertForm(TAG_PTMH);
    ParticleDescription::write(sink);
    sink.insertChunk(ParticleIff::tag0000());
    const char *const storedPath = m_meshPath.getString();
    sink.insertChunkString(storedPath);
    sink.exitChunk();
    for (const WaveForm *curve : { &m_scale, &m_rotationX, &m_rotationY, &m_rotationZ })
        putCurve(sink, *curve);
    sink.exitForm();
}
