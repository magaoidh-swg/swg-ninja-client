// EditableBasicAnimationAction.cpp -- see EditableBasicAnimationAction.h.
#include "EditableBasicAnimationAction.h"
#include "EditableAnimationStateHierarchyTemplate.h"

#include <cstdio>

namespace
{
    int s_newActionCount = 0;

    // "action" + running number
    std::string getNewActionName()
    {
        ++s_newActionCount;
        char numberAsString[32];
        std::snprintf(numberAsString, sizeof(numberAsString), "%d", s_newActionCount);
        return std::string("action") + numberAsString;
    }
}

// the debug flag and the memory block manager of the original have no counterpart here
void EditableBasicAnimationAction::install() {}

EditableBasicAnimationAction::EditableBasicAnimationAction(EditableAnimationStateHierarchyTemplate &hierarchyTemplate, Iff &iff, int versionNumber)
    : m_hierarchyTemplate(hierarchyTemplate), m_actionName(), m_logicalAnimationName(), m_hideHeldItem(false), m_applyAnimationAsAdd(false)
{
    switch (versionNumber)
    {
        case 0:
        case 1:
            load_0000(iff);
            break;
        case 2:
            load_0002(iff);
            break;
        default:
            StateGraph::dataFatal("EditableBasicAnimationAction: unsupported version [%d].", versionNumber);
    }
}

EditableBasicAnimationAction::EditableBasicAnimationAction(const CrcLowerString &actionName, EditableAnimationStateHierarchyTemplate &hierarchyTemplate)
    : m_hierarchyTemplate(hierarchyTemplate), m_actionName(), m_logicalAnimationName("default"), m_hideHeldItem(false), m_applyAnimationAsAdd(false)
{
    if (*actionName.getString() == '\0')
        m_actionName = CrcLowerString(getNewActionName().c_str());
    else
        m_actionName = actionName;
}

const CrcLowerString &EditableBasicAnimationAction::getName() const { return m_actionName; }

const CrcLowerString &EditableBasicAnimationAction::getLogicalAnimationName(const AnimationEnvironment &) const { return m_logicalAnimationName; }

bool EditableBasicAnimationAction::shouldHideHeldItem(const AnimationEnvironment &) const { return m_hideHeldItem; }

bool EditableBasicAnimationAction::shouldApplyAnimationAsAdd(const AnimationEnvironment &) const { return m_applyAnimationAsAdd; }

// inserts the logical animation name (when not empty) into the set
void EditableBasicAnimationAction::addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const
{
    if (*m_logicalAnimationName.getString() != '\0')
        set.insert(m_logicalAnimationName);
}

void EditableBasicAnimationAction::setName(const CrcLowerString &actionName) { m_actionName.set(actionName.getString(), actionName.getCrc()); }

// chunk ACTN { string name; string logicalAnimationName; int8 hideHeldItem; int8 applyAsAdd }  (the 0002 layout, whatever version was loaded)
void EditableBasicAnimationAction::write(IffWriter &iff) const
{
    iff.insertChunk(StateGraph::TAG_ACTN);
    iff.insertChunkString(m_actionName.getString());
    iff.insertChunkString(m_logicalAnimationName.getString());
    iff.insertChunkData<int8_t>(static_cast<int8_t>(m_hideHeldItem ? 1 : 0));
    iff.insertChunkData<int8_t>(static_cast<int8_t>(m_applyAnimationAsAdd ? 1 : 0));
    iff.exitChunk();
}

void EditableBasicAnimationAction::setLogicalAnimationName(const CrcLowerString &animationName)
{
    m_logicalAnimationName.set(animationName.getString(), animationName.getCrc());
}

void EditableBasicAnimationAction::setShouldHideHeldItem(bool shouldHide) { m_hideHeldItem = shouldHide; }
void EditableBasicAnimationAction::setShouldApplyAnimationAsAdd(bool applyAsAdd) { m_applyAnimationAsAdd = applyAsAdd; }

// chunk ACTN { string name; int16 logicalAnimationIndex; int8 hideHeldItem; [int8 applyAsAdd] }.  The logical animation name is looked up in
// the hierarchy template's table (vtable slot 5) and trailing spaces are removed.
void EditableBasicAnimationAction::load_0000(Iff &iff)
{
    SkelIff::enterChunk(iff, StateGraph::TAG_ACTN);
    m_actionName.set(StateGraph::readBoundedString(iff).c_str(), true);                         // set(string, true)
    const int logicalAnimationNameIndex = iff.read_int16();
    if (logicalAnimationNameIndex < 0 || logicalAnimationNameIndex >= m_hierarchyTemplate.getLogicalAnimationCount())
        StateGraph::dataFatal("EditableBasicAnimationAction: logical animation name index %d out of range [0, %d)", logicalAnimationNameIndex,
                              m_hierarchyTemplate.getLogicalAnimationCount());
    std::string name = m_hierarchyTemplate.getLogicalAnimationName(logicalAnimationNameIndex).getString();
    StateGraph::trimTrailingSpaces(name);
    m_logicalAnimationName.set(name.c_str(), true);
    m_hideHeldItem = iff.read_int8() != 0;
    if (iff.getChunkLengthLeft() != 0)                                                           // remaining bytes
        m_applyAnimationAsAdd = iff.read_int8() != 0;
    else
        m_applyAnimationAsAdd = false;
    SkelIff::exitChunk(iff);
}

// chunk ACTN { string name; string logicalAnimationName; int8 hideHeldItem; int8 applyAsAdd }
void EditableBasicAnimationAction::load_0002(Iff &iff)
{
    SkelIff::enterChunk(iff, StateGraph::TAG_ACTN);
    m_actionName.set(StateGraph::readBoundedString(iff).c_str(), true);
    std::string name = StateGraph::readBoundedString(iff);
    StateGraph::trimTrailingSpaces(name);
    m_logicalAnimationName.set(name.c_str(), true);
    m_hideHeldItem = iff.read_int8() != 0;
    m_applyAnimationAsAdd = iff.read_int8() != 0;
    SkelIff::exitChunk(iff);
}
