// Sound2.h -- abstract base of every playing sound (Sound2d / Sound3d derive from it).
//
// Object layout (sizeof == 0x460; Sound2d adds up to 0x4b4):
//   0x000 vptr  +0x004 SoundTemplate const *m_template  (reference counted)
//   +0x008 SoundId m_soundId (0x20c)        +0x214 bool m_autoDelete (true)   +0x218 EndOfSampleCallBack m_callBack
//   +0x21c SampleId m_sampleId              +0x220 int m_sampleIndex (-1)     +0x224 int m_loopCount
//   +0x228 bool m_positionSpecified         +0x229 bool m_wasParented
//   0x22c ConstWatcher<Object> m_object (vptr, target at +0x230; BaseWatcher is 8 bytes)
//   +0x234 TemporaryCrcString m_hardPointName
//   +0x43c float m_samplePreviousTime       +0x440 float m_userVolume (1.0)   +0x444 float m_userPitchDelta
//   +0x448 float m_obstructionPercent       +0x44c float m_occlusionPercent
//   +0x450 Vector m_position_w              +0x45c CellProperty const *m_parentCell
// The binary layout is documented for reference; this class does not reproduce it byte for byte (virtual table layout and
// STL types differ), the field semantics are preserved.
#ifndef SWG_CLIENT_AUDIO_SOUND2_H
#define SWG_CLIENT_AUDIO_SOUND2_H

#include "Audio.h"
#include "AudioObject.h"
#include "AudioTypes.h"
#include "SoundTemplate.h"
#include "Vector.h"

class Sound2
{
public:
    typedef Audio::EndOfSampleCallBack EndOfSampleCallBack;

    static void install();    // registers the "warnOnMissingHardpoints" debug flag; ExitChain "Sound2"

    Sound2(const SoundTemplate *soundTemplate, const SoundId &soundId);
    virtual ~Sound2();

    // vtable slots 1..25 of Sound2d / Sound3d -
    virtual void  alter(float deltaTime) = 0;
    virtual void  endOfSample() = 0;
    virtual void  stop(float fadeOutTime, bool stoppingOfOutOfRange = false) = 0;
    virtual bool  isSampleFinished() const = 0;
    virtual bool  is2d() const = 0;
    virtual bool  is3d() const = 0;
    virtual void  setCurrentTime(int milliSeconds) = 0;
    virtual void  setPlayBackRate(int playBackRate) = 0;
    virtual int   getCurrentTime() const = 0;
    virtual int   getTotalTime() const = 0;
    virtual float getCurrentSoundTime() const = 0;
    virtual bool  getSampleTime(float &timeCurrent, float &timeTotal) = 0;
    virtual float getPitchDelta() const = 0;
    virtual float getTemplateVolume() const = 0;
    virtual float getAttenuation() const = 0;
    virtual float getDistanceFromListener() const = 0;
    virtual float getDistanceSquaredFromListener() const = 0;
    virtual float getDistanceAtVolumeCutOff() const = 0;
    virtual float getVolume() = 0;
    virtual int   getPlayBackRate() const = 0;
    virtual float getPlayBackRateDelta() const = 0;
    virtual bool  isDeletable() const = 0;
    virtual bool  isPlaying() const = 0;
    virtual bool  usesSample(const CrcString &path) const = 0;
    virtual void  reset() = 0;

    // --- non-virtual accessors ---
    const SoundTemplate *getTemplate() const { return m_template; }
    const SoundId &getSoundId() const { return m_soundId; }
    void  setAutoDelete(bool autoDelete) { m_autoDelete = autoDelete; }
    void  setEndOfSampleCallBack(EndOfSampleCallBack callBack) { m_callBack = callBack; }
    // store a value into the globals.  Nothing in the client binary ever reads them back, so
    // the meaning is unknown; they are kept as plain statics (the setters are the only evidence).
    static void setUnreferencedGlobalA(int value) { ms_unreferencedGlobalA = value; }
    static void setUnreferencedGlobalB(int value) { ms_unreferencedGlobalB = value; }
    static int  getUnreferencedGlobalA() { return ms_unreferencedGlobalA; }
    static int  getUnreferencedGlobalB() { return ms_unreferencedGlobalB; }
    void  setSampleId(const SampleId &sampleId) { m_sampleId = sampleId; }
    const SampleId &getSampleId() const { return m_sampleId; }
    const CrcString *getSamplePath() const;
    void  setPosition_w(const Vector &position_w);
    void  setObject(const AudioObject *object);
    void  setHardPointName(const char *hardPointName);
    const AudioObject *getObject() const { return m_object.getPointer(); }
    int   getLoopCount() const { return m_loopCount; }
    bool  isInfiniteLooping() const { return m_loopCount == -1; }
    bool  isPositionSpecified() const { return m_positionSpecified; }
    Vector getPosition_w() const;
    void  kill(float fadeOutTime = 0.0f);                                     // stop(fade, false)
    void  setParentCell(const AudioCell *parentCell) { m_parentCell = parentCell; }
    const AudioCell *getParentCell() const;
    bool  isObstructed() const;
    bool  isOccluded() const;
    float getOcclusion() const;
    float getObstruction() const;
    void  setUserVolume(float volume) { m_userVolume = volume; }
    float getUserVolume() const { return m_userVolume; }
    void  setUserPitchDelta(float pitchDelta) { m_userPitchDelta = pitchDelta; }
    float getUserPitchDelta() const { return m_userPitchDelta; }
    const TemporaryCrcString &getHardpointName() const { return m_hardPointName; }

    static bool getWarnOnMissingHardpoints();

protected:
    const SoundTemplate *m_template;
    SoundId              m_soundId;
    bool                 m_autoDelete;
    EndOfSampleCallBack  m_callBack;
    SampleId             m_sampleId;
    int                  m_sampleIndex;
    int                  m_loopCount;
    bool                 m_positionSpecified;
    bool                 m_wasParented;
    AudioObjectWatcher   m_object;
    TemporaryCrcString   m_hardPointName;
    float                m_samplePreviousTime;
    float                m_userVolume;
    float                m_userPitchDelta;
    float                m_obstructionPercent;
    float                m_occlusionPercent;
    mutable Vector       m_position_w;
    const AudioCell     *m_parentCell;

private:
    static int ms_unreferencedGlobalA;
    static int ms_unreferencedGlobalB;
    Sound2(const Sound2 &);
    Sound2 &operator=(const Sound2 &);
};

#endif
