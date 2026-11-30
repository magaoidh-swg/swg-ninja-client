// EditableMovementAnimationAction.cpp -- see EditableMovementAnimationAction.h.
#include "EditableMovementAnimationAction.h"
#include "EditableBasicAnimationAction.h"

namespace
{
    EditableMovementAnimationAction::IsMovingFunction s_isMovingFunction = nullptr;
}

void EditableMovementAnimationAction::install() {}

EditableMovementAnimationAction::IsMovingFunction EditableMovementAnimationAction::setIsMovingFunction(IsMovingFunction function)
{
    const IsMovingFunction previous = s_isMovingFunction;
    s_isMovingFunction = function;
    return previous;
}

EditableMovementAnimationAction::EditableMovementAnimationAction(EditableAnimationStateHierarchyTemplate &hierarchyTemplate, Iff &iff, int versionNumber)
    : m_zeroSpeedAction(nullptr), m_speedAction(nullptr)
{
    try
    {
        if (versionNumber == 1)
            load_0001(iff, hierarchyTemplate);
        else if (versionNumber == 2)
            load_0002(iff, hierarchyTemplate);
        else
            StateGraph::dataFatal("EditableMovementAnimationAction: unsupported version [%d].", versionNumber);
    }
    catch (...)
    {
        // the original ends the process on these errors; here the already created half must not leak
        delete m_speedAction;
        delete m_zeroSpeedAction;
        m_speedAction = nullptr;
        m_zeroSpeedAction = nullptr;
        throw;
    }
}

// the first basic action gets the name, the second one the empty name
EditableMovementAnimationAction::EditableMovementAnimationAction(const CrcLowerString &actionName, EditableAnimationStateHierarchyTemplate &hierarchyTemplate)
    : m_zeroSpeedAction(new EditableBasicAnimationAction(actionName, hierarchyTemplate)),
      m_speedAction(new EditableBasicAnimationAction(CrcLowerString::getEmpty(), hierarchyTemplate))
{
}

EditableMovementAnimationAction::~EditableMovementAnimationAction()
{
    delete m_speedAction;
    delete m_zeroSpeedAction;
}

const CrcLowerString &EditableMovementAnimationAction::getName() const { return m_zeroSpeedAction->getName(); }

const CrcLowerString &EditableMovementAnimationAction::getLogicalAnimationName(const AnimationEnvironment &animationEnvironment) const
{
    return isMoving(animationEnvironment) ? m_speedAction->getLogicalAnimationName(animationEnvironment) : m_zeroSpeedAction->getLogicalAnimationName(animationEnvironment);
}

bool EditableMovementAnimationAction::shouldHideHeldItem(const AnimationEnvironment &animationEnvironment) const
{
    return isMoving(animationEnvironment) ? m_speedAction->shouldHideHeldItem(animationEnvironment) : m_zeroSpeedAction->shouldHideHeldItem(animationEnvironment);
}

bool EditableMovementAnimationAction::shouldApplyAnimationAsAdd(const AnimationEnvironment &animationEnvironment) const
{
    return isMoving(animationEnvironment) ? m_speedAction->shouldApplyAnimationAsAdd(animationEnvironment) : m_zeroSpeedAction->shouldApplyAnimationAsAdd(animationEnvironment);
}

// zero speed action first, then the speed action
void EditableMovementAnimationAction::addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const
{
    m_zeroSpeedAction->addReferencedLogicalAnimationNames(set);
    m_speedAction->addReferencedLogicalAnimationNames(set);
}

// only the zero speed action carries the name
void EditableMovementAnimationAction::setName(const CrcLowerString &actionName) { m_zeroSpeedAction->setName(actionName); }

// FORM MVAC { zero speed action, speed action }
void EditableMovementAnimationAction::write(IffWriter &iff) const
{
    iff.insertForm(StateGraph::TAG_MVAC);
    m_zeroSpeedAction->write(iff);
    m_speedAction->write(iff);
    iff.exitForm();
}

bool EditableMovementAnimationAction::isMoving(const AnimationEnvironment &animationEnvironment)
{
    if (!s_isMovingFunction)
        StateGraph::unimplemented("EditableMovementAnimationAction::isMoving: AnimationEnvironment (animation controller package) has not registered its \"loco_vel\" query");
    return (*s_isMovingFunction)(animationEnvironment);
}

// FORM MVAC { two ACTN chunks: zero speed action, then speed action }
void EditableMovementAnimationAction::load_0001(Iff &iff, EditableAnimationStateHierarchyTemplate &hierarchyTemplate)
{
    SkelIff::enterForm(iff, StateGraph::TAG_MVAC);
    m_zeroSpeedAction = new EditableBasicAnimationAction(hierarchyTemplate, iff, 1);
    m_speedAction = new EditableBasicAnimationAction(hierarchyTemplate, iff, 1);
    SkelIff::exitForm(iff);
}

void EditableMovementAnimationAction::load_0002(Iff &iff, EditableAnimationStateHierarchyTemplate &hierarchyTemplate)
{
    SkelIff::enterForm(iff, StateGraph::TAG_MVAC);
    m_zeroSpeedAction = new EditableBasicAnimationAction(hierarchyTemplate, iff, 2);
    m_speedAction = new EditableBasicAnimationAction(hierarchyTemplate, iff, 2);
    SkelIff::exitForm(iff);
}
