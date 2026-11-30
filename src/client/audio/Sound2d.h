// Sound2d.h -- a sound played through a Miles 2D sample or stream (also the base of Sound3d).
#ifndef SWG_CLIENT_AUDIO_SOUND2D_H
#define SWG_CLIENT_AUDIO_SOUND2D_H

#include "Sound2.h"
#include "Sound2dTemplate.h"

#include <cstddef>
#include <vector>

class Sound2d : public Sound2
{
public:
    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void operator delete(void *pointer);
    static int  getCount();                        // MemoryBlockManager allocated count
    static int  getMaxCount();

    Sound2d(const Sound2dTemplate *soundTemplate, const SoundId &soundId);
    virtual ~Sound2d();

    const Sound2dTemplate *getTemplate() const;

    virtual void  alter(float deltaTime);
    virtual void  endOfSample();
    virtual void  stop(float fadeOutTime, bool stoppingOfOutOfRange = false);
    virtual bool  isSampleFinished() const;
    virtual bool  is2d() const;
    virtual bool  is3d() const;
    virtual void  setCurrentTime(int milliSeconds);
    virtual void  setPlayBackRate(int playBackRate);
    virtual int   getCurrentTime() const;
    virtual int   getTotalTime() const;
    virtual float getCurrentSoundTime() const;
    virtual bool  getSampleTime(float &timeCurrent, float &timeTotal);
    virtual float getPitchDelta() const;
    virtual float getTemplateVolume() const;
    virtual float getAttenuation() const;
    virtual float getDistanceFromListener() const;
    virtual float getDistanceSquaredFromListener() const;
    virtual float getDistanceAtVolumeCutOff() const;
    virtual float getVolume();
    virtual int   getPlayBackRate() const;
    virtual float getPlayBackRateDelta() const;
    virtual bool  isDeletable() const;
    virtual bool  isPlaying() const;
    virtual bool  usesSample(const CrcString &path) const;
    virtual void  reset();

    // The manual fade out state of the sound (+0x4a0 / +0x474 / +0x49c); VehicleHoverDynamicsClient reads the fade out of the sound it replaces.
    bool  isManualFadeOutStarted() const { return m_manualFadeOutStarted; }
    float getFadeOutTime() const { return m_fadeOutTime; }
    float getFadeOutTimer() const { return m_fadeOutTimer; }

    // Pool of "sample index" vectors used by the PO_randomNoRepeat play order
    typedef std::vector<int> IndexPool;

protected:
    float  m_currentSoundTime;
    float  m_startDelay;
    float  m_currentStartDelay;
    float  m_fadeInTime;
    int    m_currentLoop;
    float  m_fadeOutTime;
    float  m_templateVolume;
    float  m_templateVolumeStart;
    float  m_templateVolumeGoal;
    float  m_templateVolumeTimer;
    float  m_pitchHalfStepCurrent;
    float  m_pitchHalfStepStart;
    float  m_pitchHalfStepGoal;
    float  m_pitchTimer;
    bool   m_endOfSample;
    float  m_fadeOutTimer;
    bool   m_manualFadeOutStarted;
    bool   m_stoppedOutOfRange;
    int    m_initialPlayBackRate;
    bool   m_sampleStarted;
    IndexPool *m_indexPool;
    int    m_indexPoolDepth;

private:
    bool  shouldPlayNow() const;              // the "canStart" test
    void  updateTemplatePitch(float deltaTime);
    void  updateTemplateVolume(float deltaTime);
    float getFade();
    void  startSample();
    void  setupNextSample();
    void  setupStartDelay();
    void  setupFadeIn();
    void  setupFadeOut();
    void  setupVolume();
    void  setupPitch();
    void  releaseSample();                    // via Audio::releaseSampleId
    float getFadeoutVolume() const;

    friend class Sound3d;

    Sound2d();
    Sound2d(const Sound2d &);
    Sound2d &operator=(const Sound2d &);
};

#endif
