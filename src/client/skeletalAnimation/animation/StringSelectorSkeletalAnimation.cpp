// StringSelectorSkeletalAnimation.cpp -- see StringSelectorSkeletalAnimation.h.
#include "StringSelectorSkeletalAnimation.h"
#include "StringSelectorSkeletalAnimationTemplate.h"

StringSelectorSkeletalAnimation::StringSelectorSkeletalAnimation(const StringSelectorSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap)
    : SkeletalAnimation(&animationTemplate),
      m_variable(&animationEnvironment.getConstString(animationTemplate.getEnvironmentVariableName())),
      m_previousValue(new CrcLowerString("<never use this name>")),
      m_animationEnvironment(&animationEnvironment),
      m_transformNameMap(&transformNameMap),
      m_animations(static_cast<size_t>(animationTemplate.getSelectionAnimationTemplateCount()), nullptr),
      m_currentAnimation(nullptr),
      m_currentIndex(0)
{
}

StringSelectorSkeletalAnimation::~StringSelectorSkeletalAnimation()
{
    m_currentAnimation = nullptr;
    for (size_t i = 0; i < m_animations.size(); ++i)
        if (m_animations[i])
            m_animations[i]->release();
    delete m_previousValue;
    m_previousValue = nullptr;
}

// when the variable's value differs from the one seen last, look up the selection index for it and create the child animation on demand
int StringSelectorSkeletalAnimation::selectAnimation()
{
    if (*m_previousValue == *m_variable)
        return m_currentIndex;

    const StringSelectorSkeletalAnimationTemplate &ourTemplate = *static_cast<const StringSelectorSkeletalAnimationTemplate *>(getSkeletalAnimationTemplate());
    const int index = ourTemplate.getSelectionIndexForValue(*m_variable);
    if (index >= 0 && static_cast<size_t>(index) < m_animations.size())
    {
        m_currentAnimation = m_animations[static_cast<size_t>(index)];
        if (!m_currentAnimation)
        {
            const SkeletalAnimationTemplate *const selectionTemplate = ourTemplate.fetchSelectionAnimationTemplate(index);
            if (selectionTemplate)
            {
                m_currentAnimation = selectionTemplate->fetchSkeletalAnimation(*m_animationEnvironment, *m_transformNameMap);
                m_animations[static_cast<size_t>(index)] = m_currentAnimation;
                selectionTemplate->release();
            }
        }
    }
    else
        m_currentAnimation = nullptr;
    m_previousValue->set(*m_variable);
    m_currentIndex = index;
    return index;
}

bool StringSelectorSkeletalAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining)
{
    const int index = selectAnimation();
    replacementAnimation = nullptr;
    if (!m_currentAnimation)
    {
        deltaTimeRemaining = 0.0f;
        return true;
    }
    SkeletalAnimation *childReplacement = nullptr;
    if (!m_currentAnimation->alterSingleCycle(deltaTime, childReplacement, deltaTimeRemaining))
    {
        if (childReplacement)
            childReplacement->fetch();
        m_currentAnimation->release();
        m_currentAnimation = childReplacement;
        m_animations[static_cast<size_t>(index)] = childReplacement;
    }
    return true;
}

void StringSelectorSkeletalAnimation::startNewCycle()
{
    if (m_currentAnimation)
        m_currentAnimation->startNewCycle();
}

// the original forwards to TransformNameMap::getTransformCount (vtable +0xc of the name map at +0x1c)
int StringSelectorSkeletalAnimation::getTransformCount() const { return m_transformNameMap->getTransformCount(); }

void StringSelectorSkeletalAnimation::evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation)
{
    if (m_currentAnimation)
        m_currentAnimation->evaluateTransformComponents(index, rotation, translation);
    else
    {
        rotation = Quaternion::identity;
        translation = Vector::zero;
    }
}

int StringSelectorSkeletalAnimation::getTransformPriority(int index) const { return m_currentAnimation ? m_currentAnimation->getTransformPriority(index) : 0; }

int StringSelectorSkeletalAnimation::getLocomotionPriority() const { return m_currentAnimation ? m_currentAnimation->getLocomotionPriority() : 0; }

void StringSelectorSkeletalAnimation::getScaledLocomotion(Quaternion &rotation, Vector &translation) const
{
    if (m_currentAnimation)
        m_currentAnimation->getScaledLocomotion(rotation, translation);
    else
    {
        rotation = Quaternion::identity;
        translation = Vector::zero;
    }
}

float StringSelectorSkeletalAnimation::getCycleScaledLocomotionDistance() const { return m_currentAnimation ? m_currentAnimation->getCycleScaledLocomotionDistance() : 0.0f; }

int StringSelectorSkeletalAnimation::getFrameCount() const { return m_currentAnimation ? m_currentAnimation->getFrameCount() : 0; }

float StringSelectorSkeletalAnimation::getRecordedFramesPerSecond() const { return m_currentAnimation ? m_currentAnimation->getRecordedFramesPerSecond() : 0.0f; }

void StringSelectorSkeletalAnimation::setPlaybackFramesPerSecond(float playbackFramesPerSecond)
{
    if (m_currentAnimation)
        m_currentAnimation->setPlaybackFramesPerSecond(playbackFramesPerSecond);
}

float StringSelectorSkeletalAnimation::getPlaybackFramesPerSecond() const { return m_currentAnimation ? m_currentAnimation->getPlaybackFramesPerSecond() : 0.0f; }

int StringSelectorSkeletalAnimation::getMessageCount() const { return m_currentAnimation ? m_currentAnimation->getMessageCount() : 0; }

const CrcLowerString &StringSelectorSkeletalAnimation::getMessageName(int index) const
{
    return m_currentAnimation ? m_currentAnimation->getMessageName(index) : CrcLowerString::getEmpty();
}

void StringSelectorSkeletalAnimation::getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const
{
    if (m_currentAnimation)
        m_currentAnimation->getSignaledMessages(signaledMessageIndices, elapsedTimeSinceSignal);
}

SkeletalAnimation *StringSelectorSkeletalAnimation::resolveSkeletalAnimation()
{
    selectAnimation();
    return m_currentAnimation;
}
