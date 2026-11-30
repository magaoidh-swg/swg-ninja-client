// EditableAnimationActionGroup.cpp -- see EditableAnimationActionGroup.h.
#include "EditableAnimationActionGroup.h"
#include "EditableAnimationAction.h"
#include "EditableBasicAnimationAction.h"
#include "EditableMovementAnimationAction.h"

#include <algorithm>
#include <cstdio>

namespace
{
    int s_newGroupCount = 0;

    // "action_group" + running number
    std::string getNewGroupName()
    {
        ++s_newGroupCount;
        char numberBuffer[32];
        std::snprintf(numberBuffer, sizeof(numberBuffer), "%d", s_newGroupCount);
        return std::string("action_group") + numberBuffer;
    }
}

EditableAnimationActionGroup::EditableAnimationActionGroup(EditableAnimationStateHierarchyTemplate &hierarchyTemplate, Iff &iff, int versionNumber)
    : m_hierarchyTemplate(hierarchyTemplate), m_name(nullptr), m_actions(new EditableAnimationActionVector())
{
    try
    {
        if (versionNumber == 0)
            load_0000(iff, 0);
        else if (versionNumber == 1)
            load_0001(iff, 1);
        else if (versionNumber == 2)
            load_0001(iff, 2);
        else
            StateGraph::dataFatal("EditableAnimationActionGroup version [%d] unsupported.", versionNumber);
        if (!m_name)
            m_name = new CrcLowerString(CrcLowerString::getEmpty());
    }
    catch (...)
    {
        deleteActions();
        delete m_actions;
        delete m_name;
        throw;
    }
}

EditableAnimationActionGroup::EditableAnimationActionGroup(EditableAnimationStateHierarchyTemplate &hierarchyTemplate)
    : m_hierarchyTemplate(hierarchyTemplate), m_name(new CrcLowerString(getNewGroupName().c_str())), m_actions(new EditableAnimationActionVector())
{
}

void EditableAnimationActionGroup::deleteActions()
{
    for (size_t i = 0; i < m_actions->size(); ++i)
        delete (*m_actions)[i];
    m_actions->clear();
}

EditableAnimationActionGroup::~EditableAnimationActionGroup()
{
    deleteActions();
    delete m_actions;
    delete m_name;
}

const CrcLowerString &EditableAnimationActionGroup::getName() const { return *m_name; }

int EditableAnimationActionGroup::getActionCount() const { return static_cast<int>(m_actions->size()); }

// no range check in the original
const AnimationAction &EditableAnimationActionGroup::getConstAction(int index) const
{
    if (index < 0 || index >= getActionCount())
        StateGraph::dataFatal("EditableAnimationActionGroup::getConstAction(%d): out of range [0, %d)", index, getActionCount());
    return *(*m_actions)[static_cast<size_t>(index)];
}

// std::equal_range on the CRC ordered vector (exact algorithm of the original), the first element of the range
const AnimationAction *EditableAnimationActionGroup::findConstActionByName(const CrcLowerString &actionName) const
{
    const EditableAnimationActionVector::const_iterator found = StateGraph::equalRangeFirst(m_actions->begin(), m_actions->end(), actionName,
        [](const EditableAnimationAction *action, const CrcLowerString &name) { return action->getName() < name; },
        [](const CrcLowerString &name, const EditableAnimationAction *action) { return name < action->getName(); });
    return found == m_actions->end() ? nullptr : *found;
}

void EditableAnimationActionGroup::setName(const CrcLowerString &name) { m_name->set(name.getString(), name.getCrc()); }

EditableAnimationAction &EditableAnimationActionGroup::getAction(int index)
{
    if (index < 0 || index >= getActionCount())
        StateGraph::dataFatal("EditableAnimationActionGroup::getAction(%d): out of range [0, %d)", index, getActionCount());
    return *(*m_actions)[static_cast<size_t>(index)];
}

// sorted insert; an action whose name exists already is refused with a warning
void EditableAnimationActionGroup::addAction(EditableAnimationAction *action)
{
    const AnimationAction::LessNameCrcOrderPointerComparator comparator;
    const EditableAnimationActionVector::iterator lower =
        std::lower_bound(m_actions->begin(), m_actions->end(), action, [&](const EditableAnimationAction *lhs, const EditableAnimationAction *rhs) { return comparator(static_cast<const AnimationAction *>(lhs), static_cast<const AnimationAction *>(rhs)); });
    if (lower != m_actions->end() && !comparator(static_cast<const AnimationAction *>(action), static_cast<const AnimationAction *>(*lower)))
    {
        Warning("addAction(): action [%s] already exists in action group [%s].", action->getName().getString(), m_name->getString());
        return;
    }
    m_actions->insert(lower, action);
}

// removes (does not delete) the first action whose name equals the name of the argument (std::equal_range of the original)
void EditableAnimationActionGroup::removeAction(EditableAnimationAction *action)
{
    const EditableAnimationActionVector::iterator found = StateGraph::equalRangeFirst(m_actions->begin(), m_actions->end(), action,
        [](const EditableAnimationAction *lhs, const EditableAnimationAction *rhs) { return lhs->getName() < rhs->getName(); },
        [](const EditableAnimationAction *lhs, const EditableAnimationAction *rhs) { return lhs->getName() < rhs->getName(); });
    if (found != m_actions->end())
    {
        m_actions->erase(found);
        return;
    }
    Warning("removeAction(): action [%s] is not an action owned by this group.", action->getName().getString());
}

// FORM AGRP { INFO { string name; int16 actionCount }, actions }
void EditableAnimationActionGroup::write(IffWriter &iff) const
{
    iff.insertForm(StateGraph::TAG_AGRP);
    iff.insertChunk(StateGraph::TAG_INFO);
    iff.insertChunkString(m_name->getString());
    iff.insertChunkData<int16_t>(static_cast<int16_t>(m_actions->size()));
    iff.exitChunk();
    for (size_t i = 0; i < m_actions->size(); ++i)
        (*m_actions)[i]->write(iff);
    iff.exitForm();
}

// FORM AGRP { INFO { string name; int16 count }; count x ACTN chunk }
void EditableAnimationActionGroup::load_0000(Iff &iff, int versionNumber)
{
    SkelIff::enterForm(iff, StateGraph::TAG_AGRP);
    SkelIff::enterChunk(iff, StateGraph::TAG_INFO);
    const std::string name = StateGraph::readBoundedString(iff);
    delete m_name;
    m_name = new CrcLowerString(name.c_str());
    const int count = iff.read_int16();
    SkelIff::exitChunk(iff);

    deleteActions();
    m_actions->reserve(count > 0 ? static_cast<size_t>(count) : 0);
    for (int i = 0; i < count; ++i)
    {
        const Tag actionType = iff.getCurrentName();
        if (actionType == StateGraph::TAG_ACTN)
            m_actions->push_back(new EditableBasicAnimationAction(m_hierarchyTemplate, iff, versionNumber));
        else
            StateGraph::dataFatal("unsupported action type [%s].", tagToString(actionType).c_str());
    }
    SkelIff::exitForm(iff);
}

// as load_0000, plus MVAC (movement aware) forms
void EditableAnimationActionGroup::load_0001(Iff &iff, int versionNumber)
{
    SkelIff::enterForm(iff, StateGraph::TAG_AGRP);
    SkelIff::enterChunk(iff, StateGraph::TAG_INFO);
    const std::string name = StateGraph::readBoundedString(iff);
    delete m_name;
    m_name = new CrcLowerString(name.c_str());
    const int count = iff.read_int16();
    SkelIff::exitChunk(iff);

    deleteActions();
    m_actions->reserve(count > 0 ? static_cast<size_t>(count) : 0);
    for (int i = 0; i < count; ++i)
    {
        const Tag actionType = iff.getCurrentName();
        if (actionType == StateGraph::TAG_ACTN)
            m_actions->push_back(new EditableBasicAnimationAction(m_hierarchyTemplate, iff, versionNumber));
        else if (actionType == StateGraph::TAG_MVAC)
            m_actions->push_back(new EditableMovementAnimationAction(m_hierarchyTemplate, iff, versionNumber));
        else
            StateGraph::dataFatal("unsupported action type [%s].", tagToString(actionType).c_str());
    }
    SkelIff::exitForm(iff);
}
