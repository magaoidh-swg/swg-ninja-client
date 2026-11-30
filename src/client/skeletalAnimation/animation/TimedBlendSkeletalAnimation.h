// TimedBlendSkeletalAnimation.h -- blends between two child animations over a fixed time (used by the Yaw / Speed / StringSelector /
// Direction animations to cross-fade when the environment selects another child).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_TIMEDBLENDSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_TIMEDBLENDSKELETALANIMATION_H

#include "SkeletalAnimation.h"

class TimedBlendSkeletalAnimation : public SkeletalAnimation
{
public:
    enum TerminationPolicy
    {
        TP_stopWhenBlendCompletes = 0,
        TP_continueRunning = 1
    };

    static const float cms_minBlendTime;                                                     // 0.001f (constant 0x015dc...)

    TimedBlendSkeletalAnimation(SkeletalAnimation *outgoing, SkeletalAnimation *incoming, float blendTime, TerminationPolicy terminationPolicy);
    explicit TimedBlendSkeletalAnimation(SkeletalAnimation *onlyAnimation);

    virtual bool  alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining);
    virtual void  startNewCycle();
    virtual int   getTransformCount() const;
    virtual void  evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation);
    virtual int   getTransformPriority(int index) const;
    virtual int   getLocomotionPriority() const;
    virtual void  getScaledLocomotion(Quaternion &rotation, Vector &translation) const;
    virtual float getCycleScaledLocomotionDistance() const;
    virtual int   getFrameCount() const;
    virtual float getRecordedFramesPerSecond() const;
    virtual void  setPlaybackFramesPerSecond(float playbackFramesPerSecond);
    virtual float getPlaybackFramesPerSecond() const;
    virtual int   getMessageCount() const;
    virtual const CrcLowerString &getMessageName(int index) const;
    virtual void  getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const;
    virtual SkeletalAnimation *resolveSkeletalAnimation();

    void setNewBlendTarget(SkeletalAnimation *animation, float blendTime);
    void alterBlendTime(float deltaTime);

    SkeletalAnimation *getAnimation1() const { return m_animation1; }
    SkeletalAnimation *getAnimation2() const { return m_animation2; }
    float              getBlendFraction() const { return m_blendFraction; }
    float              getBlendRate() const { return m_blendRate; }
    float              getCurrentTime() const { return m_currentTime; }
    float              getEndTime() const { return m_endTime; }
    int                getTerminationPolicy() const { return m_terminationPolicy; }

protected:
    virtual ~TimedBlendSkeletalAnimation();

private:
    static void doAnimationAlter(SkeletalAnimation *&animation, float deltaTime);

    TimedBlendSkeletalAnimation(const TimedBlendSkeletalAnimation &);
    TimedBlendSkeletalAnimation &operator=(const TimedBlendSkeletalAnimation &);

    SkeletalAnimation *m_animation1;      // +0x10
    SkeletalAnimation *m_animation2;      // +0x14
    float              m_blendFraction;   // +0x18
    float              m_blendRate;       // +0x1c
    float              m_currentTime;     // +0x20
    float              m_endTime;         // +0x24
    int                m_terminationPolicy;   // +0x28
};

#endif
