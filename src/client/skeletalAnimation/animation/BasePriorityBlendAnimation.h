// BasePriorityBlendAnimation.h -- base of the animations that blend two component animations per transform according to their transform priorities.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_BASEPRIORITYBLENDANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_BASEPRIORITYBLENDANIMATION_H

#include "AnimationVariantsCommon.h"

class BasePriorityBlendAnimation : public SkeletalAnimation
{
public:
    enum BlendState
    {
        BS_playA = 0,
        BS_blendToB = 1,
        BS_playB = 2,
        BS_blendToA = 3
    };

    struct BlendData
    {
        int   m_currentState;      // BlendState
        float m_blendFraction;
        BlendData() : m_currentState(BS_playB), m_blendFraction(1.0f) {}
        void update(float deltaTime, int priorityA, int priorityB);
    };

    static float getBlendTime();
    static float getBlendFractionPerTime();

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

    const BlendData &getBlendDataForTesting(int index) const { return (*m_blendDataVector)[static_cast<size_t>(index)]; }
    size_t getBlendDataCountForTesting() const { return m_blendDataVector->size(); }

protected:
    BasePriorityBlendAnimation(const SkeletalAnimationTemplate *animationTemplate, const TransformNameMap &transformNameMap);
    virtual ~BasePriorityBlendAnimation();

    virtual int                      getAnimationCount() const = 0;                       // vtable +0x44
    virtual const SkeletalAnimation *getAnimation(int index) const = 0;                    // vtable +0x48
    virtual SkeletalAnimation       *getAnimation(int index) = 0;                          // vtable +0x4c
    virtual const SkeletalAnimation *getPrimaryAnimation() const;                          // vtable +0x50, default
    virtual SkeletalAnimation       *getPrimaryAnimation();                                // vtable +0x54, default
    virtual bool                     doAlterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining) = 0;   // vtable +0x58
    virtual void                     doEvaluateTransformComponents(int animationIndex, int transformIndex, Quaternion &rotation, Vector &translation);
    virtual bool                     allBlendStatesMatch(int blendState) const;

private:
    void updateBlenderData(float elapsedTime);

    BasePriorityBlendAnimation(const BasePriorityBlendAnimation &);
    BasePriorityBlendAnimation &operator=(const BasePriorityBlendAnimation &);

    int                     m_transformCount;       // +0x10
    std::vector<BlendData> *m_blendDataVector;      // +0x14
};

#endif
