// PriorityBlendAnimationTemplate.cpp -- see PriorityBlendAnimationTemplate.h.
#include "PriorityBlendAnimationTemplate.h"
#include "PriorityBlendAnimation.h"
#include "ExitChain.h"
#include "IffWriter.h"

namespace
{
    SkeletalAnimationTemplateUiFactory *s_uiFactory = nullptr;
    const Tag TAG_PBAT = TAG(P, B, A, T);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_COMP = TAG(C, O, M, P);
    bool s_installed = false;
}

// without the XML element registration "priorityBlendAnimation" -> and the pool
void PriorityBlendAnimationTemplate::install()
{
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_PBAT, create))
        throw SkeletalAnimationError("Failed to register required SkeletalAnimationTemplate creator for PriorityBlendAnimationTemplate.");
    s_installed = true;
    ExitChain::add(PriorityBlendAnimationTemplate::remove, "PriorityBlendAnimationTemplate");
}

void PriorityBlendAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_PBAT);
    s_installed = false;
    delete s_uiFactory;      // the registered ui factory goes with the template type
    s_uiFactory = nullptr;
}

void PriorityBlendAnimationTemplate::setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory)
{
    if (s_uiFactory == uiFactory)
        return;
    delete s_uiFactory;
    s_uiFactory = uiFactory;
}

bool PriorityBlendAnimationTemplate::supportsWriting() const { return true; }

const SkeletalAnimationTemplateUiFactory *PriorityBlendAnimationTemplate::getConstUiFactory() const { return s_uiFactory; }

// FORM PBAT { FORM 0000 { INFO { int8 primaryAnimationIndex }  FORM COMP { [<component 0>] }  FORM COMP { [<component 1>] } } }
// garbageCollect, vtable slot 5, is the base default: this type does not forward to its components
void PriorityBlendAnimationTemplate::write(IffWriter &iff) const
{
    iff.insertForm(TAG_PBAT);
    iff.insertForm(TAG_0000);
    iff.insertChunk(TAG_INFO);
    iff.insertChunkData<int8_t>(static_cast<int8_t>(m_primaryAnimationIndex));
    iff.exitChunk();
    for (int i = 0; i < MAX_COMPONENT_COUNT; ++i)
    {
        iff.insertForm(TAG_COMP);
        if (m_componentTemplates[i] && m_componentTemplates[i]->supportsWriting())
            m_componentTemplates[i]->write(iff);
        iff.exitForm();
    }
    iff.exitForm();
    iff.exitForm();
}

bool PriorityBlendAnimationTemplate::isInstalled() { return s_installed; }

SkeletalAnimationTemplate *PriorityBlendAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new PriorityBlendAnimationTemplate(name, iff);
}

PriorityBlendAnimationTemplate::PriorityBlendAnimationTemplate()
    : SkeletalAnimationTemplate(CrcLowerString::getEmpty()), m_primaryAnimationIndex(-1)
{
    m_componentTemplates[0] = nullptr;
    m_componentTemplates[1] = nullptr;
}

PriorityBlendAnimationTemplate::PriorityBlendAnimationTemplate(const CrcString &name, Iff &iff)
    : SkeletalAnimationTemplate(name), m_primaryAnimationIndex(-1)
{
    m_componentTemplates[0] = nullptr;
    m_componentTemplates[1] = nullptr;
    SkelIff::enterForm(iff, TAG_PBAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("unsupported PriorityBlendAnimationTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);
}

void PriorityBlendAnimationTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    m_primaryAnimationIndex = static_cast<int>(iff.read_uint8());       // the original stores the byte unsigned (movzx)
    SkelIff::exitChunk(iff);

    int componentCount = 0;
    while (!iff.atEndOfForm() && componentCount < MAX_COMPONENT_COUNT)
    {
        SkelIff::enterForm(iff, TAG_COMP);
        m_componentTemplates[componentCount] = iff.atEndOfForm() ? nullptr : SkeletalAnimationTemplateList::fetch(iff);
        SkelIff::exitForm(iff);
        ++componentCount;
    }
    SkelIff::exitForm(iff);
}

PriorityBlendAnimationTemplate::~PriorityBlendAnimationTemplate()
{
    for (int i = 0; i < MAX_COMPONENT_COUNT; ++i)
        AnimationVariants::releaseTemplate(m_componentTemplates[i]);
}

SkeletalAnimation *PriorityBlendAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    SkeletalAnimation *const animation0 = m_componentTemplates[0] ? m_componentTemplates[0]->fetchSkeletalAnimation(animationEnvironment, transformNameMap) : nullptr;
    SkeletalAnimation *const animation1 = m_componentTemplates[1] ? m_componentTemplates[1]->fetchSkeletalAnimation(animationEnvironment, transformNameMap) : nullptr;
    PriorityBlendAnimation *const animation = new PriorityBlendAnimation(*this, transformNameMap, animation0, animation1, m_primaryAnimationIndex);
    animation->fetch();
    if (animation0)
        animation0->release();
    if (animation1)
        animation1->release();
    return animation;
}

const SkeletalAnimationTemplate *PriorityBlendAnimationTemplate::fetchComponentAnimationTemplate(int index) const
{
    return AnimationVariants::fetchTemplate(m_componentTemplates[index]);
}

void PriorityBlendAnimationTemplate::setComponentAnimationTemplate(int index, const SkeletalAnimationTemplate *animationTemplate)
{
    if (animationTemplate)
        animationTemplate->fetch();
    if (m_componentTemplates[index])
        m_componentTemplates[index]->release();
    m_componentTemplates[index] = animationTemplate;
}
