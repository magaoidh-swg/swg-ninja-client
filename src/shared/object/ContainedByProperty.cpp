// ContainedByProperty.cpp -- see ContainedByProperty.h.
#include "ContainedByProperty.h"

#include "Object.h"

PropertyId ContainedByProperty::getClassPropertyId() { return PropertyIds::containedByProperty; }

ContainedByProperty::ContainedByProperty(Object &thisObject, Object *containedByObject)
    : Property(getClassPropertyId(), thisObject), m_containedBy()
{
    if (containedByObject)
        m_containedBy = CachedNetworkId(*containedByObject);
}

ContainedByProperty::~ContainedByProperty() {}

Object *ContainedByProperty::getContainedBy() const { return m_containedBy.getObject(); }

const NetworkId &ContainedByProperty::getContainedByNetworkId() const { return m_containedBy.getNetworkId(); }

void ContainedByProperty::setContainedBy(const NetworkId &id, bool local)
{
    if (m_containedBy != id)
    {
        const NetworkId oldValue = m_containedBy.getNetworkId();
        m_containedBy = id;
        getOwner().containedByModified(oldValue, id, local);
    }
}
