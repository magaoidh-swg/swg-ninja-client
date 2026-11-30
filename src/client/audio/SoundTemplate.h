// SoundTemplate.h -- abstract base of the .snd sound templates (Sound2dTemplate / Sound3dTemplate).
//
// Behaviour of addSample:
//   * the "memory limit" gate: with MemoryManager::getLimit >= 375 every sample is added; below 375 only the first
//     2 (limit < 260) / 3 (limit < 375) samples of a template are kept, unless Audio::isToolApplication.  The
//     reconstruction has no MemoryManager limit (treated as "unlimited" == the >= 375 branch) and exposes setMemoryLimit() so a
//     low-memory configuration stays testable.
//   * `cacheSample = forceCacheSample || Audio::getSampleSize(path) <= Audio::getMaxCached2dSampleSize`
//   * Audio::increaseReferenceCount(path, cacheSample) returns the cache key or null (audio disabled / file missing)
//     a non-null key is appended to the list.
#ifndef SWG_CLIENT_AUDIO_SOUNDTEMPLATE_H
#define SWG_CLIENT_AUDIO_SOUNDTEMPLATE_H

#include "Audio.h"
#include "CrcStrings.h"

#include <vector>

class Iff;
class Sound2;

class SoundTemplate
{
    friend class SoundTemplateList;

public:
    enum PlayOrder { PO_random, PO_inOrder, PO_randomNoRepeat };
    enum PlayCount { PC_oneAtATime, PC_allAtOnce };
    enum LoopDelaySampleRate { LDSR_noDelay, LDSR_initial, LDSR_everySample };
    enum FadeInSampleRate { FISR_noFade, FISR_firstSample, FISR_everySample };
    enum FadeOutSampleRate { FOSR_noFade, FOSR_lastSample, FOSR_everySample };
    enum VolumeSampleRateType { VSRT_fullVolume, VSRT_initial, VSRT_everySample, VSRT_seconds };
    enum PitchSampleRateType { PSRT_basePitch, PSRT_initial, PSRT_everySample, PSRT_seconds };

    typedef std::vector<const CrcString *> StringList;

    SoundTemplate();
    explicit SoundTemplate(const char *name);
    virtual ~SoundTemplate();

    virtual bool operator==(const SoundTemplate &rhs) const;
    virtual bool operator!=(const SoundTemplate &rhs) const;

    int  getReferenceCount() const { return m_referenceCount; }
    void addReference() const { ++m_referenceCount; }                       // SoundTemplateList::reference
    int  dropReference() const { return --m_referenceCount; }                // inlined in SoundTemplateList::release
    const PersistentCrcString &getCrcName() const { return m_crcName; }
    const char *getName() const { return m_crcName.getString(); }
    const StringList &getSampleList() const { return *m_samplePathList; }
    void addSample(const char *path, bool forceCacheSample);
    void clearSampleList();
    int  getSampleCount() const { return static_cast<int>(m_samplePathList->size()); }

    virtual Sound2 *createSound() const = 0;                                 // slot 3
    virtual void    load(Iff &iff) = 0;                                      // slot 4
    virtual void    write(std::vector<uint8_t> &out) const = 0;              // slot 5 (writes a complete FORM into `out`)

    virtual bool is2d() const { return false; }
    virtual bool is3d() const { return false; }
    virtual bool isInfiniteLooping() const = 0;                              // slot 8

    virtual float getStartDelayMin() const = 0;                              // slot 9
    virtual float getStartDelayMax() const = 0;
    virtual float getFadeInMin() const = 0;
    virtual float getFadeInMax() const = 0;
    virtual float getFadeOutMin() const = 0;
    virtual float getFadeOutMax() const = 0;
    virtual int   getLoopCountMin() const = 0;
    virtual int   getLoopCountMax() const = 0;
    virtual float getLoopDelayMin() const = 0;
    virtual float getLoopDelayMax() const = 0;
    virtual Audio::SoundCategory getSoundCategory() const = 0;
    virtual PlayOrder getPlayOrder() const = 0;
    virtual PlayCount getPlayCount() const = 0;
    virtual LoopDelaySampleRate getLoopDelaySampleRate() const = 0;
    virtual FadeInSampleRate getFadeInSampleRate() const = 0;
    virtual FadeOutSampleRate getFadeOutSampleRate() const = 0;
    virtual PitchSampleRateType getPitchSampleRateType() const = 0;
    virtual float getPitchSampleRate() const = 0;
    virtual float getPitchMin() const = 0;
    virtual float getPitchMax() const = 0;
    virtual float getPitchInterpolationRate() const = 0;
    virtual int   getPriority() const = 0;
    virtual VolumeSampleRateType getVolumeSampleRateType() const = 0;
    virtual float getVolumeSampleRate() const = 0;
    virtual float getVolumeMin() const = 0;
    virtual float getVolumeMax() const = 0;
    virtual float getVolumeInterpolationRate() const = 0;
    virtual Audio::AttenuationMethod getAttenuationMethod() const = 0;       // slot 36 (+0x90)
    virtual float getDistanceAtMaxVolume() const = 0;                        // slot 37 (+0x94)

    // Test seam for the MemoryManager::getLimit() gate of addSample (default: unlimited).
    static void setMemoryLimit(int megabytes);
    static int  getMemoryLimit();

protected:
    StringList *m_samplePathList;

private:
    mutable int         m_referenceCount;
    PersistentCrcString m_crcName;

    SoundTemplate(const SoundTemplate &);
    SoundTemplate &operator=(const SoundTemplate &);
};

#endif
