// TimeScaleSkeletalAnimationTemplate.cpp -- see TimeScaleSkeletalAnimationTemplate.h for the class description.
#include "TimeScaleSkeletalAnimationTemplate.h"
#include "AnimationVariantsCommon.h"
#include "TimeScaleSkeletalAnimation.h"
#include "ExitChain.h"
#include "IffWriter.h"
#include <cmath>

namespace
{
    SkeletalAnimationTemplateUiFactory *s_uiFactory = nullptr;
    const Tag TAG_TSCL = TAG(T, S, C, L);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);
    bool s_installed = false;
}

// the original's XML element registration "timeScaleAnimation" is left out
void TimeScaleSkeletalAnimationTemplate::install()
{
    if (s_installed)
        throw SkeletalAnimationError("TimeScaleSkeletalAnimationTemplate already installed");
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_TSCL, create))
        throw SkeletalAnimationError("failed to register time scale animation template's create function.");
    s_installed = true;
    ExitChain::add(TimeScaleSkeletalAnimationTemplate::remove, "TimeScaleSkeletalAnimationTemplate");
}

void TimeScaleSkeletalAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_TSCL);
    s_installed = false;
    delete s_uiFactory;      // the registered ui factory goes with the template type
    s_uiFactory = nullptr;
}

// unlike the other seven types, this one only stores the pointer: a factory it replaces is not deleted; the ExitChain remove
// deletes the last one
void TimeScaleSkeletalAnimationTemplate::setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory)
{
    s_uiFactory = uiFactory;
}

// true when the child supports writing
bool TimeScaleSkeletalAnimationTemplate::supportsWriting() const { return m_childTemplate && m_childTemplate->supportsWriting(); }

const SkeletalAnimationTemplateUiFactory *TimeScaleSkeletalAnimationTemplate::getConstUiFactory() const { return s_uiFactory; }

// forwards to the child
void TimeScaleSkeletalAnimationTemplate::garbageCollect() const
{
    if (m_childTemplate)
        m_childTemplate->garbageCollect();
}

// FORM TSCL { FORM 0000 { INFO { float frameRateMultiplier }, <child template> } }
// (the original calls the child's write without a null or supportsWriting check: it cannot be reached through supportsWriting() above, so a null child is skipped here)
void TimeScaleSkeletalAnimationTemplate::write(IffWriter &iff) const
{
    iff.insertForm(TAG_TSCL);
    iff.insertForm(TAG_0000);
    iff.insertChunk(TAG_INFO);
    iff.insertChunkData(m_frameRateMultiplier);
    iff.exitChunk();
    if (m_childTemplate)
        m_childTemplate->write(iff);
    iff.exitForm();
    iff.exitForm();
}

bool TimeScaleSkeletalAnimationTemplate::isInstalled() { return s_installed; }

SkeletalAnimationTemplate *TimeScaleSkeletalAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new TimeScaleSkeletalAnimationTemplate(name, iff);
}

TimeScaleSkeletalAnimationTemplate::TimeScaleSkeletalAnimationTemplate()
    : SkeletalAnimationTemplate(CrcLowerString::getEmpty()), m_frameRateMultiplier(1.0f), m_inverseFrameRateMultiplier(1.0f), m_childTemplate(nullptr)
{
}

TimeScaleSkeletalAnimationTemplate::TimeScaleSkeletalAnimationTemplate(const CrcString &name, Iff &iff)
    : SkeletalAnimationTemplate(name), m_frameRateMultiplier(1.0f), m_inverseFrameRateMultiplier(1.0f), m_childTemplate(nullptr)
{
    SkelIff::enterForm(iff, TAG_TSCL);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("unknown or unsupported TimeScaleSkeletalAnimationTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);
}

void TimeScaleSkeletalAnimationTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    setFrameRateMultiplier(iff.read_float());
    SkelIff::exitChunk(iff);
    m_childTemplate = SkeletalAnimationTemplateList::fetch(iff);
    SkelIff::exitForm(iff);
}

TimeScaleSkeletalAnimationTemplate::~TimeScaleSkeletalAnimationTemplate()
{
    AnimationVariants::releaseTemplate(m_childTemplate);
}

// null when there is no child template or the child cannot make an animation
SkeletalAnimation *TimeScaleSkeletalAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    if (!m_childTemplate)
        return nullptr;
    SkeletalAnimation *const child = m_childTemplate->fetchSkeletalAnimation(animationEnvironment, transformNameMap);
    if (!child)
        return nullptr;
    TimeScaleSkeletalAnimation *const animation = new TimeScaleSkeletalAnimation(this, child);
    animation->fetch();
    child->release();
    return animation;
}

// the original accepts NaN as well (`isnan || !(x <= 0)`), rejecting zero and negative values
void TimeScaleSkeletalAnimationTemplate::setFrameRateMultiplier(float frameRateMultiplier)
{
    if (std::isnan(frameRateMultiplier) || frameRateMultiplier > 0.0f)
    {
        m_frameRateMultiplier = frameRateMultiplier;
        m_inverseFrameRateMultiplier = 1.0f / frameRateMultiplier;
    }
}

void TimeScaleSkeletalAnimationTemplate::setChildTemplate(const SkeletalAnimationTemplate *childTemplate)
{
    if (childTemplate)
        childTemplate->fetch();
    if (m_childTemplate)
        m_childTemplate->release();
    m_childTemplate = childTemplate;
}
