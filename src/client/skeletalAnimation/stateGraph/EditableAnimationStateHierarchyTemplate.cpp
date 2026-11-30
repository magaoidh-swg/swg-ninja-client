// EditableAnimationStateHierarchyTemplate.cpp -- see EditableAnimationStateHierarchyTemplate.h.
#include "EditableAnimationStateHierarchyTemplate.h"
#include "AnimationStateHierarchyTemplateList.h"
#include "AnimationStateNameIdManager.h"
#include "EditableAnimationActionGroup.h"
#include "EditableAnimationState.h"
#include "StlportSort.h"

#include <algorithm>
#include <cstdio>

// setCreateFunction, setXmlCreateFunction
void EditableAnimationStateHierarchyTemplate::install()
{
    AnimationStateHierarchyTemplateList::setCreateFunction(create);
    AnimationStateHierarchyTemplateList::setXmlCreateFunction(xmlCreate);
}

AnimationStateHierarchyTemplate *EditableAnimationStateHierarchyTemplate::create(const CrcString &pathName, Iff &iff)
{
    return new EditableAnimationStateHierarchyTemplate(pathName, iff);
}

// the XML (libxml) ASH format is a tool format outside this library.  The list calls this only when an .xml file exists.
AnimationStateHierarchyTemplate *EditableAnimationStateHierarchyTemplate::xmlCreate(const CrcString &pathName, const std::vector<uint8_t> &)
{
    StateGraph::unimplemented((std::string("EditableAnimationStateHierarchyTemplate XML constructor for ") + pathName.getString()).c_str());
}

// an empty hierarchy that only has the root state
EditableAnimationStateHierarchyTemplate::EditableAnimationStateHierarchyTemplate()
    : AnimationStateHierarchyTemplate(CrcLowerString::getEmpty()), m_rootState(nullptr), m_actionGroups(new EditableAnimationActionGroupVector()), m_logicalAnimationNames(nullptr)
{
    m_rootState = new EditableAnimationState(AnimationStateNameIdManager::getRootId(), *this);
}

EditableAnimationStateHierarchyTemplate::EditableAnimationStateHierarchyTemplate(const CrcString &name, Iff &iff)
    : AnimationStateHierarchyTemplate(name), m_rootState(nullptr), m_actionGroups(new EditableAnimationActionGroupVector()), m_logicalAnimationNames(nullptr)
{
    try
    {
        SkelIff::enterForm(iff, StateGraph::TAG_ASHT);
        const Tag version = iff.getCurrentName();
        if (version == StateGraph::TAG_0000)
            load_0000(iff);
        else if (version == StateGraph::TAG_0001)
            load_0001(iff);
        else if (version == StateGraph::TAG_0002)
            load_0002(iff);
        else
            StateGraph::dataFatal("ASH file format version [%s] is unsupported.", tagToString(version).c_str());
        SkelIff::exitForm(iff);

        if (!m_rootState)
            m_rootState = new EditableAnimationState(AnimationStateNameIdManager::getRootId(), *this);
    }
    catch (...)
    {
        destroyContents();
        throw;
    }
}

void EditableAnimationStateHierarchyTemplate::destroyContents()
{
    // order: the logical animation names, the action groups, the root state
    delete m_logicalAnimationNames;
    m_logicalAnimationNames = nullptr;
    if (m_actionGroups)
    {
        for (size_t i = 0; i < m_actionGroups->size(); ++i)
            delete (*m_actionGroups)[i];
        delete m_actionGroups;
        m_actionGroups = nullptr;
    }
    delete m_rootState;
    m_rootState = nullptr;
}

EditableAnimationStateHierarchyTemplate::~EditableAnimationStateHierarchyTemplate() { destroyContents(); }

const AnimationState *EditableAnimationStateHierarchyTemplate::getConstRootAnimationState() const { return m_rootState; }

int EditableAnimationStateHierarchyTemplate::getAnimationActionGroupCount() const { return static_cast<int>(m_actionGroups->size()); }

// no range check in the original
const AnimationActionGroup &EditableAnimationStateHierarchyTemplate::getConstAnimationActionGroup(int index) const
{
    if (index < 0 || index >= getAnimationActionGroupCount())
        StateGraph::dataFatal("getConstAnimationActionGroup(%d): out of range [0, %d)", index, getAnimationActionGroupCount());
    return *(*m_actionGroups)[static_cast<size_t>(index)];
}

// std::equal_range on the name ordered group vector (exact algorithm of the original); the index of the first match
bool EditableAnimationStateHierarchyTemplate::lookupAnimationActionGroupIndex(const CrcLowerString &groupName, int &index) const
{
    const EditableAnimationActionGroupVector::const_iterator found = StateGraph::equalRangeFirst(m_actionGroups->begin(), m_actionGroups->end(), groupName,
        [](const EditableAnimationActionGroup *group, const CrcLowerString &name) { return group->getName() < name; },
        [](const CrcLowerString &name, const EditableAnimationActionGroup *group) { return name < group->getName(); });
    if (found == m_actionGroups->end())
    {
        index = -1;
        return false;
    }
    index = static_cast<int>(found - m_actionGroups->begin());
    return true;
}

int EditableAnimationStateHierarchyTemplate::getLogicalAnimationCount() const
{
    return m_logicalAnimationNames ? static_cast<int>(m_logicalAnimationNames->size()) : 0;
}

// no range check in the original
const CrcLowerString &EditableAnimationStateHierarchyTemplate::getLogicalAnimationName(int index) const
{
    if (index < 0 || index >= getLogicalAnimationCount())
        StateGraph::dataFatal("getLogicalAnimationName(%d): out of range [0, %d)", index, getLogicalAnimationCount());
    return (*m_logicalAnimationNames)[static_cast<size_t>(index)];
}

// std::equal_range on the CRC ordered name vector (exact algorithm of the original).  The original dereferences the missing table of a version 0002
// file (crash); here a hierarchy without a name table simply does not find the name.
bool EditableAnimationStateHierarchyTemplate::lookupLogicalAnimationIndex(const CrcLowerString &animationName, int &index) const
{
    if (m_logicalAnimationNames)
    {
        const CrcLowerStringVector::const_iterator found = StateGraph::equalRangeFirst(m_logicalAnimationNames->begin(), m_logicalAnimationNames->end(), animationName,
            [](const CrcLowerString &element, const CrcLowerString &key) { return element < key; },
            [](const CrcLowerString &key, const CrcLowerString &element) { return key < element; });
        if (found != m_logicalAnimationNames->end())
        {
            index = static_cast<int>(found - m_logicalAnimationNames->begin());
            return true;
        }
    }
    index = -1;
    return false;
}

// the root state's (vtable slot 16 of the state)
void EditableAnimationStateHierarchyTemplate::addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const
{
    if (m_rootState)
        m_rootState->addReferencedLogicalAnimationNames(set);
}

EditableAnimationActionGroup &EditableAnimationStateHierarchyTemplate::getAnimationActionGroup(int index)
{
    if (index < 0 || index >= getAnimationActionGroupCount())
        StateGraph::dataFatal("getAnimationActionGroup(%d): out of range [0, %d)", index, getAnimationActionGroupCount());
    return *(*m_actionGroups)[static_cast<size_t>(index)];
}

// refused with a warning when a group of that name exists; the vector is kept sorted by name (STLport introsort of the original)
void EditableAnimationStateHierarchyTemplate::addAnimationActionGroup(EditableAnimationActionGroup *group)
{
    if (!group)
        return;
    int testIndex = -1;
    if (lookupAnimationActionGroupIndex(group->getName(), testIndex))
    {
        Warning("attempted to add already-existing group node [%s]", group->getName().getString());
        return;
    }
    m_actionGroups->push_back(group);
    const AnimationActionGroup::LessNameComparator comparator;
    StlportSort::sort(m_actionGroups->data(), m_actionGroups->data() + m_actionGroups->size(),
                      [&](const EditableAnimationActionGroup *lhs, const EditableAnimationActionGroup *rhs) {
                          return comparator(static_cast<const AnimationActionGroup *>(lhs), static_cast<const AnimationActionGroup *>(rhs));
                      });
}

// removes (does not delete) the group
void EditableAnimationStateHierarchyTemplate::deleteAnimationActionGroup(const CrcLowerString &groupName)
{
    int index = -1;
    if (!lookupAnimationActionGroupIndex(groupName, index))
    {
        Warning("AnimationActionGroup [%s] cannot be deleted because hierarchy doesn't know about it.", groupName.getString());
        return;
    }
    m_actionGroups->erase(m_actionGroups->begin() + index);
}

// without the file write: FORM ASHT { FORM 0002 { FORM AGPS { INFO { int16 groupCount }, groups } (only when there are groups), root state } }
void EditableAnimationStateHierarchyTemplate::write(IffWriter &iff) const
{
    iff.insertForm(StateGraph::TAG_ASHT);
    iff.insertForm(StateGraph::TAG_0002);
    if (!m_actionGroups->empty())
    {
        iff.insertForm(StateGraph::TAG_AGPS);
        iff.insertChunk(StateGraph::TAG_INFO);
        iff.insertChunkData<int16_t>(static_cast<int16_t>(m_actionGroups->size()));
        iff.exitChunk();
        for (size_t i = 0; i < m_actionGroups->size(); ++i)
            (*m_actionGroups)[i]->write(iff);
        iff.exitForm();
    }
    m_rootState->write(iff);
    iff.exitForm();
    iff.exitForm();
}

// Iff::write(path) is a raw write of the buffer
bool EditableAnimationStateHierarchyTemplate::write(const char *outputPathName) const
{
    IffWriter iff;
    write(iff);
    FILE *file = std::fopen(outputPathName, "wb");
    if (!file)
        return false;
    const std::vector<uint8_t> &bytes = iff.data();
    const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    std::fclose(file);
    return ok;
}

// LANS chunk of versions 0 and 1: int16 count, count x string (each lower cased into a CrcLowerString)
void EditableAnimationStateHierarchyTemplate::loadLogicalAnimationNames(Iff &iff)
{
    if (!SkelIff::enterOptionalChunk(iff, StateGraph::TAG_LANS))
        return;
    const int count = iff.read_int16();
    delete m_logicalAnimationNames;
    m_logicalAnimationNames = new CrcLowerStringVector();
    m_logicalAnimationNames->reserve(count > 0 ? static_cast<size_t>(count) : 0);
    for (int i = 0; i < count; ++i)
        m_logicalAnimationNames->push_back(CrcLowerString(StateGraph::readBoundedString(iff).c_str()));
    SkelIff::exitChunk(iff);
}

// FORM AGPS { INFO { int16 count }, count x AGRP }
void EditableAnimationStateHierarchyTemplate::loadActionGroups(Iff &iff, int versionNumber)
{
    if (!SkelIff::enterOptionalForm(iff, StateGraph::TAG_AGPS))
        return;
    SkelIff::enterChunk(iff, StateGraph::TAG_INFO);
    const int count = iff.read_int16();
    SkelIff::exitChunk(iff);
    for (size_t i = 0; i < m_actionGroups->size(); ++i)
        delete (*m_actionGroups)[i];
    m_actionGroups->clear();
    m_actionGroups->reserve(count > 0 ? static_cast<size_t>(count) : 0);
    for (int i = 0; i < count; ++i)
        m_actionGroups->push_back(new EditableAnimationActionGroup(*this, iff, versionNumber));
    SkelIff::exitForm(iff);
}

// FORM 0000 { LANS?, AGPS?, STAT }
void EditableAnimationStateHierarchyTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, StateGraph::TAG_0000);
    loadLogicalAnimationNames(iff);
    loadActionGroups(iff, 0);
    delete m_rootState;
    m_rootState = nullptr;
    m_rootState = new EditableAnimationState(*this, iff, 0);
    SkelIff::exitForm(iff);
}

// FORM 0001 { LANS?, AGPS?, STAT }
void EditableAnimationStateHierarchyTemplate::load_0001(Iff &iff)
{
    SkelIff::enterForm(iff, StateGraph::TAG_0001);
    loadLogicalAnimationNames(iff);
    loadActionGroups(iff, 1);
    delete m_rootState;
    m_rootState = nullptr;
    m_rootState = new EditableAnimationState(*this, iff, 1);
    SkelIff::exitForm(iff);
}

// FORM 0002 { AGPS?, STAT } -- the logical animation names are stored inline by the actions
void EditableAnimationStateHierarchyTemplate::load_0002(Iff &iff)
{
    SkelIff::enterForm(iff, StateGraph::TAG_0002);
    loadActionGroups(iff, 2);
    delete m_rootState;
    m_rootState = nullptr;
    m_rootState = new EditableAnimationState(*this, iff, 2);
    SkelIff::exitForm(iff);
}
