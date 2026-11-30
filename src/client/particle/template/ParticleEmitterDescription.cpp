// ParticleEmitterDescription.cpp -- see ParticleEmitterDescription.h.
#include "ParticleEmitterDescription.h"
#include "ConfigClientParticle.h"
#include "Fatal.h"
#include "Iff.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleIff.h"
#include "SoundTemplateList.h"

#include <cstdint>
#include <tuple>
#include <vector>

namespace
{
    const Tag TAG_EMTR = TAG_STR("EMTR");

    // Entry points of the original's fifteen version loaders load_0000 .. load_0014 (index = version).  loadVersion() does the work of all of them.
    const unsigned kLoaderEntry[] = {
        0x7b9d70, 0x7ba010, 0x7ba2b0, 0x7ba560, 0x7ba860, 0x7bab70, 0x7baef0, 0x7bb290,
        0x7bb6f0, 0x7bbb70, 0x7bc030, 0x7bc5a0, 0x7bcb20, 0x7bd140, 0x7bd780
    };
    const int kVersionCount = static_cast<int>(sizeof(kLoaderEntry) / sizeof(kLoaderEntry[0]));

    // __ftol: truncation towards zero through a 64 bit integer, of which the low dword is kept
    int truncateLikeFtol(double value) { return static_cast<int>(static_cast<long long>(value)); }

    // a curve that stays at `level` from 0 to 1
    void holdLevel(WaveForm &curve, float level)
    {
        curve.clear();
        curve.insert(WaveFormControlPoint(0.0f, level));
        curve.insert(WaveFormControlPoint(1.0f, level));
    }

    // random control points that all collapse to zero (randomize(0, 0) still consumes the generator like the original)
    void collapsedRandom(WaveForm &curve)
    {
        curve.clear();
        curve.randomize(0.0f, 0.0f);
    }

    // gives the reference on a cached sound template back and forgets the pointer
    void dropSound(const SoundTemplate *&slot)
    {
        if (slot == nullptr)
            return;
        SoundTemplateList::release(slot);
        slot = nullptr;
    }

    // typed reads of the EMTR chunk
    class ChunkIn
    {
    public:
        explicit ChunkIn(Iff &source) : m_source(source) {}
        float real() { return m_source.read_float(); }
        int32_t whole() { return m_source.read_int32(); }
        bool flag() { return m_source.read_uint8() != 0; }
        std::string text() { return m_source.read_string(); }
        void dropReal() { m_source.read_float(); }
        void dropFlag() { m_source.read_uint8(); }
        void dropText() { m_source.read_string(); }
    private:
        Iff &m_source;
    };

    // typed appends to the chunk of the write side
    class ChunkOut
    {
    public:
        explicit ChunkOut(ParticleIff::Writer &sink) : m_sink(sink) {}
        void real(float v) { m_sink.insertChunkData(v); }
        void whole(int v) { m_sink.insertChunkData(static_cast<int32_t>(v)); }
        void flag(bool v) { m_sink.insertChunkData(static_cast<uint8_t>(v ? 1 : 0)); }
        void text(const char *v) { m_sink.insertChunkString(v); }
    private:
        ParticleIff::Writer &m_sink;
    };
}

// The data members that plain assignment copies, as a tuple of references.  The two owned pointers and the sound path need more than a copy.
template <class Self>
auto
ParticleEmitterDescription::fieldRefs(Self &d)
{
    return std::tie(
        d.m_timing, d.m_emitterEmitDirection, d.m_generationType, d.m_emitterLoopImmediately, d.m_emitterMaxParticles, d.m_emitterOneShot,
        d.m_emitterOneShotMin, d.m_emitterOneShotMax,
        d.m_emitterTranslationX, d.m_emitterTranslationY, d.m_emitterTranslationZ, d.m_emitterRotationX, d.m_emitterRotationY, d.m_emitterRotationZ,
        d.m_emitterDistance, d.m_emitterShapeSize, d.m_emitterSpread,
        d.m_particleRandomInitialRotation, d.m_particleOrientation, d.m_particleVisible,
        d.m_particleGenerationRate, d.m_particleEmitSpeed, d.m_particleInheritVelocityPercent, d.m_particleClusterCount, d.m_particleClusterRadius,
        d.m_particleLifeTime, d.m_particleWeight,
        d.m_particleGroundCollision, d.m_particleKillParticlesOnCollision, d.m_particleCollisionHeightAboveGround,
        d.m_particleForwardVelocityMaintainedMin, d.m_particleForwardVelocityMaintainedMax,
        d.m_particleUpVelocityMaintainedMin, d.m_particleUpVelocityMaintainedMax, d.m_windResistenceGlobalPercent, d.m_localSpaceParticles,
        d.m_flockingType, d.m_flockingSeperationDistance, d.m_flockingSeperationGain, d.m_flockingAlignmentGain, d.m_flockingCohesionGain,
        d.m_flockingCageWidth, d.m_flockingCageHeight, d.m_flockingCageShape, d.m_flockingCageEdgeType,
        d.m_flockingHeadingChangeRadian, d.m_flockingHeadingChangeTime,
        d.m_particleTimeOfDayColorPercent, d.m_particleSnapToTerrainOnCreation, d.m_particleAlignToTerrainNormalOnCreation,
        d.m_particleSnapToTerrainOnCreationHeight, d.m_particleChangeDirectionRadian, d.m_particleChangeDirectionTime,
        d.m_firstParticleImmediately, d.m_usePriorityParticles,
        d.m_emitterLifeTimeMin, d.m_emitterLifeTimeMax, d.m_emitterLodDistanceMin, d.m_emitterLodDistanceMax);
}

// ---- life cycle -------------------------------------------------------------------------------------------------------------------------
// the members take the values of their initialisers (see the header); the description and the shape are created here
ParticleEmitterDescription::ParticleEmitterDescription() {
    m_particleDescription = new ParticleDescriptionQuad;
    m_emitterShape = ParticleEmitterShape::createEmitterShape(ParticleEmitterShape::Shape_circle);
}

// the original copy-constructs every member, clones the emitter shape through its vtable slot 0 and copy-constructs the quad / mesh
// description after a dynamic_cast.  Here the members start from their initialisers and operator= makes the same deep copy; the
// resulting object is the same (the copies were compared bit for bit with the original's).
ParticleEmitterDescription::ParticleEmitterDescription(const ParticleEmitterDescription &other) { *this = other; }

ParticleEmitterDescription &
ParticleEmitterDescription::operator=(const ParticleEmitterDescription &other)
{
    if (this == &other)
        return *this;

    fieldRefs(*this) = fieldRefs(other);
    setSoundPath(other.m_soundPath);

    // the shape is rebuilt from the other one's enum, the description is cloned through its virtual clone()
    delete m_emitterShape;
    m_emitterShape = other.m_emitterShape ? ParticleEmitterShape::createEmitterShape(other.m_emitterShape->getEnum()) : nullptr;
    delete m_particleDescription;
    m_particleDescription = other.m_particleDescription ? other.m_particleDescription->clone() : nullptr;
    return *this;
}

ParticleEmitterDescription::~ParticleEmitterDescription() {
    delete m_particleDescription;
    delete m_emitterShape;
    dropSound(m_cachedSoundTemplate);
}

// nothing happens for the path the description already has; otherwise the cached template is released and the new one fetched
void
ParticleEmitterDescription::setSoundPath(const std::string &path)
{
    if (path == m_soundPath)
        return;
    dropSound(m_cachedSoundTemplate);
    m_soundPath = path;
    if (!m_soundPath.empty())
        m_cachedSoundTemplate = SoundTemplateList::fetch(m_soundPath.c_str());
}

// Resets the timing, the emitter, the particle curves, collision / velocity and LOD fields, the shape (back to a circle) and the particle
// description; the flocking and terrain fields are left alone.
void
ParticleEmitterDescription::initializeDefault()
{
    m_timing.reset();
    m_emitterEmitDirection = ED_omni;
    m_generationType = G_rate;
    m_emitterLoopImmediately = false;
    m_emitterLifeTimeMin = m_emitterLifeTimeMax = 4.0f;
    m_emitterMaxParticles = 256.0f;
    m_emitterOneShot = false;
    m_emitterOneShotMin = m_emitterOneShotMax = 8;
    m_soundPath.clear();            // assigned "" without releasing the cached template, as retail does
    m_localSpaceParticles = false;

    setDefaultEmitterTranslationX(m_emitterTranslationX);
    setDefaultEmitterTranslationY(m_emitterTranslationY);
    setDefaultEmitterTranslationZ(m_emitterTranslationZ);
    setDefaultEmitterRotationX(m_emitterRotationX);
    setDefaultEmitterRotationY(m_emitterRotationY);
    setDefaultEmitterRotationZ(m_emitterRotationZ);
    setDefaultEmitterDistance(m_emitterDistance);
    setDefaultEmitterShapeSize(m_emitterShapeSize);
    setDefaultEmitterSpread(m_emitterSpread);

    m_particleRandomInitialRotation = false;
    m_particleOrientation = PO_faceCamera;
    m_particleVisible = true;

    setDefaultParticleGenerationRate(m_particleGenerationRate);
    setDefaultParticleEmitSpeed(m_particleEmitSpeed);
    setDefaultParticleInheritVelocityPercent(m_particleInheritVelocityPercent);
    setDefaultParticleClusterCount(m_particleClusterCount);
    setDefaultParticleClusterRadius(m_particleClusterRadius);
    setDefaultParticleLifeTime(m_particleLifeTime);
    setDefaultParticleWeight(m_particleWeight);

    m_particleGroundCollision = m_particleKillParticlesOnCollision = false;
    m_particleCollisionHeightAboveGround = 0.0f;
    m_particleForwardVelocityMaintainedMin = m_particleForwardVelocityMaintainedMax = 1.0f;
    m_particleUpVelocityMaintainedMin = m_particleUpVelocityMaintainedMax = 1.0f;
    m_windResistenceGlobalPercent = 1.0f;
    m_emitterLodDistanceMin = m_emitterLodDistanceMax = -1.0f;
    m_firstParticleImmediately = m_usePriorityParticles = false;

    delete m_emitterShape;
    m_emitterShape = ParticleEmitterShape::createEmitterShape(ParticleEmitterShape::Shape_circle);
    delete m_particleDescription;
    m_particleDescription = new ParticleDescriptionQuad;
    m_particleDescription->initializeDefault();
}

// default curves, in member order
void ParticleEmitterDescription::setDefaultEmitterTranslationX(WaveForm &c) { holdLevel(c, 0.0f); }
void ParticleEmitterDescription::setDefaultEmitterTranslationY(WaveForm &c) { holdLevel(c, 0.0f); }
void ParticleEmitterDescription::setDefaultEmitterTranslationZ(WaveForm &c) { holdLevel(c, 0.0f); }
void ParticleEmitterDescription::setDefaultEmitterRotationX(WaveForm &c) { holdLevel(c, 0.0f); }
void ParticleEmitterDescription::setDefaultEmitterRotationY(WaveForm &c) { holdLevel(c, 0.0f); }
void ParticleEmitterDescription::setDefaultEmitterRotationZ(WaveForm &c) { holdLevel(c, 0.0f); }
void ParticleEmitterDescription::setDefaultEmitterDistance(WaveForm &c) { holdLevel(c, 0.0f); }

void ParticleEmitterDescription::setDefaultEmitterShapeSize(WaveForm &c)
{
    holdLevel(c, 0.0f);
    c.setValueMin(0.0f);
}

void ParticleEmitterDescription::setDefaultEmitterSpread(WaveForm &c)
{
    holdLevel(c, 0.0f);
    c.setValueMin(0.0f);
    c.setValueMax(180.0f);
}

void ParticleEmitterDescription::setDefaultParticleGenerationRate(WaveForm &c)
{
    holdLevel(c, 8.0f);
    c.setValueMin(0.0f);
}

void ParticleEmitterDescription::setDefaultParticleEmitSpeed(WaveForm &c) { holdLevel(c, 1.0f); }

void ParticleEmitterDescription::setDefaultParticleInheritVelocityPercent(WaveForm &c) { collapsedRandom(c); }

void ParticleEmitterDescription::setDefaultParticleClusterCount(WaveForm &c)
{
    collapsedRandom(c);
    c.setValueMin(0.0f);
}

void ParticleEmitterDescription::setDefaultParticleClusterRadius(WaveForm &c)
{
    collapsedRandom(c);
    c.setValueMin(0.0f);
}

void ParticleEmitterDescription::setDefaultParticleLifeTime(WaveForm &c)
{
    holdLevel(c, 2.0f);
    c.setValueMin(0.01f);
}

void ParticleEmitterDescription::setDefaultParticleWeight(WaveForm &c) { holdLevel(c, 0.0f); }

// ---- ranges and queries -----------------------------------------------------------------------------------------------------------------
// a reversed pair is stored swapped
void
ParticleEmitterDescription::setEmitterLifeTime(float lo, float hi)
{
    m_emitterLifeTimeMin = (hi < lo) ? hi : lo;
    m_emitterLifeTimeMax = (hi < lo) ? lo : hi;
}

void
ParticleEmitterDescription::setEmitterLodDistance(float lo, float hi)
{
    m_emitterLodDistanceMin = (hi < lo) ? hi : lo;
    m_emitterLodDistanceMax = (hi < lo) ? lo : hi;
}

// a negative stored distance stands for the global one
float
ParticleEmitterDescription::getEmitterLodDistanceMin() const
{
    if (m_emitterLodDistanceMin < 0.0f)
        return ConfigClientParticle::getMinGlobalLodDistance();
    return m_emitterLodDistanceMin;
}

float
ParticleEmitterDescription::getEmitterLodDistanceMax() const
{
    if (m_emitterLodDistanceMax < 0.0f)
        return ConfigClientParticle::getMaxGlobalLodDistance();
    return m_emitterLodDistanceMax;
}

// a stored value in [-1, 0) in either bound means "use the global distances"
bool
ParticleEmitterDescription::isEmitterUsingGlobalLod() const
{
    const auto isGlobalMarker = [](float stored) { return stored >= -1.0f && stored < 0.0f; };
    return isGlobalMarker(m_emitterLodDistanceMin) || isGlobalMarker(m_emitterLodDistanceMax);
}

bool
ParticleEmitterDescription::isEmitterUsingNoLod() const
{
    return !isEmitterUsingGlobalLod() && (m_emitterLodDistanceMin < 1.0f || m_emitterLodDistanceMax < 1.0f);
}

// loops forever when the emitter's own count is -1, or when it loops finitely but a particle attachment loops forever
bool
ParticleEmitterDescription::isInfiniteLooping() const
{
    const int loops = m_timing.getLoopCountMin();
    if (loops == -1)
        return true;
    return m_particleDescription != nullptr && m_particleDescription->isInfiniteLooping();
}

// ---- load -------------------------------------------------------------------------------------------------------------------------------
// FORM EMTR, then the version FORM; the loader of the fifteen known versions is loadVersion
void
ParticleEmitterDescription::load(Iff &iff)
{
    ParticleIff::requireForm(iff, TAG_EMTR, "ParticleEmitterDescription::load");
    const Tag found = iff.getCurrentName();
    int version = 0;
    while (version < kVersionCount && found != ParticleIff::tagNumber(version))
        ++version;
    if (version < kVersionCount)
        loadVersion(iff, version);
    else
        Fatal("ParticleEmitterDescription::load() - Unsupported data version: %s", ParticleIff::tagName(found).c_str());
    ParticleIff::exitForm(iff);
}

// What each version adds to the common prefix (the 16 curves, then chunk 0000):
//   0000/0001  curves with the weight scaled by 0.28; chunk { direction, shape, loopImmediately, lifeTime, maxParticles, oneShot, randomRotation,
//              orientation (0000: a bool, 0 or 2), a byte that is ignored, visible, description count } and an old format quad description
//   0002       the PTIM timing in front of the curves
//   0003       an emitter name string (ignored); the description is built by type
//   0004       the particle type int      0005 the sound path      0006 localSpace (and the ignored byte is gone)
//   0007       generationType, explicit one shot min / max (no 0.28 scale), ground collision, the collision / velocity block
//   0008       kill on collision          0009 separate emitter life min / max and the LOD distances
//   0010       flocking (a bool for the type, cage min / max)       0011 time-of-day colour percent
//   0012       flocking type int, cage height / shape / edge type / heading change, terrain snap / align / direction change, no ignored float
//   0013       first particle immediately       0014 priority particles
// An orientation value of 3 (the later "face camera mesh") is folded into 2 by every version from 0001 on.
void
ParticleEmitterDescription::loadVersion(Iff &iff, int v)
{
    ParticleIff::requireForm(iff, ParticleIff::tagNumber(v), "ParticleEmitterDescription::load_00NN");

    if (v >= 2)
        m_timing.load(iff);

    WaveForm *const curves[] = {
        &m_emitterTranslationX, &m_emitterTranslationY, &m_emitterTranslationZ, &m_emitterRotationX, &m_emitterRotationY, &m_emitterRotationZ,
        &m_emitterDistance, &m_emitterShapeSize, &m_emitterSpread, &m_particleGenerationRate, &m_particleEmitSpeed, &m_particleInheritVelocityPercent,
        &m_particleClusterCount, &m_particleClusterRadius, &m_particleLifeTime, &m_particleWeight
    };
    for (WaveForm *curve : curves)
        curve->load(iff);
    if (v <= 6)
        m_particleWeight.scaleAll(0.28f);

    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleEmitterDescription::load_00NN");
    ChunkIn in(iff);

    if (v >= 3)
        in.dropText();

    m_emitterEmitDirection = static_cast<EmitDirection>(in.whole());
    if (v >= 7)
        m_generationType = static_cast<GenerationType>(in.whole());

    delete m_emitterShape;
    m_emitterShape = ParticleEmitterShape::createEmitterShape(in.whole());
    m_emitterLoopImmediately = in.flag();

    m_emitterLifeTimeMin = in.real();
    m_emitterLifeTimeMax = (v >= 9) ? in.real() : m_emitterLifeTimeMin;

    m_emitterMaxParticles = in.real();
    m_emitterOneShot = in.flag();
    if (v >= 7)
    {
        m_emitterOneShotMin = in.whole();
        m_emitterOneShotMax = in.whole();
    }
    else
    {
        m_emitterOneShotMin = m_emitterOneShotMax = truncateLikeFtol(static_cast<double>(m_emitterMaxParticles) - 1.0);
    }

    m_particleRandomInitialRotation = in.flag();

    if (v == 0)
    {
        m_particleOrientation = in.flag() ? PO_orientWithVelocityBankToCamera : PO_faceCamera;
    }
    else
    {
        const int stored = in.whole();
        m_particleOrientation = static_cast<ParticleOrientation>(stored == 3 ? 2 : stored);
    }

    if (v <= 5)
        in.dropFlag();                          // the old "inherit transform" byte
    m_particleVisible = in.flag();

    in.whole();                                 // number of particle descriptions
    const int particleType = (v >= 4) ? in.whole() : 0;

    if (v >= 5)
        setSoundPath(in.text());
    if (v >= 6)
        m_localSpaceParticles = in.flag();

    if (v >= 7)
    {
        m_particleGroundCollision = in.flag();
        if (v >= 8)
            m_particleKillParticlesOnCollision = in.flag();
        if (v <= 11)
            in.dropReal();
        m_particleCollisionHeightAboveGround = in.real();
        m_particleForwardVelocityMaintainedMin = in.real();
        m_particleForwardVelocityMaintainedMax = in.real();
        m_particleUpVelocityMaintainedMin = in.real();
        m_particleUpVelocityMaintainedMax = in.real();
        m_windResistenceGlobalPercent = in.real();
    }

    if (v >= 9)
    {
        m_emitterLodDistanceMin = in.real();
        m_emitterLodDistanceMax = in.real();
    }

    if (v >= 10)
    {
        if (v >= 12)
            m_flockingType = static_cast<FlockingType>(in.whole());
        else
            m_flockingType = in.flag() ? FT_air : FT_none;
        m_flockingSeperationDistance = in.real();
        m_flockingAlignmentGain = in.real();
        m_flockingCohesionGain = in.real();
        m_flockingSeperationGain = in.real();
        m_flockingCageWidth = in.real();
        if (v >= 12)
        {
            m_flockingCageHeight = in.real();
            m_flockingCageShape = static_cast<FlockCageShape>(in.whole());
            m_flockingCageEdgeType = static_cast<FlockCageEdgeType>(in.whole());
            m_flockingHeadingChangeRadian = in.real();
            m_flockingHeadingChangeTime = in.real();
        }
        else
        {
            const float cageLow = in.real();
            const float cageHigh = in.real();
            m_flockingCageHeight = static_cast<float>(static_cast<double>(cageHigh) - static_cast<double>(cageLow));
        }
    }

    if (v >= 11)
        m_particleTimeOfDayColorPercent = in.real();

    if (v >= 12)
    {
        m_particleSnapToTerrainOnCreation = in.flag();
        m_particleAlignToTerrainNormalOnCreation = in.flag();
        m_particleSnapToTerrainOnCreationHeight = in.real();
        m_particleChangeDirectionRadian = in.real();
        m_particleChangeDirectionTime = in.real();
    }
    if (v >= 13)
        m_firstParticleImmediately = in.flag();
    if (v >= 14)
        m_usePriorityParticles = in.flag();

    ParticleIff::exitChunk(iff);

    delete m_particleDescription;
    m_particleDescription = (v <= 2) ? new ParticleDescriptionQuad : ParticleDescription::createDescription(particleType);
    if (m_particleDescription == nullptr)
    {
        Fatal("ParticleEmitterDescription::load: unsupported particle type %d", particleType);
        m_particleDescription = new ParticleDescriptionQuad;
    }
    m_particleDescription->load(iff);

    ParticleIff::exitForm(iff);
}

// ---- write ------------------------------------------------------------------------------------------------------------------------------
// always version 0014; the emitter name is written as the empty string
void
ParticleEmitterDescription::write(ParticleIff::Writer &sink) const
{
    sink.insertForm(TAG_EMTR);
    sink.insertForm(ParticleIff::tagNumber(14));
    m_timing.write(sink);

    const WaveForm *const curves[] = {
        &m_emitterTranslationX, &m_emitterTranslationY, &m_emitterTranslationZ, &m_emitterRotationX, &m_emitterRotationY, &m_emitterRotationZ,
        &m_emitterDistance, &m_emitterShapeSize, &m_emitterSpread, &m_particleGenerationRate, &m_particleEmitSpeed, &m_particleInheritVelocityPercent,
        &m_particleClusterCount, &m_particleClusterRadius, &m_particleLifeTime, &m_particleWeight
    };
    std::vector<uint8_t> image;
    for (const WaveForm *curve : curves)
    {
        curve->write(image);
        sink.insertBlock(image);
    }

    sink.insertChunk(ParticleIff::tag0000());
    ChunkOut out(sink);
    out.text("");
    out.whole(m_emitterEmitDirection);
    out.whole(m_generationType);
    out.whole(m_emitterShape->getEnum());
    out.flag(m_emitterLoopImmediately);
    out.real(m_emitterLifeTimeMin);
    out.real(m_emitterLifeTimeMax);
    out.real(m_emitterMaxParticles);
    out.flag(m_emitterOneShot);
    out.whole(m_emitterOneShotMin);
    out.whole(m_emitterOneShotMax);
    out.flag(m_particleRandomInitialRotation);
    out.whole(m_particleOrientation);
    out.flag(m_particleVisible);
    out.whole(1);                                              // particle description count
    out.whole(m_particleDescription->getParticleType());
    out.text(m_soundPath.c_str());
    out.flag(m_localSpaceParticles);
    out.flag(m_particleGroundCollision);
    out.flag(m_particleKillParticlesOnCollision);
    for (float v : { m_particleCollisionHeightAboveGround, m_particleForwardVelocityMaintainedMin, m_particleForwardVelocityMaintainedMax,
                     m_particleUpVelocityMaintainedMin, m_particleUpVelocityMaintainedMax, m_windResistenceGlobalPercent,
                     m_emitterLodDistanceMin, m_emitterLodDistanceMax })
        out.real(v);
    out.whole(m_flockingType);
    for (float v : { m_flockingSeperationDistance, m_flockingAlignmentGain, m_flockingCohesionGain, m_flockingSeperationGain,
                     m_flockingCageWidth, m_flockingCageHeight })
        out.real(v);
    out.whole(m_flockingCageShape);
    out.whole(m_flockingCageEdgeType);
    out.real(m_flockingHeadingChangeRadian);
    out.real(m_flockingHeadingChangeTime);
    out.real(m_particleTimeOfDayColorPercent);
    out.flag(m_particleSnapToTerrainOnCreation);
    out.flag(m_particleAlignToTerrainNormalOnCreation);
    for (float v : { m_particleSnapToTerrainOnCreationHeight, m_particleChangeDirectionRadian, m_particleChangeDirectionTime })
        out.real(v);
    out.flag(m_firstParticleImmediately);
    out.flag(m_usePriorityParticles);
    sink.exitChunk();

    m_particleDescription->write(sink);
    sink.exitForm();
    sink.exitForm();
}
