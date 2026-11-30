// YawSkeletalAnimationTemplate.cpp -- see YawSkeletalAnimationTemplate.h.
#include "YawSkeletalAnimationTemplate.h"
#include "AnimationVariantsCommon.h"
#include "YawSkeletalAnimation.h"
#include "ExitChain.h"
#include "IffWriter.h"

namespace
{
    SkeletalAnimationTemplateUiFactory *s_uiFactory = nullptr;
    const Tag TAG_YWAT = TAG(Y, W, A, T);
    const Tag TAG_YNEG = TAG(Y, N, E, G);
    const Tag TAG_YPOS = TAG(Y, P, O, S);
    const Tag TAG_NONE = TAG(N, O, N, E);
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void YawSkeletalAnimationTemplate::install()
{
    if (s_installed)
        throw SkeletalAnimationError("YawSkeletalAnimationTemplate already installed");
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_YWAT, create))
        throw SkeletalAnimationError("failed to register yaw animation template's create function.");
    s_installed = true;
    ExitChain::add(YawSkeletalAnimationTemplate::remove, "YawSkeletalAnimationTemplate");
}

// ExitChain
void YawSkeletalAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_YWAT);
    s_installed = false;
    delete s_uiFactory;      // the registered ui factory goes with the template type
    s_uiFactory = nullptr;
}

void YawSkeletalAnimationTemplate::setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory)
{
    if (s_uiFactory == uiFactory)
        return;
    delete s_uiFactory;
    s_uiFactory = uiFactory;
}

bool YawSkeletalAnimationTemplate::isInstalled() { return s_installed; }

SkeletalAnimationTemplate *YawSkeletalAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new YawSkeletalAnimationTemplate(name, iff);
}

YawSkeletalAnimationTemplate::YawSkeletalAnimationTemplate()
    : SkeletalAnimationTemplate(CrcLowerString::getEmpty()), m_yawLeftAnimationTemplate(nullptr), m_yawRightAnimationTemplate(nullptr), m_noYawAnimationTemplate(nullptr)
{
}

YawSkeletalAnimationTemplate::YawSkeletalAnimationTemplate(const CrcString &name, Iff &iff)
    : SkeletalAnimationTemplate(name), m_yawLeftAnimationTemplate(nullptr), m_yawRightAnimationTemplate(nullptr), m_noYawAnimationTemplate(nullptr)
{
    SkelIff::enterForm(iff, TAG_YWAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        // the 2005 release build skips the unknown version silently (the Fatal is a debug-only check); the reconstruction fails loudly like the KFAT/CKAT loaders
        throw SkeletalAnimationError("unknown or unsupported YawSkeletalAnimationTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);
}

void YawSkeletalAnimationTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    if (SkelIff::enterOptionalForm(iff, TAG_YNEG))
    {
        m_yawLeftAnimationTemplate = SkeletalAnimationTemplateList::fetch(iff);
        SkelIff::exitForm(iff);
    }
    if (SkelIff::enterOptionalForm(iff, TAG_YPOS))
    {
        m_yawRightAnimationTemplate = SkeletalAnimationTemplateList::fetch(iff);
        SkelIff::exitForm(iff);
    }
    if (SkelIff::enterOptionalForm(iff, TAG_NONE))
    {
        m_noYawAnimationTemplate = SkeletalAnimationTemplateList::fetch(iff);
        SkelIff::exitForm(iff);
    }
    SkelIff::exitForm(iff);
}

YawSkeletalAnimationTemplate::~YawSkeletalAnimationTemplate()
{
    AnimationVariants::releaseTemplate(m_yawLeftAnimationTemplate);
    AnimationVariants::releaseTemplate(m_yawRightAnimationTemplate);
    AnimationVariants::releaseTemplate(m_noYawAnimationTemplate);
}

SkeletalAnimation *YawSkeletalAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    YawSkeletalAnimation *const animation = new YawSkeletalAnimation(*this, animationEnvironment, transformNameMap);
    animation->fetch();
    return animation;
}

// forwards to the three children (left, right, none)
void YawSkeletalAnimationTemplate::garbageCollect() const
{
    if (m_yawLeftAnimationTemplate)
        m_yawLeftAnimationTemplate->garbageCollect();
    if (m_yawRightAnimationTemplate)
        m_yawRightAnimationTemplate->garbageCollect();
    if (m_noYawAnimationTemplate)
        m_noYawAnimationTemplate->garbageCollect();
}

bool YawSkeletalAnimationTemplate::supportsWriting() const { return true; }

const SkeletalAnimationTemplateUiFactory *YawSkeletalAnimationTemplate::getConstUiFactory() const { return s_uiFactory; }

// FORM YWAT { FORM 0000 { [FORM YNEG { <left> }] [FORM YPOS { <right> }] [FORM NONE { <none> }] } }; a child is written only when it supports writing
void YawSkeletalAnimationTemplate::write(IffWriter &iff) const
{
    iff.insertForm(TAG_YWAT);
    iff.insertForm(TAG_0000);
    if (m_yawLeftAnimationTemplate && m_yawLeftAnimationTemplate->supportsWriting())
    {
        iff.insertForm(TAG_YNEG);
        m_yawLeftAnimationTemplate->write(iff);
        iff.exitForm();
    }
    if (m_yawRightAnimationTemplate && m_yawRightAnimationTemplate->supportsWriting())
    {
        iff.insertForm(TAG_YPOS);
        m_yawRightAnimationTemplate->write(iff);
        iff.exitForm();
    }
    if (m_noYawAnimationTemplate && m_noYawAnimationTemplate->supportsWriting())
    {
        iff.insertForm(TAG_NONE);
        m_noYawAnimationTemplate->write(iff);
        iff.exitForm();
    }
    iff.exitForm();
    iff.exitForm();
}

const SkeletalAnimationTemplate *YawSkeletalAnimationTemplate::fetchYawLeftAnimationTemplate() const { return AnimationVariants::fetchTemplate(m_yawLeftAnimationTemplate); }
const SkeletalAnimationTemplate *YawSkeletalAnimationTemplate::fetchYawRightAnimationTemplate() const { return AnimationVariants::fetchTemplate(m_yawRightAnimationTemplate); }
const SkeletalAnimationTemplate *YawSkeletalAnimationTemplate::fetchNoYawAnimationTemplate() const { return AnimationVariants::fetchTemplate(m_noYawAnimationTemplate); }

void YawSkeletalAnimationTemplate::setYawLeftAnimationTemplate(const SkeletalAnimationTemplate *animationTemplate) { AnimationVariants::replaceTemplate(m_yawLeftAnimationTemplate, animationTemplate); }
void YawSkeletalAnimationTemplate::setYawRightAnimationTemplate(const SkeletalAnimationTemplate *animationTemplate) { AnimationVariants::replaceTemplate(m_yawRightAnimationTemplate, animationTemplate); }
void YawSkeletalAnimationTemplate::setNoYawAnimationTemplate(const SkeletalAnimationTemplate *animationTemplate) { AnimationVariants::replaceTemplate(m_noYawAnimationTemplate, animationTemplate); }
