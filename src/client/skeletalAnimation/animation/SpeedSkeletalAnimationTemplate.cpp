// SpeedSkeletalAnimationTemplate.cpp -- see SpeedSkeletalAnimationTemplate.h.
#include "SpeedSkeletalAnimationTemplate.h"
#include "SpeedSkeletalAnimation.h"
#include "ExitChain.h"
#include "IffWriter.h"
#include "Log.h"
#include <algorithm>

namespace
{
    SkeletalAnimationTemplateUiFactory *s_uiFactory = nullptr;
    const Tag TAG_SPAT = TAG(S, P, A, T);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);
    bool s_installed = false;
}

// without the XML element registration "speedAnimation" ->
void SpeedSkeletalAnimationTemplate::install()
{
    if (s_installed)
        throw SkeletalAnimationError("SpeedSkeletalAnimationTemplate already installed");
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_SPAT, create))
        throw SkeletalAnimationError("failed to register speed animation template's create function.");
    s_installed = true;
    ExitChain::add(SpeedSkeletalAnimationTemplate::remove, "SpeedSkeletalAnimationTemplate");
}

void SpeedSkeletalAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_SPAT);
    s_installed = false;
    delete s_uiFactory;      // the registered ui factory goes with the template type
    s_uiFactory = nullptr;
}

void SpeedSkeletalAnimationTemplate::setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory)
{
    if (s_uiFactory == uiFactory)
        return;
    delete s_uiFactory;
    s_uiFactory = uiFactory;
}

bool SpeedSkeletalAnimationTemplate::supportsWriting() const { return true; }

const SkeletalAnimationTemplateUiFactory *SpeedSkeletalAnimationTemplate::getConstUiFactory() const { return s_uiFactory; }

// forwards to every speed choice template
void SpeedSkeletalAnimationTemplate::garbageCollect() const
{
    for (size_t i = 0; i < m_speedChoiceTemplates.size(); ++i)
        if (m_speedChoiceTemplates[i])
            m_speedChoiceTemplates[i]->garbageCollect();
}

// how many speed choices are written (non null and supporting writing)
int SpeedSkeletalAnimationTemplate::countWritableSpeedChoices() const
{
    int count = 0;
    for (size_t i = 0; i < m_speedChoiceTemplates.size(); ++i)
        if (m_speedChoiceTemplates[i] && m_speedChoiceTemplates[i]->supportsWriting())
            ++count;
    return count;
}

// FORM SPAT { FORM 0000 { INFO { uint8 writableChoiceCount }  count x <template> } }
void SpeedSkeletalAnimationTemplate::write(IffWriter &iff) const
{
    iff.insertForm(TAG_SPAT);
    iff.insertForm(TAG_0000);
    iff.insertChunk(TAG_INFO);
    iff.insertChunkData<uint8_t>(static_cast<uint8_t>(countWritableSpeedChoices()));
    iff.exitChunk();
    for (size_t i = 0; i < m_speedChoiceTemplates.size(); ++i)
        if (m_speedChoiceTemplates[i] && m_speedChoiceTemplates[i]->supportsWriting())
            m_speedChoiceTemplates[i]->write(iff);
    iff.exitForm();
    iff.exitForm();
}

bool SpeedSkeletalAnimationTemplate::isInstalled() { return s_installed; }

SkeletalAnimationTemplate *SpeedSkeletalAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new SpeedSkeletalAnimationTemplate(name, iff);
}

SpeedSkeletalAnimationTemplate::SpeedSkeletalAnimationTemplate() : SkeletalAnimationTemplate(CrcLowerString::getEmpty()) {}

SpeedSkeletalAnimationTemplate::SpeedSkeletalAnimationTemplate(const CrcString &name, Iff &iff) : SkeletalAnimationTemplate(name)
{
    SkelIff::enterForm(iff, TAG_SPAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("unknown or unsupported SpeedSkeletalAnimationTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);
}

void SpeedSkeletalAnimationTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    const int count = static_cast<int>(iff.read_int8());
    SkelIff::exitChunk(iff);
    if (count > 0)
        m_speedChoiceTemplates.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
        m_speedChoiceTemplates.push_back(SkeletalAnimationTemplateList::fetch(iff));
    SkelIff::exitForm(iff);
}

SpeedSkeletalAnimationTemplate::~SpeedSkeletalAnimationTemplate()
{
    for (size_t i = 0; i < m_speedChoiceTemplates.size(); ++i)
        m_speedChoiceTemplates[i]->release();
}

SkeletalAnimation *SpeedSkeletalAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    SpeedSkeletalAnimation *const animation = new SpeedSkeletalAnimation(*this, animationEnvironment, transformNameMap);
    animation->fetch();
    return animation;
}

int SpeedSkeletalAnimationTemplate::getSpeedChoiceCount() const { return static_cast<int>(m_speedChoiceTemplates.size()); }

const SkeletalAnimationTemplate *SpeedSkeletalAnimationTemplate::fetchSpeedChoiceAnimationTemplate(int index) const
{
    const SkeletalAnimationTemplate *const speedChoice = m_speedChoiceTemplates[static_cast<size_t>(index)];
    if (speedChoice)
        speedChoice->fetch();
    return speedChoice;
}

void SpeedSkeletalAnimationTemplate::addSpeedChoiceAnimationTemplate(const SkeletalAnimationTemplate *speedChoiceTemplate)
{
    if (!speedChoiceTemplate)
        return;
    if (std::find(m_speedChoiceTemplates.begin(), m_speedChoiceTemplates.end(), speedChoiceTemplate) != m_speedChoiceTemplates.end())
    {
        Log::write("WARNING: tried to add skeletal animation template to speed animation template more than once, ignoring.");
        return;
    }
    speedChoiceTemplate->fetch();
    m_speedChoiceTemplates.push_back(speedChoiceTemplate);
}

void SpeedSkeletalAnimationTemplate::removeSpeedChoiceAnimationTemplate(const SkeletalAnimationTemplate *speedChoiceTemplate)
{
    std::vector<const SkeletalAnimationTemplate *>::iterator found = std::find(m_speedChoiceTemplates.begin(), m_speedChoiceTemplates.end(), speedChoiceTemplate);
    if (found == m_speedChoiceTemplates.end())
    {
        Log::write("WARNING: tried to delete skeletal animation template from speed animation template but it was not found.");
        return;
    }
    if (*found)
        (*found)->release();
    m_speedChoiceTemplates.erase(found);
}
