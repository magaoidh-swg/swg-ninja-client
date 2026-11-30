// TimedBlendSkeletalAnimation.cpp -- see TimedBlendSkeletalAnimation.h for the class description.
//
// Two different "still blending" tests appear in the original, and they disagree only for a NaN fraction:
//   fcomp 1.0 / test ah,1 / jne      -> below one OR unordered   (most getters)            -> blendingOrUnordered()
//   fcomp 1.0 / test ah,5 / jp       -> below one, ordered only  (alter, cycle, count)     -> belowOne()
#include "TimedBlendSkeletalAnimation.h"

#include <climits>

// the shortest blend; read as a float constant by the first constructor
const float TimedBlendSkeletalAnimation::cms_minBlendTime = 0.001f;

namespace
{
    constexpr int kAbsentPriority = INT_MIN;     // a missing child counts as 0x80000000

    inline bool blendingOrUnordered(float fraction)
    {
        return !(fraction >= 1.0f);
    }

    inline bool belowOne(float fraction)
    {
        return fraction < 1.0f;
    }

    // the max getters keep the first value unless the second is strictly greater
    template <typename T>
    T greaterOf(T first, T second)
    {
        return (first < second) ? second : first;
    }

    void dropChild(SkeletalAnimation *&child)
    {
        if (child == nullptr)
            return;
        child->release();
        child = nullptr;
    }

    // translation cross fade: the x87 code multiplies the incoming lanes by f and the outgoing lanes by (1 - f), with
    // (1 - f) left unrounded on the stack, spills all six products to float locals, then adds the spilled pairs
    float fadeLane(float outgoing, float incoming, double keep, float fraction)
    {
        const float outPart = static_cast<float>(keep * outgoing);
        const float inPart  = static_cast<float>(static_cast<double>(incoming) * fraction);
        return static_cast<float>(static_cast<double>(outPart) + inPart);
    }

    Vector fadeTranslation(const Vector &outgoing, const Vector &incoming, float fraction)
    {
        const double keep = 1.0 - static_cast<double>(fraction);
        return Vector(fadeLane(outgoing.x, incoming.x, keep, fraction),
                      fadeLane(outgoing.y, incoming.y, keep, fraction),
                      fadeLane(outgoing.z, incoming.z, keep, fraction));
    }
}

// the end time keeps the requested value; only the rate uses the clamped one.  The clamp is "fcomp 0.001 / test ah,0x41 / jp"
// taken for below or equal, skipped for greater and for NaN.
TimedBlendSkeletalAnimation::TimedBlendSkeletalAnimation(SkeletalAnimation *outgoing, SkeletalAnimation *incoming, float duration, TerminationPolicy policy)
    : SkeletalAnimation(nullptr),
      m_animation1(outgoing),
      m_animation2(incoming),
      m_blendFraction(0.0f),
      m_blendRate(1.0f),
      m_currentTime(0.0f),
      m_endTime(duration),
      m_terminationPolicy(policy)
{
    const float rateBase = (duration <= cms_minBlendTime) ? cms_minBlendTime : duration;
    m_blendRate = 1.0f / rateBase;

    if (outgoing != nullptr)
        outgoing->fetch();
    if (m_animation2 != nullptr)
        m_animation2->fetch();
}

// a finished blend: everything on the second slot, continue running
TimedBlendSkeletalAnimation::TimedBlendSkeletalAnimation(SkeletalAnimation *target)
    : SkeletalAnimation(nullptr),
      m_animation1(nullptr),
      m_animation2(target),
      m_blendFraction(1.0f),
      m_blendRate(1.0f),
      m_currentTime(0.0f),
      m_endTime(0.0f),
      m_terminationPolicy(TP_continueRunning)
{
    if (target != nullptr)
        target->fetch();
}

TimedBlendSkeletalAnimation::~TimedBlendSkeletalAnimation()
{
    dropChild(m_animation1);
    dropChild(m_animation2);
}

bool TimedBlendSkeletalAnimation::alterSingleCycle(float elapsed, SkeletalAnimation *&replacement, float &leftover)
{
    bool keepRunning = true;

    // fld dt / fadd time / fst time / fcomp end: memory gets the rounded time, the test the unrounded sum (NaN -> not finished)
    const double advanced = static_cast<double>(elapsed) + m_currentTime;
    m_currentTime = static_cast<float>(advanced);

    if (advanced > m_endTime)
    {
        m_currentTime   = m_endTime;
        m_blendFraction = 1.0f;
        dropChild(m_animation1);

        if (m_terminationPolicy == TP_stopWhenBlendCompletes)
        {
            keepRunning = false;
            leftover    = m_currentTime - m_endTime;
        }
        else
        {
            leftover = 0.0f;
        }
    }
    else
    {
        leftover        = 0.0f;
        m_blendFraction = m_blendRate * m_currentTime;     // from the stored (rounded) time
    }

    const float slice = elapsed - leftover;

    if (m_animation1 != nullptr && belowOne(m_blendFraction))
        doAnimationAlter(m_animation1, slice);

    if (m_animation2 != nullptr)
    {
        if (belowOne(m_blendFraction))
        {
            doAnimationAlter(m_animation2, slice);
        }
        else
        {
            // a finished blend advances the target directly; its verdict and replacement are dropped, its remaining time is passed out
            SkeletalAnimation *discarded = nullptr;
            m_animation2->alterSingleCycle(slice, discarded, leftover);
        }
    }

    replacement = keepRunning ? nullptr : m_animation2;
    return keepRunning;
}

void TimedBlendSkeletalAnimation::startNewCycle()
{
    if (m_animation1 != nullptr && belowOne(m_blendFraction))
        m_animation1->startNewCycle();
    if (m_animation2 != nullptr)
        m_animation2->startNewCycle();
}

int TimedBlendSkeletalAnimation::getTransformCount() const
{
    if (m_animation1 != nullptr && belowOne(m_blendFraction))
        return m_animation1->getTransformCount();
    return (m_animation2 != nullptr) ? m_animation2->getTransformCount() : 0;
}

// while blending, both children are sampled (identity / zero for a missing one), the translation is cross faded and the rotation
// slerped from the outgoing to the incoming pose; afterwards the target answers alone
void TimedBlendSkeletalAnimation::evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation)
{
    if (!blendingOrUnordered(m_blendFraction))
    {
        if (m_animation2 != nullptr)
        {
            m_animation2->evaluateTransformComponents(transformIndex, outRotation, outTranslation);
            return;
        }
        outRotation    = Quaternion::identity;
        outTranslation = Vector::zero;
        return;
    }

    Quaternion fromRotation(Quaternion::identity);
    Vector     fromOffset(Vector::zero);
    if (m_animation1 != nullptr)
        m_animation1->evaluateTransformComponents(transformIndex, fromRotation, fromOffset);

    Quaternion toRotation(Quaternion::identity);
    Vector     toOffset(Vector::zero);
    if (m_animation2 != nullptr)
        m_animation2->evaluateTransformComponents(transformIndex, toRotation, toOffset);

    outTranslation = fadeTranslation(fromOffset, toOffset, m_blendFraction);
    outRotation    = fromRotation.slerp(toRotation, m_blendFraction);
}

int TimedBlendSkeletalAnimation::getTransformPriority(int transformIndex) const
{
    if (!blendingOrUnordered(m_blendFraction))
        return (m_animation2 != nullptr) ? m_animation2->getTransformPriority(transformIndex) : kAbsentPriority;

    const int outgoing = (m_animation1 != nullptr) ? m_animation1->getTransformPriority(transformIndex) : kAbsentPriority;
    const int incoming = (m_animation2 != nullptr) ? m_animation2->getTransformPriority(transformIndex) : kAbsentPriority;
    return greaterOf(outgoing, incoming);
}

int TimedBlendSkeletalAnimation::getLocomotionPriority() const
{
    if (!blendingOrUnordered(m_blendFraction))
        return (m_animation2 != nullptr) ? m_animation2->getLocomotionPriority() : kAbsentPriority;

    const int outgoing = (m_animation1 != nullptr) ? m_animation1->getLocomotionPriority() : kAbsentPriority;
    const int incoming = (m_animation2 != nullptr) ? m_animation2->getLocomotionPriority() : kAbsentPriority;
    return greaterOf(outgoing, incoming);
}

// the locomotion counterpart of evaluateTransformComponents (same fade, same fallbacks)
void TimedBlendSkeletalAnimation::getScaledLocomotion(Quaternion &outRotation, Vector &outTranslation) const
{
    if (!blendingOrUnordered(m_blendFraction))
    {
        if (m_animation2 != nullptr)
        {
            m_animation2->getScaledLocomotion(outRotation, outTranslation);
            return;
        }
        outRotation    = Quaternion::identity;
        outTranslation = Vector::zero;
        return;
    }

    Quaternion fromRotation(Quaternion::identity);
    Vector     fromOffset(Vector::zero);
    if (m_animation1 != nullptr)
        m_animation1->getScaledLocomotion(fromRotation, fromOffset);

    Quaternion toRotation(Quaternion::identity);
    Vector     toOffset(Vector::zero);
    if (m_animation2 != nullptr)
        m_animation2->getScaledLocomotion(toRotation, toOffset);

    outTranslation = fadeTranslation(fromOffset, toOffset, m_blendFraction);
    outRotation    = fromRotation.slerp(toRotation, m_blendFraction);
}

// the outgoing distance is spilled to a float, the incoming one stays on the stack: (1 - f) * d1 + d2 * f, rounded once
float TimedBlendSkeletalAnimation::getCycleScaledLocomotionDistance() const
{
    if (!blendingOrUnordered(m_blendFraction))
        return (m_animation2 != nullptr) ? m_animation2->getCycleScaledLocomotionDistance() : 0.0f;

    const float  outgoing = (m_animation1 != nullptr) ? m_animation1->getCycleScaledLocomotionDistance() : 0.0f;
    const double incoming = (m_animation2 != nullptr) ? m_animation2->getCycleScaledLocomotionDistance() : 0.0;
    const double f        = m_blendFraction;
    const double mixed    = (1.0 - f) * outgoing + incoming * f;
    return static_cast<float>(mixed);
}

int TimedBlendSkeletalAnimation::getFrameCount() const
{
    if (!blendingOrUnordered(m_blendFraction))
        return (m_animation2 != nullptr) ? m_animation2->getFrameCount() : 0;

    const int outgoing = (m_animation1 != nullptr) ? m_animation1->getFrameCount() : 0;
    const int incoming = (m_animation2 != nullptr) ? m_animation2->getFrameCount() : 0;
    return greaterOf(outgoing, incoming);
}

float TimedBlendSkeletalAnimation::getRecordedFramesPerSecond() const
{
    if (!blendingOrUnordered(m_blendFraction))
        return (m_animation2 != nullptr) ? m_animation2->getRecordedFramesPerSecond() : 0.0f;

    const float outgoing = (m_animation1 != nullptr) ? m_animation1->getRecordedFramesPerSecond() : 0.0f;
    const float incoming = (m_animation2 != nullptr) ? m_animation2->getRecordedFramesPerSecond() : 0.0f;
    return greaterOf(outgoing, incoming);
}

// both children, whatever the fraction
void TimedBlendSkeletalAnimation::setPlaybackFramesPerSecond(float rate)
{
    if (m_animation1 != nullptr)
        m_animation1->setPlaybackFramesPerSecond(rate);
    if (m_animation2 != nullptr)
        m_animation2->setPlaybackFramesPerSecond(rate);
}

float TimedBlendSkeletalAnimation::getPlaybackFramesPerSecond() const
{
    if (!blendingOrUnordered(m_blendFraction))
        return (m_animation2 != nullptr) ? m_animation2->getPlaybackFramesPerSecond() : 0.0f;

    const float outgoing = (m_animation1 != nullptr) ? m_animation1->getPlaybackFramesPerSecond() : 0.0f;
    const float incoming = (m_animation2 != nullptr) ? m_animation2->getPlaybackFramesPerSecond() : 0.0f;
    return greaterOf(outgoing, incoming);
}

// while blending the message lists are concatenated: the outgoing child's messages first
int TimedBlendSkeletalAnimation::getMessageCount() const
{
    if (!blendingOrUnordered(m_blendFraction))
        return (m_animation2 != nullptr) ? m_animation2->getMessageCount() : 0;

    int total = (m_animation1 != nullptr) ? m_animation1->getMessageCount() : 0;
    if (m_animation2 != nullptr)
        total += m_animation2->getMessageCount();
    return total;
}

// index into the concatenated list; a slot without a child yields the shared empty name
const CrcLowerString &TimedBlendSkeletalAnimation::getMessageName(int messageIndex) const
{
    if (!blendingOrUnordered(m_blendFraction))
    {
        if (m_animation2 == nullptr)
            return CrcLowerString::getEmpty();
        return m_animation2->getMessageName(messageIndex);
    }

    const int outgoingCount = (m_animation1 != nullptr) ? m_animation1->getMessageCount() : 0;
    const bool inOutgoing   = messageIndex < outgoingCount;
    const SkeletalAnimation *const owner = inOutgoing ? m_animation1 : m_animation2;
    if (owner == nullptr)
        return CrcLowerString::getEmpty();
    return owner->getMessageName(inOutgoing ? messageIndex : messageIndex - outgoingCount);
}

// the incoming child's indices are shifted past the outgoing child's messages (counted after both children reported)
void TimedBlendSkeletalAnimation::getSignaledMessages(std::vector<int> &indices, std::vector<float> &ages) const
{
    if (!blendingOrUnordered(m_blendFraction))
    {
        if (m_animation2 != nullptr)
            m_animation2->getSignaledMessages(indices, ages);
        return;
    }

    if (m_animation1 != nullptr)
        m_animation1->getSignaledMessages(indices, ages);

    const std::size_t firstIncoming = indices.size();
    if (m_animation2 == nullptr)
        return;

    m_animation2->getSignaledMessages(indices, ages);
    const std::size_t stop  = indices.size();
    const int         shift = (m_animation1 != nullptr) ? m_animation1->getMessageCount() : 0;
    for (std::size_t slot = firstIncoming; slot < stop; ++slot)
        indices[slot] += shift;
}

// compared against the double constant 0.5: below -> the outgoing child, otherwise (NaN too) the target
SkeletalAnimation *TimedBlendSkeletalAnimation::resolveSkeletalAnimation()
{
    const bool firstHalf = static_cast<double>(m_blendFraction) < 0.5;
    return firstHalf ? m_animation1 : m_animation2;
}

// "fcomp 0.0 / test ah,0x41 / jnp": negative and zero times return at once (NaN does not)
void TimedBlendSkeletalAnimation::setNewBlendTarget(SkeletalAnimation *target, float duration)
{
    if (duration <= 0.0f)
        return;

    if (target != nullptr)
        target->fetch();
    if (m_animation1 != nullptr)
        m_animation1->release();

    // the old target becomes the outgoing child
    m_animation1 = m_animation2;
    m_animation2 = target;

    if (m_animation1 == target)
    {
        m_blendFraction = 1.0f;
        m_currentTime   = duration;
        m_endTime       = duration;
        m_blendRate     = 1.0f;
        return;
    }

    // the reversed fraction is stored rounded (fst) but the rate is computed from the unrounded register value
    const double reversed = 1.0 - static_cast<double>(m_blendFraction);
    m_currentTime   = 0.0f;
    m_endTime       = duration;
    m_blendFraction = static_cast<float>(reversed);
    m_blendRate     = static_cast<float>((1.0 - reversed) / duration);
}

// fld dt / fadd time / fcom end / fst time: the test and the product both use the unrounded sum
void TimedBlendSkeletalAnimation::alterBlendTime(float elapsed)
{
    const double advanced = static_cast<double>(elapsed) + m_currentTime;
    m_currentTime = static_cast<float>(advanced);

    const bool finished = advanced > m_endTime;     // "test ah,0x41 / jne": below, equal and NaN keep blending
    if (!finished)
    {
        m_blendFraction = static_cast<float>(advanced * m_blendRate);
        return;
    }

    m_currentTime   = m_endTime;
    m_blendFraction = 1.0f;
    dropChild(m_animation1);
}

// one alter step of a child slot; a child that stops is replaced by its successor (which gains a reference first)
void TimedBlendSkeletalAnimation::doAnimationAlter(SkeletalAnimation *&slot, float elapsed)
{
    SkeletalAnimation *successor = nullptr;
    float              scratch   = elapsed;      // the callee's remaining time lands in the argument slot and is never read
    if (slot->alterSingleCycle(elapsed, successor, scratch))
        return;

    if (successor != nullptr)
        successor->fetch();
    slot->release();
    slot = successor;
}
