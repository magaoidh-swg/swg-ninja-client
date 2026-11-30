// SlotCustomizationVariable.cpp -- see SlotCustomizationVariable.h.
#include "SlotCustomizationVariable.h"

#include "CustomizationData.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "SlotRule.h"
#include "UtilityDiag.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager;
    SlotCustomizationVariable::ContainerProvider s_containerProvider;
    bool s_reportedMissingProvider;
}

void SlotCustomizationVariable::setContainerProvider(ContainerProvider provider)
{
    s_containerProvider = provider;
}

void SlotCustomizationVariable::install()
{
    s_memoryBlockManager = new MemoryBlockManager("SlotCustomizationVariable memoryBlockManager", true, memoryBlockElementSize<SlotCustomizationVariable>(0x18), 0, 0, 0);
    ExitChain::add(&SlotCustomizationVariable::remove, "SlotCustomizationVariable::remove", 0, false);
}

void SlotCustomizationVariable::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool SlotCustomizationVariable::isInstalled() { return s_memoryBlockManager != nullptr; }

void *SlotCustomizationVariable::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("SlotCustomizationVariable::operator new: not installed");
    return s_memoryBlockManager->allocate(false);
}

void SlotCustomizationVariable::operator delete(void *p)
{
    if (p)
        s_memoryBlockManager->free(p);
}

SlotCustomizationVariable::SlotCustomizationVariable(SlotRule const *slotRule)
    : RangedIntCustomizationVariable(),
      m_slotRule(slotRule),
      m_ruleState(false)
{
}

SlotCustomizationVariable::~SlotCustomizationVariable()
{
    m_slotRule = nullptr;
}

// never persisted
bool SlotCustomizationVariable::doesVariablePersist() const
{
    return false;
}

// 255 while the rule holds, otherwise 0
int SlotCustomizationVariable::getValue() const
{
    return m_ruleState ? 255 : 0;
}

// does nothing
void SlotCustomizationVariable::setValue(int)
{
}

void SlotCustomizationVariable::getRange(int &minRangeInclusive, int &maxRangeExclusive) const
{
    minRangeInclusive = 0;
    maxRangeExclusive = 256;
}

void SlotCustomizationVariable::alter(CustomizationData &owner)
{
    if (!s_containerProvider)
    {
        if (!s_reportedMissingProvider)
        {
            s_reportedMissingProvider = true;
            UtilityDiag::unimplemented("SlotCustomizationVariable::alter: SlottedContainer (sharedObject) is not reconstructed; no container provider set");
        }
        return;
    }
    SlotRuleContainer const *const container = s_containerProvider(owner.getOwnerObject());   // Object::getSlottedContainerProperty
    if (!container)
        return;
    const bool oldState = m_ruleState;
    m_ruleState = m_slotRule->test(*container);
    if (oldState != m_ruleState)
        signalVariableModified();
}

void SlotCustomizationVariable::writeObjectTemplateExportString(const std::string &, ObjectTemplateCustomizationDataWriter &) const
{
    Warning("SlotCustomizationVariable::writeObjectTemplateExportString() called on procedural variable that does not persist.");
}
