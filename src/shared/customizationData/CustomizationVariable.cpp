// CustomizationVariable.cpp -- see CustomizationVariable.h.
#include "CustomizationVariable.h"
#include "CustomizationData.h"

CustomizationVariable::~CustomizationVariable()
{
    m_owner = nullptr;
}

CustomizationVariable::CustomizationVariable()
    : m_owner(nullptr)
{
}

void CustomizationVariable::signalVariableModified() const
{
    if (m_owner)
        m_owner->signalModified();
}

void CustomizationVariable::alter(CustomizationData &)
{
}
