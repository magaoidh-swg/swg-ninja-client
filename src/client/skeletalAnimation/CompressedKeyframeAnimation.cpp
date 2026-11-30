// CompressedKeyframeAnimation.cpp -- see CompressedKeyframeAnimation.h.
// x87 precision: see the note at the top of CompressedKeyframeAnimationTemplate.cpp (53-bit intermediates, floats stored where the original stores).
#include "CompressedKeyframeAnimation.h"
#include "SkeletalAnimationTemplate.h"
#include "AnimationEvaluators.h"

#include <cmath>
#include <climits>

using SkeletalAnimationEvaluators::ftolCeil;

namespace
{
    typedef CompressedKeyframeAnimationTemplate AnimationTemplate;

    // ---- rotation operations ----
    class StaticQuaternionOperation : public CompressedKeyframeAnimation::QuaternionOperation
    {
    public:
        explicit StaticQuaternionOperation(const Quaternion &quaternion) : m_quaternion(quaternion) {}      // ctor (the packed static rotation is expanded when the operation is created)
        virtual void evaluateCurrentTime(float, Quaternion &result) { result = m_quaternion; }              // evaluate
    private:
        Quaternion m_quaternion;
    };

    // ctor, destructor, evaluate : keeps its own start-key index; calls (expand lower/upper, slerp)
    class KeyframeRotationOperation : public CompressedKeyframeAnimation::QuaternionOperation
    {
    public:
        explicit KeyframeRotationOperation(const AnimationTemplate::RotationChannel &channel) : m_channel(&channel), m_startKeyIndex(0) {}
        virtual void evaluateCurrentTime(float animationFrameNumber, Quaternion &result)
        {
            result = AnimationTemplate::computeQuaternionFromKeys(*m_channel, animationFrameNumber, m_startKeyIndex);
        }
    private:
        const AnimationTemplate::RotationChannel *m_channel;
        int m_startKeyIndex;
    };

    // ---- per-component evaluators of the translation operations ----
    // StaticEvaluator ctor (value from getStatic{X,Y,Z}Translation); KeyframeEvaluator ctor / evaluate
    class StaticEvaluator
    {
    public:
        StaticEvaluator(int component, const AnimationTemplate &t, const AnimationTemplate::TransformInfo &info) : m_value(0.0f)
        {
            switch (component)
            {
                case 0: m_value = t.getStaticXTranslation(info); break;
                case 1: m_value = t.getStaticYTranslation(info); break;
                case 2: m_value = t.getStaticZTranslation(info); break;
                case 3: case 4: case 5: break;
                default: throw SkeletalAnimationError("unknown component value (" + std::to_string(component) + ")");
            }
        }
        float evaluate(float) { return m_value; }
    private:
        float m_value;
    };

    class KeyframeEvaluator
    {
    public:
        KeyframeEvaluator(int component, const AnimationTemplate &t, const AnimationTemplate::TransformInfo &info) : m_keys(nullptr), m_startKeyIndex(0)
        {
            switch (component)
            {
                case 0: m_keys = &t.getXTranslationChannelData(info); break;
                case 1: m_keys = &t.getYTranslationChannelData(info); break;
                case 2: m_keys = &t.getZTranslationChannelData(info); break;
                case 3: case 4: case 5: break;
                default: throw SkeletalAnimationError("unknown component value (" + std::to_string(component) + ")");
            }
        }
        float evaluate(float frameNumber)
        {
            if (!m_keys)
                return 0.0f;
            return AnimationTemplate::computeFloatFromKeys(*m_keys, frameNumber, m_startKeyIndex);
        }
    private:
        const AnimationTemplate::RealKeyDataVector *m_keys;
        int m_startKeyIndex;
    };

    // KeyframeTranslationOperation<X,Y,Z> : the 8 instantiations (constructors) and (evaluate)
    template <class EX, class EY, class EZ>
    class KeyframeTranslationOperation : public CompressedKeyframeAnimation::VectorOperation
    {
    public:
        KeyframeTranslationOperation(const AnimationTemplate &t, const AnimationTemplate::TransformInfo &info) : m_x(0, t, info), m_y(1, t, info), m_z(2, t, info) {}
        virtual void evaluateCurrentTime(float animationFrameNumber, Vector &result)
        {
            result.x = m_x.evaluate(animationFrameNumber);
            result.y = m_y.evaluate(animationFrameNumber);
            result.z = m_z.evaluate(animationFrameNumber);
        }
    private:
        EX m_x; EY m_y; EZ m_z;
    };

    class StaticVectorOperation : public CompressedKeyframeAnimation::VectorOperation
    {
    public:
        explicit StaticVectorOperation(const Vector &v) : m_vector(v) {}
        virtual void evaluateCurrentTime(float, Vector &result) { result = m_vector; }                       // evaluate
    private:
        Vector m_vector;
    };

    typedef StaticEvaluator S;
    typedef KeyframeEvaluator K;

    // creator table, index = x animated | y animated << 1 | z animated << 2
    CompressedKeyframeAnimation::VectorOperation *createTranslationOperation(unsigned index, const AnimationTemplate &t, const AnimationTemplate::TransformInfo &info)
    {
        switch (index)
        {
            case 0: return new KeyframeTranslationOperation<S, S, S>(t, info);
            case 1: return new KeyframeTranslationOperation<K, S, S>(t, info);
            case 2: return new KeyframeTranslationOperation<S, K, S>(t, info);
            case 3: return new KeyframeTranslationOperation<K, K, S>(t, info);
            case 4: return new KeyframeTranslationOperation<S, S, K>(t, info);
            case 5: return new KeyframeTranslationOperation<K, S, K>(t, info);
            case 6: return new KeyframeTranslationOperation<S, K, K>(t, info);
            default: return new KeyframeTranslationOperation<K, K, K>(t, info);
        }
    }
}

// ======================================================================================================================

CompressedKeyframeAnimation::CompressedKeyframeAnimation(const CompressedKeyframeAnimationTemplate *skeletalAnimationTemplate, AnimationEnvironment &animationEnvironment,
                                                     const TransformNameMap &skeletonTransformNameMap)
    : SkeletalAnimation(skeletalAnimationTemplate),
      m_currentFrameNumber(0.0f), m_previousFrameNumber(0.0f), m_currentCycleTime(0.0f), m_cyclePeriod(1.0f),
      m_playbackFramesPerSecond(30.0f), m_ooPlaybackFramesPerSecond(1.0f / 30.0f),    // 0x41f00000, 0x3d088889
      m_frameCount(static_cast<float>(skeletalAnimationTemplate->getFrameCount())),
      m_rotationStartKeyIndex(0), m_translationStartKeyIndex(0),
      m_scale(&animationEnvironment.getConstFloat(ConstCharCrcLowerString(AnimationEnvironment::appearanceScaleName)))
{
    const int transformCount = skeletonTransformNameMap.getTransformCount();
    m_rotationOperations.resize(static_cast<size_t>(transformCount));
    m_translationOperations.resize(static_cast<size_t>(transformCount));

    // non-virtual call of CompressedKeyframeAnimation::setPlaybackFramesPerSecond(getRecordedFramesPerSecond())
    CompressedKeyframeAnimation::setPlaybackFramesPerSecond(skeletalAnimationTemplate->getFramesPerSecond());

    for (int i = 0; i < transformCount; ++i)
    {
        const int animationTransformIndex = skeletalAnimationTemplate->getTransformIndex(skeletonTransformNameMap.getTransformName(i));
        if (animationTransformIndex < 0)
        {
            // this skeleton transform is not in the animation: identity rotation, zero translation
            m_rotationOperations[static_cast<size_t>(i)].reset(new StaticQuaternionOperation(Quaternion::identity));
            m_translationOperations[static_cast<size_t>(i)].reset(new StaticVectorOperation(Vector::zero));
        }
        else
        {
            const AnimationTemplate::TransformInfo &info = skeletalAnimationTemplate->getTransformInfo(animationTransformIndex);
            if (skeletalAnimationTemplate->hasAnimatedRotation(info))
                m_rotationOperations[static_cast<size_t>(i)].reset(new KeyframeRotationOperation(skeletalAnimationTemplate->getAnimatedRotationChannel(info)));
            else
                m_rotationOperations[static_cast<size_t>(i)].reset(new StaticQuaternionOperation(skeletalAnimationTemplate->getStaticRotation(info)));

            unsigned creatorIndex = skeletalAnimationTemplate->animatesTranslationX(info) ? 1u : 0u;
            if (skeletalAnimationTemplate->animatesTranslationY(info))
                creatorIndex |= 2u;
            if (skeletalAnimationTemplate->animatesTranslationZ(info))
                creatorIndex |= 4u;
            m_translationOperations[static_cast<size_t>(i)].reset(createTranslationOperation(creatorIndex, *skeletalAnimationTemplate, info));
        }
    }
}

CompressedKeyframeAnimation::~CompressedKeyframeAnimation() {}

const CompressedKeyframeAnimationTemplate *CompressedKeyframeAnimation::getOurTemplate() const
{
    return static_cast<const CompressedKeyframeAnimationTemplate *>(getSkeletalAnimationTemplate());
}

// cycle time advances by the whole delta; past the end of the cycle the time is clipped to the period and the excess is reported
bool CompressedKeyframeAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&, float &deltaTimeRemaining)
{
    m_previousFrameNumber = m_currentFrameNumber;

    // x87: fld delta; fadd cycleTime; fcom period; fst [cycleTime] -- the cycle time is stored rounded to float, but the comparison and the
    // remainder (fsub period; fstp) use the UNROUNDED 53-bit sum that is still on the FPU stack.
    const double sum = static_cast<double>(deltaTime) + static_cast<double>(m_currentCycleTime);
    m_currentCycleTime = static_cast<float>(sum);
    if (sum <= static_cast<double>(m_cyclePeriod))
        deltaTimeRemaining = 0.0f;
    else
    {
        deltaTimeRemaining = static_cast<float>(sum - static_cast<double>(m_cyclePeriod));
        m_currentCycleTime = m_cyclePeriod;
        if (m_cyclePeriod <= 0.0f)      // single-frame animation: all the time is eaten by the alter
            deltaTimeRemaining = 0.0f;
    }

    // frame = playbackFPS * cycleTime, never past the last frame (std::min with the frame count)
    m_currentFrameNumber = m_playbackFramesPerSecond * m_currentCycleTime;
    if (m_frameCount < m_currentFrameNumber)
        m_currentFrameNumber = m_frameCount;
    return true;
}

void CompressedKeyframeAnimation::startNewCycle()
{
    m_currentCycleTime = 0.0f;
    m_previousFrameNumber = 0.0f;
    m_currentFrameNumber = 0.0f;
}

int CompressedKeyframeAnimation::getTransformCount() const { return static_cast<int>(m_rotationOperations.size()); }

// rotation operation [index] (vtable +4) then translation operation [index]
void CompressedKeyframeAnimation::evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation)
{
    if (index < 0 || static_cast<size_t>(index) >= m_rotationOperations.size())
        throw SkeletalAnimationError("transform index out of range");
    m_rotationOperations[static_cast<size_t>(index)]->evaluateCurrentTime(m_currentFrameNumber, rotation);
    m_translationOperations[static_cast<size_t>(index)]->evaluateCurrentTime(m_currentFrameNumber, translation);
}

int CompressedKeyframeAnimation::getTransformPriority(int) const { return 0; }
int CompressedKeyframeAnimation::getLocomotionPriority() const { return 0; }

// locomotion between the previous and the current frame, translation scaled by the appearance scale
void CompressedKeyframeAnimation::getScaledLocomotion(Quaternion &rotation, Vector &translation) const
{
    getOurTemplate()->getLocomotion(m_previousFrameNumber, m_currentFrameNumber, m_rotationStartKeyIndex, m_translationStartKeyIndex, rotation, translation);
    const float scale = *m_scale;
    translation.x = scale * translation.x;
    translation.y = scale * translation.y;
    translation.z = scale * translation.z;
}

// locomotion translation over frames [0, frameCount]| * scale
float CompressedKeyframeAnimation::getCycleScaledLocomotionDistance() const
{
    int rotationKey = 0;
    int translationKey = 0;
    Quaternion rotation;
    Vector translation(0.0f, 0.0f, 0.0f);
    getOurTemplate()->getLocomotion(0.0f, m_frameCount, rotationKey, translationKey, rotation, translation);
    // fld z; fmul z; fld y; fmul y; faddp; fld x; fmul x; faddp; fsqrt; fmul scale; fstp dword
    const double sum = static_cast<double>(translation.z) * static_cast<double>(translation.z) + static_cast<double>(translation.y) * static_cast<double>(translation.y)
                       + static_cast<double>(translation.x) * static_cast<double>(translation.x);
    return static_cast<float>(std::sqrt(sum) * static_cast<double>(*m_scale));
}

int CompressedKeyframeAnimation::getFrameCount() const { return getOurTemplate()->getFrameCount(); }
float CompressedKeyframeAnimation::getRecordedFramesPerSecond() const { return getOurTemplate()->getFramesPerSecond(); }

void CompressedKeyframeAnimation::setPlaybackFramesPerSecond(float playbackFramesPerSecond)
{
    if (playbackFramesPerSecond <= 0.0f)
        return;
    m_playbackFramesPerSecond = playbackFramesPerSecond;
    // x87: fld1; fdiv fps -> st0 (kept unrounded for the products below); fst [1/fps] stores the float
    const double reciprocal = 1.0 / static_cast<double>(playbackFramesPerSecond);
    m_ooPlaybackFramesPerSecond = static_cast<float>(reciprocal);
    if (m_frameCount > 0.0f)
    {
        // fmul frameCount; fst [period]: the period is stored as a float, but the cycle time below uses the unrounded product that is still on the stack
        const double period = reciprocal * static_cast<double>(m_frameCount);
        m_cyclePeriod = static_cast<float>(period);
        m_currentCycleTime = static_cast<float>((static_cast<double>(m_currentFrameNumber) / static_cast<double>(m_frameCount)) * period);
    }
    else
        m_cyclePeriod = 0.0f;
}

float CompressedKeyframeAnimation::getPlaybackFramesPerSecond() const { return m_playbackFramesPerSecond; }

int CompressedKeyframeAnimation::getMessageCount() const { return getOurTemplate()->getMessageCount(); }
const CrcLowerString &CompressedKeyframeAnimation::getMessageName(int index) const { return getOurTemplate()->getMessageName(index); }

// messages signaled in [ceil(previous), ceil(current)); the frame numbers are converted to "time since signal"
void CompressedKeyframeAnimation::getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const
{
    const int beginRange = ftolCeil(m_previousFrameNumber);
    const int endRange = ftolCeil(m_currentFrameNumber);
    getOurTemplate()->getSignaledMessages(beginRange, endRange, signaledMessageIndices, elapsedTimeSinceSignal);

    const size_t count = elapsedTimeSinceSignal.size();
    for (size_t i = 0; i < count; ++i)
    {
        const float signalFrameNumber = elapsedTimeSinceSignal[i];
        // fsubr / (fsubr; fadd) stay in extended precision; the product with 1/playbackFps is the only rounding (fstp dword)
        double timeSinceSignal;
        if (signalFrameNumber <= m_currentFrameNumber)
            timeSinceSignal = static_cast<double>(m_currentFrameNumber) - static_cast<double>(signalFrameNumber);
        else
            timeSinceSignal = (static_cast<double>(m_frameCount) - static_cast<double>(signalFrameNumber)) + static_cast<double>(m_currentFrameNumber);
        elapsedTimeSinceSignal[i] = static_cast<float>(timeSinceSignal * static_cast<double>(m_ooPlaybackFramesPerSecond));
    }
}

SkeletalAnimation *CompressedKeyframeAnimation::resolveSkeletalAnimation() { return nullptr; }
