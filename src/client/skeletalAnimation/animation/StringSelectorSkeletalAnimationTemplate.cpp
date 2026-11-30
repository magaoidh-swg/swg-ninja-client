// StringSelectorSkeletalAnimationTemplate.cpp -- see StringSelectorSkeletalAnimationTemplate.h.
#include "StringSelectorSkeletalAnimationTemplate.h"
#include "StringSelectorSkeletalAnimation.h"
#include "ExitChain.h"
#include "IffWriter.h"
#include <algorithm>

namespace
{
    SkeletalAnimationTemplateUiFactory *s_uiFactory = nullptr;
    const Tag TAG_SSAT = TAG(S, S, A, T);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_ANMS = TAG(A, N, M, S);
    const Tag TAG_VAL = TAG_STR("VAL ");
    const Tag TAG_DFLT = TAG(D, F, L, T);
    bool s_installed = false;
}

// without the XML element registration "stringSelectorAnimation" -> and the "default" value string, which only the writers read
void StringSelectorSkeletalAnimationTemplate::install()
{
    if (s_installed)
        throw SkeletalAnimationError("StringSelectorSkeletalAnimationTemplate already installed");
    if (!SkeletalAnimationTemplateList::registerCreateFunction(TAG_SSAT, create))
        throw SkeletalAnimationError("failed to register create function.");
    s_installed = true;
    ExitChain::add(StringSelectorSkeletalAnimationTemplate::remove, "StringSelectorSkeletalAnimationTemplate");
}

void StringSelectorSkeletalAnimationTemplate::remove()
{
    if (!s_installed)
        return;
    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_SSAT);
    s_installed = false;
    delete s_uiFactory;      // the registered ui factory goes with the template type
    s_uiFactory = nullptr;
}

void StringSelectorSkeletalAnimationTemplate::setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory)
{
    if (s_uiFactory == uiFactory)
        return;
    delete s_uiFactory;
    s_uiFactory = uiFactory;
}

bool StringSelectorSkeletalAnimationTemplate::supportsWriting() const { return true; }

const SkeletalAnimationTemplateUiFactory *StringSelectorSkeletalAnimationTemplate::getConstUiFactory() const { return s_uiFactory; }

// forwards to every selection template
void StringSelectorSkeletalAnimationTemplate::garbageCollect() const
{
    for (size_t i = 0; i < m_templates.size(); ++i)
        if (m_templates[i])
            m_templates[i]->garbageCollect();
}

// FORM SSAT { FORM 0000 { INFO { string variableName }  FORM ANMS { INFO { int16 count }  count x <template> }
//                                      ['VAL ' { int16 count; count x { string value; int16 templateIndex } }]  [DFLT { int16 templateIndex }] } }
// The templates are numbered by their position in the vector; the value map is walked in its own (CRC) order.  A template the map names but the vector lacks gets index 0
// (the original's map lookup inserts a zero).
void StringSelectorSkeletalAnimationTemplate::write(IffWriter &iff) const
{
    iff.insertForm(TAG_SSAT);
    iff.insertForm(TAG_0000);

    iff.insertChunk(TAG_INFO);
    iff.insertChunkString(m_environmentVariableName.getString());
    iff.exitChunk();

    std::map<const SkeletalAnimationTemplate *, uint16_t> indexOfTemplate;
    int nextIndex = 0;

    iff.insertForm(TAG_ANMS);
    iff.insertChunk(TAG_INFO);
    iff.insertChunkData<int16_t>(static_cast<int16_t>(m_templates.size()));
    iff.exitChunk();
    for (size_t i = 0; i < m_templates.size(); ++i)
    {
        const SkeletalAnimationTemplate *const selectionTemplate = m_templates[i];
        selectionTemplate->write(iff);
        indexOfTemplate[selectionTemplate] = static_cast<uint16_t>(nextIndex);
        ++nextIndex;
    }
    iff.exitForm();

    if (!m_valueMap.empty())
    {
        iff.insertChunk(TAG_VAL);
        iff.insertChunkData<int16_t>(static_cast<int16_t>(m_valueMap.size()));
        for (ValueMap::const_iterator it = m_valueMap.begin(); it != m_valueMap.end(); ++it)
        {
            const uint16_t index = indexOfTemplate[it->second];
            iff.insertChunkString(it->first.getString());
            iff.insertChunkData<int16_t>(static_cast<int16_t>(index));
        }
        iff.exitChunk();
    }

    if (m_defaultTemplate)
    {
        iff.insertChunk(TAG_DFLT);
        iff.insertChunkData<int16_t>(static_cast<int16_t>(indexOfTemplate[m_defaultTemplate]));
        iff.exitChunk();
    }

    iff.exitForm();
    iff.exitForm();
}

bool StringSelectorSkeletalAnimationTemplate::isInstalled() { return s_installed; }

SkeletalAnimationTemplate *StringSelectorSkeletalAnimationTemplate::create(const CrcLowerString &name, Iff &iff)
{
    return new StringSelectorSkeletalAnimationTemplate(name, iff);
}

StringSelectorSkeletalAnimationTemplate::StringSelectorSkeletalAnimationTemplate()
    : SkeletalAnimationTemplate(CrcLowerString::getEmpty()), m_environmentVariableName("<unspecified>"), m_defaultTemplate(nullptr)
{
}

StringSelectorSkeletalAnimationTemplate::StringSelectorSkeletalAnimationTemplate(const CrcString &name, Iff &iff)
    : SkeletalAnimationTemplate(name), m_defaultTemplate(nullptr)
{
    SkelIff::enterForm(iff, TAG_SSAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("unknown or unsupported StringSelectorSkeletalAnimationTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);
}

StringSelectorSkeletalAnimationTemplate::~StringSelectorSkeletalAnimationTemplate()
{
    m_defaultTemplate = nullptr;
    m_valueMap.clear();
    for (size_t i = 0; i < m_templates.size(); ++i)
        m_templates[i]->release();
    m_templates.clear();
}

void StringSelectorSkeletalAnimationTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);

    SkelIff::enterChunk(iff, TAG_INFO);
    m_environmentVariableName.set(SkelIff::readString(iff).c_str(), true);
    SkelIff::exitChunk(iff);

    SkelIff::enterForm(iff, TAG_ANMS);
    SkelIff::enterChunk(iff, TAG_INFO);
    const int templateCount = static_cast<int>(iff.read_int16());
    SkelIff::exitChunk(iff);
    if (templateCount > 0)
        m_templates.reserve(static_cast<size_t>(templateCount));
    for (int i = 0; i < templateCount; ++i)
        m_templates.push_back(SkeletalAnimationTemplateList::fetch(iff));
    SkelIff::exitForm(iff);

    if (SkelIff::enterOptionalChunk(iff, TAG_VAL))
    {
        int valueCount = static_cast<int>(iff.read_int16());
        for (; valueCount > 0; --valueCount)
        {
            const std::string value = SkelIff::readString(iff);
            const int index = static_cast<int>(iff.read_int16());
            if (index >= 0 && index < static_cast<int>(m_templates.size()))
                m_valueMap.insert(ValueMap::value_type(CrcLowerString(value.c_str()), m_templates[static_cast<size_t>(index)]));
        }
        SkelIff::exitChunk(iff);
    }

    if (SkelIff::enterOptionalChunk(iff, TAG_DFLT))
    {
        const int index = static_cast<int>(iff.read_int16());
        if (index >= 0 && index < static_cast<int>(m_templates.size()))
            m_defaultTemplate = m_templates[static_cast<size_t>(index)];
        SkelIff::exitChunk(iff);
    }
    SkelIff::exitForm(iff);
}

SkeletalAnimation *StringSelectorSkeletalAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const
{
    StringSelectorSkeletalAnimation *const animation = new StringSelectorSkeletalAnimation(*this, animationEnvironment, transformNameMap);
    animation->fetch();
    return animation;
}

void StringSelectorSkeletalAnimationTemplate::setEnvironmentVariableName(const CrcString &variableName) { m_environmentVariableName = CrcLowerString(variableName); }

// the template mapped to the value, else the default; reference counted for the caller
const SkeletalAnimationTemplate *StringSelectorSkeletalAnimationTemplate::fetchConstAnimationTemplateForValue(const CrcString &value) const
{
    const SkeletalAnimationTemplate *selected = nullptr;
    ValueMap::const_iterator it = m_valueMap.find(value);
    if (it != m_valueMap.end())
        selected = it->second;
    if (!selected)
        selected = m_defaultTemplate;
    if (selected)
        selected->fetch();
    return selected;
}

int StringSelectorSkeletalAnimationTemplate::getSelectionAnimationTemplateCount() const { return static_cast<int>(m_templates.size()); }

// index of the mapped (else default) template in the template vector; 0 when there is none
int StringSelectorSkeletalAnimationTemplate::getSelectionIndexForValue(const CrcString &value) const
{
    const SkeletalAnimationTemplate *selected = nullptr;
    ValueMap::const_iterator it = m_valueMap.find(value);
    if (it != m_valueMap.end())
        selected = it->second;
    if (!selected)
        selected = m_defaultTemplate;
    std::vector<const SkeletalAnimationTemplate *>::const_iterator found = std::find(m_templates.begin(), m_templates.end(), selected);
    return found != m_templates.end() ? static_cast<int>(found - m_templates.begin()) : 0;
}

const SkeletalAnimationTemplate *StringSelectorSkeletalAnimationTemplate::fetchSelectionAnimationTemplate(int index) const
{
    const SkeletalAnimationTemplate *const selected = m_templates[static_cast<size_t>(index)];
    if (selected)
        selected->fetch();
    return selected;
}

int StringSelectorSkeletalAnimationTemplate::getSelectionValueCount(const SkeletalAnimationTemplate *selectionTemplate) const
{
    if (!selectionTemplate)
        return 0;
    int count = 0;
    for (ValueMap::const_iterator it = m_valueMap.begin(); it != m_valueMap.end(); ++it)
        if (it->second == selectionTemplate)
            ++count;
    return count;
}

const CrcLowerString &StringSelectorSkeletalAnimationTemplate::getSelectionValue(const SkeletalAnimationTemplate *selectionTemplate, int index) const
{
    if (selectionTemplate)
    {
        int count = 0;
        for (ValueMap::const_iterator it = m_valueMap.begin(); it != m_valueMap.end(); ++it)
            if (it->second == selectionTemplate)
            {
                if (count == index)
                    return it->first;
                ++count;
            }
    }
    return CrcLowerString::getEmpty();
}

bool StringSelectorSkeletalAnimationTemplate::hasValue(const CrcString &value) const { return m_valueMap.find(value) != m_valueMap.end(); }

void StringSelectorSkeletalAnimationTemplate::addSelectionAnimationTemplateMapping(const SkeletalAnimationTemplate *selectionTemplate, const CrcString &value)
{
    if (!selectionTemplate)
        return;
    ValueMap::iterator it = m_valueMap.lower_bound(value);
    if (it == m_valueMap.end() || value < it->first)
        m_valueMap.insert(it, ValueMap::value_type(CrcLowerString(value), selectionTemplate));
    else
    {
        const SkeletalAnimationTemplate *const old = it->second;
        if (old == selectionTemplate)
            return;
        it->second = selectionTemplate;
        removeSelectionTemplateIfUnreferenced(old);
    }
    addSelectionTemplateIfNotPresent(selectionTemplate);
}

void StringSelectorSkeletalAnimationTemplate::replaceSelectionAnimationTemplateMapping(const SkeletalAnimationTemplate *selectionTemplate, const CrcString &oldValue, const CrcString &newValue)
{
    if (!selectionTemplate)
        return;
    ValueMap::iterator oldIt = m_valueMap.find(oldValue);
    if (oldIt != m_valueMap.end())
        m_valueMap.erase(oldIt);
    ValueMap::iterator it = m_valueMap.lower_bound(newValue);
    if (it == m_valueMap.end() || newValue < it->first)
        m_valueMap.insert(it, ValueMap::value_type(CrcLowerString(newValue), selectionTemplate));
    else
    {
        const SkeletalAnimationTemplate *const old = it->second;
        if (old == selectionTemplate)
            return;
        it->second = selectionTemplate;
        removeSelectionTemplateIfUnreferenced(old);
    }
    addSelectionTemplateIfNotPresent(selectionTemplate);
}

void StringSelectorSkeletalAnimationTemplate::deleteSelectionAnimationTemplateMapping(const SkeletalAnimationTemplate *selectionTemplate, const CrcString &value)
{
    if (!selectionTemplate)
        return;
    ValueMap::iterator it = m_valueMap.find(value);
    if (it != m_valueMap.end())
        m_valueMap.erase(it);
}

// append when not present, then take the vector's reference
void StringSelectorSkeletalAnimationTemplate::addSelectionAnimationTemplate(const SkeletalAnimationTemplate *selectionTemplate)
{
    if (!selectionTemplate)
        return;
    if (std::find(m_templates.begin(), m_templates.end(), selectionTemplate) != m_templates.end())
        return;
    m_templates.push_back(selectionTemplate);
    selectionTemplate->fetch();
}

void StringSelectorSkeletalAnimationTemplate::replaceSelectionAnimationTemplate(const SkeletalAnimationTemplate *oldTemplate, const SkeletalAnimationTemplate *newTemplate)
{
    if (!oldTemplate)
    {
        addSelectionAnimationTemplate(newTemplate);
        return;
    }
    std::vector<const SkeletalAnimationTemplate *>::iterator found = std::find(m_templates.begin(), m_templates.end(), oldTemplate);
    if (found != m_templates.end() && newTemplate)
    {
        newTemplate->fetch();
        *found = newTemplate;
        for (ValueMap::iterator it = m_valueMap.begin(); it != m_valueMap.end(); ++it)
            if (it->second == oldTemplate)
                it->second = newTemplate;
        oldTemplate->release();
    }
}

// drop every value that maps to the template, clear the default if it is that template, erase it from the vector (and see the note on the reference)
void StringSelectorSkeletalAnimationTemplate::removeSelectionAnimationTemplate(const SkeletalAnimationTemplate *selectionTemplate)
{
    if (!selectionTemplate)
        return;
    for (ValueMap::iterator it = m_valueMap.begin(); it != m_valueMap.end();)
    {
        if (it->second == selectionTemplate)
            it = m_valueMap.erase(it);
        else
            ++it;
    }
    if (m_defaultTemplate == selectionTemplate)
        m_defaultTemplate = nullptr;
    std::vector<const SkeletalAnimationTemplate *>::iterator found = std::find(m_templates.begin(), m_templates.end(), selectionTemplate);
    if (found != m_templates.end())
    {
        m_templates.erase(found);
        selectionTemplate->release();
    }
}

void StringSelectorSkeletalAnimationTemplate::setDefaultTemplate(const SkeletalAnimationTemplate *defaultTemplate)
{
    const SkeletalAnimationTemplate *const previous = m_defaultTemplate;
    if (previous != defaultTemplate)
    {
        m_defaultTemplate = defaultTemplate;
        removeSelectionTemplateIfUnreferenced(previous);
        addSelectionTemplateIfNotPresent(defaultTemplate);
    }
}

void StringSelectorSkeletalAnimationTemplate::addSelectionTemplateIfNotPresent(const SkeletalAnimationTemplate *selectionTemplate)
{
    if (!selectionTemplate)
        return;
    if (std::find(m_templates.begin(), m_templates.end(), selectionTemplate) == m_templates.end())
    {
        selectionTemplate->fetch();
        m_templates.push_back(selectionTemplate);
    }
}

// see the header note: the removed template gains a reference
void StringSelectorSkeletalAnimationTemplate::removeSelectionTemplateIfUnreferenced(const SkeletalAnimationTemplate *selectionTemplate)
{
    if (m_defaultTemplate == selectionTemplate)
        return;
    for (ValueMap::const_iterator it = m_valueMap.begin(); it != m_valueMap.end(); ++it)
        if (it->second == selectionTemplate)
            return;
    std::vector<const SkeletalAnimationTemplate *>::iterator found = std::find(m_templates.begin(), m_templates.end(), selectionTemplate);
    if (found != m_templates.end())
    {
        m_templates.erase(found);
        if (selectionTemplate)
            selectionTemplate->fetch();
    }
}
