// ControlledBlendSkeletalAnimation.h -- blends two animations by an externally controlled fraction (used by SpeedSkeletalAnimation for the locomotion pair).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLEDBLENDSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLEDBLENDSKELETALANIMATION_H

#include "AnimationVariantsCommon.h"

class ControlledBlendSkeletalAnimation : public SkeletalAnimation
{
public:
    enum BlendEquation
    {
        BE_simpleBlend = 0,
        BE_anchoredBlend = 1
    };

    typedef Quaternion (*QuaternionBlender)(const Quaternion &a, const Quaternion &b, float blendFactor);
    typedef Vector     (*VectorBlender)(const Vector &a, const Vector &b, float blendFactor);

    ControlledBlendSkeletalAnimation(bool ignoreAlterRequests, BlendEquation blendEquation);

    void setAnimation1(SkeletalAnimation *animation);
    void setAnimation2(SkeletalAnimation *animation);
    void setBlendFactor(float blendFactor) { m_blendFraction = blendFactor; }
    float getBlendFactor() const { return m_blendFraction; }
    SkeletalAnimation *getAnimation1() const { return m_animation1; }
    SkeletalAnimation *getAnimation2() const { return m_animation2; }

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

    // the blender functions of the original (cdecl with a hidden return slot)
    static Quaternion simpleQuaternionBlender(const Quaternion &from, const Quaternion &to, float weight);
    static Quaternion anchoredQuaternionBlender(const Quaternion &from, const Quaternion &to, float weight);
    static Vector     simpleVectorBlender(const Vector &from, const Vector &to, float weight);
    static Vector     anchoredVectorBlender(const Vector &from, const Vector &to, float weight);

protected:
    virtual ~ControlledBlendSkeletalAnimation();

private:
    SkeletalAnimation *m_animation1;      // +0x10
    SkeletalAnimation *m_animation2;      // +0x14
    float              m_blendFraction;   // +0x18
    bool               m_ignoreAlter;     // +0x1c
    QuaternionBlender  m_rotationBlender; // +0x20
    VectorBlender      m_translationBlender;   // +0x24
};

#endif
