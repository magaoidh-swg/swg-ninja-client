// MaskedPrioritySkeletalAnimation.cpp -- see MaskedPrioritySkeletalAnimation.h.
#include "MaskedPrioritySkeletalAnimation.h"
#include "TransformMask.h"

MaskedPrioritySkeletalAnimation::MaskedPrioritySkeletalAnimation(SkeletalAnimation &animation, const TransformNameMap &transformNameMap, const TransformMask &transformMask,
                                                                 int inGroupTransformPriority, int outGroupTransformPriority, int locomotionPriority)
    : SkeletalAnimation(nullptr), m_animation(&animation), m_transformPriorities(static_cast<size_t>(transformNameMap.getTransformCount()), 0), m_locomotionPriority(locomotionPriority)
{
    m_animation->fetch();
    transformMask.fillTransformPriorityVector(transformNameMap, inGroupTransformPriority, outGroupTransformPriority, m_transformPriorities);
}

MaskedPrioritySkeletalAnimation::~MaskedPrioritySkeletalAnimation()
{
    m_animation->release();
    m_animation = nullptr;
}

bool MaskedPrioritySkeletalAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining) { return m_animation->alterSingleCycle(deltaTime, replacementAnimation, deltaTimeRemaining); }
void MaskedPrioritySkeletalAnimation::startNewCycle() { m_animation->startNewCycle(); }
int  MaskedPrioritySkeletalAnimation::getTransformCount() const { return m_animation->getTransformCount(); }
void MaskedPrioritySkeletalAnimation::evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation) { m_animation->evaluateTransformComponents(index, rotation, translation); }
int  MaskedPrioritySkeletalAnimation::getTransformPriority(int index) const { return m_transformPriorities[static_cast<size_t>(index)]; }
int  MaskedPrioritySkeletalAnimation::getLocomotionPriority() const { return m_locomotionPriority; }
void MaskedPrioritySkeletalAnimation::getScaledLocomotion(Quaternion &rotation, Vector &translation) const { m_animation->getScaledLocomotion(rotation, translation); }
float MaskedPrioritySkeletalAnimation::getCycleScaledLocomotionDistance() const { return m_animation->getCycleScaledLocomotionDistance(); }
int  MaskedPrioritySkeletalAnimation::getFrameCount() const { return m_animation->getFrameCount(); }
float MaskedPrioritySkeletalAnimation::getRecordedFramesPerSecond() const { return m_animation->getRecordedFramesPerSecond(); }
void MaskedPrioritySkeletalAnimation::setPlaybackFramesPerSecond(float playbackFramesPerSecond) { m_animation->setPlaybackFramesPerSecond(playbackFramesPerSecond); }
float MaskedPrioritySkeletalAnimation::getPlaybackFramesPerSecond() const { return m_animation->getPlaybackFramesPerSecond(); }
int  MaskedPrioritySkeletalAnimation::getMessageCount() const { return m_animation->getMessageCount(); }
const CrcLowerString &MaskedPrioritySkeletalAnimation::getMessageName(int index) const { return m_animation->getMessageName(index); }
void MaskedPrioritySkeletalAnimation::getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const { m_animation->getSignaledMessages(signaledMessageIndices, elapsedTimeSinceSignal); }
SkeletalAnimation *MaskedPrioritySkeletalAnimation::resolveSkeletalAnimation() { return m_animation; }
