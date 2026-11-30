// ActionGeneratorSkeletalAnimation.h -- plays the looping animation and, at random intervals, asks the owning appearance to play a random action.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_ACTIONGENERATORSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_ACTIONGENERATORSKELETALANIMATION_H

#include "AnimationVariantsCommon.h"

class ActionGeneratorSkeletalAnimationTemplate;

class ActionGeneratorSkeletalAnimation : public SkeletalAnimation
{
public:
    ActionGeneratorSkeletalAnimation(const ActionGeneratorSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap);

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

    float getCountdownToNextAction() const { return m_countdownToNextAction; }

protected:
    virtual ~ActionGeneratorSkeletalAnimation();

private:
    AnimationEnvironment *m_animationEnvironment;    // +0x10
    SkeletalAnimation    *m_currentAnimation;        // +0x14
    float                 m_countdownToNextAction;   // +0x18
};

#endif
