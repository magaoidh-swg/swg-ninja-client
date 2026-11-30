// ActionGeneratorSkeletalAnimation.cpp -- see ActionGeneratorSkeletalAnimation.h.
#include "ActionGeneratorSkeletalAnimation.h"
#include "ActionGeneratorSkeletalAnimationTemplate.h"
#include "Log.h"
#include "SkeletalAnimationConfig.h"
#include <limits>

ActionGeneratorSkeletalAnimation::ActionGeneratorSkeletalAnimation(const ActionGeneratorSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap)
    : SkeletalAnimation(&animationTemplate),
      m_animationEnvironment(&animationEnvironment),
      m_currentAnimation(nullptr),
      m_countdownToNextAction(animationTemplate.getElapsedTimeUntilNextAction())
{
    const SkeletalAnimationTemplate *const loopingTemplate = animationTemplate.fetchLoopingAnimationTemplate();
    if (loopingTemplate)
    {
        m_currentAnimation = loopingTemplate->fetchSkeletalAnimation(animationEnvironment, transformNameMap);
        loopingTemplate->release();
    }
}

ActionGeneratorSkeletalAnimation::~ActionGeneratorSkeletalAnimation()
{
    AnimationVariants::releaseAnimation(m_currentAnimation);
}

bool ActionGeneratorSkeletalAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining)
{
    m_countdownToNextAction = m_countdownToNextAction - deltaTime;
    if (m_countdownToNextAction <= 0.0f)
    {
        SkeletalAppearance2 *const appearance = m_animationEnvironment->getSkeletalAppearance();
        const SkeletalAppearanceHooks &hooks = SkeletalAppearanceHooks::get();

        bool playAction = false;
        if (appearance && hooks.getAlwaysPlayActionGeneratorAnimations && hooks.getAlwaysPlayActionGeneratorAnimations(appearance))
            playAction = true;                     // the appearance template requires the action generators to run (overhead ships)
        else
        {
            // skip unless the appearance was visible within the last skipActionGenerationFrameCount frames
            const int mostRecent = m_animationEnvironment->getMostRecentVisibleGraphicsFrameNumber();
            if (mostRecent != std::numeric_limits<int>::min())
            {
                const int frameNumber = hooks.getGraphicsFrameNumber ? hooks.getGraphicsFrameNumber() : 0;
                if (frameNumber - mostRecent <= SkeletalAnimationConfig::getSkipActionGenerationFrameCount())
                    playAction = true;
            }
        }

        const ActionGeneratorSkeletalAnimationTemplate &ourTemplate = *static_cast<const ActionGeneratorSkeletalAnimationTemplate *>(getSkeletalAnimationTemplate());
        if (playAction)
        {
            const CrcLowerString &actionName = ourTemplate.randomSelectActionName();
            if (appearance)
            {
                if (hooks.playAction)
                    hooks.playAction(appearance, actionName);
                else
                    Log::write("UNIMPLEMENTED ActionGeneratorSkeletalAnimation: SkeletalAppearanceHooks::playAction is not installed (action [%s] dropped)", actionName.getString());
            }
        }
        m_countdownToNextAction = ourTemplate.getElapsedTimeUntilNextAction();
    }

    replacementAnimation = nullptr;
    if (!m_currentAnimation)
        deltaTimeRemaining = 0.0f;
    else
    {
        SkeletalAnimation *loopReplacement = nullptr;
        if (!m_currentAnimation->alterSingleCycle(deltaTime, loopReplacement, deltaTimeRemaining))
        {
            if (loopReplacement)
                loopReplacement->fetch();
            m_currentAnimation->release();
            m_currentAnimation = loopReplacement;
        }
    }
    return true;
}

void ActionGeneratorSkeletalAnimation::startNewCycle()
{
    if (m_currentAnimation)
        m_currentAnimation->startNewCycle();
}

int ActionGeneratorSkeletalAnimation::getTransformCount() const { return m_currentAnimation ? m_currentAnimation->getTransformCount() : 0; }

void ActionGeneratorSkeletalAnimation::evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation)
{
    if (m_currentAnimation)
        m_currentAnimation->evaluateTransformComponents(index, rotation, translation);
    else
    {
        rotation = Quaternion::identity;
        translation = Vector::zero;
    }
}

int ActionGeneratorSkeletalAnimation::getTransformPriority(int index) const { return m_currentAnimation ? m_currentAnimation->getTransformPriority(index) : 0; }

int ActionGeneratorSkeletalAnimation::getLocomotionPriority() const { return m_currentAnimation ? m_currentAnimation->getLocomotionPriority() : 0; }

void ActionGeneratorSkeletalAnimation::getScaledLocomotion(Quaternion &rotation, Vector &translation) const
{
    if (m_currentAnimation)
        m_currentAnimation->getScaledLocomotion(rotation, translation);
    else
    {
        rotation = Quaternion::identity;
        translation = Vector::zero;
    }
}

float ActionGeneratorSkeletalAnimation::getCycleScaledLocomotionDistance() const { return m_currentAnimation ? m_currentAnimation->getCycleScaledLocomotionDistance() : 0.0f; }

int ActionGeneratorSkeletalAnimation::getFrameCount() const { return m_currentAnimation ? m_currentAnimation->getFrameCount() : 0; }

float ActionGeneratorSkeletalAnimation::getRecordedFramesPerSecond() const { return m_currentAnimation ? m_currentAnimation->getRecordedFramesPerSecond() : 0.0f; }

void ActionGeneratorSkeletalAnimation::setPlaybackFramesPerSecond(float playbackFramesPerSecond)
{
    if (m_currentAnimation)
        m_currentAnimation->setPlaybackFramesPerSecond(playbackFramesPerSecond);
}

float ActionGeneratorSkeletalAnimation::getPlaybackFramesPerSecond() const { return m_currentAnimation ? m_currentAnimation->getPlaybackFramesPerSecond() : 0.0f; }

int ActionGeneratorSkeletalAnimation::getMessageCount() const { return m_currentAnimation ? m_currentAnimation->getMessageCount() : 0; }

const CrcLowerString &ActionGeneratorSkeletalAnimation::getMessageName(int index) const
{
    return m_currentAnimation ? m_currentAnimation->getMessageName(index) : CrcLowerString::getEmpty();
}

void ActionGeneratorSkeletalAnimation::getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const
{
    if (m_currentAnimation)
        m_currentAnimation->getSignaledMessages(signaledMessageIndices, elapsedTimeSinceSignal);
}

SkeletalAnimation *ActionGeneratorSkeletalAnimation::resolveSkeletalAnimation() { return m_currentAnimation; }
