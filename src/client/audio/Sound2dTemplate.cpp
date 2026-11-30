// Sound2dTemplate.cpp -- see Sound2dTemplate.h.
#include "Sound2dTemplate.h"

#include "Fatal.h"
#include "Sound2d.h"
#include "SoundTemplateList.h"

#include <cstring>
#include <exception>

namespace
{
    const Tag TAG_SD2D = TAG_STR("SD2D");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_0003 = TAG_STR("0003");

    // ---- byte writer (the Iff writer of the original is not part of the recon file library) -------------------------------
    void putU32LE(std::vector<uint8_t> &b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i))); }
    void putFloat(std::vector<uint8_t> &b, float f)
    {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        putU32LE(b, v);
    }
    void putTagBE(std::vector<uint8_t> &b, uint32_t tag) { for (int i = 3; i >= 0; --i) b.push_back(static_cast<uint8_t>(tag >> (8 * i))); }
    void putU32BE(std::vector<uint8_t> &b, uint32_t v) { for (int i = 3; i >= 0; --i) b.push_back(static_cast<uint8_t>(v >> (8 * i))); }

    // reads the (version independent) head + common tail of a SD2D chunk; the version specific fields are read by the caller
    void readSamplePaths(Iff &iff, SoundTemplateData &d)
    {
        const int32_t count = iff.read_int32();
        d.samplePaths.clear();
        for (int32_t i = 0; i < count; ++i)
            d.samplePaths.push_back(iff.read_string());
    }

    void readBody(Iff &iff, SoundTemplateData &d, bool readLoopCounts)
    {
        // order shared by the four loaders
        d.startDelayMin = iff.read_float();
        d.startDelayMax = iff.read_float();
        d.fadeInMin = iff.read_float();
        d.fadeInMax = iff.read_float();
        (void)readLoopCounts;
        d.loopCountMin = iff.read_int32();
        d.loopCountMax = iff.read_int32();
        d.loopDelayMin = iff.read_float();
        d.loopDelayMax = iff.read_float();
        d.fadeOutMin = iff.read_float();
        d.fadeOutMax = iff.read_float();
        d.soundCategory = iff.read_int32();
        d.playOrder = iff.read_int32();
        d.playCount = iff.read_int32();
        d.loopDelaySampleRate = iff.read_int32();
        d.fadeInSampleRate = iff.read_int32();
        d.fadeOutSampleRate = iff.read_int32();
        d.volumeSampleRateType = iff.read_int32();
        d.volumeSampleRate = iff.read_float();
        d.volumeMin = iff.read_float();
        d.volumeMax = iff.read_float();
        d.volumeInterpolationRate = iff.read_float();
        d.pitchSampleRateType = iff.read_int32();
        d.pitchSampleRate = iff.read_float();
        d.pitchMin = iff.read_float();
        d.pitchMax = iff.read_float();
        d.pitchInterpolationRate = iff.read_float();
        d.priority = iff.read_int32();
    }
}

SoundTemplateData::SoundTemplateData()
    : version(-1)
    , startDelayMin(0), startDelayMax(0), fadeInMin(0), fadeInMax(0)
    , loopCountMin(0), loopCountMax(0)
    , loopDelayMin(0), loopDelayMax(0), fadeOutMin(0), fadeOutMax(0)
    , soundCategory(0), playOrder(0), playCount(0), loopDelaySampleRate(0), fadeInSampleRate(0), fadeOutSampleRate(0)
    , volumeSampleRateType(0), volumeSampleRate(0), volumeMin(0), volumeMax(0), volumeInterpolationRate(0)
    , pitchSampleRateType(0), pitchSampleRate(0), pitchMin(0), pitchMax(0), pitchInterpolationRate(0)
    , priority(0), attenuationMethod(0), hasAttenuationMethod(false), distanceAtMaxVolume(0), hasDistanceAtMaxVolume(false)
    , bytesLeftInChunk(0), distance3d(0), has3dDistance(false), bytesLeftIn3dChunk(0)
{
}

// The anonymous template: the same field initialisation as the named constructor below.
Sound2dTemplate::Sound2dTemplate()
    : SoundTemplate()
    , m_startDelayMin(0), m_startDelayMax(0), m_fadeInMin(0), m_fadeInMax(0)
    , m_loopCountMin(0), m_loopCountMax(0), m_loopDelayMin(0), m_loopDelayMax(0), m_fadeOutMin(0), m_fadeOutMax(0)
    , m_soundCategory(Audio::SC_ambient)
    , m_playOrder(PO_inOrder)                       // +0x48 := 1
    , m_playCount(PC_oneAtATime)
    , m_loopDelaySampleRate(LDSR_noDelay), m_fadeInSampleRate(FISR_noFade), m_fadeOutSampleRate(FOSR_noFade)
    , m_pitchSampleRateType(PSRT_basePitch), m_pitchSampleRate(0), m_pitchMin(0), m_pitchMax(0), m_pitchInterpolationRate(0)
    , m_volumeSampleRateType(VSRT_fullVolume), m_volumeSampleRate(0), m_volumeMin(0), m_volumeMax(0), m_volumeInterpolationRate(0)
    , m_priority(9)                                 // +0x84 := 9
    , m_attenuationMethod(Audio::AM_none), m_distanceAtMaxVolume(0)
{
}

Sound2dTemplate::Sound2dTemplate(const char *name)
    : SoundTemplate(name)
    , m_startDelayMin(0), m_startDelayMax(0), m_fadeInMin(0), m_fadeInMax(0)
    , m_loopCountMin(0), m_loopCountMax(0), m_loopDelayMin(0), m_loopDelayMax(0), m_fadeOutMin(0), m_fadeOutMax(0)
    , m_soundCategory(Audio::SC_ambient)
    , m_playOrder(PO_inOrder)
    , m_playCount(PC_oneAtATime)
    , m_loopDelaySampleRate(LDSR_noDelay), m_fadeInSampleRate(FISR_noFade), m_fadeOutSampleRate(FOSR_noFade)
    , m_pitchSampleRateType(PSRT_basePitch), m_pitchSampleRate(0), m_pitchMin(0), m_pitchMax(0), m_pitchInterpolationRate(0)
    , m_volumeSampleRateType(VSRT_fullVolume), m_volumeSampleRate(0), m_volumeMin(0), m_volumeMax(0), m_volumeInterpolationRate(0)
    , m_priority(9)
    , m_attenuationMethod(Audio::AM_none), m_distanceAtMaxVolume(0)
{
}

Sound2dTemplate::~Sound2dTemplate() {}

bool Sound2dTemplate::isInfiniteLooping() const
{
    return m_loopCountMin == -1 || m_loopCountMax == -1;
}

// field by field comparison (float compare, not bitwise), then SoundTemplate::operator
bool Sound2dTemplate::equals2d(const Sound2dTemplate &rhs) const
{
    if (this == &rhs)
        return true;
    return m_startDelayMin == rhs.m_startDelayMin && m_startDelayMax == rhs.m_startDelayMax
        && m_fadeInMin == rhs.m_fadeInMin && m_fadeInMax == rhs.m_fadeInMax
        && m_loopCountMin == rhs.m_loopCountMin && m_loopCountMax == rhs.m_loopCountMax
        && m_loopDelayMin == rhs.m_loopDelayMin && m_loopDelayMax == rhs.m_loopDelayMax
        && m_fadeOutMin == rhs.m_fadeOutMin && m_fadeOutMax == rhs.m_fadeOutMax
        && m_soundCategory == rhs.m_soundCategory && m_playOrder == rhs.m_playOrder && m_playCount == rhs.m_playCount
        && m_loopDelaySampleRate == rhs.m_loopDelaySampleRate && m_fadeInSampleRate == rhs.m_fadeInSampleRate
        && m_fadeOutSampleRate == rhs.m_fadeOutSampleRate
        && m_pitchSampleRateType == rhs.m_pitchSampleRateType && m_pitchSampleRate == rhs.m_pitchSampleRate
        && m_pitchMin == rhs.m_pitchMin && m_pitchMax == rhs.m_pitchMax && m_pitchInterpolationRate == rhs.m_pitchInterpolationRate
        && m_priority == rhs.m_priority
        && m_volumeSampleRateType == rhs.m_volumeSampleRateType && m_volumeSampleRate == rhs.m_volumeSampleRate
        && m_volumeMin == rhs.m_volumeMin && m_volumeMax == rhs.m_volumeMax
        && m_volumeInterpolationRate == rhs.m_volumeInterpolationRate
        && m_attenuationMethod == rhs.m_attenuationMethod && m_distanceAtMaxVolume == rhs.m_distanceAtMaxVolume
        && SoundTemplate::operator==(rhs);
}

// new Sound2d (allocated from the Sound2d MemoryBlockManager) bound to SoundId(0, name)
Sound2 *Sound2dTemplate::createSound() const
{
    return new Sound2d(this, SoundId(0, getName()));
}

SoundTemplate *Sound2dTemplate::create(const char *name, Iff &iff)
{
    Sound2dTemplate *t = new Sound2dTemplate(name);
    t->load(iff);
    return t;
}

void Sound2dTemplate::install()
{
    SoundTemplateList::assignBinding(getTag(), create);
}

void Sound2dTemplate::remove()
{
    SoundTemplateList::removeBinding(getTag());
}

void Sound2dTemplate::load(Iff &iff)
{
    load(iff, false);
}

static std::string tagText(Tag t)
{
    // each of the four bytes is printed when isprint, else '?'
    std::string s;
    for (int i = 0; i < 4; ++i)
    {
        const unsigned c = (t >> (24 - 8 * i)) & 0xff;
        s += (c >= 0x20 && c < 0x7f) ? static_cast<char>(c) : '?';
    }
    return s;
}

// The four loaders (0000) (0001) (0002) (0003).
bool Sound2dTemplate::parse(Iff &iff, SoundTemplateData &d, std::string *error)
{
    try
    {
        iff.enterForm(TAG_SD2D);
        const Tag version = iff.getCurrentName();
        switch (version)
        {
        case TAG_0000: case TAG_0001: case TAG_0002: case TAG_0003:
            break;
        default:
            if (error) *error = "Sound2dTemplate::load() - Unsupported data version: " + tagText(version);
            return false;
        }
        iff.enterChunk(version);
        d.version = static_cast<int>(version & 0xff) - '0';
        readSamplePaths(iff, d);
        readBody(iff, d, true);
        d.hasAttenuationMethod = false;
        d.hasDistanceAtMaxVolume = false;
        if (version == TAG_0001)
        {
            d.attenuationMethod = iff.read_int32();      // +0x88
            d.hasAttenuationMethod = true;
            d.distanceAtMaxVolume = iff.read_float();    // +0x8c
            d.hasDistanceAtMaxVolume = true;
        }
        else if (version == TAG_0002 || version == TAG_0003)
        {
            d.distanceAtMaxVolume = iff.read_float();
            d.hasDistanceAtMaxVolume = true;
        }
        d.bytesLeftInChunk = iff.getChunkLengthLeft();
        iff.exitChunk();
        iff.exitForm();
        return true;
    }
    catch (const std::exception &e)
    {
        if (error) *error = std::string("Sound2dTemplate::parse: ") + e.what();
        return false;
    }
}

void Sound2dTemplate::apply(const SoundTemplateData &d, bool forceCacheSample)
{
    // sample list: reserve + clear, then addSample for each path (prologue; note that clear does NOT release
    // references -- the original clears the vector only; templates are freshly constructed so the list is empty anyway)
    m_samplePathList->clear();
    for (size_t i = 0; i < d.samplePaths.size(); ++i)
        addSample(d.samplePaths[i].c_str(), forceCacheSample);

    m_startDelayMin = d.startDelayMin;
    m_startDelayMax = d.startDelayMax;
    m_fadeInMin = d.fadeInMin;
    m_fadeInMax = d.fadeInMax;
    m_loopCountMin = d.loopCountMin;
    m_loopCountMax = d.loopCountMax;
    if (d.version != 3 && m_loopCountMin > -1)       // versions 0..2: both counts are stored 0 based
    {
        ++m_loopCountMin;
        ++m_loopCountMax;
    }
    m_loopDelayMin = d.loopDelayMin;
    m_loopDelayMax = d.loopDelayMax;
    m_fadeOutMin = d.fadeOutMin;
    m_fadeOutMax = d.fadeOutMax;
    m_soundCategory = static_cast<Audio::SoundCategory>(d.soundCategory);
    m_playOrder = static_cast<PlayOrder>(d.playOrder);
    m_playCount = static_cast<PlayCount>(d.playCount);
    m_loopDelaySampleRate = static_cast<LoopDelaySampleRate>(d.loopDelaySampleRate);
    m_fadeInSampleRate = static_cast<FadeInSampleRate>(d.fadeInSampleRate);
    m_fadeOutSampleRate = static_cast<FadeOutSampleRate>(d.fadeOutSampleRate);
    m_volumeSampleRateType = static_cast<VolumeSampleRateType>(d.volumeSampleRateType);
    m_volumeSampleRate = d.volumeSampleRate;
    m_volumeMin = d.volumeMin;
    m_volumeMax = d.volumeMax;
    m_volumeInterpolationRate = d.volumeInterpolationRate;
    m_pitchSampleRateType = static_cast<PitchSampleRateType>(d.pitchSampleRateType);
    m_pitchSampleRate = d.pitchSampleRate;
    m_pitchMin = d.pitchMin;
    m_pitchMax = d.pitchMax;
    m_pitchInterpolationRate = d.pitchInterpolationRate;
    m_priority = d.priority;
    if (d.hasAttenuationMethod)
        m_attenuationMethod = static_cast<Audio::AttenuationMethod>(d.attenuationMethod);
    if (d.hasDistanceAtMaxVolume)
        m_distanceAtMaxVolume = d.distanceAtMaxVolume;

    // post-load rules
    if (m_soundCategory == Audio::SC_ambient)
        m_priority = 5;
    else if (m_soundCategory == Audio::SC_playerMusic)
        m_priority = 3;
    if (0.0f < m_distanceAtMaxVolume)
        m_attenuationMethod = Audio::AM_2d;
    if (getAttenuationMethod() != Audio::AM_none && m_distanceAtMaxVolume <= 0.0f)
        m_distanceAtMaxVolume = 0.01f;               // 0x3c23d70a
}

void Sound2dTemplate::load(Iff &iff, bool forceCacheSample)
{
    SoundTemplateData d;
    std::string error;
    if (!parse(iff, d, &error))
    {
        Fatal("%s", error.c_str());                  // "Sound2dTemplate::load() - Unsupported data version: %s"
        return;
    }
    apply(d, forceCacheSample);
}

// writes FORM SD2D { CHUNK 0003 } (the current format) into `out`
void Sound2dTemplate::write(std::vector<uint8_t> &out) const
{
    std::vector<uint8_t> chunk;
    putU32LE(chunk, static_cast<uint32_t>(m_samplePathList->size()));
    for (StringList::const_iterator it = m_samplePathList->begin(); it != m_samplePathList->end(); ++it)
    {
        const char *s = (*it)->getString();
        const size_t n = std::strlen(s);
        chunk.insert(chunk.end(), s, s + n);
        chunk.push_back(0);
    }
    putFloat(chunk, m_startDelayMin);
    putFloat(chunk, m_startDelayMax);
    putFloat(chunk, m_fadeInMin);
    putFloat(chunk, m_fadeInMax);
    putU32LE(chunk, static_cast<uint32_t>(m_loopCountMin));
    putU32LE(chunk, static_cast<uint32_t>(m_loopCountMax));
    putFloat(chunk, m_loopDelayMin);
    putFloat(chunk, m_loopDelayMax);
    putFloat(chunk, m_fadeOutMin);
    putFloat(chunk, m_fadeOutMax);
    putU32LE(chunk, static_cast<uint32_t>(m_soundCategory));
    putU32LE(chunk, static_cast<uint32_t>(m_playOrder));
    putU32LE(chunk, static_cast<uint32_t>(m_playCount));
    putU32LE(chunk, static_cast<uint32_t>(m_loopDelaySampleRate));
    putU32LE(chunk, static_cast<uint32_t>(m_fadeInSampleRate));
    putU32LE(chunk, static_cast<uint32_t>(m_fadeOutSampleRate));
    putU32LE(chunk, static_cast<uint32_t>(m_volumeSampleRateType));
    putFloat(chunk, m_volumeSampleRate);
    putFloat(chunk, m_volumeMin);
    putFloat(chunk, m_volumeMax);
    putFloat(chunk, m_volumeInterpolationRate);
    putU32LE(chunk, static_cast<uint32_t>(m_pitchSampleRateType));
    putFloat(chunk, m_pitchSampleRate);
    putFloat(chunk, m_pitchMin);
    putFloat(chunk, m_pitchMax);
    putFloat(chunk, m_pitchInterpolationRate);
    putU32LE(chunk, static_cast<uint32_t>(m_priority));
    putFloat(chunk, m_distanceAtMaxVolume);

    const uint32_t chunkTotal = 8 + static_cast<uint32_t>(chunk.size());
    putTagBE(out, TAG_FORM);
    putU32BE(out, 4 + chunkTotal);
    putTagBE(out, TAG_SD2D);
    putTagBE(out, TAG_0003);
    putU32BE(out, static_cast<uint32_t>(chunk.size()));
    out.insert(out.end(), chunk.begin(), chunk.end());
}
