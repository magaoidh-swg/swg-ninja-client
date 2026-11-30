// TrackAnimationControllerBlend.cpp -- TrackAnimationController::AddAnimation (add combiner track) and TrackAnimationController::PriorityBlendAnimation (action combiner
// track); see TrackAnimationController.h for the layouts and vtables.
//
// the frame rate / frame count stubs of AddAnimation return 1 / 30.0 (constant) without a warning; the locomotion priority comparisons use the
// stored animations.
#include "TrackAnimationController.h"
#include <limits>

namespace
{
    const int kNoPriority = std::numeric_limits<int>::min();      // 0x80000000, the priority of a missing animation
    inline float addFloats(float a, float b) { return static_cast<float>(static_cast<double>(a) + static_cast<double>(b)); }
}

// ----------------------------------------------------------------------------------------------------------------------
// AddAnimation
// ----------------------------------------------------------------------------------------------------------------------

TrackAnimationController::AddAnimation::AddAnimation(const TransformNameMap &transformNameMap, TrackAnimationController &animationController, const AnimationTrackId &trackId1,
                                                     const AnimationTrackId &trackId2)
    : SkeletalAnimation(nullptr),
      m_transformCount(transformNameMap.getTransformCount()),
      m_controller(animationController),
      m_trackId1(trackId1),
      m_trackId2(trackId2),
      m_animation1(nullptr),
      m_animation2(nullptr)
{
}

TrackAnimationController::AddAnimation::~AddAnimation()
{
    if (m_animation1)
    {
        m_animation1->release();
        m_animation1 = nullptr;
    }
    if (m_animation2)
    {
        m_animation2->release();
        m_animation2 = nullptr;
    }
}

bool TrackAnimationController::AddAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&, float &deltaTimeRemaining)
{
    m_controller.getTrack(m_trackId1).alter(deltaTime, true);
    m_controller.getTrack(m_trackId2).alter(deltaTime, true);
    SkeletalAnimation *const animation1 = m_controller.getTrack(m_trackId1).fetchCurrentAnimation();
    SkeletalAnimation *const animation2 = m_controller.getTrack(m_trackId2).fetchCurrentAnimation();
    if (m_animation1)
        m_animation1->release();
    m_animation1 = animation1;
    if (m_animation2)
        m_animation2->release();
    m_animation2 = animation2;
    deltaTimeRemaining = 0.0f;
    return true;
}

void TrackAnimationController::AddAnimation::startNewCycle() {}

int TrackAnimationController::AddAnimation::getTransformCount() const { return m_transformCount; }

// the add animation (track 2) is applied on top of the base animation (track 1)
void TrackAnimationController::AddAnimation::evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation)
{
    SkeletalAnimation *const animation1 = m_controller.getTrack(m_trackId1).fetchCurrentAnimation();
    SkeletalAnimation *const animation2 = m_controller.getTrack(m_trackId2).fetchCurrentAnimation();
    if (animation1)
    {
        animation1->evaluateTransformComponents(index, rotation, translation);
        animation1->release();
    }
    else
    {
        rotation = Quaternion::identity;
        translation = Vector(0.0f, 0.0f, 0.0f);
    }
    if (animation2)
    {
        Quaternion addRotation;
        Vector addTranslation(0.0f, 0.0f, 0.0f);
        animation2->evaluateTransformComponents(index, addRotation, addTranslation);
        animation2->release();
        rotation = addRotation * rotation;
        translation.x = addFloats(addTranslation.x, translation.x);
        translation.y = addFloats(addTranslation.y, translation.y);
        translation.z = addFloats(addTranslation.z, translation.z);
    }
}

int TrackAnimationController::AddAnimation::getTransformPriority(int index) const
{
    const int priority1 = m_animation1 ? m_animation1->getTransformPriority(index) : kNoPriority;
    const int priority2 = m_animation2 ? m_animation2->getTransformPriority(index) : kNoPriority;
    return priority1 < priority2 ? priority2 : priority1;
}

int TrackAnimationController::AddAnimation::getLocomotionPriority() const
{
    const int priority1 = m_animation1 ? m_animation1->getLocomotionPriority() : kNoPriority;
    const int priority2 = m_animation2 ? m_animation2->getLocomotionPriority() : kNoPriority;
    return priority1 < priority2 ? priority2 : priority1;
}

void TrackAnimationController::AddAnimation::getScaledLocomotion(Quaternion &rotation, Vector &translation) const
{
    if (m_animation1)
        m_animation1->getScaledLocomotion(rotation, translation);
    else
    {
        rotation = Quaternion::identity;
        translation = Vector(0.0f, 0.0f, 0.0f);
    }
    if (m_animation2)
    {
        Quaternion addRotation;
        Vector addTranslation(0.0f, 0.0f, 0.0f);
        m_animation2->getScaledLocomotion(addRotation, addTranslation);
        rotation = addRotation * rotation;
        translation.x = addFloats(addTranslation.x, translation.x);
        translation.y = addFloats(addTranslation.y, translation.y);
        translation.z = addFloats(addTranslation.z, translation.z);
    }
}

float TrackAnimationController::AddAnimation::getCycleScaledLocomotionDistance() const
{
    if (!m_animation1 && !m_animation2)
        return 0.0f;
    const int priority1 = m_animation1 ? m_animation1->getLocomotionPriority() : kNoPriority;
    const int priority2 = m_animation2 ? m_animation2->getLocomotionPriority() : kNoPriority;
    if (priority1 >= priority2)
        return m_animation1->getCycleScaledLocomotionDistance();
    return m_animation2->getCycleScaledLocomotionDistance();
}

int   TrackAnimationController::AddAnimation::getFrameCount() const { return 1; }
float TrackAnimationController::AddAnimation::getRecordedFramesPerSecond() const { return 30.0f; }
void  TrackAnimationController::AddAnimation::setPlaybackFramesPerSecond(float) {}
float TrackAnimationController::AddAnimation::getPlaybackFramesPerSecond() const { return 30.0f; }
void  TrackAnimationController::AddAnimation::setFrameNumber(float) {}

int TrackAnimationController::AddAnimation::getMessageCount() const
{
    const int count1 = m_animation1 ? m_animation1->getMessageCount() : 0;
    const int count2 = m_animation2 ? m_animation2->getMessageCount() : 0;
    return count1 + count2;
}

const CrcLowerString &TrackAnimationController::AddAnimation::getMessageName(int index) const
{
    const int count1 = m_animation1 ? m_animation1->getMessageCount() : 0;
    if (index < count1)
    {
        if (m_animation1)
            return m_animation1->getMessageName(index);
    }
    else if (m_animation2)
        return m_animation2->getMessageName(index - count1);
    return CrcLowerString::getEmpty();
}

void TrackAnimationController::AddAnimation::getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const
{
    if (m_animation1)
        m_animation1->getSignaledMessages(signaledMessageIndices, elapsedTimeSinceSignal);
    size_t index = signaledMessageIndices.size();
    if (m_animation2)
    {
        m_animation2->getSignaledMessages(signaledMessageIndices, elapsedTimeSinceSignal);
        const int count1 = m_animation1 ? m_animation1->getMessageCount() : 0;
        for (; index < signaledMessageIndices.size(); ++index)
            signaledMessageIndices[index] += count1;
    }
}

SkeletalAnimation *TrackAnimationController::AddAnimation::resolveSkeletalAnimation() { return m_animation1; }

// ----------------------------------------------------------------------------------------------------------------------
// PriorityBlendAnimation
// ----------------------------------------------------------------------------------------------------------------------

TrackAnimationController::PriorityBlendAnimation::PriorityBlendAnimation(const TransformNameMap &transformNameMap, TrackAnimationController &animationController,
                                                                         const AnimationTrackId &trackId1, const AnimationTrackId &trackId2)
    : BasePriorityBlendAnimation(nullptr, transformNameMap),
      m_controller(animationController),
      m_trackId1(trackId1),
      m_trackId2(trackId2),
      m_track1(&animationController.getTrack(trackId1)),
      m_track2(&animationController.getTrack(trackId2)),
      m_optionalTrackIndex(0)
{
}

TrackAnimationController::PriorityBlendAnimation::~PriorityBlendAnimation()
{
    m_track2 = nullptr;
    m_track1 = nullptr;
}

const TrackAnimationController::Track &TrackAnimationController::PriorityBlendAnimation::getLocomotionPriorityTrack() const
{
    Track &track1 = m_controller.getTrack(m_trackId1);
    Track &track2 = m_controller.getTrack(m_trackId2);
    SkeletalAnimation *const animation1 = track1.fetchCurrentAnimation();
    SkeletalAnimation *const animation2 = track2.fetchCurrentAnimation();
    int priority1 = kNoPriority;
    if (animation1)
    {
        priority1 = animation1->getLocomotionPriority();
        animation1->release();
    }
    int priority2 = kNoPriority;
    if (animation2)
    {
        priority2 = animation2->getLocomotionPriority();
        animation2->release();
    }
    return priority1 < priority2 ? track2 : track1;
}

void TrackAnimationController::PriorityBlendAnimation::startNewCycle() {}

int TrackAnimationController::PriorityBlendAnimation::getAnimationCount() const { return 2; }

// the animation currently playing on track 1 / 2 (fetched and released again: the pointer is only used for the duration of the caller)
SkeletalAnimation *TrackAnimationController::PriorityBlendAnimation::getAnimation(int index)
{
    SkeletalAnimation *const animation = (index == 0 ? m_track1 : m_track2)->fetchCurrentAnimation();
    if (animation)
        animation->release();
    return animation;
}

const SkeletalAnimation *TrackAnimationController::PriorityBlendAnimation::getAnimation(int index) const
{
    SkeletalAnimation *const animation = (index == 0 ? m_track1 : m_track2)->fetchCurrentAnimation();
    if (animation)
        animation->release();
    return animation;
}

bool TrackAnimationController::PriorityBlendAnimation::doAlterSingleCycle(float deltaTime, SkeletalAnimation *&, float &deltaTimeRemaining)
{
    m_track1 = &m_controller.getTrack(m_trackId1);
    m_track2 = &m_controller.getTrack(m_trackId2);
    SkeletalAnimation *const animation1 = m_track1->fetchCurrentAnimation();
    SkeletalAnimation *const animation2 = m_track2->fetchCurrentAnimation();
    int priority1 = kNoPriority;
    if (animation1)
    {
        priority1 = animation1->getLocomotionPriority();
        animation1->release();
    }
    int priority2 = kNoPriority;
    if (animation2)
    {
        priority2 = animation2->getLocomotionPriority();
        animation2->release();
    }
    // only the track with the higher locomotion priority processes its animation messages
    m_track1->alter(deltaTime, priority2 <= priority1);
    m_track2->alter(deltaTime, priority2 > priority1);
    deltaTimeRemaining = 0.0f;
    if (readyToDisableTrack())
        disableTrack();
    return true;
}

void TrackAnimationController::PriorityBlendAnimation::doEvaluateTransformComponents(int animationIndex, int transformIndex, Quaternion &rotation, Vector &translation)
{
    (animationIndex == 0 ? m_track1 : m_track2)->evaluateTransformComponents(transformIndex, rotation, translation);
}

// the optional track can be disabled when it has no animation and every blend is complete on the other animation
bool TrackAnimationController::PriorityBlendAnimation::readyToDisableTrack() const
{
    if (getAnimation(m_optionalTrackIndex) != nullptr)
        return false;
    return allBlendStatesMatch(m_optionalTrackIndex != 0 ? BS_playA : BS_playB);
}

void TrackAnimationController::PriorityBlendAnimation::disableTrack()
{
    m_controller.disableTrack(m_optionalTrackIndex != 0 ? m_trackId2 : m_trackId1);
}
