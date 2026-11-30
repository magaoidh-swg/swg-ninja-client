// Sound2dTemplate.h -- the "SD2D" sound template (.snd) used for 2D / streamed sounds, and the base of Sound3dTemplate.
//
// File format: FORM SD2D { CHUNK 0000 | 0001 | 0002 | 0003 }.  All four chunk versions share one field order (little endian):
//   int32 fileNameCount; fileNameCount x NUL-terminated path;
//   float startDelayMin, startDelayMax, fadeInMin, fadeInMax; int32 loopCountMin, loopCountMax;
//   float loopDelayMin, loopDelayMax, fadeOutMin, fadeOutMax;
//   int32 soundCategory, playOrder, playCount, loopDelaySampleRate, fadeInSampleRate, fadeOutSampleRate, volumeSampleRateType;
//   float volumeSampleRate, volumeMin, volumeMax, volumeInterpolationRate;
//   int32 pitchSampleRateType; float pitchSampleRate, pitchMin, pitchMax, pitchInterpolationRate; int32 priority;
//   then 0000: nothing;  0001: int32 attenuationMethod, float distanceAtMaxVolume;  0002 / 0003: float distanceAtMaxVolume.
// Versions 0000..0002 store the loop counts 0 based: when loopCountMin > -1 both counts are incremented by one after reading;
// version 0003 stores them as used (also what write() emits).
// Post-load (after the version dispatch)
//   category 0 (ambient) -> priority 5; category 9 (playerMusic) -> priority 3;
//   distanceAtMaxVolume > 0 -> attenuationMethod = AM_2d;
//   attenuationMethod != AM_none && distanceAtMaxVolume <= 0 -> distanceAtMaxVolume = 0.01f (0x3c23d70a).
#ifndef SWG_CLIENT_AUDIO_SOUND2DTEMPLATE_H
#define SWG_CLIENT_AUDIO_SOUND2DTEMPLATE_H

#include "Iff.h"
#include "SoundTemplate.h"
#include "Tag.h"

#include <cstdint>
#include <string>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// Plain image of one .snd chunk after parsing, before the post-load adjustments.  Used by the loader and by the
// population test (census of versions / field values).
struct SoundTemplateData
{
    int      version;                    // 0..3 (the chunk tag 0000..0003)
    std::vector<std::string> samplePaths;
    float    startDelayMin, startDelayMax, fadeInMin, fadeInMax;
    int32_t  loopCountMin, loopCountMax;
    float    loopDelayMin, loopDelayMax, fadeOutMin, fadeOutMax;
    int32_t  soundCategory, playOrder, playCount, loopDelaySampleRate, fadeInSampleRate, fadeOutSampleRate;
    int32_t  volumeSampleRateType;
    float    volumeSampleRate, volumeMin, volumeMax, volumeInterpolationRate;
    int32_t  pitchSampleRateType;
    float    pitchSampleRate, pitchMin, pitchMax, pitchInterpolationRate;
    int32_t  priority;
    int32_t  attenuationMethod;          // only version 1 stores it; others leave the template default
    bool     hasAttenuationMethod;
    float    distanceAtMaxVolume;
    bool     hasDistanceAtMaxVolume;     // versions 1..3
    size_t   bytesLeftInChunk;           // unread bytes when the loader stopped (0 for a well formed file)
    // Sound3dTemplate only: the SD3D chunk 0000 distance (overrides the 2D one) and its leftover bytes
    float    distance3d;
    bool     has3dDistance;
    size_t   bytesLeftIn3dChunk;

    SoundTemplateData();
};

class Sound2dTemplate : public SoundTemplate
{
public:
    Sound2dTemplate();
    explicit Sound2dTemplate(const char *name);
    virtual ~Sound2dTemplate();

    bool equals2d(const Sound2dTemplate &rhs) const;           // the overload; not virtual in the original

    virtual Sound2 *createSound() const;
    static SoundTemplate *create(const char *name, Iff &iff);
    static void install();
    static void remove();                                      // ? (see SoundTemplateList::removeBinding)
    static Tag getTag() { return TAG(S, D, 2, D); }

    virtual void load(Iff &iff);
    virtual void load(Iff &iff, bool forceCacheSample);
    virtual void write(std::vector<uint8_t> &out) const;

    // Parse FORM SD2D (already entered by the caller or not -- see implementation) into plain data.
    // Returns false and fills `error` for an unsupported version.  The Iff is left at the end of the SD2D form.
    static bool parse(Iff &iff, SoundTemplateData &data, std::string *error);   // the four load_000N functions
    // Apply parsed data to this template: sample list via addSample, fields, loopCount increment, post-load rules.
    void apply(const SoundTemplateData &data, bool forceCacheSample);

    void setStartDelayMin(float v) { m_startDelayMin = v; }
    void setStartDelayMax(float v) { m_startDelayMax = v; }
    void setFadeInMin(float v) { m_fadeInMin = v; }
    void setFadeInMax(float v) { m_fadeInMax = v; }
    void setFadeOutMin(float v) { m_fadeOutMin = v; }
    void setFadeOutMax(float v) { m_fadeOutMax = v; }
    void setLoopCountMin(int v) { m_loopCountMin = v; }
    void setLoopCountMax(int v) { m_loopCountMax = v; }
    void setLoopDelayMin(float v) { m_loopDelayMin = v; }
    void setLoopDelayMax(float v) { m_loopDelayMax = v; }
    void setSoundCategory(Audio::SoundCategory v) { m_soundCategory = v; }
    void setPlayOrder(PlayOrder v) { m_playOrder = v; }
    void setPlayCount(PlayCount v) { m_playCount = v; }
    void setLoopDelaySampleRate(LoopDelaySampleRate v) { m_loopDelaySampleRate = v; }
    void setFadeInSampleRate(FadeInSampleRate v) { m_fadeInSampleRate = v; }
    void setFadeOutSampleRate(FadeOutSampleRate v) { m_fadeOutSampleRate = v; }
    void setPitchSampleRateType(PitchSampleRateType v) { m_pitchSampleRateType = v; }
    void setPitchSampleRate(float v) { m_pitchSampleRate = v; }
    void setPitchMin(float v) { m_pitchMin = v; }
    void setPitchMax(float v) { m_pitchMax = v; }
    void setPitchInterpolationRate(float v) { m_pitchInterpolationRate = v; }
    void setPriority(int v) { m_priority = v; }
    void setVolumeSampleRateType(VolumeSampleRateType v) { m_volumeSampleRateType = v; }
    void setVolumeSampleRate(float v) { m_volumeSampleRate = v; }
    void setVolumeMin(float v) { m_volumeMin = v; }
    void setVolumeMax(float v) { m_volumeMax = v; }
    void setVolumeInterpolationRate(float v) { m_volumeInterpolationRate = v; }
    void setAttenuationMethod(Audio::AttenuationMethod v) { m_attenuationMethod = v; }
    void setDistanceAtMaxVolume(float v) { m_distanceAtMaxVolume = v; }

    virtual bool  is2d() const { return true; }
    virtual bool  isInfiniteLooping() const;
    virtual float getStartDelayMin() const { return m_startDelayMin; }
    virtual float getStartDelayMax() const { return m_startDelayMax; }
    virtual float getFadeInMin() const { return m_fadeInMin; }
    virtual float getFadeInMax() const { return m_fadeInMax; }
    virtual float getFadeOutMin() const { return m_fadeOutMin; }
    virtual float getFadeOutMax() const { return m_fadeOutMax; }
    virtual int   getLoopCountMin() const { return m_loopCountMin; }
    virtual int   getLoopCountMax() const { return m_loopCountMax; }
    virtual float getLoopDelayMin() const { return m_loopDelayMin; }
    virtual float getLoopDelayMax() const { return m_loopDelayMax; }
    virtual Audio::SoundCategory getSoundCategory() const { return m_soundCategory; }
    virtual PlayOrder getPlayOrder() const { return m_playOrder; }
    virtual PlayCount getPlayCount() const { return m_playCount; }
    virtual LoopDelaySampleRate getLoopDelaySampleRate() const { return m_loopDelaySampleRate; }
    virtual FadeInSampleRate getFadeInSampleRate() const { return m_fadeInSampleRate; }
    virtual FadeOutSampleRate getFadeOutSampleRate() const { return m_fadeOutSampleRate; }
    virtual PitchSampleRateType getPitchSampleRateType() const { return m_pitchSampleRateType; }
    virtual float getPitchSampleRate() const { return m_pitchSampleRate; }
    virtual float getPitchMin() const { return m_pitchMin; }
    virtual float getPitchMax() const { return m_pitchMax; }
    virtual float getPitchInterpolationRate() const { return m_pitchInterpolationRate; }
    virtual int   getPriority() const { return m_priority; }
    virtual VolumeSampleRateType getVolumeSampleRateType() const { return m_volumeSampleRateType; }
    virtual float getVolumeSampleRate() const { return m_volumeSampleRate; }
    virtual float getVolumeMin() const { return m_volumeMin; }
    virtual float getVolumeMax() const { return m_volumeMax; }
    virtual float getVolumeInterpolationRate() const { return m_volumeInterpolationRate; }
    virtual Audio::AttenuationMethod getAttenuationMethod() const { return m_attenuationMethod; }
    virtual float getDistanceAtMaxVolume() const { return m_distanceAtMaxVolume; }

protected:
    float                    m_startDelayMin;      // +0x1c
    float                    m_startDelayMax;      // +0x20
    float                    m_fadeInMin;          // +0x24
    float                    m_fadeInMax;          // +0x28
    int                      m_loopCountMin;       // +0x2c
    int                      m_loopCountMax;       // +0x30
    float                    m_loopDelayMin;       // +0x34
    float                    m_loopDelayMax;       // +0x38
    float                    m_fadeOutMin;         // +0x3c
    float                    m_fadeOutMax;         // +0x40
    Audio::SoundCategory     m_soundCategory;      // +0x44
    PlayOrder                m_playOrder;          // +0x48
    PlayCount                m_playCount;          // +0x4c
    LoopDelaySampleRate      m_loopDelaySampleRate;// +0x50
    FadeInSampleRate         m_fadeInSampleRate;   // +0x54
    FadeOutSampleRate        m_fadeOutSampleRate;  // +0x58
    PitchSampleRateType      m_pitchSampleRateType;// +0x5c
    float                    m_pitchSampleRate;    // +0x60
    float                    m_pitchMin;           // +0x64
    float                    m_pitchMax;           // +0x68
    float                    m_pitchInterpolationRate; // +0x6c
    VolumeSampleRateType     m_volumeSampleRateType;   // +0x70
    float                    m_volumeSampleRate;   // +0x74
    float                    m_volumeMin;          // +0x78
    float                    m_volumeMax;          // +0x7c
    float                    m_volumeInterpolationRate; // +0x80
    int                      m_priority;           // +0x84
    Audio::AttenuationMethod m_attenuationMethod;  // +0x88
    float                    m_distanceAtMaxVolume;// +0x8c

private:
    Sound2dTemplate(const Sound2dTemplate &);
    Sound2dTemplate &operator=(const Sound2dTemplate &);
};

SWG_ORIGINAL_LAYOUT(sizeof(Sound2dTemplate) == 0x90, "Sound2dTemplate is 0x90 bytes in SwgClient_r (operator new(0x90))");

#endif
