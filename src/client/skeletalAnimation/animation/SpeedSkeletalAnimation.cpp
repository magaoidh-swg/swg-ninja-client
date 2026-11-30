// SpeedSkeletalAnimation.cpp -- see SpeedSkeletalAnimation.h for the class description.
#include "SpeedSkeletalAnimation.h"

#include "SpeedSkeletalAnimationTemplate.h"
#include "StlportSort.h"

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cmath>

namespace
{
    constexpr int   kAbsentPriority  = INT_MIN;
    constexpr float kToIdleBlend     = 0.3f;
    constexpr float kToMovingBlend   = 0.25f;
    constexpr float kStandStillBand  = 0.01f;
    constexpr float kBadDataCycles   = 10.0f;    // 0x41200000

    // "fcom 0.0 / test ah,0x41 / jne": the fallback is taken for zero, negative and NaN
    inline bool positive(double value)
    {
        return value > 0.0;
    }

    // "fcom 0.0 / test ah,5 / jp / fchs": only an ordered negative value flips sign
    inline double unsignedGap(double value)
    {
        return (value < 0.0) ? -value : value;
    }

    // the magnitude of the loco_vel vector, summed in the order the two callers load the lanes
    inline float speedXZY(const Vector &v)      // x*x + z*z + y*y
    {
        const double sum = static_cast<double>(v.x) * v.x + static_cast<double>(v.z) * v.z + static_cast<double>(v.y) * v.y;
        return static_cast<float>(std::sqrt(sum));
    }

    inline float speedYXZ(const Vector &v)      // y*y + x*x + z*z
    {
        const double sum = static_cast<double>(v.y) * v.y + static_cast<double>(v.x) * v.x + static_cast<double>(v.z) * v.z;
        return static_cast<float>(std::sqrt(sum));
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// SpeedChoice

// the frame count is converted to float first; then (all on the x87 stack)
//     cycle time = frames / recorded fps,   recorded speed = distance / cycle time,   playback factor = recorded fps / recorded speed
// with the unrounded intermediates; recorded speed is stored rounded (fst) while the division still uses the register value.
SpeedSkeletalAnimation::SpeedChoice::SpeedChoice(SkeletalAnimation *choiceAnimation, float distancePerCycle)
    : m_animation(choiceAnimation),
      m_recordedSpeed(1.0f),
      m_factorDesiredSpeedToPlaybackFps(1.0f),
      m_locoSpeedToCycleFrequencyFactor(1.0f),
      m_frameCount(0.0f),
      m_cycleLocomotionDistance(0.0f)
{
    m_frameCount              = static_cast<float>(choiceAnimation->getFrameCount());
    m_cycleLocomotionDistance = distancePerCycle;

    const double fps   = choiceAnimation->getRecordedFramesPerSecond();
    double       speed = 0.0;
    if (positive(fps))
    {
        const double secondsPerCycle = static_cast<double>(m_frameCount) / fps;
        if (positive(secondsPerCycle))
            speed = static_cast<double>(distancePerCycle) / secondsPerCycle;
    }

    m_recordedSpeed                   = static_cast<float>(speed);
    m_factorDesiredSpeedToPlaybackFps = positive(speed) ? static_cast<float>(fps / speed) : 1.0f;
    m_locoSpeedToCycleFrequencyFactor = positive(distancePerCycle) ? 1.0f / distancePerCycle : 1.0f;

    m_animation->fetch();
}

SpeedSkeletalAnimation::SpeedChoice::~SpeedChoice()
{
    SkeletalAnimation *const held = m_animation;
    m_animation = nullptr;
    held->release();
}

// cycles per second -> frames per second
void SpeedSkeletalAnimation::SpeedChoice::setCyclesPerSecond(float cycleRate)
{
    const float framesPerSecond = cycleRate * m_frameCount;
    m_animation->setPlaybackFramesPerSecond(framesPerSecond);
}

// returns the child's remaining time.  The original bumps the successor's count without a null test (a child that stops without a
// successor would crash it); this code tolerates the null.
float SpeedSkeletalAnimation::SpeedChoice::alterSingleCycle(float elapsed)
{
    SkeletalAnimation *successor = nullptr;
    float              unused    = 0.0f;
    const bool         keep      = m_animation->alterSingleCycle(elapsed, successor, unused);
    if (!keep)
    {
        if (successor != nullptr)
            successor->fetch();
        m_animation->release();
        m_animation = successor;
    }
    return unused;
}

void SpeedSkeletalAnimation::SpeedChoice::startNewCycle()
{
    m_animation->startNewCycle();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// SpeedSkeletalAnimation

// every template choice is instantiated; a choice whose cycle moves at most 0.01 either way becomes the idle animation (the last
// one wins, earlier ones are released), the others become speed choices ordered by recorded speed with the original's STLport introsort
// (median, insertion sort; StlportSort), so equal speeds keep the original's order for any number of choices.
SpeedSkeletalAnimation::SpeedSkeletalAnimation(const SpeedSkeletalAnimationTemplate &speedTemplate, AnimationEnvironment &environment, const TransformNameMap &nameMap)
    : SkeletalAnimation(&speedTemplate),
      m_speedChoices(),
      m_speedChoiceCount(0),
      m_locomotionAnimation(nullptr),
      m_idleAnimation(nullptr),
      m_evaluationAnimation(nullptr),
      m_animationEnvironment(&environment),
      m_transformNameMap(&nameMap),
      m_locomotionVelocity(nullptr),
      m_currentState(S_idle)
{
    m_locomotionAnimation = new ControlledBlendSkeletalAnimation(true, ControlledBlendSkeletalAnimation::BE_simpleBlend);
    m_locomotionVelocity  = &environment.getVector(AnimationEnvironmentNames::locomotionVelocity());
    m_locomotionAnimation->fetch();

    const int templateCount = speedTemplate.getSpeedChoiceCount();
    if (templateCount > 0)
        m_speedChoices.reserve(static_cast<std::size_t>(templateCount));

    for (int choiceIndex = 0; choiceIndex < templateCount; ++choiceIndex)
    {
        const SkeletalAnimationTemplate *const choiceTemplate = speedTemplate.fetchSpeedChoiceAnimationTemplate(choiceIndex);
        if (choiceTemplate == nullptr)
            continue;

        SkeletalAnimation *const instance = choiceTemplate->fetchSkeletalAnimation(environment, nameMap);
        if (instance != nullptr)
        {
            const float distance = instance->getCycleScaledLocomotionDistance();
            // "test ah,1 / jne" against -0.01 then "test ah,0x41 / jp" against +0.01: NaN counts as moving
            const bool standsStill = (distance >= -kStandStillBand) && (distance <= kStandStillBand);
            if (standsStill)
            {
                if (m_idleAnimation != nullptr)
                    m_idleAnimation->release();
                m_idleAnimation = instance;               // keeps the reference fetched above
            }
            else
            {
                m_speedChoices.push_back(new SpeedChoice(instance, distance));
                instance->release();                      // the choice holds its own reference
            }
        }
        choiceTemplate->release();
    }

    m_speedChoiceCount = static_cast<int>(m_speedChoices.size());
    StlportSort::sort(m_speedChoices.data(), m_speedChoices.data() + m_speedChoices.size(),
                      [](const SpeedChoice *a, const SpeedChoice *b) { return a->getRecordedSpeed() < b->getRecordedSpeed(); });

    m_evaluationAnimation = new TimedBlendSkeletalAnimation(m_idleAnimation);
    m_evaluationAnimation->fetch();
}

// idle (may be null), then the locomotion and evaluation blends (never null), then the choices
SpeedSkeletalAnimation::~SpeedSkeletalAnimation()
{
    AnimationVariants::releaseAnimation(m_idleAnimation);

    m_locomotionAnimation->release();
    m_locomotionAnimation = nullptr;

    m_evaluationAnimation->release();
    m_evaluationAnimation = nullptr;

    for (SpeedChoice *choice : m_speedChoices)
        delete choice;
}

// "fcomp 0.0 / test ah,0x41 / jne": zero, negative and NaN speeds are idle.  Entering a state retargets the evaluation blend.
float SpeedSkeletalAnimation::updateAnimationState(float desiredSpeed)
{
    const int previous = m_currentState;
    m_currentState = (desiredSpeed > 0.0f) ? S_locomoting : S_idle;

    if (m_currentState == S_locomoting)
    {
        if (previous != S_locomoting)
            m_evaluationAnimation->setNewBlendTarget(m_locomotionAnimation, kToMovingBlend);
        return prepareLocomotionAnimation(desiredSpeed);
    }

    if (previous != S_idle)
        m_evaluationAnimation->setNewBlendTarget(m_idleAnimation, kToIdleBlend);
    return 0.0f;
}

// walks the (speed sorted) choices while the gap to the desired speed keeps shrinking; the last one taken is the primary.  Its
// neighbour on the far side of the desired speed (faster when the primary is not faster than desired, else slower) becomes the secondary, and
// the blend weight is gap1 / (gap2 + gap1).  Returns the playback cycles per second.
float SpeedSkeletalAnimation::prepareLocomotionAnimation(float desiredSpeed)
{
    if (m_speedChoices.empty())
        return 1.0f;

    SkeletalAnimation *primaryAnimation   = nullptr;
    SkeletalAnimation *secondaryAnimation = nullptr;
    float              primaryCycles      = 1.0f;
    float              bestGap            = FLT_MAX;    // 0x7f7fffff
    int                primaryIndex       = -1;

    for (std::size_t position = 0; position < m_speedChoices.size(); ++position)
    {
        const SpeedChoice &candidate = *m_speedChoices[position];
        // the gap stays unrounded for the comparison; only an accepted gap is stored (rounded) to the float local
        const double gap = unsignedGap(static_cast<double>(candidate.getRecordedSpeed()) - desiredSpeed);
        if (!(gap < bestGap))
            break;
        bestGap          = static_cast<float>(gap);
        primaryAnimation = candidate.getAnimation();
        primaryCycles    = candidate.calculateCycleFrequency(desiredSpeed);
        primaryIndex     = static_cast<int>(position);
    }

    float cycles = primaryCycles;
    float weight = 0.0f;

    // (the original indexes element -1 when even the first gap was not below FLT_MAX; that case is treated as "no secondary" here)
    if (primaryIndex >= 0)
    {
        const SpeedChoice &primary  = *m_speedChoices[static_cast<std::size_t>(primaryIndex)];
        const SpeedChoice *neighbour = nullptr;

        // "fcomp desired / test ah,0x41 / jne": not faster than desired (NaN included) -> look one choice up, else one choice down
        const bool lookFaster = !(primary.getRecordedSpeed() > desiredSpeed);
        if (lookFaster)
        {
            if (primaryIndex < m_speedChoiceCount - 1)
                neighbour = m_speedChoices[static_cast<std::size_t>(primaryIndex + 1)];
        }
        else if (primaryIndex > 0)
        {
            neighbour = m_speedChoices[static_cast<std::size_t>(primaryIndex - 1)];
        }

        if (neighbour != nullptr)
        {
            // the second gap is never stored: gap1 / (gap2 + gap1) is one x87 expression, rounded on the store of the weight
            const double secondGap = unsignedGap(static_cast<double>(neighbour->getRecordedSpeed()) - desiredSpeed);
            weight = static_cast<float>(bestGap / (secondGap + bestGap));

            const double w            = weight;
            const double metersPerCycle = (1.0 - w) * primary.getCycleLocomotionDistance() + static_cast<double>(neighbour->getCycleLocomotionDistance()) * w;
            cycles = positive(metersPerCycle) ? static_cast<float>(desiredSpeed / metersPerCycle) : kBadDataCycles;
            secondaryAnimation = neighbour->getAnimation();
        }
    }

    m_locomotionAnimation->setAnimation1(primaryAnimation);
    m_locomotionAnimation->setAnimation2(secondaryAnimation);
    m_locomotionAnimation->setBlendFactor(weight);
    return cycles;
}

// always continues.  Idle: the idle child is altered (and replaced when it stops).  Moving: every choice gets the new cycle
// rate, the first choice reports the remaining time and the others follow it.  The evaluation blend advances in both states.
bool SpeedSkeletalAnimation::alterSingleCycle(float elapsed, SkeletalAnimation *&replacement, float &leftover)
{
    replacement = nullptr;

    const float cycleRate = updateAnimationState(speedXZY(*m_locomotionVelocity));

    if (m_currentState == S_idle)
    {
        if (m_idleAnimation != nullptr)
        {
            SkeletalAnimation *successor = nullptr;
            if (!m_idleAnimation->alterSingleCycle(elapsed, successor, leftover))
            {
                if (successor != nullptr)
                    successor->fetch();
                m_idleAnimation->release();
                m_idleAnimation = successor;
            }
        }
    }
    else if (m_speedChoices.empty())
    {
        leftover = 0.0f;
    }
    else
    {
        for (SpeedChoice *choice : m_speedChoices)
            choice->setCyclesPerSecond(cycleRate);

        auto choice = m_speedChoices.begin();
        leftover = (*choice)->alterSingleCycle(elapsed);
        for (++choice; choice != m_speedChoices.end(); ++choice)
            (*choice)->alterSingleCycle(elapsed);
    }

    m_evaluationAnimation->alterBlendTime(elapsed);
    return true;
}

void SpeedSkeletalAnimation::startNewCycle()
{
    if (m_currentState != S_idle)
    {
        for (SpeedChoice *choice : m_speedChoices)
            choice->startNewCycle();
        return;
    }
    if (m_idleAnimation != nullptr)
        m_idleAnimation->startNewCycle();
}

// the skeleton's transform count
int SpeedSkeletalAnimation::getTransformCount() const
{
    return m_transformNameMap->getTransformCount();
}

// the evaluation blend does the sampling
void SpeedSkeletalAnimation::evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation)
{
    m_evaluationAnimation->evaluateTransformComponents(transformIndex, outRotation, outTranslation);
}

// The remaining getters ask the focus animation (idle while idle, else the locomotion blend) and fall back when it is missing.

int SpeedSkeletalAnimation::getTransformPriority(int transformIndex) const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    return (focus != nullptr) ? focus->getTransformPriority(transformIndex) : kAbsentPriority;
}

int SpeedSkeletalAnimation::getLocomotionPriority() const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    return (focus != nullptr) ? focus->getLocomotionPriority() : kAbsentPriority;
}

void SpeedSkeletalAnimation::getScaledLocomotion(Quaternion &outRotation, Vector &outTranslation) const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    if (focus != nullptr)
    {
        focus->getScaledLocomotion(outRotation, outTranslation);
        return;
    }
    outRotation    = Quaternion::identity;
    outTranslation = Vector::zero;
}

float SpeedSkeletalAnimation::getCycleScaledLocomotionDistance() const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    return (focus != nullptr) ? focus->getCycleScaledLocomotionDistance() : 0.0f;
}

int SpeedSkeletalAnimation::getFrameCount() const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    return (focus != nullptr) ? focus->getFrameCount() : 0;
}

float SpeedSkeletalAnimation::getRecordedFramesPerSecond() const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    return (focus != nullptr) ? focus->getRecordedFramesPerSecond() : 0.0f;
}

// only the locomotion blend hears about it
void SpeedSkeletalAnimation::setPlaybackFramesPerSecond(float rate)
{
    m_locomotionAnimation->setPlaybackFramesPerSecond(rate);
}

float SpeedSkeletalAnimation::getPlaybackFramesPerSecond() const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    return (focus != nullptr) ? focus->getPlaybackFramesPerSecond() : 0.0f;
}

int SpeedSkeletalAnimation::getMessageCount() const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    return (focus != nullptr) ? focus->getMessageCount() : 0;
}

const CrcLowerString &SpeedSkeletalAnimation::getMessageName(int messageIndex) const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    if (focus == nullptr)
        return CrcLowerString::getEmpty();
    return focus->getMessageName(messageIndex);
}

void SpeedSkeletalAnimation::getSignaledMessages(std::vector<int> &indices, std::vector<float> &ages) const
{
    const SkeletalAnimation *const focus = getFocusAnimation();
    if (focus != nullptr)
        focus->getSignaledMessages(indices, ages);
}

// refreshes the state from loco_vel (the cycle rate is dropped) and answers with the focus animation
SkeletalAnimation *SpeedSkeletalAnimation::resolveSkeletalAnimation()
{
    static_cast<void>(updateAnimationState(speedYXZ(*m_locomotionVelocity)));
    if (m_currentState == S_idle)
        return m_idleAnimation;
    return m_locomotionAnimation;
}
