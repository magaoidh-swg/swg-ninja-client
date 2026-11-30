// ActionGeneratorSkeletalAnimationTemplate.cpp -- see ActionGeneratorSkeletalAnimationTemplate.h.
#include "ActionGeneratorSkeletalAnimationTemplate.h"
#include "ActionGeneratorSkeletalAnimation.h"
#include "AnimationVariantsCommon.h"
#include "ExitChain.h"
#include "IffWriter.h"
#include "Random.h"
#include "SkeletalAnimationConfig.h"
#include <cstring>

namespace
{
    SkeletalAnimationTemplateUiFactory *s_uiFactory = nullptr;
    const Tag TAG_AGAT = TAG(A, G, A, T);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_ACTN = TAG(A, C, T, N);
    const Tag TAG_LOOP = TAG(L, O, O, P);
    bool s_installed = false;
}

// without the XML element registration "actionGeneratorAnimation" ->: XML is out of scope
void ActionGeneratorSkeletalAnimationTemplate::install()
{
    if (s_installed)
        throw SkeletalAnimationError("ActionGeneratorSkeletalAnimationTemplate already installed");
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_AGAT, create))
        throw SkeletalAnimationError("registerCreateFunction failed.");
    s_installed = true;
    ExitChain::add(ActionGeneratorSkeletalAnimationTemplate::remove, "ActionGeneratorSkeletalAnimationTemplate");
}

void ActionGeneratorSkeletalAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_AGAT);
    s_installed = false;
    delete s_uiFactory;      // the registered ui factory goes with the template type
    s_uiFactory = nullptr;
}

void ActionGeneratorSkeletalAnimationTemplate::setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory)
{
    if (s_uiFactory == uiFactory)
        return;
    delete s_uiFactory;
    s_uiFactory = uiFactory;
}

bool ActionGeneratorSkeletalAnimationTemplate::supportsWriting() const { return true; }

const SkeletalAnimationTemplateUiFactory *ActionGeneratorSkeletalAnimationTemplate::getConstUiFactory() const { return s_uiFactory; }

// forwards to the looping (idle) template
void ActionGeneratorSkeletalAnimationTemplate::garbageCollect() const
{
    if (m_loopingAnimationTemplate)
        m_loopingAnimationTemplate->garbageCollect();
}

// FORM AGAT { FORM 0000 { INFO { float minTime; float maxTime }  [ACTN { int16 count; count x { string actionName; float relativeWeight } }]
//                                      [FORM LOOP { <looping template> }] } }
void ActionGeneratorSkeletalAnimationTemplate::write(IffWriter &iff) const
{
    iff.insertForm(TAG_AGAT);
    iff.insertForm(TAG_0000);

    iff.insertChunk(TAG_INFO);
    iff.insertChunkData(m_minActionElapsedTime);
    iff.insertChunkData(m_maxActionElapsedTime);
    iff.exitChunk();

    if (!m_actionDataVector.empty())
    {
        iff.insertChunk(TAG_ACTN);
        iff.insertChunkData<int16_t>(static_cast<int16_t>(m_actionDataVector.size()));
        for (size_t i = 0; i < m_actionDataVector.size(); ++i)
        {
            const ActionData *const data = m_actionDataVector[i];
            iff.insertChunkString(data->m_actionName.getString());
            iff.insertChunkData(data->m_relativeWeight);
        }
        iff.exitChunk();
    }

    if (m_loopingAnimationTemplate && m_loopingAnimationTemplate->supportsWriting())
    {
        iff.insertForm(TAG_LOOP);
        m_loopingAnimationTemplate->write(iff);
        iff.exitForm();
    }

    iff.exitForm();
    iff.exitForm();
}

bool ActionGeneratorSkeletalAnimationTemplate::isInstalled() { return s_installed; }
bool ActionGeneratorSkeletalAnimationTemplate::shouldLogInfo() { return SkeletalAnimationConfig::getLogActionGeneratorInfo(); }

SkeletalAnimationTemplate *ActionGeneratorSkeletalAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new ActionGeneratorSkeletalAnimationTemplate(name, iff);
}

ActionGeneratorSkeletalAnimationTemplate::ActionGeneratorSkeletalAnimationTemplate()
    : SkeletalAnimationTemplate(CrcLowerString::getEmpty()), m_minActionElapsedTime(5.0f), m_maxActionElapsedTime(20.0f), m_loopingAnimationTemplate(nullptr)
{
}

ActionGeneratorSkeletalAnimationTemplate::ActionGeneratorSkeletalAnimationTemplate(const CrcString &name, Iff &iff)
    : SkeletalAnimationTemplate(name), m_minActionElapsedTime(5.0f), m_maxActionElapsedTime(20.0f), m_loopingAnimationTemplate(nullptr)
{
    SkelIff::enterForm(iff, TAG_AGAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("ActionGeneratorSkeletalAnimationTemplate version [" + SkelIff::describe(version) + "] unsupported.");
    SkelIff::exitForm(iff);
    computePercentileData();
}

ActionGeneratorSkeletalAnimationTemplate::~ActionGeneratorSkeletalAnimationTemplate()
{
    AnimationVariants::releaseTemplate(m_loopingAnimationTemplate);
    for (size_t i = 0; i < m_actionDataVector.size(); ++i)
        delete m_actionDataVector[i];
}

void ActionGeneratorSkeletalAnimationTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);

    SkelIff::enterChunk(iff, TAG_INFO);
    m_minActionElapsedTime = iff.read_float();
    m_maxActionElapsedTime = iff.read_float();
    SkelIff::exitChunk(iff);

    if (SkelIff::enterOptionalChunk(iff, TAG_ACTN))
    {
        const int actionCount = static_cast<int>(iff.read_int16());
        if (actionCount > 0)
            m_actionDataVector.reserve(static_cast<size_t>(actionCount));
        for (int i = 0; i < actionCount; ++i)
        {
            const std::string name = SkelIff::readString(iff);
            const float relativeWeight = iff.read_float();
            const CrcLowerString lowerName(name.c_str());
            m_actionDataVector.push_back(new ActionData(lowerName, relativeWeight));
        }
        SkelIff::exitChunk(iff);
    }

    if (SkelIff::enterOptionalForm(iff, TAG_LOOP))
    {
        m_loopingAnimationTemplate = SkeletalAnimationTemplateList::fetch(iff);
        SkelIff::exitForm(iff);
    }
    SkelIff::exitForm(iff);
}

SkeletalAnimation *ActionGeneratorSkeletalAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    ActionGeneratorSkeletalAnimation *const animation = new ActionGeneratorSkeletalAnimation(*this, animationEnvironment, transformNameMap);
    animation->fetch();
    return animation;
}

// Random::randomReal(min, max) evaluated on the x87 stack: (max - min) * random * 2^-31 + min
float ActionGeneratorSkeletalAnimationTemplate::getElapsedTimeUntilNextAction() const
{
    const double minimum = static_cast<double>(m_minActionElapsedTime);
    const double range = static_cast<double>(m_maxActionElapsedTime) - minimum;
    const double roll = static_cast<double>(Random::random());
    return static_cast<float>(range * roll * static_cast<double>(4.656612873077393e-10f) + minimum);
}

// a percentile roll 0..100 (random * 100/2^31, stored as float) against the cumulative percentile of each action
const CrcLowerString &ActionGeneratorSkeletalAnimationTemplate::randomSelectActionName() const
{
    if (m_actionDataVector.empty())
        return CrcLowerString::getEmpty();
    const float percentileRoll = static_cast<float>(static_cast<double>(Random::random()) * static_cast<double>(4.6566128730773926e-08f));
    for (size_t i = 0; i < m_actionDataVector.size(); ++i)
        if (!(m_actionDataVector[i]->m_maxPercentileRoll < percentileRoll))     // fcomp: `maxPercentileRoll < roll` skips the entry
            return m_actionDataVector[i]->m_actionName;
    return CrcLowerString::getEmpty();
}

const SkeletalAnimationTemplate *ActionGeneratorSkeletalAnimationTemplate::fetchLoopingAnimationTemplate() const
{
    return AnimationVariants::fetchTemplate(m_loopingAnimationTemplate);
}

// note the original fetches before it releases, so re-setting the same template is safe
void ActionGeneratorSkeletalAnimationTemplate::setLoopingSkeletalAnimationTemplate(const SkeletalAnimationTemplate *loopingTemplate)
{
    if (loopingTemplate)
        loopingTemplate->fetch();
    if (m_loopingAnimationTemplate)
        m_loopingAnimationTemplate->release();
    m_loopingAnimationTemplate = loopingTemplate;
}

const CrcLowerString &ActionGeneratorSkeletalAnimationTemplate::getActionName(int index) const
{
    return m_actionDataVector[static_cast<size_t>(index)]->m_actionName;
}

// first entry whose name equals (CRC and string) the argument
ActionGeneratorSkeletalAnimationTemplate::ActionData *ActionGeneratorSkeletalAnimationTemplate::findActionData(const CrcString &actionName) const
{
    for (size_t i = 0; i < m_actionDataVector.size(); ++i)
        if (m_actionDataVector[i]->m_actionName == actionName)
            return m_actionDataVector[i];
    return nullptr;
}

void ActionGeneratorSkeletalAnimationTemplate::addNewAction(const CrcString &actionName, float relativeWeight)
{
    if (findActionData(actionName))
        return;
    m_actionDataVector.push_back(new ActionData(actionName, relativeWeight));
    computePercentileData();
}

void ActionGeneratorSkeletalAnimationTemplate::removeAction(const CrcString &actionName)
{
    ActionData *const data = findActionData(actionName);
    if (!data)
        return;
    for (size_t i = 0; i < m_actionDataVector.size(); ++i)
        if (m_actionDataVector[i] == data)
        {
            m_actionDataVector.erase(m_actionDataVector.begin() + static_cast<std::ptrdiff_t>(i));
            delete data;
            computePercentileData();
            return;
        }
}

float ActionGeneratorSkeletalAnimationTemplate::getRelativeWeight(const CrcString &actionName) const
{
    const ActionData *const data = findActionData(actionName);
    return data ? data->m_relativeWeight : 0.0f;
}

void ActionGeneratorSkeletalAnimationTemplate::setRelativeWeight(const CrcString &actionName, float relativeWeight)
{
    ActionData *const data = findActionData(actionName);
    if (data)
    {
        data->m_relativeWeight = relativeWeight;
        computePercentileData();
    }
}

// an empty replacement name is ignored
void ActionGeneratorSkeletalAnimationTemplate::changeActionName(const CrcString &oldActionName, const CrcString &newActionName)
{
    ActionData *const data = findActionData(oldActionName);
    if (data)
    {
        const char *const text = newActionName.getString();
        if (text && std::strlen(text) != 0)
            static_cast<PersistentCrcString &>(data->m_actionName) = newActionName;
    }
}

// cumulative weights scaled so that the last entry reaches 100
void ActionGeneratorSkeletalAnimationTemplate::computePercentileData()
{
    // x87 (precision control 53): the total, the multiplier and the running sum never leave the register stack; only the product is stored
    double total = 0.0;
    for (size_t i = 0; i < m_actionDataVector.size(); ++i)
        total = total + static_cast<double>(m_actionDataVector[i]->m_relativeWeight);
    const double multiplier = !(total > 0.0) ? 100.0 : 100.0 / total;       // `test ah,0x41; jne`: below, equal or unordered -> 100
    double accumulated = 0.0;
    for (size_t i = 0; i < m_actionDataVector.size(); ++i)
    {
        accumulated = accumulated + static_cast<double>(m_actionDataVector[i]->m_relativeWeight);
        m_actionDataVector[i]->m_maxPercentileRoll = static_cast<float>(multiplier * accumulated);
    }
}
