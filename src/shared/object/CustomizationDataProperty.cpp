// CustomizationDataProperty.cpp -- see CustomizationDataProperty.h.
#include "CustomizationDataProperty.h"

#include "ObjectExternals.h"

PropertyId CustomizationDataProperty::getClassPropertyId() { return PropertyIds::customizationDataProperty; }

CustomizationDataProperty::CustomizationDataProperty(Object &owner)
    : Property(getClassPropertyId(), owner), m_customizationData(ObjectExternals::hooks().customizationDataCreate(&owner))
{
    if (m_customizationData)
        ObjectExternals::hooks().customizationDataFetch(m_customizationData);   // ++*data
}

CustomizationDataProperty::~CustomizationDataProperty()
{
    if (m_customizationData)
        ObjectExternals::hooks().releaseCustomizationData(m_customizationData);
}

CustomizationData *CustomizationDataProperty::getCustomizationData() const
{
    if (m_customizationData)
        ObjectExternals::hooks().customizationDataFetch(m_customizationData);
    return m_customizationData;
}
