// ControlledBlendSkeletalAnimation.cpp -- the layout and the vtable are in ControlledBlendSkeletalAnimation.h.
#include "ControlledBlendSkeletalAnimation.h"

#include <climits>
#include <initializer_list>

namespace
{
    // a missing child takes part in the priority maximum as 0x80000000
    constexpr int kMissingChildPriority = INT_MIN;

    // "a < b ? b : a": ties and unordered floats keep the first operand (fcomp + jnp / cmp + jl in every max getter)
    template <typename T>
    T keepLarger(T first, T second)
    {
        if (first < second)
            return second;
        return first;
    }

    // the pose one child contributes; a missing child contributes the identity
    struct ChildPose
    {
        Quaternion rotation = Quaternion::identity;
        Vector     offset   = Vector::zero;
    };

    // fcomp against 0.5 + jp: a fraction below one half picks the first child, anything else (NaN included) the second
    template <typename P>
    P childForMessages(float fraction, P first, P second)
    {
        if (fraction < 0.5f)
            return first;
        return second;
    }
}

// rotation blender 0: the plain slerp a -> b
Quaternion ControlledBlendSkeletalAnimation::simpleQuaternionBlender(const Quaternion &from, const Quaternion &to, float weight)
{
    return from.slerp(to, weight);
}

// rotation blender 1: slerp the relative rotation (to * conj(from)) away from identity, then re-apply from
Quaternion ControlledBlendSkeletalAnimation::anchoredQuaternionBlender(const Quaternion &from, const Quaternion &to, float weight)
{
    const Quaternion relative = to * from.getComplexConjugate();
    const Quaternion partial  = Quaternion::identity.slerp(relative, weight);
    return partial * from;
}

// translation blender 0: (1 - w) * from + w * to.  The function runs with precision control 53, so every x87 step is a double
// operation; 1 - w stays unrounded.  The spills to float differ per lane:
//   x  -- neither product is spilled, the sum is rounded once on the store
//   y  -- (1 - w) * from.y goes through a float slot (ebp-8), w * to.y stays on the stack
//   z  -- both products go through float slots (ebp-4, ebp-0x10) and the two floats are added
// (w * to of two floats is exact in a double, so its spill only matters for z.)
Vector ControlledBlendSkeletalAnimation::simpleVectorBlender(const Vector &from, const Vector &to, float weight)
{
    const double w   = weight;
    const double rem = 1.0 - w;

    Vector blended;
    blended.x = static_cast<float>(rem * from.x + w * to.x);

    const float remY = static_cast<float>(rem * from.y);
    blended.y = static_cast<float>(static_cast<double>(remY) + w * to.y);

    const float remZ  = static_cast<float>(rem * from.z);
    const float partZ = static_cast<float>(w * to.z);
    blended.z = static_cast<float>(static_cast<double>(remZ) + static_cast<double>(partZ));
    return blended;
}

// translation blender 1: from + w * (to - from), again at precision control 53
//   x, y  -- the difference stays on the stack, the product (diff * w) is spilled to a float, then from is added
//   z     -- the difference is spilled to a float (ebp-0x10), then diff * w + from.z is evaluated without a spill
Vector ControlledBlendSkeletalAnimation::anchoredVectorBlender(const Vector &from, const Vector &to, float weight)
{
    const double w = weight;

    const float stepX = static_cast<float>((static_cast<double>(to.x) - from.x) * w);
    const float stepY = static_cast<float>((static_cast<double>(to.y) - from.y) * w);
    const float diffZ = static_cast<float>(static_cast<double>(to.z) - from.z);

    Vector blended;
    blended.x = static_cast<float>(static_cast<double>(stepX) + from.x);
    blended.y = static_cast<float>(static_cast<double>(stepY) + from.y);
    blended.z = static_cast<float>(static_cast<double>(diffZ) * w + from.z);
    return blended;
}

// the base gets no template; fraction 0.5; the two blenders come from the selectors (0 -> simple
// anything else -> anchored)
ControlledBlendSkeletalAnimation::ControlledBlendSkeletalAnimation(bool ignoreAlterRequests, BlendEquation equation)
    : SkeletalAnimation(nullptr),
      m_animation1(nullptr),
      m_animation2(nullptr),
      m_blendFraction(0.5f),
      m_ignoreAlter(ignoreAlterRequests),
      m_rotationBlender(nullptr),
      m_translationBlender(nullptr)
{
    const bool simple = (equation == BE_simpleBlend);
    m_rotationBlender    = simple ? &ControlledBlendSkeletalAnimation::simpleQuaternionBlender
                                  : &ControlledBlendSkeletalAnimation::anchoredQuaternionBlender;
    m_translationBlender = simple ? &ControlledBlendSkeletalAnimation::simpleVectorBlender
                                  : &ControlledBlendSkeletalAnimation::anchoredVectorBlender;
}

// drops both child references
ControlledBlendSkeletalAnimation::~ControlledBlendSkeletalAnimation()
{
    AnimationVariants::releaseAnimation(m_animation1);
    AnimationVariants::releaseAnimation(m_animation2);
}

// the incoming child gains its reference before the old one loses its own (no same-pointer check)
void ControlledBlendSkeletalAnimation::setAnimation1(SkeletalAnimation *child)
{
    SkeletalAnimation *const previous = m_animation1;
    if (child != nullptr)
        child->fetch();
    if (previous != nullptr)
        previous->release();
    m_animation1 = child;
}

// as setAnimation1, for the second child
void ControlledBlendSkeletalAnimation::setAnimation2(SkeletalAnimation *child)
{
    SkeletalAnimation *const previous = m_animation2;
    if (child != nullptr)
        child->fetch();
    if (previous != nullptr)
        previous->release();
    m_animation2 = child;
}

// never replaces itself and consumes all of the time; m_ignoreAlter is stored but never read
bool ControlledBlendSkeletalAnimation::alterSingleCycle(float, SkeletalAnimation *&replacement, float &unusedTime)
{
    replacement = nullptr;
    unusedTime  = 0.0f;
    return true;
}

void ControlledBlendSkeletalAnimation::startNewCycle()
{
    for (SkeletalAnimation *child : {m_animation1, m_animation2})
    {
        if (child != nullptr)
            child->startNewCycle();
    }
}

// the first child that exists answers (tail jumps)
int ControlledBlendSkeletalAnimation::getTransformCount() const
{
    for (const SkeletalAnimation *child : {m_animation1, m_animation2})
    {
        if (child != nullptr)
            return child->getTransformCount();
    }
    return 0;
}

// both children are sampled (identity for a missing one); the translation blender runs before the rotation blender
void ControlledBlendSkeletalAnimation::evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation)
{
    ChildPose first;
    if (m_animation1 != nullptr)
        m_animation1->evaluateTransformComponents(transformIndex, first.rotation, first.offset);

    ChildPose second;
    if (m_animation2 != nullptr)
        m_animation2->evaluateTransformComponents(transformIndex, second.rotation, second.offset);

    outTranslation = m_translationBlender(first.offset, second.offset, m_blendFraction);
    outRotation    = m_rotationBlender(first.rotation, second.rotation, m_blendFraction);
}

int ControlledBlendSkeletalAnimation::getTransformPriority(int transformIndex) const
{
    const int first  = (m_animation1 != nullptr) ? m_animation1->getTransformPriority(transformIndex) : kMissingChildPriority;
    const int second = (m_animation2 != nullptr) ? m_animation2->getTransformPriority(transformIndex) : kMissingChildPriority;
    return keepLarger(first, second);
}

int ControlledBlendSkeletalAnimation::getLocomotionPriority() const
{
    const int first  = (m_animation1 != nullptr) ? m_animation1->getLocomotionPriority() : kMissingChildPriority;
    const int second = (m_animation2 != nullptr) ? m_animation2->getLocomotionPriority() : kMissingChildPriority;
    return keepLarger(first, second);
}

// the same two-child sampling as, over the scaled locomotion
void ControlledBlendSkeletalAnimation::getScaledLocomotion(Quaternion &outRotation, Vector &outTranslation) const
{
    ChildPose first;
    if (m_animation1 != nullptr)
        m_animation1->getScaledLocomotion(first.rotation, first.offset);

    ChildPose second;
    if (m_animation2 != nullptr)
        m_animation2->getScaledLocomotion(second.rotation, second.offset);

    outTranslation = m_translationBlender(first.offset, second.offset, m_blendFraction);
    outRotation    = m_rotationBlender(first.rotation, second.rotation, m_blendFraction);
}

// the distances are blended as the x lanes of two vectors (y = z = 0) and the x lane of the result is returned
float ControlledBlendSkeletalAnimation::getCycleScaledLocomotionDistance() const
{
    Vector lane1(0.0f, 0.0f, 0.0f);
    Vector lane2(0.0f, 0.0f, 0.0f);
    if (m_animation1 != nullptr)
        lane1.x = m_animation1->getCycleScaledLocomotionDistance();
    if (m_animation2 != nullptr)
        lane2.x = m_animation2->getCycleScaledLocomotionDistance();
    return m_translationBlender(lane1, lane2, m_blendFraction).x;
}

int ControlledBlendSkeletalAnimation::getFrameCount() const
{
    const int first  = (m_animation1 != nullptr) ? m_animation1->getFrameCount() : 0;
    const int second = (m_animation2 != nullptr) ? m_animation2->getFrameCount() : 0;
    return keepLarger(first, second);
}

float ControlledBlendSkeletalAnimation::getRecordedFramesPerSecond() const
{
    const float first  = (m_animation1 != nullptr) ? m_animation1->getRecordedFramesPerSecond() : 0.0f;
    const float second = (m_animation2 != nullptr) ? m_animation2->getRecordedFramesPerSecond() : 0.0f;
    return keepLarger(first, second);
}

// forwarded to both children
void ControlledBlendSkeletalAnimation::setPlaybackFramesPerSecond(float rate)
{
    for (SkeletalAnimation *child : {m_animation1, m_animation2})
    {
        if (child != nullptr)
            child->setPlaybackFramesPerSecond(rate);
    }
}

float ControlledBlendSkeletalAnimation::getPlaybackFramesPerSecond() const
{
    const float first  = (m_animation1 != nullptr) ? m_animation1->getPlaybackFramesPerSecond() : 0.0f;
    const float second = (m_animation2 != nullptr) ? m_animation2->getPlaybackFramesPerSecond() : 0.0f;
    return keepLarger(first, second);
}

int ControlledBlendSkeletalAnimation::getMessageCount() const
{
    const SkeletalAnimation *const source = childForMessages<const SkeletalAnimation *>(m_blendFraction, m_animation1, m_animation2);
    return (source != nullptr) ? source->getMessageCount() : 0;
}

// a missing child yields the shared empty name
const CrcLowerString &ControlledBlendSkeletalAnimation::getMessageName(int messageIndex) const
{
    const SkeletalAnimation *const source = childForMessages<const SkeletalAnimation *>(m_blendFraction, m_animation1, m_animation2);
    if (source == nullptr)
        return CrcLowerString::getEmpty();
    return source->getMessageName(messageIndex);
}

void ControlledBlendSkeletalAnimation::getSignaledMessages(std::vector<int> &indices, std::vector<float> &ages) const
{
    const SkeletalAnimation *const source = childForMessages<const SkeletalAnimation *>(m_blendFraction, m_animation1, m_animation2);
    if (source != nullptr)
        source->getSignaledMessages(indices, ages);
}

SkeletalAnimation *ControlledBlendSkeletalAnimation::resolveSkeletalAnimation()
{
    return childForMessages(m_blendFraction, m_animation1, m_animation2);
}
