// KeyframeSkeletalAnimationTemplate.cpp -- see KeyframeSkeletalAnimationTemplate.h.
//
// x87 precision: the original runs with the x87 precision control at 53 bits (control word 0x27f, checked by the CRT __ftol helper).
// Expressions that the original keeps on the FPU stack are reproduced in `double`; values are rounded to `float` exactly where the original
// stores a float (fstp dword) or passes a float argument.  Each kernel below documents its instruction-level evaluation order.
#include "KeyframeSkeletalAnimationTemplate.h"
#include "KeyframeSkeletalAnimation.h"
#include "ExitChain.h"
#include "Transform.h"
#include "AnimationEvaluators.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    bool s_installed = false;
    std::vector<std::string> *s_inefficientFormatNames = nullptr;   // std::set<CrcLowerString>

    const Tag TAG_AROT = TAG(A, R, O, T);
    const Tag TAG_ATRN = TAG(A, T, R, N);
    const Tag TAG_CHNL = TAG(C, H, N, L);
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_KFAT = TAG(K, F, A, T);
    const Tag TAG_LOCR = TAG(L, O, C, R);
    const Tag TAG_LOCT = TAG(L, O, C, T);
    const Tag TAG_MESG = TAG(M, E, S, G);
    const Tag TAG_MSGS = TAG(M, S, G, S);
    const Tag TAG_QCHN = TAG(Q, C, H, N);
    const Tag TAG_SROT = TAG(S, R, O, T);
    const Tag TAG_STRN = TAG(S, T, R, N);
    const Tag TAG_XFIN = TAG(X, F, I, N);
    const Tag TAG_XFRM = TAG(X, F, R, M);
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_0003 = TAG_STR("0003");

    inline float toFloat(double v) { return static_cast<float>(v); }
}

// ======================================================================================================================
// TransformInfo / Message
// ======================================================================================================================

// the name is a PersistentCrcString(name, false)
KeyframeSkeletalAnimationTemplate::TransformInfo::TransformInfo(const char *name, bool hasAnimatedRotation, int rotationChannelIndex,
                                                                unsigned translationMask, int xTranslationChannelIndex,
                                                                int yTranslationChannelIndex, int zTranslationChannelIndex)
    : m_name(name, false), m_hasAnimatedRotation(hasAnimatedRotation), m_rotationChannelIndex(rotationChannelIndex),
      m_translationMask(translationMask), m_xTranslationChannelIndex(xTranslationChannelIndex),
      m_yTranslationChannelIndex(yTranslationChannelIndex), m_zTranslationChannelIndex(zTranslationChannelIndex)
{
}

KeyframeSkeletalAnimationTemplate::Message *KeyframeSkeletalAnimationTemplate::Message::createFromIff(Iff &iff)
{
    std::unique_ptr<Message> message(new Message());
    message->load(iff);
    return message.release();
}

// MESG: int16 signal count, name, count x int16 frame number.  Runs of 3 or more consecutive frame numbers are thinned
// a frame that is contiguous with its predecessor increments a counter; counter < 2 keeps the frame, counter == 2 removes the frame kept
// before (the "repeat entry"), counter > 2 drops the frame.
void KeyframeSkeletalAnimationTemplate::Message::load(Iff &iff)
{
    SkelIff::enterChunk(iff, TAG_MESG);
    const int signalCount = static_cast<int>(iff.read_int16());
    m_signaledFrameNumbers.reserve(signalCount > 0 ? static_cast<size_t>(signalCount) : 0);
    m_name.set(SkelIff::readString(iff).c_str(), true);

    int lastTriggerFrameNumber = std::numeric_limits<int>::min();
    int contiguousCount = 0;
    for (int i = 0; i < signalCount; ++i)
    {
        const int triggerFrameNumber = static_cast<int>(iff.read_int16());
        if (triggerFrameNumber == lastTriggerFrameNumber + 1)
            ++contiguousCount;
        else
            contiguousCount = 0;

        if (contiguousCount < 2)
            m_signaledFrameNumbers.push_back(triggerFrameNumber);
        else if (contiguousCount == 2)
            m_signaledFrameNumbers.pop_back();

        lastTriggerFrameNumber = triggerFrameNumber;
    }
    SkelIff::exitChunk(iff);
}

// ======================================================================================================================
// install / create
// ======================================================================================================================

void KeyframeSkeletalAnimationTemplate::install()
{
    if (s_installed)
        throw SkeletalAnimationError("KeyframeSkeletalAnimationTemplate already installed");
    // TransformInfo::install / MemoryBlockManager "KeyframeSkeletalAnimationTemplate" (sizeof 0x70): allocation pooling only
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_KFAT, create))
        throw SkeletalAnimationError("failed to register KeyframeSkeletalAnimationTemplate");
    s_inefficientFormatNames = new std::vector<std::string>();
    s_installed = true;
    ExitChain::add(KeyframeSkeletalAnimationTemplate::remove, "KeyframeSkeletalAnimationTemplate");
}

// ExitChain (the original reports the 0002 names through a debug warning, then deregisters)
void KeyframeSkeletalAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_KFAT);
    delete s_inefficientFormatNames;
    s_inefficientFormatNames = nullptr;
    s_installed = false;
}

bool KeyframeSkeletalAnimationTemplate::isInstalled() { return s_installed; }

const std::vector<std::string> &KeyframeSkeletalAnimationTemplate::getInefficientFormatNames()
{
    static const std::vector<std::string> empty;
    return s_inefficientFormatNames ? *s_inefficientFormatNames : empty;
}

SkeletalAnimationTemplate *KeyframeSkeletalAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new KeyframeSkeletalAnimationTemplate(name, iff);
}

KeyframeSkeletalAnimationTemplate::KeyframeSkeletalAnimationTemplate(const CrcString &name, Iff &iff)
    : SkeletalAnimationTemplate(name), m_framesPerSecond(0.0f), m_frameCount(0), m_averageTranslationSpeed(0.0f),
      m_locomotionMode(LM_none), m_loadedVersion(0)
{
    SkelIff::enterForm(iff, TAG_KFAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0002)
    {
        m_loadedVersion = 2;
        load_0002(iff);
        // remember the name of the animation loaded through the inefficient format (the original inserts it into its set with)
        if (s_inefficientFormatNames)
        {
            const std::string text = name.getString();
            if (std::find(s_inefficientFormatNames->begin(), s_inefficientFormatNames->end(), text) == s_inefficientFormatNames->end())
                s_inefficientFormatNames->push_back(text);
        }
    }
    else if (version == TAG_0003)
    {
        m_loadedVersion = 3;
        load_0003(iff);
    }
    else
        throw SkeletalAnimationError("unknown or unsupported KeyframeSkeletalAnimationTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);

    // pick the locomotion function from the data present
    if (m_locomotionRotationKeys && m_locomotionTranslationKeys)
        m_locomotionMode = LM_rotationTranslation;
    else if (m_locomotionRotationKeys)
        m_locomotionMode = LM_rotation;
    else if (m_locomotionTranslationKeys)
        m_locomotionMode = LM_translation;
}

KeyframeSkeletalAnimationTemplate::~KeyframeSkeletalAnimationTemplate() {}

// ======================================================================================================================
// loading
// ======================================================================================================================

// see SkeletalAnimationEvaluators::calculateDistanceToNextFrame
void KeyframeSkeletalAnimationTemplate::calculateVectorDistanceToNextFrame(VectorKeyDataVector &keys) { SkeletalAnimationEvaluators::calculateDistanceToNextFrame(keys); }
void KeyframeSkeletalAnimationTemplate::calculateQuaternionDistanceToNextFrame(QuaternionKeyDataVector &keys) { SkeletalAnimationEvaluators::calculateDistanceToNextFrame(keys); }
void KeyframeSkeletalAnimationTemplate::calculateFloatDistanceToNextFrame(RealKeyDataVector &keys) { SkeletalAnimationEvaluators::calculateDistanceToNextFrame(keys); }

// QCHN { int32 keyCount; keyCount x { int32 frame; quaternion } }  (the key vector is NOT thinned in this version)
void KeyframeSkeletalAnimationTemplate::loadRotationChannel(RotationChannel &channel, Iff &iff)
{
    SkelIff::enterChunk(iff, TAG_QCHN);
    const int keyCount = static_cast<int>(iff.read_int32());
    if (keyCount < 0)
        throw SkeletalAnimationError("negative rotation key count");
    channel.keys.reserve(static_cast<size_t>(keyCount));
    for (int i = 0; i < keyCount; ++i)
    {
        const float frameNumber = static_cast<float>(iff.read_int32());
        const Quaternion rotation = SkelIff::readQuaternion(iff);
        channel.keys.push_back(QuaternionKeyData(frameNumber, rotation));
    }
    // runs even for an empty vector in the original (writing before the array); an empty channel is invalid data
    calculateQuaternionDistanceToNextFrame(channel.keys);
    SkelIff::exitChunk(iff);
}

// CHNL { int32 keyCount; keyCount x { int32 frame; float value } }
void KeyframeSkeletalAnimationTemplate::loadTranslationChannel(TranslationChannel &channel, Iff &iff)
{
    SkelIff::enterChunk(iff, TAG_CHNL);
    const int keyCount = static_cast<int>(iff.read_int32());
    if (keyCount < 0)
        throw SkeletalAnimationError("negative translation key count");
    channel.keys.reserve(static_cast<size_t>(keyCount));
    for (int i = 0; i < keyCount; ++i)
    {
        const float frameNumber = static_cast<float>(iff.read_int32());
        const float value = iff.read_float();
        channel.keys.push_back(RealKeyData(frameNumber, value));
    }
    calculateFloatDistanceToNextFrame(channel.keys);
    SkelIff::exitChunk(iff);
}

// FORM 0003
void KeyframeSkeletalAnimationTemplate::load_0003(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0003);

    SkelIff::enterChunk(iff, TAG_INFO);
    m_framesPerSecond = iff.read_float();
    m_frameCount = static_cast<int>(iff.read_int32());
    const int transformInfoCount = static_cast<int>(iff.read_int32());
    const int rotationChannelCount = static_cast<int>(iff.read_int32());
    const int staticRotationCount = static_cast<int>(iff.read_int32());
    const int translationChannelCount = static_cast<int>(iff.read_int32());
    const int staticTranslationCount = static_cast<int>(iff.read_int32());
    SkelIff::exitChunk(iff);
    if (transformInfoCount < 0 || rotationChannelCount < 0 || staticRotationCount < 0 || translationChannelCount < 0 || staticTranslationCount < 0)
        throw SkeletalAnimationError("negative count in KFAT 0003 INFO");

    // XFRM { transformInfoCount x XFIN { name, bool animatedRotation, int32 rotationChannel, uint32 translationMask, int32 x, y, z channel } }
    SkelIff::enterForm(iff, TAG_XFRM);
    m_transformInfoVector.reserve(static_cast<size_t>(transformInfoCount));
    for (int i = 0; i < transformInfoCount; ++i)
    {
        SkelIff::enterChunk(iff, TAG_XFIN);
        const std::string transformName = SkelIff::readString(iff);
        const bool hasAnimatedRotation = iff.read_int8() != 0;
        const int rotationChannelIndex = static_cast<int>(iff.read_int32());
        const unsigned translationMask = iff.read_uint32();
        const int xChannel = static_cast<int>(iff.read_int32());
        const int yChannel = static_cast<int>(iff.read_int32());
        const int zChannel = static_cast<int>(iff.read_int32());
        m_transformInfoVector.emplace_back(new TransformInfo(transformName.c_str(), hasAnimatedRotation, rotationChannelIndex, translationMask, xChannel, yChannel, zChannel));
        SkelIff::exitChunk(iff);
    }
    SkelIff::exitForm(iff);

    // AROT { rotationChannelCount x QCHN }
    if (SkelIff::enterOptionalForm(iff, TAG_AROT))
    {
        m_rotationChannels.resize(static_cast<size_t>(rotationChannelCount));
        for (int i = 0; i < rotationChannelCount; ++i)
            loadRotationChannel(m_rotationChannels[static_cast<size_t>(i)], iff);
        SkelIff::exitForm(iff);
    }
    else if (rotationChannelCount)
        throw SkeletalAnimationError("rotationChannelCount with no data");

    // SROT { staticRotationCount x quaternion }
    if (SkelIff::enterOptionalChunk(iff, TAG_SROT))
    {
        m_staticRotations.reserve(static_cast<size_t>(staticRotationCount));
        for (int i = 0; i < staticRotationCount; ++i)
            m_staticRotations.push_back(SkelIff::readQuaternion(iff));
        SkelIff::exitChunk(iff);
    }
    else if (staticRotationCount)
        throw SkeletalAnimationError("staticRotationCount with no data");

    // ATRN { translationChannelCount x CHNL }
    if (SkelIff::enterOptionalForm(iff, TAG_ATRN))
    {
        m_translationChannels.resize(static_cast<size_t>(translationChannelCount));
        for (int i = 0; i < translationChannelCount; ++i)
            loadTranslationChannel(m_translationChannels[static_cast<size_t>(i)], iff);
        SkelIff::exitForm(iff);
    }
    else if (translationChannelCount)
        throw SkeletalAnimationError("translationChannelCount with no data");

    // STRN { staticTranslationCount x float }
    if (SkelIff::enterOptionalChunk(iff, TAG_STRN))
    {
        m_staticTranslations.reserve(static_cast<size_t>(staticTranslationCount));
        for (int i = 0; i < staticTranslationCount; ++i)
            m_staticTranslations.push_back(iff.read_float());
        SkelIff::exitChunk(iff);
    }
    else if (staticTranslationCount)
        throw SkeletalAnimationError("staticTranslationCount with no data");

    // MSGS { INFO { int16 count }, count x MESG }
    if (SkelIff::enterOptionalForm(iff, TAG_MSGS))
    {
        SkelIff::enterChunk(iff, TAG_INFO);
        const int messageCount = static_cast<int>(iff.read_int16());
        SkelIff::exitChunk(iff);
        for (int i = 0; i < messageCount; ++i)
            m_messages.emplace_back(Message::createFromIff(iff));
        SkelIff::exitForm(iff);
    }

    // LOCT { float averageSpeed; int16 count; count x { int16 frame; vector } }
    if (SkelIff::enterOptionalChunk(iff, TAG_LOCT))
    {
        m_averageTranslationSpeed = iff.read_float();
        const int keyCount = static_cast<int>(iff.read_int16());
        m_locomotionTranslationKeys.reset(new VectorKeyDataVector());
        m_locomotionTranslationKeys->reserve(keyCount > 0 ? static_cast<size_t>(keyCount) : 0);
        for (int i = 0; i < keyCount; ++i)
        {
            const float frameNumber = static_cast<float>(iff.read_int16());
            const Vector translation = SkelIff::readVector(iff);
            m_locomotionTranslationKeys->push_back(VectorKeyData(frameNumber, translation));
        }
        // the original recomputes after every push_back (O(n^2)); only the final state is observable
        if (!m_locomotionTranslationKeys->empty())
            calculateVectorDistanceToNextFrame(*m_locomotionTranslationKeys);
        SkelIff::exitChunk(iff);
    }

    // LOCR { int16 count; count x { int16 frame; quaternion } }
    if (SkelIff::enterOptionalChunk(iff, TAG_LOCR))
    {
        const int keyCount = static_cast<int>(iff.read_int16());
        m_locomotionRotationKeys.reset(new QuaternionKeyDataVector());
        m_locomotionRotationKeys->reserve(keyCount > 0 ? static_cast<size_t>(keyCount) : 0);
        for (int i = 0; i < keyCount; ++i)
        {
            const float frameNumber = static_cast<float>(iff.read_int16());
            const Quaternion rotation = SkelIff::readQuaternion(iff);
            m_locomotionRotationKeys->push_back(QuaternionKeyData(frameNumber, rotation));
        }
        if (!m_locomotionRotationKeys->empty())
            calculateQuaternionDistanceToNextFrame(*m_locomotionRotationKeys);
        SkelIff::exitChunk(iff);
    }

    SkelIff::exitForm(iff);
}

// ----------------------------------------------------------------------------------------------------------------------
// FORM 0002 : Euler-angle channels, converted at load time into quaternion key frames
// ----------------------------------------------------------------------------------------------------------------------
struct KeyframeSkeletalAnimationTemplate::EvaluateRotationRequest
{
    unsigned m_rotationMask;
    int      m_xRotationChannelIndex;
    int      m_yRotationChannelIndex;
    int      m_zRotationChannelIndex;

    EvaluateRotationRequest(unsigned rotationMask, int x, int y, int z) : m_rotationMask(rotationMask), m_xRotationChannelIndex(x), m_yRotationChannelIndex(y), m_zRotationChannelIndex(z) {}

    // float10 evaluateAnimatedRotation(frameNumber, channelIndex, channels). The search always starts at key 0 and compares
    // the integer frame (converted to extended) with the next key's frame; the interpolation stays in extended precision and the caller
    // rounds to float.
    static float evaluateAnimatedRotation(int frameNumber, int channelIndex, const std::vector<TranslationChannel> &channels)
    {
        if (channelIndex < 0 || static_cast<size_t>(channelIndex) >= channels.size())
            throw SkeletalAnimationError("Euler rotation channel index out of range");
        const RealKeyDataVector &keys = channels[static_cast<size_t>(channelIndex)].keys;
        if (keys.empty())
            throw SkeletalAnimationError("empty Euler rotation channel");
        const int keyCount = static_cast<int>(keys.size());
        int lower = 0;
        const int last = keyCount - 1;
        if (0 < last)
        {
            const double frame = static_cast<double>(frameNumber);
            while (lower < last)
            {
                if (frame < static_cast<double>(keys[static_cast<size_t>(lower + 1)].m_frameNumber))
                    break;
                ++lower;
            }
        }
        const RealKeyData &low = keys[static_cast<size_t>(lower)];
        if (static_cast<double>(low.m_oneOverDistanceToNextKeyframe) != 0.0)
        {
            const RealKeyData &up = keys[static_cast<size_t>(lower + 1)];
            const double w = (static_cast<double>(up.m_frameNumber) - static_cast<double>(frameNumber)) * static_cast<double>(low.m_oneOverDistanceToNextKeyframe);
            return toFloat(w * static_cast<double>(low.m_keyValue) + (1.0 - w) * static_cast<double>(up.m_keyValue));
        }
        return low.m_keyValue;
    }

    Quaternion evaluateRotation(int frameNumber, const std::vector<TranslationChannel> &channels, const FloatVector &staticChannels) const
    {
        const float angleX = (m_rotationMask & SATCCF_xRotation) == 0 ? staticChannels.at(static_cast<size_t>(m_xRotationChannelIndex)) : evaluateAnimatedRotation(frameNumber, m_xRotationChannelIndex, channels);
        const float angleY = (m_rotationMask & SATCCF_yRotation) == 0 ? staticChannels.at(static_cast<size_t>(m_yRotationChannelIndex)) : evaluateAnimatedRotation(frameNumber, m_yRotationChannelIndex, channels);
        const float angleZ = (m_rotationMask & SATCCF_zRotation) == 0 ? staticChannels.at(static_cast<size_t>(m_zRotationChannelIndex)) : evaluateAnimatedRotation(frameNumber, m_zRotationChannelIndex, channels);
        const Quaternion qx(angleX, Vector::unitX);
        const Quaternion qy(angleY, Vector::unitY);
        const Quaternion qz(angleZ, Vector::unitZ);
        return qz * (qy * qx);
    }
};

void KeyframeSkeletalAnimationTemplate::buildQuaternionKeyframesFromEulers(const EvaluateRotationRequestVector &requestVector, int frameCount,
                                                                           const std::vector<TranslationChannel> &animatedEulerRotationChannels,
                                                                           const FloatVector &staticEulerRotationChannels, std::vector<RotationChannel> &rotationChannels)
{
    rotationChannels.clear();
    rotationChannels.resize(requestVector.size());
    const double epsilon = 0.001;
    size_t requestIndex = 0;
    for (EvaluateRotationRequestVector::const_iterator it = requestVector.begin(); it != requestVector.end(); ++it, ++requestIndex)
    {
        const EvaluateRotationRequest &request = *it;
        QuaternionKeyDataVector &keys = rotationChannels[requestIndex].keys;

        keys.push_back(QuaternionKeyData(0.0f, request.evaluateRotation(0, animatedEulerRotationChannels, staticEulerRotationChannels)));
        for (int frameNumber = 1; frameNumber < frameCount; ++frameNumber)
        {
            const Quaternion frameRotation = request.evaluateRotation(frameNumber, animatedEulerRotationChannels, staticEulerRotationChannels);
            const Quaternion &last = keys.back().m_rotation;
            // |(double)last - (double)frame| > 0.001 on any component (x87: the float subtraction is exact in extended precision)
            if (std::fabs(static_cast<double>(last.w) - static_cast<double>(frameRotation.w)) > epsilon ||
                std::fabs(static_cast<double>(last.x) - static_cast<double>(frameRotation.x)) > epsilon ||
                std::fabs(static_cast<double>(last.y) - static_cast<double>(frameRotation.y)) > epsilon ||
                std::fabs(static_cast<double>(last.z) - static_cast<double>(frameRotation.z)) > epsilon)
                keys.push_back(QuaternionKeyData(static_cast<float>(frameNumber), frameRotation));
        }
        keys.push_back(QuaternionKeyData(static_cast<float>(frameCount), request.evaluateRotation(frameCount, animatedEulerRotationChannels, staticEulerRotationChannels)));
        calculateQuaternionDistanceToNextFrame(keys);
    }
}

void KeyframeSkeletalAnimationTemplate::buildStaticQuaternionsFromEulers(const EvaluateRotationRequestVector &staticRequestVector, const FloatVector &eulerStaticRotationChannels,
                                                                         std::vector<Quaternion> &staticRotations)
{
    staticRotations.clear();
    staticRotations.reserve(staticRequestVector.size());
    for (EvaluateRotationRequestVector::const_iterator it = staticRequestVector.begin(); it != staticRequestVector.end(); ++it)
    {
        const Quaternion qx(eulerStaticRotationChannels.at(static_cast<size_t>(it->m_xRotationChannelIndex)), Vector::unitX);
        const Quaternion qy(eulerStaticRotationChannels.at(static_cast<size_t>(it->m_yRotationChannelIndex)), Vector::unitY);
        const Quaternion qz(eulerStaticRotationChannels.at(static_cast<size_t>(it->m_zRotationChannelIndex)), Vector::unitZ);
        staticRotations.push_back(qz * (qy * qx));
    }
}

// FORM 0002 (int32 INFO, Euler rotation channels)
void KeyframeSkeletalAnimationTemplate::load_0002(Iff &iff)
{
    EvaluateRotationRequestVector animatedRequestVector;
    EvaluateRotationRequestVector staticRequestVector;
    int newAnimatedRotationCount = 0;
    int newStaticRotationCount = 0;

    SkelIff::enterForm(iff, TAG_0002);

    SkelIff::enterChunk(iff, TAG_INFO);
    m_framesPerSecond = iff.read_float();
    m_frameCount = static_cast<int>(iff.read_int32());
    const int transformInfoCount = static_cast<int>(iff.read_int32());
    const int rotationChannelCount = static_cast<int>(iff.read_int32());
    const int staticRotationCount = static_cast<int>(iff.read_int32());
    const int translationChannelCount = static_cast<int>(iff.read_int32());
    const int staticTranslationCount = static_cast<int>(iff.read_int32());
    SkelIff::exitChunk(iff);
    if (transformInfoCount < 0 || rotationChannelCount < 0 || staticRotationCount < 0 || translationChannelCount < 0 || staticTranslationCount < 0)
        throw SkeletalAnimationError("negative count in KFAT 0002 INFO");

    // XFRM { XFIN { name, uint32 rotationMask, int32 x/y/z euler channel, uint32 translationMask, int32 x/y/z channel } }
    SkelIff::enterForm(iff, TAG_XFRM);
    for (int i = 0; i < transformInfoCount; ++i)
    {
        SkelIff::enterChunk(iff, TAG_XFIN);
        const std::string transformName = SkelIff::readString(iff);
        const unsigned rotationMask = iff.read_uint32();
        const int xRotation = static_cast<int>(iff.read_int32());
        const int yRotation = static_cast<int>(iff.read_int32());
        const int zRotation = static_cast<int>(iff.read_int32());
        const bool animatedRotation = (rotationMask & SATCCF_rotationMask) != 0;
        const int newRotationChannelIndex = animatedRotation ? newAnimatedRotationCount++ : newStaticRotationCount++;
        if (animatedRotation)
            animatedRequestVector.push_back(EvaluateRotationRequest(rotationMask, xRotation, yRotation, zRotation));
        else
            staticRequestVector.push_back(EvaluateRotationRequest(rotationMask, xRotation, yRotation, zRotation));
        const unsigned translationMask = iff.read_uint32();
        const int xChannel = static_cast<int>(iff.read_int32());
        const int yChannel = static_cast<int>(iff.read_int32());
        const int zChannel = static_cast<int>(iff.read_int32());
        m_transformInfoVector.emplace_back(new TransformInfo(transformName.c_str(), animatedRotation, newRotationChannelIndex, translationMask, xChannel, yChannel, zChannel));
        SkelIff::exitChunk(iff);
    }
    SkelIff::exitForm(iff);

    // AROT { rotationChannelCount x CHNL } Euler angle channels; SROT { staticRotationCount x float }
    std::vector<TranslationChannel> eulerAnimatedRotationChannels;
    if (SkelIff::enterOptionalForm(iff, TAG_AROT))
    {
        eulerAnimatedRotationChannels.resize(static_cast<size_t>(rotationChannelCount));
        for (int i = 0; i < rotationChannelCount; ++i)
            loadTranslationChannel(eulerAnimatedRotationChannels[static_cast<size_t>(i)], iff);
        SkelIff::exitForm(iff);
    }
    else if (rotationChannelCount)
        throw SkeletalAnimationError("rotationChannelCount with no data");

    FloatVector eulerStaticRotationChannels;
    if (SkelIff::enterOptionalChunk(iff, TAG_SROT))
    {
        for (int i = 0; i < staticRotationCount; ++i)
            eulerStaticRotationChannels.push_back(iff.read_float());
        SkelIff::exitChunk(iff);
    }
    else if (staticRotationCount)
        throw SkeletalAnimationError("staticRotationCount with no data");

    buildQuaternionKeyframesFromEulers(animatedRequestVector, m_frameCount, eulerAnimatedRotationChannels, eulerStaticRotationChannels, m_rotationChannels);
    buildStaticQuaternionsFromEulers(staticRequestVector, eulerStaticRotationChannels, m_staticRotations);

    if (SkelIff::enterOptionalForm(iff, TAG_ATRN))
    {
        m_translationChannels.resize(static_cast<size_t>(translationChannelCount));
        for (int i = 0; i < translationChannelCount; ++i)
            loadTranslationChannel(m_translationChannels[static_cast<size_t>(i)], iff);
        SkelIff::exitForm(iff);
    }
    else if (translationChannelCount)
        throw SkeletalAnimationError("translationChannelCount with no data");

    if (SkelIff::enterOptionalChunk(iff, TAG_STRN))
    {
        for (int i = 0; i < staticTranslationCount; ++i)
            m_staticTranslations.push_back(iff.read_float());
        SkelIff::exitChunk(iff);
    }
    else if (staticTranslationCount)
        throw SkeletalAnimationError("staticTranslationCount with no data");

    if (SkelIff::enterOptionalForm(iff, TAG_MSGS))
    {
        SkelIff::enterChunk(iff, TAG_INFO);
        const int messageCount = static_cast<int>(iff.read_int16());
        SkelIff::exitChunk(iff);
        for (int i = 0; i < messageCount; ++i)
            m_messages.emplace_back(Message::createFromIff(iff));
        SkelIff::exitForm(iff);
    }

    SkelIff::exitForm(iff);
}

// ======================================================================================================================
// evaluation kernels
// ======================================================================================================================

// weight = (float)(((double)t - (double)lower.frame) * (double)oneOver)  [fld t; fsub lower; fmul oneOver; fstp dword (argument)]
Quaternion KeyframeSkeletalAnimationTemplate::computeQuaternionFromKeys(const QuaternionKeyDataVector &keys, float frameTime, int &startKeyIndex)
{
    const int lower = SkeletalAnimationEvaluators::findLowerKeyIndex(keys, frameTime, startKeyIndex);
    startKeyIndex = lower;
    const QuaternionKeyData &low = keys[static_cast<size_t>(lower)];
    if (low.m_oneOverDistanceToNextKeyframe == 0.0f)
        return low.m_rotation;
    const float weight = SkeletalAnimationEvaluators::slerpWeight(frameTime, low.m_frameNumber, low.m_oneOverDistanceToNextKeyframe);
    return low.m_rotation.slerp(keys[static_cast<size_t>(lower + 1)].m_rotation, weight);
}

Vector KeyframeSkeletalAnimationTemplate::computeVectorFromKeys(const VectorKeyDataVector &keys, float frameTime, int &startKeyIndex)
{
    return SkeletalAnimationEvaluators::computeVectorFromKeys(keys, frameTime, startKeyIndex);
}

// returns the extended-precision blend rounded to float; used by the animation instance (KeyframeEvaluator)
float KeyframeSkeletalAnimationTemplate::computeFloatFromKeys(const RealKeyDataVector &keys, float frameTime, int &startKeyIndex)
{
    return SkeletalAnimationEvaluators::computeFloatFromKeys(keys, frameTime, startKeyIndex);
}

// ======================================================================================================================
// accessors
// ======================================================================================================================

int KeyframeSkeletalAnimationTemplate::getTransformCount() const { return static_cast<int>(m_transformInfoVector.size()); }

const KeyframeSkeletalAnimationTemplate::TransformInfo &KeyframeSkeletalAnimationTemplate::getTransformInfo(int index) const
{
    return *m_transformInfoVector.at(static_cast<size_t>(index));   // *(vector[+0x20] + index*4)
}

// probing binary search + equal_range (lower_bound / upper_bound) over the name-CRC ordered transform
// infos; -1 when the equal range is empty.  For data ordered by CRC (the census verifies that every shipped file is) this is exactly lower_bound
// followed by an equality test, which is what is implemented here.
int KeyframeSkeletalAnimationTemplate::getTransformIndex(CrcString const &transformName) const
{
    int first = 0;
    int count = static_cast<int>(m_transformInfoVector.size());
    while (count > 0)
    {
        const int half = count >> 1;
        if (m_transformInfoVector[static_cast<size_t>(first + half)]->getTransformName() < transformName)
        {
            first += half + 1;
            count -= half + 1;
        }
        else
            count = half;
    }
    if (first < static_cast<int>(m_transformInfoVector.size()) && !(transformName < m_transformInfoVector[static_cast<size_t>(first)]->getTransformName()))
        return first;
    return -1;
}

const KeyframeSkeletalAnimationTemplate::QuaternionKeyDataVector &KeyframeSkeletalAnimationTemplate::getAnimatedRotationData(const TransformInfo &t) const
{
    return m_rotationChannels.at(static_cast<size_t>(t.getRotationChannelIndex())).keys;   // 0x2c + index*0xc
}

const Quaternion &KeyframeSkeletalAnimationTemplate::getStaticRotation(const TransformInfo &t) const
{
    return m_staticRotations.at(static_cast<size_t>(t.getRotationChannelIndex()));         // 0x44 + index*0x10
}

const KeyframeSkeletalAnimationTemplate::RealKeyDataVector &KeyframeSkeletalAnimationTemplate::getXTranslationChannelData(const TransformInfo &t) const
{
    return m_translationChannels.at(static_cast<size_t>(t.getXTranslationChannelIndex())).keys;
}
const KeyframeSkeletalAnimationTemplate::RealKeyDataVector &KeyframeSkeletalAnimationTemplate::getYTranslationChannelData(const TransformInfo &t) const
{
    return m_translationChannels.at(static_cast<size_t>(t.getYTranslationChannelIndex())).keys;
}
const KeyframeSkeletalAnimationTemplate::RealKeyDataVector &KeyframeSkeletalAnimationTemplate::getZTranslationChannelData(const TransformInfo &t) const
{
    return m_translationChannels.at(static_cast<size_t>(t.getZTranslationChannelIndex())).keys;
}

float KeyframeSkeletalAnimationTemplate::getStaticXTranslation(const TransformInfo &t) const { return m_staticTranslations.at(static_cast<size_t>(t.getXTranslationChannelIndex())); }
float KeyframeSkeletalAnimationTemplate::getStaticYTranslation(const TransformInfo &t) const { return m_staticTranslations.at(static_cast<size_t>(t.getYTranslationChannelIndex())); }
float KeyframeSkeletalAnimationTemplate::getStaticZTranslation(const TransformInfo &t) const { return m_staticTranslations.at(static_cast<size_t>(t.getZTranslationChannelIndex())); }

int KeyframeSkeletalAnimationTemplate::getMessageCount() const { return static_cast<int>(m_messages.size()); }

const CrcLowerString &KeyframeSkeletalAnimationTemplate::getMessageName(int index) const
{
    return m_messages.at(static_cast<size_t>(index))->getName();
}

// SignaledMessageReporter (ctor, operator): for every message, report each signaled frame in
// [begin, end) (lower_bound(begin) .. upper_bound(end - 1)); the frame number list is sorted ascending.
void KeyframeSkeletalAnimationTemplate::getSignaledMessages(int beginFrameNumber, int endFrameNumber, IntVector &signaledMessageIndices, FloatVector &signaledMessageFrameNumbers) const
{
    int messageIndex = 0;
    for (std::vector<std::unique_ptr<Message> >::const_iterator it = m_messages.begin(); it != m_messages.end(); ++it, ++messageIndex)
    {
        const IntVector &frames = (*it)->getSignaledFrameNumbers();
        const IntVector::const_iterator lowerIt = std::lower_bound(frames.begin(), frames.end(), beginFrameNumber);
        const IntVector::const_iterator upperIt = std::upper_bound(frames.begin(), frames.end(), endFrameNumber - 1);
        if (upperIt > lowerIt)
        {
            signaledMessageIndices.insert(signaledMessageIndices.end(), static_cast<size_t>(upperIt - lowerIt), messageIndex);
            for (IntVector::const_iterator f = lowerIt; f != upperIt; ++f)
                signaledMessageFrameNumbers.push_back(static_cast<float>(*f));
        }
    }
}

// ======================================================================================================================
// locomotion
// ======================================================================================================================

void KeyframeSkeletalAnimationTemplate::getLocomotion(float beginFrameTime, float endFrameTime, int &rotationStartKeyIndex, int &translationStartKeyIndex,
                                                      Quaternion &rotation, Vector &translation) const
{
    switch (m_locomotionMode)
    {
        case LM_none:
            rotation = Quaternion::identity;
            translation = Vector::zero;
            break;
        case LM_rotation:
        {
            const Quaternion begin = computeQuaternionFromKeys(*m_locomotionRotationKeys, beginFrameTime, rotationStartKeyIndex);
            const Quaternion end = computeQuaternionFromKeys(*m_locomotionRotationKeys, endFrameTime, rotationStartKeyIndex);
            rotation = end * begin.getComplexConjugate();   // conjugate, operator*
            translation = Vector::zero;
            break;
        }
        case LM_translation:
        {
            const Vector begin = computeVectorFromKeys(*m_locomotionTranslationKeys, beginFrameTime, translationStartKeyIndex);
            const Vector end = computeVectorFromKeys(*m_locomotionTranslationKeys, endFrameTime, translationStartKeyIndex);
            translation = Vector(SkeletalAnimationEvaluators::fsubStore(end.x, begin.x), SkeletalAnimationEvaluators::fsubStore(end.y, begin.y),
                                 SkeletalAnimationEvaluators::fsubStore(end.z, begin.z));
            rotation = Quaternion::identity;
            break;
        }
        case LM_rotationTranslation:
        {
            const Quaternion begin = computeQuaternionFromKeys(*m_locomotionRotationKeys, beginFrameTime, rotationStartKeyIndex);
            const Quaternion end = computeQuaternionFromKeys(*m_locomotionRotationKeys, endFrameTime, rotationStartKeyIndex);
            rotation = end * begin.getComplexConjugate();
            const Vector beginPosition = computeVectorFromKeys(*m_locomotionTranslationKeys, beginFrameTime, translationStartKeyIndex);
            const Vector endPosition = computeVectorFromKeys(*m_locomotionTranslationKeys, endFrameTime, translationStartKeyIndex);
            translation = SkeletalAnimationEvaluators::rotateDeltaIntoObjectSpace(end, beginPosition, endPosition);
            break;
        }
    }
}

// see KeyframeSkeletalAnimation.cpp
SkeletalAnimation *KeyframeSkeletalAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    KeyframeSkeletalAnimation *const animation = new KeyframeSkeletalAnimation(this, animationEnvironment, transformNameMap);
    animation->fetch();
    return animation;
}
