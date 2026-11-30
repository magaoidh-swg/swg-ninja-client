// CompressedKeyframeAnimation.h -- playing instance of a CKAT animation: per-transform evaluation operations + cycle bookkeeping.
//
//
// Function map:
//   alterSingleCycle startNewCycle getTransformCount evaluateTransformComponents
//   getTransformPriority getLocomotionPriority getScaledLocomotion getCycleScaledLocomotionDistance
//   getFrameCount getRecordedFramesPerSecond setPlaybackFramesPerSecond getPlaybackFramesPerSecond
//   getMessageCount getMessageName getSignaledMessages resolveSkeletalAnimation
//   operations: StaticQuaternionOperation ctor / scalar deleting destructor / evaluate
//   keyframe rotation operation ctor / destructor / evaluate
//   StaticVectorOperation ctor / destructor / evaluate
//   Static/Keyframe evaluator constructors, KeyframeEvaluator::evaluate
//   KeyframeTranslationOperation<X,Y,Z> constructors/evaluators, creator table
#ifndef SWG_CLIENT_SKELETALANIMATION_COMPRESSEDKEYFRAMEANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_COMPRESSEDKEYFRAMEANIMATION_H

#include "SkeletalAnimation.h"
#include "CompressedKeyframeAnimationTemplate.h"
#include <memory>

class CompressedKeyframeAnimation : public SkeletalAnimation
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

    CompressedKeyframeAnimation(const CompressedKeyframeAnimationTemplate *skeletalAnimationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &skeletonTransformNameMap);
    virtual ~CompressedKeyframeAnimation();

    const CompressedKeyframeAnimationTemplate *getOurTemplate() const;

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
