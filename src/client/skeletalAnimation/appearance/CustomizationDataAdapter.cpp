// CustomizationDataAdapter.cpp -- see CustomizationDataAdapter.h.
#include "CustomizationDataAdapter.h"

#include "BasicRangedIntCustomizationVariable.h"
#include "CustomizationData.h"
#include "RangedIntCustomizationVariable.h"

#include <algorithm>

CustomizationDataAdapter::CustomizationDataAdapter(CustomizationData &customizationData) : m_customizationData(&customizationData) {}

CustomizationDataAdapter::~CustomizationDataAdapter()
{
    // a listener that was never deregistered would call into a deleted adapter
    for (size_t i = 0; i < m_registrations.size(); ++i)
    {
        m_customizationData->deregisterModificationListener(trampoline, m_registrations[i]);
        delete m_registrations[i];
    }
}

bool CustomizationDataAdapter::findRangedIntVariable(const std::string &variablePathName, int *value) const
{
    const CustomizationVariable *const variable = m_customizationData->findConstVariable(variablePathName);
    const RangedIntCustomizationVariable *const rangedInt = dynamic_cast<const RangedIntCustomizationVariable *>(variable);
    if (!rangedInt)
        return false;
    *value = rangedInt->getValue();
    return true;
}

void CustomizationDataAdapter::addRangedIntVariable(const std::string &variablePathName, int value, int minimumValue, int maximumValueExclusive)
{
    m_customizationData->addVariableTakeOwnership(variablePathName, new BasicRangedIntCustomizationVariable(minimumValue, value, maximumValueExclusive));
}

bool CustomizationDataAdapter::hasVariable(const std::string &variablePathName) const
{
    return m_customizationData->findConstVariable(variablePathName) != nullptr;
}

void CustomizationDataAdapter::registerModificationListener(ModificationListener listener, const void *context)
{
    Registration *const registration = new Registration;
    registration->m_adapter = this;
    registration->m_listener = listener;
    registration->m_context = context;
    m_registrations.push_back(registration);
    m_customizationData->registerModificationListener(trampoline, registration);
}

void CustomizationDataAdapter::deregisterModificationListener(ModificationListener listener, const void *context)
{
    for (size_t i = 0; i < m_registrations.size(); ++i)
    {
        Registration *const registration = m_registrations[i];
        if (registration->m_listener == listener && registration->m_context == context)
        {
            m_customizationData->deregisterModificationListener(trampoline, registration);
            delete registration;
            m_registrations.erase(m_registrations.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    }
}

void CustomizationDataAdapter::fetch() { m_customizationData->fetch(); }
void CustomizationDataAdapter::release() { m_customizationData->release(); }

void CustomizationDataAdapter::trampoline(const CustomizationData &, const void *context)
{
    const Registration *const registration = static_cast<const Registration *>(context);
    registration->m_listener(*registration->m_adapter, registration->m_context);
}
