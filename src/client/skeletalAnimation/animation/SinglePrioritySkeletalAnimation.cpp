// SinglePrioritySkeletalAnimation.cpp -- see SinglePrioritySkeletalAnimation.h.
#include "SinglePrioritySkeletalAnimation.h"

SinglePrioritySkeletalAnimation::SinglePrioritySkeletalAnimation(SkeletalAnimation &animation, int transformPriority, int locomotionPriority)
    : SkeletalAnimation(nullptr), m_animation(&animation), m_transformPriority(transformPriority), m_locomotionPriority(locomotionPriority)
{
    m_animation->fetch();
}

SinglePrioritySkeletalAnimation::~SinglePrioritySkeletalAnimation()
{
    m_animation->release();
}

bool SinglePrioritySkeletalAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining) { return m_animation->alterSingleCycle(deltaTime, replacementAnimation, deltaTimeRemaining); }
void SinglePrioritySkeletalAnimation::startNewCycle() { m_animation->startNewCycle(); }
int  SinglePrioritySkeletalAnimation::getTransformCount() const { return m_animation->getTransformCount(); }
void SinglePrioritySkeletalAnimation::evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation) { m_animation->evaluateTransformComponents(index, rotation, translation); }
int  SinglePrioritySkeletalAnimation::getTransformPriority(int) const { return m_transformPriority; }
int  SinglePrioritySkeletalAnimation::getLocomotionPriority() const { return m_locomotionPriority; }
void SinglePrioritySkeletalAnimation::getScaledLocomotion(Quaternion &rotation, Vector &translation) const { m_animation->getScaledLocomotion(rotation, translation); }
float SinglePrioritySkeletalAnimation::getCycleScaledLocomotionDistance() const { return m_animation->getCycleScaledLocomotionDistance(); }
int  SinglePrioritySkeletalAnimation::getFrameCount() const { return m_animation->getFrameCount(); }
float SinglePrioritySkeletalAnimation::getRecordedFramesPerSecond() const { return m_animation->getRecordedFramesPerSecond(); }
void SinglePrioritySkeletalAnimation::setPlaybackFramesPerSecond(float playbackFramesPerSecond) { m_animation->setPlaybackFramesPerSecond(playbackFramesPerSecond); }
float SinglePrioritySkeletalAnimation::getPlaybackFramesPerSecond() const { return m_animation->getPlaybackFramesPerSecond(); }
int  SinglePrioritySkeletalAnimation::getMessageCount() const { return m_animation->getMessageCount(); }
const CrcLowerString &SinglePrioritySkeletalAnimation::getMessageName(int index) const { return m_animation->getMessageName(index); }
void SinglePrioritySkeletalAnimation::getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const { m_animation->getSignaledMessages(signaledMessageIndices, elapsedTimeSinceSignal); }
SkeletalAnimation *SinglePrioritySkeletalAnimation::resolveSkeletalAnimation() { return m_animation; }
