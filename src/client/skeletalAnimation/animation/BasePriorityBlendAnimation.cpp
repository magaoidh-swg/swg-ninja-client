// BasePriorityBlendAnimation.cpp -- the layout and the vtable are in BasePriorityBlendAnimation.h.
#include "BasePriorityBlendAnimation.h"

#include <climits>

namespace
{
    constexpr int   kAbsentPriority     = INT_MIN;     // a missing component animation
    constexpr float kSecondsPerBlend    = 0.25f;
    constexpr float kFallbackFrameRate  = 30.0f;       // the fps getters without a primary animation

    // filled by the static initialiser as 1 / 0.25
    const float s_fractionPerSecond = 1.0f / kSecondsPerBlend;

    inline int transformPriorityOf(const SkeletalAnimation *animation, int transformIndex)
    {
        return (animation != nullptr) ? animation->getTransformPriority(transformIndex) : kAbsentPriority;
    }

    inline int locomotionPriorityOf(const SkeletalAnimation *animation)
    {
        return (animation != nullptr) ? animation->getLocomotionPriority() : kAbsentPriority;
    }

    // the cross fade shared: the x87 code multiplies B's lanes by f and A's lanes by (1 - f) (left unrounded on
    // the stack), stores all six products as floats and adds the stored pairs
    float mixLane(float laneA, float laneB, double weightA, float weightB)
    {
        const float partA = static_cast<float>(weightA * laneA);
        const float partB = static_cast<float>(static_cast<double>(laneB) * weightB);
        return static_cast<float>(static_cast<double>(partA) + partB);
    }

    void mixPoses(const Quaternion &rotationA, const Vector &offsetA, const Quaternion &rotationB, const Vector &offsetB, float fraction,
                  Quaternion &outRotation, Vector &outTranslation)
    {
        const double weightA = 1.0 - static_cast<double>(fraction);
        outTranslation.x = mixLane(offsetA.x, offsetB.x, weightA, fraction);
        outTranslation.y = mixLane(offsetA.y, offsetB.y, weightA, fraction);
        outTranslation.z = mixLane(offsetA.z, offsetB.z, weightA, fraction);
        outRotation      = rotationA.slerp(rotationB, fraction);
    }
}

float BasePriorityBlendAnimation::getBlendTime()
{
    return kSecondsPerBlend;
}

float BasePriorityBlendAnimation::getBlendFractionPerTime()
{
    return s_fractionPerSecond;
}

// a small state machine per transform; a transition re-runs the switch for the new state in the same call.  A plays while it
// has the higher-or-equal priority, B while it is strictly higher.
void BasePriorityBlendAnimation::BlendData::update(float elapsed, int priorityA, int priorityB)
{
    const bool bWins = priorityA < priorityB;
    for (;;)
    {
        if (m_currentState == BS_playA)
        {
            if (!bWins)
                return;
            m_currentState = BS_blendToB;
        }
        else if (m_currentState == BS_blendToB)
        {
            if (!bWins)
            {
                m_currentState = BS_blendToA;
                continue;
            }
            // fld rate / fmul dt / fadd fraction / fst fraction / fcomp 1.0 / test ah,1 / jne: the test sees the unrounded sum and keeps
            // blending while it is below one (or NaN)
            const double grown = static_cast<double>(s_fractionPerSecond) * elapsed + m_blendFraction;
            m_blendFraction = static_cast<float>(grown);
            if (!(grown >= 1.0))
                return;
            m_currentState  = BS_playB;
            m_blendFraction = 1.0f;
            return;
        }
        else if (m_currentState == BS_playB)
        {
            if (bWins)
                return;
            m_currentState = BS_blendToA;
        }
        else if (m_currentState == BS_blendToA)
        {
            if (bWins)
            {
                m_currentState = BS_blendToB;
                continue;
            }
            // fld rate / fmul dt / fsubr fraction / fst fraction / fcomp 0.0 / test ah,0x41 / jp: keep blending while the unrounded value is
            // above zero (or NaN)
            const double shrunk = static_cast<double>(m_blendFraction) - static_cast<double>(s_fractionPerSecond) * elapsed;
            m_blendFraction = static_cast<float>(shrunk);
            if (!(shrunk <= 0.0))
                return;
            m_currentState  = BS_playA;
            m_blendFraction = 0.0f;
            return;
        }
        else
        {
            return;
        }
    }
}

// one BlendData per transform plus one for the locomotion, all starting in "play B"; the name map is asked twice
BasePriorityBlendAnimation::BasePriorityBlendAnimation(const SkeletalAnimationTemplate *owningTemplate, const TransformNameMap &nameMap)
    : SkeletalAnimation(owningTemplate),
      m_transformCount(nameMap.getTransformCount()),
      m_blendDataVector(nullptr)
{
    const std::size_t slots = static_cast<std::size_t>(nameMap.getTransformCount()) + 1u;
    m_blendDataVector = new std::vector<BlendData>(slots);
}

BasePriorityBlendAnimation::~BasePriorityBlendAnimation()
{
    std::vector<BlendData> *const states = m_blendDataVector;
    m_blendDataVector = nullptr;
    delete states;
}

// the derived class alters its components (doAlterSingleCycle), then the blend states advance by the time actually consumed
bool BasePriorityBlendAnimation::alterSingleCycle(float elapsed, SkeletalAnimation *&replacement, float &leftover)
{
    const bool keep = doAlterSingleCycle(elapsed, replacement, leftover);
    updateBlenderData(elapsed - leftover);
    return keep;
}

// both components are looked up (non-const accessor) before the empty test
void BasePriorityBlendAnimation::updateBlenderData(float consumed)
{
    SkeletalAnimation *const componentA = getAnimation(0);
    SkeletalAnimation *const componentB = getAnimation(1);

    std::vector<BlendData> &states = *m_blendDataVector;
    if (states.empty())
        return;

    const std::size_t locomotionSlot = states.size() - 1u;
    for (std::size_t slot = 0; slot < locomotionSlot; ++slot)
    {
        const int transformIndex = static_cast<int>(slot);
        const int fromA          = transformPriorityOf(componentA, transformIndex);
        const int fromB          = transformPriorityOf(componentB, transformIndex);
        states[slot].update(consumed, fromA, fromB);
    }

    const int locomotionA = locomotionPriorityOf(componentA);
    const int locomotionB = locomotionPriorityOf(componentB);
    states[locomotionSlot].update(consumed, locomotionA, locomotionB);
}

void BasePriorityBlendAnimation::startNewCycle()
{
    const int components = getAnimationCount();
    for (int component = 0; component < components; ++component)
    {
        SkeletalAnimation *const animation = getAnimation(component);
        if (animation != nullptr)
            animation->startNewCycle();
    }
}

int BasePriorityBlendAnimation::getTransformCount() const
{
    return m_transformCount;
}

// a playing state samples one component through doEvaluateTransformComponents; a blending state samples both
// (default rotation, zero translation as the starting values) and mixes them by the state's fraction
void BasePriorityBlendAnimation::evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation)
{
    const BlendData &state = (*m_blendDataVector)[static_cast<std::size_t>(transformIndex)];

    if (state.m_currentState == BS_playA || state.m_currentState == BS_playB)
    {
        const int component = (state.m_currentState == BS_playA) ? 0 : 1;
        doEvaluateTransformComponents(component, transformIndex, outRotation, outTranslation);
        return;
    }
    if (state.m_currentState != BS_blendToB && state.m_currentState != BS_blendToA)
        return;

    Quaternion rotationA;
    Vector     offsetA(0.0f, 0.0f, 0.0f);
    doEvaluateTransformComponents(0, transformIndex, rotationA, offsetA);

    Quaternion rotationB;
    Vector     offsetB(0.0f, 0.0f, 0.0f);
    doEvaluateTransformComponents(1, transformIndex, rotationB, offsetB);

    mixPoses(rotationA, offsetA, rotationB, offsetB, state.m_blendFraction, outRotation, outTranslation);
}

// both components are looked up (const accessor) first, then the larger priority wins (the first one on a tie)
int BasePriorityBlendAnimation::getTransformPriority(int transformIndex) const
{
    const SkeletalAnimation *const componentA = getAnimation(0);
    const SkeletalAnimation *const componentB = getAnimation(1);
    const int fromA = transformPriorityOf(componentA, transformIndex);
    const int fromB = transformPriorityOf(componentB, transformIndex);
    return (fromA < fromB) ? fromB : fromA;
}

int BasePriorityBlendAnimation::getLocomotionPriority() const
{
    return locomotionPriorityOf(getPrimaryAnimation());
}

// follows the locomotion state (the last BlendData); here a missing component leaves identity / zero
void BasePriorityBlendAnimation::getScaledLocomotion(Quaternion &outRotation, Vector &outTranslation) const
{
    const BlendData &state = m_blendDataVector->back();

    if (state.m_currentState == BS_playA || state.m_currentState == BS_playB)
    {
        const SkeletalAnimation *const playing = getAnimation((state.m_currentState == BS_playA) ? 0 : 1);
        if (playing != nullptr)
        {
            playing->getScaledLocomotion(outRotation, outTranslation);
            return;
        }
        outRotation    = Quaternion::identity;
        outTranslation = Vector::zero;
        return;
    }
    if (state.m_currentState != BS_blendToB && state.m_currentState != BS_blendToA)
        return;

    Quaternion rotationA(Quaternion::identity);
    Vector     offsetA(Vector::zero);
    if (const SkeletalAnimation *const componentA = getAnimation(0))
        componentA->getScaledLocomotion(rotationA, offsetA);

    Quaternion rotationB(Quaternion::identity);
    Vector     offsetB(Vector::zero);
    if (const SkeletalAnimation *const componentB = getAnimation(1))
        componentB->getScaledLocomotion(rotationB, offsetB);

    mixPoses(rotationA, offsetA, rotationB, offsetB, state.m_blendFraction, outRotation, outTranslation);
}

// The getters below ask the primary animation (getPrimaryAnimation, const or non-const) and fall back when there is none.

float BasePriorityBlendAnimation::getCycleScaledLocomotionDistance() const
{
    const SkeletalAnimation *const primary = getPrimaryAnimation();
    return (primary != nullptr) ? primary->getCycleScaledLocomotionDistance() : 0.0f;
}

int BasePriorityBlendAnimation::getFrameCount() const
{
    const SkeletalAnimation *const primary = getPrimaryAnimation();
    return (primary != nullptr) ? primary->getFrameCount() : 0;
}

float BasePriorityBlendAnimation::getRecordedFramesPerSecond() const
{
    const SkeletalAnimation *const primary = getPrimaryAnimation();
    return (primary != nullptr) ? primary->getRecordedFramesPerSecond() : kFallbackFrameRate;
}

void BasePriorityBlendAnimation::setPlaybackFramesPerSecond(float rate)
{
    SkeletalAnimation *const primary = getPrimaryAnimation();
    if (primary != nullptr)
        primary->setPlaybackFramesPerSecond(rate);
}

float BasePriorityBlendAnimation::getPlaybackFramesPerSecond() const
{
    const SkeletalAnimation *const primary = getPrimaryAnimation();
    return (primary != nullptr) ? primary->getPlaybackFramesPerSecond() : kFallbackFrameRate;
}

int BasePriorityBlendAnimation::getMessageCount() const
{
    const SkeletalAnimation *const primary = getPrimaryAnimation();
    return (primary != nullptr) ? primary->getMessageCount() : 0;
}

const CrcLowerString &BasePriorityBlendAnimation::getMessageName(int messageIndex) const
{
    const SkeletalAnimation *const primary = getPrimaryAnimation();
    if (primary == nullptr)
        return CrcLowerString::getEmpty();
    return primary->getMessageName(messageIndex);
}

void BasePriorityBlendAnimation::getSignaledMessages(std::vector<int> &indices, std::vector<float> &ages) const
{
    const SkeletalAnimation *const primary = getPrimaryAnimation();
    if (primary != nullptr)
        primary->getSignaledMessages(indices, ages);
}

// a tail jump into the non-const primary accessor
SkeletalAnimation *BasePriorityBlendAnimation::resolveSkeletalAnimation()
{
    return getPrimaryAnimation();
}

// the const overload: both components first, then B only when its locomotion priority is strictly higher
const SkeletalAnimation *BasePriorityBlendAnimation::getPrimaryAnimation() const
{
    const SkeletalAnimation *const componentA = getAnimation(0);
    const SkeletalAnimation *const componentB = getAnimation(1);
    const int fromA = locomotionPriorityOf(componentA);
    const int fromB = locomotionPriorityOf(componentB);
    return (fromA < fromB) ? componentB : componentA;
}

// the non-const twin
SkeletalAnimation *BasePriorityBlendAnimation::getPrimaryAnimation()
{
    SkeletalAnimation *const componentA = getAnimation(0);
    SkeletalAnimation *const componentB = getAnimation(1);
    const int fromA = locomotionPriorityOf(componentA);
    const int fromB = locomotionPriorityOf(componentB);
    return (fromA < fromB) ? componentB : componentA;
}

// identity / zero for a missing component
void BasePriorityBlendAnimation::doEvaluateTransformComponents(int component, int transformIndex, Quaternion &outRotation, Vector &outTranslation)
{
    SkeletalAnimation *const animation = getAnimation(component);
    if (animation != nullptr)
    {
        animation->evaluateTransformComponents(transformIndex, outRotation, outTranslation);
        return;
    }
    outRotation    = Quaternion::identity;
    outTranslation = Vector::zero;
}

// true for an empty vector
bool BasePriorityBlendAnimation::allBlendStatesMatch(int expectedState) const
{
    for (const BlendData &state : *m_blendDataVector)
    {
        if (state.m_currentState != expectedState)
            return false;
    }
    return true;
}
