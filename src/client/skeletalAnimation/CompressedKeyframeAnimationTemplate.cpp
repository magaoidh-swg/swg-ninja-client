// CompressedKeyframeAnimationTemplate.cpp -- see CompressedKeyframeAnimationTemplate.h.
// x87 precision: see AnimationEvaluators.h.
#include "CompressedKeyframeAnimationTemplate.h"
#include "CompressedKeyframeAnimation.h"
#include "AnimationEvaluators.h"
#include "ExitChain.h"

#include <algorithm>

namespace
{
    bool s_installed = false;      // DAT_.. (sets it)

    const Tag TAG_AROT = TAG(A, R, O, T);
    const Tag TAG_ATRN = TAG(A, T, R, N);
    const Tag TAG_CHNL = TAG(C, H, N, L);
    const Tag TAG_CKAT = TAG(C, K, A, T);
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_LOCT = TAG(L, O, C, T);
    const Tag TAG_MSGS = TAG(M, S, G, S);
    const Tag TAG_QCHN = TAG(Q, C, H, N);
    const Tag TAG_SROT = TAG(S, R, O, T);
    const Tag TAG_STRN = TAG(S, T, R, N);
    const Tag TAG_XFIN = TAG(X, F, I, N);
    const Tag TAG_XFRM = TAG(X, F, R, M);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
}

// ======================================================================================================================
// install / create
// ======================================================================================================================

void CompressedKeyframeAnimationTemplate::install()
{
    if (s_installed)
        throw SkeletalAnimationError("CompressedKeyframeAnimationTemplate already installed");
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_CKAT, create))
        throw SkeletalAnimationError("failed to register CompressedKeyframeAnimationTemplate");
    s_installed = true;
    ExitChain::add(CompressedKeyframeAnimationTemplate::remove, "CompressedKeyframeAnimationTemplate");
}

void CompressedKeyframeAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_CKAT);
    s_installed = false;
}

bool CompressedKeyframeAnimationTemplate::isInstalled() { return s_installed; }

SkeletalAnimationTemplate *CompressedKeyframeAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new CompressedKeyframeAnimationTemplate(name, iff);
}

// version 0000 is accepted and ignored (nothing is read; the FORM is skipped by the exit), 0001 is loaded, anything else is fatal
CompressedKeyframeAnimationTemplate::CompressedKeyframeAnimationTemplate(const CrcString &name, Iff &iff)
    : SkeletalAnimationTemplate(name), m_framesPerSecond(0.0f), m_frameCount(0), m_averageTranslationSpeed(0.0f), m_locomotionMode(LM_none)
{
    SkelIff::enterForm(iff, TAG_CKAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
    {
        // "I canned this format before code was ever submitted": the original does nothing and leaves the child FORM unread
        iff.enterForm();
        iff.exitForm();
    }
    else if (version == TAG_0001)
        load_0001(iff);
    else
        throw SkeletalAnimationError("unknown or unsupported CompressedKeyframeAnimationTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);

    if (m_locomotionRotationChannel && m_locomotionTranslationKeys)
        m_locomotionMode = LM_rotationTranslation;
    else if (m_locomotionRotationChannel)
        m_locomotionMode = LM_rotation;
    else if (m_locomotionTranslationKeys)
        m_locomotionMode = LM_translation;
}

CompressedKeyframeAnimationTemplate::~CompressedKeyframeAnimationTemplate() {}

// ======================================================================================================================
// loading
// ======================================================================================================================

void CompressedKeyframeAnimationTemplate::calculateVectorDistanceToNextFrame(VectorKeyDataVector &keys) { SkeletalAnimationEvaluators::calculateDistanceToNextFrame(keys); }
void CompressedKeyframeAnimationTemplate::calculateQuaternionDistanceToNextFrame(QuaternionKeyDataVector &keys) { SkeletalAnimationEvaluators::calculateDistanceToNextFrame(keys); }
void CompressedKeyframeAnimationTemplate::calculateFloatDistanceToNextFrame(RealKeyDataVector &keys) { SkeletalAnimationEvaluators::calculateDistanceToNextFrame(keys); }

// QCHN { int16 keyCount; u8 xFormat, yFormat, zFormat; keyCount x { int16 frame; u32 packed rotation } }
void CompressedKeyframeAnimationTemplate::RotationChannel::load(Iff &iff)
{
    SkelIff::enterChunk(iff, TAG_QCHN);
    const int keyCount = static_cast<int>(iff.read_int16());
    m_xCompressionFormat = iff.read_uint8();
    m_yCompressionFormat = iff.read_uint8();
    m_zCompressionFormat = iff.read_uint8();
    if (keyCount < 0)
        throw SkeletalAnimationError("negative rotation key count");
    m_keyDataVector.reserve(static_cast<size_t>(keyCount));
    for (int i = 0; i < keyCount; ++i)
    {
        const float frameNumber = static_cast<float>(iff.read_int16());
        const uint32_t packed = iff.read_uint32();
        m_keyDataVector.push_back(QuaternionKeyData(frameNumber, CompressedQuaternion(packed)));
    }
    calculateQuaternionDistanceToNextFrame(m_keyDataVector);
    SkelIff::exitChunk(iff);
}

// CHNL { int16 keyCount; keyCount x { int16 frame; float value } }
void CompressedKeyframeAnimationTemplate::loadTranslationChannel(TranslationChannel &channel, Iff &iff)
{
    SkelIff::enterChunk(iff, TAG_CHNL);
    const int keyCount = static_cast<int>(iff.read_int16());
    if (keyCount < 0)
        throw SkeletalAnimationError("negative translation key count");
    channel.keys.reserve(static_cast<size_t>(keyCount));
    for (int i = 0; i < keyCount; ++i)
    {
        const float frameNumber = static_cast<float>(iff.read_int16());
        const float value = iff.read_float();
        channel.keys.push_back(RealKeyData(frameNumber, value));
    }
    calculateFloatDistanceToNextFrame(channel.keys);
    SkelIff::exitChunk(iff);
}

// FORM 0001 (int16 counts)
void CompressedKeyframeAnimationTemplate::load_0001(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0001);

    SkelIff::enterChunk(iff, TAG_INFO);
    m_framesPerSecond = iff.read_float();
    m_frameCount = static_cast<int>(iff.read_int16());
    const int transformInfoCount = static_cast<int>(iff.read_int16());
    const int rotationChannelCount = static_cast<int>(iff.read_int16());
    const int staticRotationCount = static_cast<int>(iff.read_int16());
    const int translationChannelCount = static_cast<int>(iff.read_int16());
    const int staticTranslationCount = static_cast<int>(iff.read_int16());
    SkelIff::exitChunk(iff);
    if (transformInfoCount < 0 || rotationChannelCount < 0 || staticRotationCount < 0 || translationChannelCount < 0 || staticTranslationCount < 0)
        throw SkeletalAnimationError("negative count in CKAT 0001 INFO");

    // XFRM { transformInfoCount x XFIN { name, bool animatedRotation, int16 rotationChannel, u8 translationMask, int16 x, y, z channel } }
    SkelIff::enterForm(iff, TAG_XFRM);
    m_transformInfoVector.reserve(static_cast<size_t>(transformInfoCount));
    for (int i = 0; i < transformInfoCount; ++i)
    {
        SkelIff::enterChunk(iff, TAG_XFIN);
        const std::string transformName = SkelIff::readString(iff);
        const bool hasAnimatedRotation = iff.read_int8() != 0;
        const int rotationChannelIndex = static_cast<int>(iff.read_int16());
        const unsigned translationMask = iff.read_uint8();
        const int xChannel = static_cast<int>(iff.read_int16());
        const int yChannel = static_cast<int>(iff.read_int16());
        const int zChannel = static_cast<int>(iff.read_int16());
        m_transformInfoVector.emplace_back(new TransformInfo(transformName.c_str(), hasAnimatedRotation, rotationChannelIndex, translationMask, xChannel, yChannel, zChannel));
        SkelIff::exitChunk(iff);
    }
    SkelIff::exitForm(iff);

    if (SkelIff::enterOptionalForm(iff, TAG_AROT))
    {
        m_rotationChannels.resize(static_cast<size_t>(rotationChannelCount));
        for (int i = 0; i < rotationChannelCount; ++i)
            m_rotationChannels[static_cast<size_t>(i)].load(iff);
        SkelIff::exitForm(iff);
    }
    else if (rotationChannelCount)
        throw SkeletalAnimationError("rotationChannelCount with no data");

    // SROT { staticRotationCount x { u8 xFormat, yFormat, zFormat; u32 packed } }
    if (SkelIff::enterOptionalChunk(iff, TAG_SROT))
    {
        m_staticRotations.reserve(static_cast<size_t>(staticRotationCount));
        for (int i = 0; i < staticRotationCount; ++i)
        {
            const uint8_t xFormat = iff.read_uint8();
            const uint8_t yFormat = iff.read_uint8();
            const uint8_t zFormat = iff.read_uint8();
            const uint32_t packed = iff.read_uint32();
            m_staticRotations.push_back(FullCompressedQuaternion(CompressedQuaternion(packed), xFormat, yFormat, zFormat));
        }
        SkelIff::exitChunk(iff);
    }
    else if (staticRotationCount)
        throw SkeletalAnimationError("staticRotationCount with no data");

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
        m_staticTranslations.reserve(static_cast<size_t>(staticTranslationCount));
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
        if (!m_locomotionTranslationKeys->empty())
            calculateVectorDistanceToNextFrame(*m_locomotionTranslationKeys);
        SkelIff::exitChunk(iff);
    }

    // trailing QCHN = locomotion rotation channel (loaded with the same code as the animated rotation channels)
    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_QCHN)
    {
        m_locomotionRotationChannel.reset(new RotationChannel());
        m_locomotionRotationChannel->load(iff);
    }

    SkelIff::exitForm(iff);
}

// ======================================================================================================================
// evaluation kernels
// ======================================================================================================================

// expand lower and upper (three format bytes of the channel), weight (t - lower.frame) * oneOver rounded to float, slerp(lower, upper)
Quaternion CompressedKeyframeAnimationTemplate::computeQuaternionFromKeys(const RotationChannel &rotationChannel, float frameTime, int &startKeyIndex)
{
    const QuaternionKeyDataVector &keys = rotationChannel.getKeyDataVector();
    const int lower = SkeletalAnimationEvaluators::findLowerKeyIndex(keys, frameTime, startKeyIndex);
    startKeyIndex = lower;
    const QuaternionKeyData &low = keys[static_cast<size_t>(lower)];
    const uint8_t xf = rotationChannel.getXCompressionFormat();
    const uint8_t yf = rotationChannel.getYCompressionFormat();
    const uint8_t zf = rotationChannel.getZCompressionFormat();
    if (low.m_oneOverDistanceToNextKeyframe == 0.0f)
        return low.m_rotation.expand(xf, yf, zf);
    const Quaternion upperRotation = keys[static_cast<size_t>(lower + 1)].m_rotation.expand(xf, yf, zf);
    const Quaternion lowerRotation = low.m_rotation.expand(xf, yf, zf);
    return lowerRotation.slerp(upperRotation, SkeletalAnimationEvaluators::slerpWeight(frameTime, low.m_frameNumber, low.m_oneOverDistanceToNextKeyframe));
}

Vector CompressedKeyframeAnimationTemplate::computeVectorFromKeys(const VectorKeyDataVector &keys, float frameTime, int &startKeyIndex)
{
    return SkeletalAnimationEvaluators::computeVectorFromKeys(keys, frameTime, startKeyIndex);
}

float CompressedKeyframeAnimationTemplate::computeFloatFromKeys(const RealKeyDataVector &keys, float frameTime, int &startKeyIndex)
{
    return SkeletalAnimationEvaluators::computeFloatFromKeys(keys, frameTime, startKeyIndex);
}

// ======================================================================================================================
// accessors
// ======================================================================================================================

const CompressedKeyframeAnimationTemplate::TransformInfo &CompressedKeyframeAnimationTemplate::getTransformInfo(int index) const
{
    return *m_transformInfoVector.at(static_cast<size_t>(index));
}

// same binary search as KeyframeSkeletalAnimationTemplate::getTransformIndex
int CompressedKeyframeAnimationTemplate::getTransformIndex(CrcString const &transformName) const
{
    // lower_bound over the name-CRC ordered infos, equality test on the hit (equal_range semantics of the original on sorted data)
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

const CompressedKeyframeAnimationTemplate::RotationChannel &CompressedKeyframeAnimationTemplate::getAnimatedRotationChannel(const TransformInfo &t) const
{
    return m_rotationChannels.at(static_cast<size_t>(t.getRotationChannelIndex()));       // 0x2c + index*0x10
}

Quaternion CompressedKeyframeAnimationTemplate::getStaticRotation(const TransformInfo &t) const
{
    return m_staticRotations.at(static_cast<size_t>(t.getRotationChannelIndex())).expand();   // 0x44 + index*8 -> expand
}

const CompressedKeyframeAnimationTemplate::RealKeyDataVector &CompressedKeyframeAnimationTemplate::getXTranslationChannelData(const TransformInfo &t) const
{
    return m_translationChannels.at(static_cast<size_t>(t.getXTranslationChannelIndex())).keys;
}
const CompressedKeyframeAnimationTemplate::RealKeyDataVector &CompressedKeyframeAnimationTemplate::getYTranslationChannelData(const TransformInfo &t) const
{
    return m_translationChannels.at(static_cast<size_t>(t.getYTranslationChannelIndex())).keys;
}
const CompressedKeyframeAnimationTemplate::RealKeyDataVector &CompressedKeyframeAnimationTemplate::getZTranslationChannelData(const TransformInfo &t) const
{
    return m_translationChannels.at(static_cast<size_t>(t.getZTranslationChannelIndex())).keys;
}

float CompressedKeyframeAnimationTemplate::getStaticXTranslation(const TransformInfo &t) const { return m_staticTranslations.at(static_cast<size_t>(t.getXTranslationChannelIndex())); }
float CompressedKeyframeAnimationTemplate::getStaticYTranslation(const TransformInfo &t) const { return m_staticTranslations.at(static_cast<size_t>(t.getYTranslationChannelIndex())); }
float CompressedKeyframeAnimationTemplate::getStaticZTranslation(const TransformInfo &t) const { return m_staticTranslations.at(static_cast<size_t>(t.getZTranslationChannelIndex())); }

const CrcLowerString &CompressedKeyframeAnimationTemplate::getMessageName(int index) const
{
    return m_messages.at(static_cast<size_t>(index))->getName();
}

// same algorithm as KeyframeSkeletalAnimationTemplate::getSignaledMessages
void CompressedKeyframeAnimationTemplate::getSignaledMessages(int beginFrameNumber, int endFrameNumber, IntVector &signaledMessageIndices, FloatVector &signaledMessageFrameNumbers) const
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

void CompressedKeyframeAnimationTemplate::getLocomotion(float beginFrameTime, float endFrameTime, int &rotationStartKeyIndex, int &translationStartKeyIndex,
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
            const Quaternion begin = computeQuaternionFromKeys(*m_locomotionRotationChannel, beginFrameTime, rotationStartKeyIndex);
            const Quaternion end = computeQuaternionFromKeys(*m_locomotionRotationChannel, endFrameTime, rotationStartKeyIndex);
            rotation = end * begin.getComplexConjugate();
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
            const Quaternion begin = computeQuaternionFromKeys(*m_locomotionRotationChannel, beginFrameTime, rotationStartKeyIndex);
            const Quaternion end = computeQuaternionFromKeys(*m_locomotionRotationChannel, endFrameTime, rotationStartKeyIndex);
            rotation = end * begin.getComplexConjugate();
            const Vector beginPosition = computeVectorFromKeys(*m_locomotionTranslationKeys, beginFrameTime, translationStartKeyIndex);
            const Vector endPosition = computeVectorFromKeys(*m_locomotionTranslationKeys, endFrameTime, translationStartKeyIndex);
            translation = SkeletalAnimationEvaluators::rotateDeltaIntoObjectSpace(end, beginPosition, endPosition);
            break;
        }
    }
}

// see CompressedKeyframeAnimation.cpp
SkeletalAnimation *CompressedKeyframeAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    CompressedKeyframeAnimation *const animation = new CompressedKeyframeAnimation(this, animationEnvironment, transformNameMap);
    animation->fetch();
    return animation;
}
