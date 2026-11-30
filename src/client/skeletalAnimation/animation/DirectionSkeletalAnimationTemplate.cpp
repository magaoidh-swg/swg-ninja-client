// DirectionSkeletalAnimationTemplate.cpp -- see DirectionSkeletalAnimationTemplate.h.
#include "DirectionSkeletalAnimationTemplate.h"
#include "DirectionSkeletalAnimation.h"
#include "ExitChain.h"
#include "IffWriter.h"
#include "Log.h"
#include "MathCommon.h"
#include <cmath>
#include <cstring>
#include <limits>

namespace
{
    SkeletalAnimationTemplateUiFactory *s_uiFactory = nullptr;
    const Tag TAG_DRAT = TAG(D, R, A, T);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_DIR = TAG_STR("DIR ");
    bool s_installed = false;

    // static initialisers (float arithmetic, one rounding per statement)
    // pi (the float) is SharedMath::PI; pi * (1/180), which the first initialiser stores, is SharedMath::PI_OVER_180
    const float kMinYaw = SharedMath::PI_OVER_180 * -180.0f;
    const float kMaxYaw = SharedMath::PI_OVER_180 * 180.0f;

    struct ThetaEntry
    {
        float yaw;
        int   encodedDirection;
    };

    // the x/z magnitude columns of the original entries are never read by the code in this directory
    const ThetaEntry kThetaEntries[7] =
    {
        { kMinYaw,                           10 },
        { SharedMath::PI_OVER_180 * -90.0f,   2 },
        { SharedMath::PI_OVER_180 * -45.0f,   6 },
        { SharedMath::PI_OVER_180 * 0.0f,     4 },
        { SharedMath::PI_OVER_180 * 45.0f,    5 },
        { SharedMath::PI_OVER_180 * 90.0f,    1 },
        { kMaxYaw,                            9 }
    };

    const char *const kDirectionNames[16] = { nullptr, "right", "left", nullptr, "forward", "forwardRight", "forwardLeft", nullptr,
                                              "backward", "backwardRight", "backwardLeft", nullptr, nullptr, nullptr, nullptr, nullptr };
    const unsigned int kSupportedDirectionBits[16] = { 0x0, 0x8, 0x80, 0x0, 0x2, 0x4, 0x1, 0x0, 0x20, 0x10, 0x40, 0x0, 0x0, 0x0, 0x0, 0x0 };

    inline float absoluteValue(float value) { return value < 0.0f ? -value : value; }
    inline double absoluteValue(double value) { return value < 0.0 ? -value : value; }
}

float DirectionSkeletalAnimationTemplate::getPiOver180() { return SharedMath::PI_OVER_180; }
float DirectionSkeletalAnimationTemplate::getMinYaw() { return kMinYaw; }
float DirectionSkeletalAnimationTemplate::getMaxYaw() { return kMaxYaw; }
int   DirectionSkeletalAnimationTemplate::getThetaMagnitudeEntryCount() { return 7; }
float DirectionSkeletalAnimationTemplate::getThetaMagnitudeEntryYaw(int entry) { return kThetaEntries[entry].yaw; }
int   DirectionSkeletalAnimationTemplate::getThetaMagnitudeEntryEncodedDirection(int entry) { return kThetaEntries[entry].encodedDirection; }

int DirectionSkeletalAnimationTemplate::findEncodedDirectionByName(const char *directionName)
{
    for (int i = 0; i < 16; ++i)
        if (kDirectionNames[i] && _stricmp(directionName, kDirectionNames[i]) == 0)
            return i;
    throw SkeletalAnimationError(std::string("failed to find an encoded direction match for directionName [") + directionName + "].");
}

// The original also registers the XML element "directionAnimation" and a MemoryBlockManager; this install does neither.
void DirectionSkeletalAnimationTemplate::install()
{
    if (s_installed)
        throw SkeletalAnimationError("DirectionSkeletalAnimationTemplate already installed.");
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_DRAT, create))
        throw SkeletalAnimationError("DirectionSkeletalAnimationTemplate failed to register create function.");
    s_installed = true;
    ExitChain::add(DirectionSkeletalAnimationTemplate::remove, "DirectionSkeletalAnimationTemplate");
}

void DirectionSkeletalAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_DRAT);
    s_installed = false;
    delete s_uiFactory;      // the registered ui factory goes with the template type
    s_uiFactory = nullptr;
}

void DirectionSkeletalAnimationTemplate::setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory)
{
    if (s_uiFactory == uiFactory)
        return;
    delete s_uiFactory;
    s_uiFactory = uiFactory;
}

bool DirectionSkeletalAnimationTemplate::supportsWriting() const { return true; }

const SkeletalAnimationTemplateUiFactory *DirectionSkeletalAnimationTemplate::getConstUiFactory() const { return s_uiFactory; }

// forwards to every directional template
void DirectionSkeletalAnimationTemplate::garbageCollect() const
{
    for (size_t i = 0; i < m_directionTemplates.size(); ++i)
        if (m_directionTemplates[i])
            m_directionTemplates[i]->garbageCollect();
}

// how many directions are written (non null and supporting writing)
int DirectionSkeletalAnimationTemplate::countWritableDirections() const
{
    int count = 0;
    for (size_t i = 0; i < m_directionTemplates.size(); ++i)
        if (m_directionTemplates[i] && m_directionTemplates[i]->supportsWriting())
            ++count;
    return count;
}

// FORM DRAT { FORM 0000 { INFO { uint8 writableDirectionCount }  count x FORM 'DIR ' { INFO { uint8 encodedDirection }  <template> } } }
void DirectionSkeletalAnimationTemplate::write(IffWriter &iff) const
{
    iff.insertForm(TAG_DRAT);
    iff.insertForm(TAG_0000);
    iff.insertChunk(TAG_INFO);
    iff.insertChunkData<uint8_t>(static_cast<uint8_t>(countWritableDirections()));
    iff.exitChunk();
    for (size_t i = 0; i < m_directionTemplates.size(); ++i)
    {
        const SkeletalAnimationTemplate *const directionTemplate = m_directionTemplates[i];
        if (directionTemplate && directionTemplate->supportsWriting())
        {
            iff.insertForm(TAG_DIR);
            iff.insertChunk(TAG_INFO);
            iff.insertChunkData<uint8_t>(static_cast<uint8_t>(i));
            iff.exitChunk();
            directionTemplate->write(iff);
            iff.exitForm();
        }
    }
    iff.exitForm();
    iff.exitForm();
}

bool DirectionSkeletalAnimationTemplate::isInstalled() { return s_installed; }

SkeletalAnimationTemplate *DirectionSkeletalAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new DirectionSkeletalAnimationTemplate(name, iff);
}

DirectionSkeletalAnimationTemplate::DirectionSkeletalAnimationTemplate()
    : SkeletalAnimationTemplate(CrcLowerString::getEmpty()), m_directionTemplates(DIRECTION_COUNT, nullptr), m_supportedLocomotionDirections(0)
{
}

DirectionSkeletalAnimationTemplate::DirectionSkeletalAnimationTemplate(const CrcString &name, Iff &iff)
    : SkeletalAnimationTemplate(name), m_directionTemplates(DIRECTION_COUNT, nullptr), m_supportedLocomotionDirections(0)
{
    SkelIff::enterForm(iff, TAG_DRAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("unknown or unsupported DirectionSkeletalAnimationTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);
}

void DirectionSkeletalAnimationTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    int count = static_cast<int>(iff.read_uint8());
    SkelIff::exitChunk(iff);

    for (; count > 0; --count)
    {
        SkelIff::enterForm(iff, TAG_DIR);
        SkelIff::enterChunk(iff, TAG_INFO);
        const int encodedDirection = static_cast<int>(iff.read_uint8());
        SkelIff::exitChunk(iff);
        if (encodedDirection >= DIRECTION_COUNT)
            throw SkeletalAnimationError("DirectionSkeletalAnimationTemplate: encoded direction out of range");
        if (!iff.atEndOfForm())
        {
            const SkeletalAnimationTemplate *const loaded = SkeletalAnimationTemplateList::fetch(iff);
            if (!loaded)
                Log::write("WARNING: failed to load animation template for direction %d", encodedDirection);     // WarningStrictFatal
            m_directionTemplates[static_cast<size_t>(encodedDirection)] = loaded;
        }
        SkelIff::exitForm(iff);
    }
    SkelIff::exitForm(iff);
    calculateSupportedLocomotionDirections();
}

DirectionSkeletalAnimationTemplate::~DirectionSkeletalAnimationTemplate()
{
    for (size_t i = 0; i < m_directionTemplates.size(); ++i)
        if (m_directionTemplates[i])
            m_directionTemplates[i]->release();
}

SkeletalAnimation *DirectionSkeletalAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    DirectionSkeletalAnimation *const animation = new DirectionSkeletalAnimation(*this, animationEnvironment, transformNameMap);
    animation->fetch();
    return animation;
}

const SkeletalAnimationTemplate *DirectionSkeletalAnimationTemplate::fetchDirectionalAnimationTemplate(int encodedDirection) const
{
    return AnimationVariants::fetchTemplate(m_directionTemplates[static_cast<size_t>(encodedDirection)]);
}

void DirectionSkeletalAnimationTemplate::setDirectionalAnimationTemplate(Magnitude xMagnitude, Magnitude zMagnitude, const SkeletalAnimationTemplate *animationTemplate)
{
    const size_t index = static_cast<size_t>(encodeDirectionInInt(xMagnitude, zMagnitude));
    if (animationTemplate)
        animationTemplate->fetch();
    if (m_directionTemplates[index])
        m_directionTemplates[index]->release();
    m_directionTemplates[index] = animationTemplate;
    calculateSupportedLocomotionDirections();
}

void DirectionSkeletalAnimationTemplate::calculateSupportedLocomotionDirections()
{
    m_supportedLocomotionDirections = 0;
    for (size_t i = 0; i < m_directionTemplates.size(); ++i)
        m_supportedLocomotionDirections |= kSupportedDirectionBits[i];
}

void DirectionSkeletalAnimationTemplate::getClosestAvailableEncodedDirections(float targetYaw, int &index1, int &index2, float &blendFactor) const
{
    // clamp to [minYaw, maxYaw] (a NaN yaw is left as it is)
    if (targetYaw < kMinYaw)
        targetYaw = kMinYaw;
    else if (targetYaw > kMaxYaw)
        targetYaw = kMaxYaw;

    float closestDeltaYaw = std::numeric_limits<float>::max();
    int closestEncodedDirection = 0;
    int closestEntryIndex = 0;
    // x87 (precision control 53): |target - yaw| stays unrounded for the comparison; only the accepted delta is stored
    for (int i = 0; i < 7; ++i)
    {
        const double deltaYaw = absoluteValue(static_cast<double>(targetYaw) - static_cast<double>(kThetaEntries[i].yaw));
        if (deltaYaw < static_cast<double>(closestDeltaYaw) && m_directionTemplates[static_cast<size_t>(kThetaEntries[i].encodedDirection)] != nullptr)
        {
            closestDeltaYaw = static_cast<float>(deltaYaw);
            closestEncodedDirection = kThetaEntries[i].encodedDirection;
            closestEntryIndex = i;
        }
    }

    int secondEntryIndex = -1;
    if (!(kThetaEntries[closestEntryIndex].yaw > targetYaw))      // below, equal or unordered -> upper side
    {
        // second blend partner on the upper side
        for (int i = closestEntryIndex + 1; i < 7; ++i)
            if (m_directionTemplates[static_cast<size_t>(kThetaEntries[i].encodedDirection)] != nullptr)
            {
                secondEntryIndex = i;
                break;
            }
    }
    else
    {
        // on the lower side
        for (int i = closestEntryIndex - 1; i >= 0; --i)
            if (m_directionTemplates[static_cast<size_t>(kThetaEntries[i].encodedDirection)] != nullptr)
            {
                secondEntryIndex = i;
                break;
            }
    }

    if (secondEntryIndex < 0)
    {
        blendFactor = 0.0f;
        index1 = closestEncodedDirection;
        index2 = closestEncodedDirection;
        return;
    }

    // the second delta and the denominator stay unrounded on the x87 stack; divide when the denominator is positive (or NaN)
    const double secondDeltaYaw = absoluteValue(static_cast<double>(targetYaw) - static_cast<double>(kThetaEntries[secondEntryIndex].yaw));
    const double denominator = secondDeltaYaw + static_cast<double>(closestDeltaYaw);
    blendFactor = (denominator > 0.0 || std::isnan(denominator)) ? static_cast<float>(static_cast<double>(closestDeltaYaw) / denominator) : 0.0f;
    index1 = closestEncodedDirection;
    index2 = kThetaEntries[secondEntryIndex].encodedDirection;
}
