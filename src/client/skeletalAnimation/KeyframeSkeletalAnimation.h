// KeyframeSkeletalAnimation.h -- playing instance of a KFAT animation: per-transform evaluation operations + cycle bookkeeping.
//
// Instance layout: +0x00 vtable  +0x04 refcount  +0x08 template  +0x0c (notification slot)
//   +0x10 float currentFrameNumber   +0x14 float previousFrameNumber   +0x18 float currentCycleTime   +0x1c float cyclePeriod (init 1.0)
//   +0x20 float playbackFramesPerSecond (init 30.0)   +0x24 float 1/playbackFPS (init 0x3d088889)   +0x28 float frameCount
//   +0x2c vector<QuaternionOperation*>   +0x38 vector<VectorOperation*>   +0x44 int rotationStartKeyIndex   +0x48 int translationStartKeyIndex
//   +0x4c const float *scale (AnimationEnvironment "apr_scale")
#ifndef SWG_CLIENT_SKELETALANIMATION_KEYFRAMESKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_KEYFRAMESKELETALANIMATION_H

#include "SkeletalAnimation.h"
#include "KeyframeSkeletalAnimationTemplate.h"
#include <memory>

class KeyframeSkeletalAnimation : public SkeletalAnimation
{
public:
    class QuaternionOperation
    {
    public:
        virtual ~QuaternionOperation() {}
        virtual void evaluateCurrentTime(float animationFrameNumber, Quaternion &result) = 0;
    };
    class VectorOperation
    {
    public:
        virtual ~VectorOperation() {}
        virtual void evaluateCurrentTime(float animationFrameNumber, Vector &result) = 0;
    };

    KeyframeSkeletalAnimation(const KeyframeSkeletalAnimationTemplate *skeletalAnimationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &skeletonTransformNameMap);
    virtual ~KeyframeSkeletalAnimation();

    const KeyframeSkeletalAnimationTemplate *getOurTemplate() const;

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

    // state inspection for the tests
    float getCurrentFrameNumber() const { return m_currentFrameNumber; }
    float getPreviousFrameNumber() const { return m_previousFrameNumber; }
    float getCurrentCycleTime() const { return m_currentCycleTime; }
    float getCyclePeriod() const { return m_cyclePeriod; }

private:
    float m_currentFrameNumber;    // +0x10
    float m_previousFrameNumber;   // +0x14
    float m_currentCycleTime;      // +0x18
    float m_cyclePeriod;           // +0x1c
    float m_playbackFramesPerSecond;     // +0x20
    float m_ooPlaybackFramesPerSecond;   // +0x24
    float m_frameCount;            // +0x28
    std::vector<std::unique_ptr<QuaternionOperation> > m_rotationOperations;      // +0x2c
    std::vector<std::unique_ptr<VectorOperation> >     m_translationOperations;   // +0x38
    mutable int m_rotationStartKeyIndex;      // +0x44
    mutable int m_translationStartKeyIndex;   // +0x48
    const float *m_scale;          // +0x4c
};

#endif
