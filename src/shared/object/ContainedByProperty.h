// ContainedByProperty.h -- the property every containable object carries to say which container object holds it.
//
#ifndef SWG_SHARED_OBJECT_CONTAINEDBYPROPERTY_H
#define SWG_SHARED_OBJECT_CONTAINEDBYPROPERTY_H

#include "CachedNetworkId.h"
#include "Property.h"

class Object;

class ContainedByProperty : public Property
{
public:
    static PropertyId getClassPropertyId();

    ContainedByProperty(Object &thisObject, Object *containedByObject);
    virtual ~ContainedByProperty();

    Object *getContainedBy() const;
    const NetworkId &getContainedByNetworkId() const;
    void setContainedBy(const NetworkId &id, bool local = true);

private:
    ContainedByProperty();
    ContainedByProperty(const ContainedByProperty &);
    ContainedByProperty &operator=(const ContainedByProperty &);

    CachedNetworkId m_containedBy;   // +0x10
};

#endif
