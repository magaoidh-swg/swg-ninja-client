// DirectionSkeletalAnimation.h -- plays up to 16 directional animations in sync and blends the two that bracket the angle to the "tgt_dir" environment vector.
#ifndef SWG_CLIENT_SKELETALANIMATION_DIRECTIONSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_DIRECTIONSKELETALANIMATION_H

#include "AnimationVariantsCommon.h"
#include <vector>

class ControlledBlendSkeletalAnimation;
class DirectionSkeletalAnimationTemplate;

class DirectionSkeletalAnimation : public SkeletalAnimation
{
public:
    enum { ANIMATION_COUNT = 16 };

    static float getMaxRotationVelocity();                                                  // 4 pi radians per second
    static float getNegativeWrapAroundThreshold();                                          // -165 degrees

    DirectionSkeletalAnimation(const DirectionSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap);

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

    float getCurrentTheta() const { return m_currentTheta; }
    int   getFirstNonNullIndexForTesting() const { return m_firstNonNullIndex; }
    ControlledBlendSkeletalAnimation *getBlendForTesting() const { return m_currentAnimation; }

protected:
    virtual ~DirectionSkeletalAnimation();

private:
    void setupCurrentAnimation(float deltaTime);
    void calculateCurrentDirection(float deltaTime);
    void findFirstNonNullAnimationIndex();

    AnimationEnvironment             *m_animationEnvironment;   // +0x10
    const TransformNameMap           *m_transformNameMap;       // +0x14
    std::vector<SkeletalAnimation *>  m_animations;             // +0x18
    ControlledBlendSkeletalAnimation *m_currentAnimation;       // +0x24
    const Vector                     *m_targetDirection;        // +0x28
    int                               m_firstNonNullIndex;      // +0x2c
    float                             m_currentTheta;           // +0x30
};

#endif
