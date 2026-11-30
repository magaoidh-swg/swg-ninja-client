// Sound2d.cpp -- see Sound2d.h.
#include "Sound2d.h"

#include "Audio.h"
#include "AudioMath.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "Random.h"
#include "SoundTemplateList.h"

#include <cmath>
#include <cstdlib>

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;
    int                 s_maxAllocatedSoundCount = 0;
    std::vector<Sound2d::IndexPool *> s_indexPools;           // bc/c0: free pool of "random no repeat" index vectors

    // take a pool vector (create one with room for 10 ints when none is free)
    Sound2d::IndexPool *acquireIndexPool()
    {
        if (s_indexPools.empty())
        {
            Sound2d::IndexPool *pool = new Sound2d::IndexPool;
            pool->reserve(10);
            s_indexPools.push_back(pool);
        }
        Sound2d::IndexPool *pool = s_indexPools.back();
        s_indexPools.pop_back();
        return pool;
    }

    void releaseIndexPool(Sound2d::IndexPool *pool) { s_indexPools.push_back(pool); }

    // createIndexPools pre-creates 10 pools; destroyIndexPools deletes every free pool.
    void createIndexPools()
    {
        s_indexPools.reserve(10);
        for (int i = 0; i < 10; ++i)
        {
            Sound2d::IndexPool *pool = new Sound2d::IndexPool;
            pool->reserve(10);
            s_indexPools.push_back(pool);
        }
    }

    void destroyIndexPools()
    {
        for (size_t i = 0; i < s_indexPools.size(); ++i)
            delete s_indexPools[i];
        s_indexPools.clear();
    }

    // Random::random interpolation between two template values (see AudioMath::randomInterval)
    float randomBetween(float min, float max)
    {
        return AudioMath::randomInterval(min, max, Random::random());
    }
}

void Sound2d::install()
{
    s_memoryBlockManager = new MemoryBlockManager("Sound2d::install::m_memoryBlockManager", false, static_cast<int>(sizeof(Sound2d)), 128, 1, 0);
    createIndexPools();
    ExitChain::add(&Sound2d::remove, "Sound2d::remove()");
}

void Sound2d::remove()
{
    destroyIndexPools();
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

void *Sound2d::operator new(size_t)
{
    const int allocated = s_memoryBlockManager->getAllocatedCount();
    if (s_maxAllocatedSoundCount < allocated + 1)
        s_maxAllocatedSoundCount = allocated + 1;
    return s_memoryBlockManager->allocate(false);
}

void Sound2d::operator delete(void *pointer)
{
    s_memoryBlockManager->free(pointer);
}

int Sound2d::getCount() { return s_memoryBlockManager ? s_memoryBlockManager->getAllocatedCount() : 0; }
int Sound2d::getMaxCount() { return s_maxAllocatedSoundCount; }

Sound2d::Sound2d(const Sound2dTemplate *soundTemplate, const SoundId &soundId)
    : Sound2(soundTemplate, soundId)
    , m_currentSoundTime(0.0f)
    , m_startDelay(0.0f)
    , m_currentStartDelay(0.0f)
    , m_fadeInTime(0.0f)
    , m_currentLoop(0)
    , m_fadeOutTime(0.0f)
    , m_templateVolume(0.0f)
    , m_templateVolumeStart(0.0f)
    , m_templateVolumeGoal(0.0f)
    , m_templateVolumeTimer(0.0f)
    , m_pitchHalfStepCurrent(0.0f)
    , m_pitchHalfStepStart(0.0f)
    , m_pitchHalfStepGoal(0.0f)
    , m_pitchTimer(0.0f)
    , m_endOfSample(true)
    , m_fadeOutTimer(0.0f)
    , m_manualFadeOutStarted(false)
    , m_stoppedOutOfRange(false)
    , m_initialPlayBackRate(-1)
    , m_sampleStarted(false)
    , m_indexPool(nullptr)
    , m_indexPoolDepth(0)
{
    // m_loopCount := random in [loopCountMin, loopCountMax]  (vtable 0x3c / 0x40, Random::random() % (range + 1))
    const int loopCountMax = m_template->getLoopCountMax();
    const int loopCountMin = m_template->getLoopCountMin();
    const int range = (loopCountMax - loopCountMin) + 1;
    m_loopCount = (range != 0 ? Random::random() % range : 0) + loopCountMin;

    const int sampleCount = m_template->getSampleCount();
    if (1 < sampleCount && m_template->getPlayOrder() == SoundTemplate::PO_randomNoRepeat)
    {
        m_indexPool = acquireIndexPool();
        m_indexPoolDepth = sampleCount;
        m_indexPool->resize(static_cast<size_t>(sampleCount));
        for (int i = 0; i < sampleCount; ++i)
            (*m_indexPool)[static_cast<size_t>(i)] = i;
    }
}

Sound2d::~Sound2d()
{
    if (m_indexPool != nullptr)
        releaseIndexPool(m_indexPool);
}

const Sound2dTemplate *Sound2d::getTemplate() const
{
    return static_cast<const Sound2dTemplate *>(m_template);
}

bool Sound2d::shouldPlayNow() const
{
    const int sampleCount = m_template->getSampleCount();
    const float loopDelayMax = m_template->getLoopDelayMax();
    const bool keepSample = !(m_currentLoop < 1 || loopDelayMax > 0.0f || 1 < sampleCount);
    const bool infinite = isInfiniteLooping();
    if ((m_loopCount <= m_currentLoop || keepSample) && !infinite)
        return false;
    return true;
}

void Sound2d::alter(float deltaTime)
{
    if (m_endOfSample)
        reset();                                                    // vtable slot 25

    if (!isDeletable())                                             // vtable slot 22
    {
        if (m_manualFadeOutStarted)
            stop(m_fadeOutTime, false);                             // vtable slot 3

        if (m_currentStartDelay <= 0.0f)
        {
            const float cutOff = getDistanceAtVolumeCutOff();
            const float distanceSquared = getDistanceSquaredFromListener();
            if (distanceSquared <= cutOff * cutOff)
            {
                const bool ready = shouldPlayNow();
                if ((!m_sampleStarted || m_stoppedOutOfRange) && ready && !m_manualFadeOutStarted)
                {
                    startSample();
                }
                else
                {
                    if (Audio::isSampleValid(m_sampleId))
                    {
                        updateTemplateVolume(deltaTime);
                        Audio::setSampleVolume(m_sampleId, getVolume());
                        updateTemplatePitch(deltaTime);
                        Audio::setSamplePlayBackRate(m_sampleId, m_initialPlayBackRate, getPlayBackRateDelta());

                        if (m_template->getAttenuationMethod() != Audio::AM_none)
                        {
                            const float rate = deltaTime * 0.33333334f;
                            if (!isObstructed())
                            {
                                m_obstructionPercent = -m_obstructionPercent * rate + m_obstructionPercent;
                                if (m_obstructionPercent < 0.05f)
                                    m_obstructionPercent = 0.0f;
                            }
                            else
                            {
                                m_obstructionPercent = (1.0f - m_obstructionPercent) * rate + m_obstructionPercent;
                                if (0.95f < m_obstructionPercent)
                                    m_obstructionPercent = 1.0f;
                            }
                            if (!isOccluded())
                            {
                                m_occlusionPercent = -m_occlusionPercent * rate + m_occlusionPercent;
                                if (m_occlusionPercent < 0.05f)
                                    m_occlusionPercent = 0.0f;
                            }
                            else
                            {
                                m_occlusionPercent = (1.0f - m_occlusionPercent) * rate + m_occlusionPercent;
                                if (0.95f < m_occlusionPercent)
                                    m_occlusionPercent = 1.0f;
                            }
                            m_obstructionPercent = AudioMath::clamp01(m_obstructionPercent);
                            m_occlusionPercent = AudioMath::clamp01(m_occlusionPercent);
                        }
                        if (m_template->getAttenuationMethod() == Audio::AM_3d)
                        {
                            const float obstruction = getObstruction();
                            const float occlusion = getOcclusion();
                            Audio::setSampleObstruction(m_sampleId, obstruction);
                            Audio::setSampleOcclusion(m_sampleId, occlusion);
                        }
                    }
                }
            }
            m_currentSoundTime = deltaTime + m_currentSoundTime;
            return;
        }
        m_currentStartDelay = m_currentStartDelay - deltaTime;
    }
}

void Sound2d::updateTemplatePitch(float deltaTime)
{
    if (m_template->getPitchSampleRateType() == SoundTemplate::PSRT_seconds)
    {
        m_pitchTimer = deltaTime + m_pitchTimer;
        if (m_template->getPitchSampleRate() <= m_pitchTimer)
        {
            m_pitchTimer = 0.0f;
            m_pitchHalfStepStart = m_pitchHalfStepCurrent;
            m_pitchHalfStepGoal = randomBetween(m_template->getPitchMin(), m_template->getPitchMax());
        }
        const float span = m_pitchHalfStepGoal - m_pitchHalfStepStart;
        if (m_pitchHalfStepCurrent != m_pitchHalfStepGoal)
        {
            const float rate = m_template->getPitchInterpolationRate();
            if (rate < 0.0f || rate == 0.0f)
            {
                m_pitchHalfStepCurrent = m_pitchHalfStepGoal;
                return;
            }
            const float value = (1.0f / rate) * span * deltaTime + m_pitchHalfStepCurrent;
            m_pitchHalfStepCurrent = value;
            if (span < 0.0f)
            {
                if (value < m_pitchHalfStepGoal)
                    m_pitchHalfStepCurrent = m_pitchHalfStepGoal;
            }
            else if (m_pitchHalfStepGoal < value)
            {
                m_pitchHalfStepCurrent = m_pitchHalfStepGoal;
                return;
            }
        }
    }
}

void Sound2d::updateTemplateVolume(float deltaTime)
{
    m_fadeOutTimer = m_fadeOutTimer - deltaTime;
    if (m_template->getVolumeSampleRateType() == SoundTemplate::VSRT_seconds)
    {
        m_templateVolumeTimer = deltaTime + m_templateVolumeTimer;
        if (m_template->getVolumeSampleRate() <= m_templateVolumeTimer)
        {
            m_templateVolumeTimer = 0.0f;
            m_templateVolumeStart = m_templateVolume;
            m_templateVolumeGoal = randomBetween(m_template->getVolumeMin(), m_template->getVolumeMax());
        }
        const float span = m_templateVolumeGoal - m_templateVolumeStart;
        if (m_templateVolume != m_templateVolumeGoal)
        {
            const float rate = m_template->getVolumeInterpolationRate();
            if (0.0f < rate)
            {
                const float value = (1.0f / rate) * span * deltaTime + m_templateVolume;
                m_templateVolume = value;
                if (span < 0.0f)
                {
                    if (value < m_templateVolumeGoal)
                        m_templateVolume = m_templateVolumeGoal;
                }
                else if (m_templateVolumeGoal < value)
                {
                    m_templateVolume = m_templateVolumeGoal;
                }
            }
            else
            {
                m_templateVolume = m_templateVolumeGoal;
            }
        }
    }

    if (m_template->getSampleCount() == 1)
    {
        float timeCurrent;
        float timeTotal;
        if (getSampleTime(timeCurrent, timeTotal))
        {
            if (timeCurrent < m_samplePreviousTime)
            {
                // the single sample wrapped around: a new loop starts
                ++m_currentLoop;
                m_currentSoundTime = 0.0f;
                setupFadeIn();
                setupFadeOut();
                setupVolume();
                setupPitch();
            }
            m_samplePreviousTime = timeCurrent;
        }
    }

    if (m_templateVolume < 0.0f)
        m_templateVolume = 0.0f;
    else if (1.0f < m_templateVolume)
        m_templateVolume = 1.0f;
}

// fade in / fade out factor
float Sound2d::getFade()
{
    if (!m_manualFadeOutStarted)
    {
        float timeCurrent;
        float timeTotal;
        if (!getSampleTime(timeCurrent, timeTotal))
        {
            if (0.0f < m_fadeInTime)
                return 0.0f;
            return 1.0f;
        }
        const float fadeSum = m_fadeOutTime + m_fadeInTime;
        if (timeTotal < fadeSum)
        {
            float inShare;
            float outShare;
            if (fadeSum <= 0.0f)
            {
                inShare = 0.0f;
                outShare = 0.0f;
            }
            else
            {
                inShare = m_fadeInTime / fadeSum;
                outShare = m_fadeOutTime / fadeSum;
            }
            m_fadeInTime = inShare * timeTotal;
            m_fadeOutTime = outShare * timeTotal;
        }
        if (timeCurrent <= timeTotal)
        {
            float v;
            if (m_fadeInTime <= 0.0f || timeCurrent > m_fadeInTime)
            {
                if (m_fadeOutTime <= 0.0f)
                    return 1.0f;
                const float remaining = timeTotal - timeCurrent;
                if (remaining > m_fadeOutTime)
                    return 1.0f;
                v = remaining / m_fadeOutTime;
            }
            else
            {
                v = timeCurrent / m_fadeInTime;
            }
            if (v < 0.0f) return 0.0f;
            if (v <= 1.0f) return v;
            return 1.0f;
        }
    }
    else if (0.0f < m_fadeOutTime)
    {
        const float v = m_fadeOutTimer / m_fadeOutTime;
        if (v < 0.0f) return 0.0f;
        if (v <= 1.0f) return v;
        return 1.0f;
    }
    return 0.0f;
}

void Sound2d::stop(float fadeOutTime, bool stoppingOfOutOfRange)
{
    m_stoppedOutOfRange = stoppingOfOutOfRange;
    if (fadeOutTime <= 0.0f)
    {
        if (Audio::isSampleValid(m_sampleId))
        {
            Audio::releaseSampleId(this);
            m_sampleId.invalidate();
            if (!m_stoppedOutOfRange)
                m_manualFadeOutStarted = true;
            return;
        }
    }
    if (!m_manualFadeOutStarted)
    {
        m_fadeOutTimer = fadeOutTime;
        m_fadeOutTime = fadeOutTime;
    }
    else if (m_fadeOutTime <= 0.0f)
    {
        m_fadeOutTime = fadeOutTime;
        m_fadeOutTimer = fadeOutTime;
    }
    else
    {
        const float old = m_fadeOutTime;
        m_fadeOutTime = fadeOutTime;
        m_fadeOutTimer = (m_fadeOutTimer / old) * fadeOutTime;
    }
    if (!m_stoppedOutOfRange)
        m_manualFadeOutStarted = true;
}

void Sound2d::endOfSample()
{
    m_endOfSample = true;
    ++m_currentLoop;
    if (m_callBack != nullptr)
        m_callBack();
    m_fadeOutTimer = 0.0f;
    m_currentSoundTime = 0.0f;
}

void Sound2d::reset()
{
    m_endOfSample = false;
    m_sampleStarted = false;
    if (m_autoDelete)
    {
        if (Audio::isSampleValid(m_sampleId))
        {
            Audio::releaseSampleId(this);
            m_sampleId.invalidate();
        }
    }
    if (shouldPlayNow())
    {
        setupNextSample();
        setupStartDelay();
        setupFadeIn();
        setupFadeOut();
        setupVolume();
        setupPitch();
    }
}

// the sample list of the template contains `path`
bool Sound2d::usesSample(const CrcString &path) const
{
    const SoundTemplate::StringList &list = m_template->getSampleList();
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i] == &path)                                       // compares the cache keys by address (std::find on pointers)
            return true;
    return false;
}

bool Sound2d::getSampleTime(float &timeCurrent, float &timeTotal)
{
    if (Audio::isSampleValid(m_sampleId))
    {
        Audio::getSampleTime(m_sampleId, timeTotal, timeCurrent);
        if (!(timeCurrent < timeTotal) && !(timeCurrent == timeTotal))
            timeCurrent = timeTotal;
        return true;
    }
    timeTotal = 0.0f;
    timeCurrent = 0.0f;
    return false;
}

void Sound2d::startSample()
{
    if (m_stoppedOutOfRange)
        reset();                                                    // vtable +0x64
    m_obstructionPercent = isObstructed() ? 1.0f : 0.0f;
    m_occlusionPercent = isOccluded() ? 1.0f : 0.0f;
    if (Audio::queueSample(this, false))
    {
        m_stoppedOutOfRange = false;
        m_manualFadeOutStarted = false;
        m_sampleStarted = true;
        return;
    }
    endOfSample();                                                  // vtable +8
}

void Sound2d::setupNextSample()
{
    const int count = m_template->getSampleCount();
    if (count < 2)
    {
        m_sampleIndex = 0;
        return;
    }
    switch (m_template->getPlayOrder())
    {
    case SoundTemplate::PO_random:
        m_sampleIndex = std::rand() % count;                        // CRT rand (0x131e??: _rand)
        break;
    case SoundTemplate::PO_inOrder:
        ++m_sampleIndex;
        if (count <= m_sampleIndex)
            m_sampleIndex = 0;
        break;
    default:   // PO_randomNoRepeat
        {
            IndexPool &pool = *m_indexPool;
            const int pick = std::rand() % m_indexPoolDepth;
            m_sampleIndex = pool[static_cast<size_t>(pick)];
            pool.erase(pool.begin() + pick);
            pool.push_back(m_sampleIndex);                          // the chosen index goes to the back
            if (count - 1 < m_indexPoolDepth)
                --m_indexPoolDepth;
        }
        break;
    }
}

void Sound2d::setupStartDelay()
{
    if (m_currentLoop < 1)
    {
        m_startDelay = randomBetween(m_template->getStartDelayMin(), m_template->getStartDelayMax());
        m_currentStartDelay = m_startDelay;
        return;
    }
    switch (m_template->getLoopDelaySampleRate())
    {
    case SoundTemplate::LDSR_initial:
        if (m_currentLoop < 2)
        {
            m_startDelay = randomBetween(m_template->getLoopDelayMin(), m_template->getLoopDelayMax());
            m_currentStartDelay = m_startDelay;
            return;
        }
        m_currentStartDelay = m_startDelay;
        return;
    case SoundTemplate::LDSR_everySample:
        m_startDelay = randomBetween(m_template->getLoopDelayMin(), m_template->getLoopDelayMax());
        m_currentStartDelay = m_startDelay;
        return;
    default:
        break;
    }
    m_startDelay = 0.0f;
    m_currentStartDelay = m_startDelay;
}

void Sound2d::setupFadeIn()
{
    switch (m_template->getFadeInSampleRate())
    {
    case SoundTemplate::FISR_firstSample:
        if (m_currentLoop < 1)
        {
            m_fadeInTime = randomBetween(m_template->getFadeInMin(), m_template->getFadeInMax());
            return;
        }
        break;
    case SoundTemplate::FISR_everySample:
        m_fadeInTime = randomBetween(m_template->getFadeInMin(), m_template->getFadeInMax());
        return;
    default:
        break;
    }
    m_fadeInTime = 0.0f;
}

void Sound2d::setupFadeOut()
{
    if (!m_manualFadeOutStarted)
    {
        switch (m_template->getFadeOutSampleRate())
        {
        case SoundTemplate::FOSR_lastSample:
            if (m_currentLoop == m_loopCount - 1)
            {
                m_fadeOutTime = randomBetween(m_template->getFadeOutMin(), m_template->getFadeOutMax());
                return;
            }
            break;
        case SoundTemplate::FOSR_everySample:
            m_fadeOutTime = randomBetween(m_template->getFadeOutMin(), m_template->getFadeOutMax());
            return;
        default:
            break;
        }
        m_fadeOutTime = 0.0f;
    }
}

void Sound2d::setupVolume()
{
    switch (m_template->getVolumeSampleRateType())
    {
    case SoundTemplate::VSRT_initial:
        if (m_currentLoop < 1)
            m_templateVolume = randomBetween(m_template->getVolumeMin(), m_template->getVolumeMax());
        break;
    case SoundTemplate::VSRT_everySample:
        m_templateVolume = randomBetween(m_template->getVolumeMin(), m_template->getVolumeMax());
        break;
    case SoundTemplate::VSRT_seconds:
        if (m_currentLoop < 1)
        {
            const float v = randomBetween(m_template->getVolumeMin(), m_template->getVolumeMax());
            m_templateVolumeStart = v;
            m_templateVolumeGoal = v;
            m_templateVolume = v;
        }
        break;
    default:
        m_templateVolume = 1.0f;
        break;
    }
}

void Sound2d::setupPitch()
{
    m_pitchTimer = 0.0f;
    switch (m_template->getPitchSampleRateType())
    {
    case SoundTemplate::PSRT_initial:
        if (m_currentLoop < 1)
            m_pitchHalfStepCurrent = randomBetween(m_template->getPitchMin(), m_template->getPitchMax());
        break;
    case SoundTemplate::PSRT_everySample:
        m_pitchHalfStepCurrent = randomBetween(m_template->getPitchMin(), m_template->getPitchMax());
        break;
    case SoundTemplate::PSRT_seconds:
        if (m_currentLoop < 1)
        {
            m_pitchHalfStepCurrent = m_templateVolumeStart;
            const float v = randomBetween(m_template->getPitchMin(), m_template->getPitchMax());
            m_pitchHalfStepStart = v;
            m_pitchHalfStepGoal = v;
        }
        break;
    default:
        m_pitchHalfStepCurrent = 0.0f;
        break;
    }
}

float Sound2d::getTemplateVolume() const { return m_templateVolume; }

float Sound2d::getAttenuation() const
{
    if (m_template->getAttenuationMethod() != Audio::AM_none)
    {
        const float distance = getDistanceFromListener();
        const float distanceAtMaxVolume = m_template->getDistanceAtMaxVolume();
        const float cutOff = getDistanceAtVolumeCutOff();
        return AudioMath::attenuation(distance, distanceAtMaxVolume, cutOff);
    }
    return 1.0f;
}

float Sound2d::getDistanceSquaredFromListener() const
{
    float result = 0.0f;
    if (isPositionSpecified())
    {
        const Vector &listener = Audio::getListenerPosition();
        const Vector position = getPosition_w();
        const float dx = position.x - listener.x;
        const float dy = position.y - listener.y;
        const float dz = position.z - listener.z;
        result = dz * dz + dy * dy + dx * dx;
    }
    return result;
}

float Sound2d::getDistanceFromListener() const
{
    float result = 0.0f;
    if (isPositionSpecified())
    {
        const Vector &listener = Audio::getListenerPosition();
        const Vector position = getPosition_w();
        const float dx = position.x - listener.x;
        const float dy = position.y - listener.y;
        const float dz = position.z - listener.z;
        result = std::sqrt(dz * dz + dy * dy + dx * dx);
    }
    return result;
}

float Sound2d::getDistanceAtVolumeCutOff() const
{
    return Audio::getFallOffDistance(m_template->getDistanceAtMaxVolume());
}

float Sound2d::getVolume()
{
    float volume = m_templateVolume;
    const float fade = getFade();
    const float attenuation = getAttenuation();
    const float userVolume = getUserVolume();
    volume = userVolume * (attenuation * (fade * volume));
    if (m_template->getAttenuationMethod() == Audio::AM_2d)
    {
        const float obstruction = getObstruction();
        if (0.0f < obstruction)
            return (1.0f - obstruction) * volume;
        const float occlusion = getOcclusion();
        if (0.0f < occlusion)
            return (1.0f - occlusion) * volume;
    }
    return volume;
}

float Sound2d::getPlayBackRateDelta() const
{
    return AudioMath::playBackRateDelta(getPitchDelta());
}

float Sound2d::getPitchDelta() const { return getUserPitchDelta() + m_pitchHalfStepCurrent; }

int Sound2d::getPlayBackRate() const { return m_initialPlayBackRate; }
void Sound2d::setPlayBackRate(int playBackRate) { m_initialPlayBackRate = playBackRate; }

int Sound2d::getCurrentTime() const { return Audio::getSampleCurrentTime(m_sampleId); }
int Sound2d::getTotalTime() const { return Audio::getSampleTotalTime(m_sampleId); }
void Sound2d::setCurrentTime(int milliSeconds)
{
    Audio::setSampleCurrentTime(m_sampleId, milliSeconds);
    if (milliSeconds < getTotalTime())
        m_endOfSample = false;
}

float Sound2d::getCurrentSoundTime() const { return m_currentSoundTime; }
bool Sound2d::isSampleFinished() const { return m_endOfSample; }
bool Sound2d::is2d() const { return true; }
bool Sound2d::is3d() const { return false; }

bool Sound2d::isDeletable() const
{
    const float cutOff = getDistanceAtVolumeCutOff();
    const float distanceSquared = getDistanceSquaredFromListener();
    if (cutOff * cutOff < distanceSquared && !isInfiniteLooping())
        return true;
    if (!m_wasParented || m_object.getPointer() != nullptr)
    {
        if (isPlaying())
            return false;
    }
    return m_autoDelete;
}

bool Sound2d::isPlaying() const
{
    if (m_stoppedOutOfRange)
        return true;
    if (m_manualFadeOutStarted)
    {
        if (Audio::isSampleValid(m_sampleId))
        {
            // still audible?  (Audio::getSampleVolume > 0)
            if (0.0f < Audio::getSampleVolume(m_sampleId))
                return true;
            return false;
        }
        return false;
    }
    if (m_sampleStarted)
        return true;
    if (shouldPlayNow())
        return true;
    return false;
}
