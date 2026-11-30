// SpeedSkeletalAnimation.h -- plays an idle animation or a blend of two locomotion animations chosen by the magnitude of the "loco_vel" environment vector.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_SPEEDSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_SPEEDSKELETALANIMATION_H

#include "AnimationVariantsCommon.h"
#include "ControlledBlendSkeletalAnimation.h"
#include "TimedBlendSkeletalAnimation.h"

class SpeedSkeletalAnimationTemplate;

class SpeedSkeletalAnimation : public SkeletalAnimation
{
public:
    enum State
    {
        S_idle = 0,
        S_locomoting = 1
    };

    class SpeedChoice
    {
    public:
        SpeedChoice(SkeletalAnimation *animation, float cycleLocomotionDistance);
        ~SpeedChoice();
        void  setCyclesPerSecond(float cyclesPerSecond);
        float alterSingleCycle(float deltaTime);
        void  startNewCycle();
        float calculateCycleFrequency(float desiredLocomotionSpeed) const { return desiredLocomotionSpeed * m_locoSpeedToCycleFrequencyFactor; }
        SkeletalAnimation *getAnimation() const { return m_animation; }
        float getRecordedSpeed() const { return m_recordedSpeed; }
        float getCycleLocomotionDistance() const { return m_cycleLocomotionDistance; }
        float getFactorDesiredSpeedToPlaybackFps() const { return m_factorDesiredSpeedToPlaybackFps; }
    private:
        SpeedChoice(const SpeedChoice &);
        SpeedChoice &operator=(const SpeedChoice &);
        SkeletalAnimation *m_animation;                     // +0
        float              m_recordedSpeed;                 // +4
        float              m_factorDesiredSpeedToPlaybackFps;   // +8
        float              m_locoSpeedToCycleFrequencyFactor;   // +0xc
        float              m_frameCount;                    // +0x10
        float              m_cycleLocomotionDistance;       // +0x14
    };

    SpeedSkeletalAnimation(const SpeedSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap);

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

    State getStateForTesting() const { return static_cast<State>(m_currentState); }
    int   getSpeedChoiceCountForTesting() const { return m_speedChoiceCount; }
    const SpeedChoice *getSpeedChoiceForTesting(int index) const { return m_speedChoices[static_cast<size_t>(index)]; }
    ControlledBlendSkeletalAnimation *getLocomotionAnimationForTesting() const { return m_locomotionAnimation; }
    TimedBlendSkeletalAnimation *getEvaluationAnimationForTesting() const { return m_evaluationAnimation; }
    SkeletalAnimation *getIdleAnimationForTesting() const { return m_idleAnimation; }

protected:
    virtual ~SpeedSkeletalAnimation();

private:
    float updateAnimationState(float desiredLocomotionSpeed);
    float prepareLocomotionAnimation(float desiredLocomotionSpeed);
    const SkeletalAnimation *getFocusAnimation() const { return m_currentState == S_idle ? m_idleAnimation : m_locomotionAnimation; }

    std::vector<SpeedChoice *>        m_speedChoices;        // +0x10
    int                               m_speedChoiceCount;    // +0x14
    ControlledBlendSkeletalAnimation *m_locomotionAnimation; // +0x18
    SkeletalAnimation                *m_idleAnimation;       // +0x1c
    TimedBlendSkeletalAnimation      *m_evaluationAnimation; // +0x20
    AnimationEnvironment             *m_animationEnvironment;   // +0x24
    const TransformNameMap           *m_transformNameMap;    // +0x28
    const Vector                     *m_locomotionVelocity;  // +0x2c
    int                               m_currentState;        // +0x30
};

#endif
