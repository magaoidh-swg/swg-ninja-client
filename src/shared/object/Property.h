// Property.h -- base class of everything that can be attached to an Object with Object::addProperty.
//
#ifndef SWG_SHARED_OBJECT_PROPERTY_H
#define SWG_SHARED_OBJECT_PROPERTY_H

#include "PropertyId.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;

class Property
{
public:
    virtual ~Property() = 0;                    // slot 0 (pure in the original vtable)
    virtual void initializeFirstTimeObject();
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void conclude();

    Object &getOwner() { return *m_owner; }
    const Object &getOwner() const { return *m_owner; }
    PropertyId getPropertyId() const { return m_propertyId; }

protected:
    Property(PropertyId propertyId, Object &owner);

private:
    Property();
    Property(const Property &);
    Property &operator=(const Property &);

    Object    *m_owner;        // +4
    PropertyId m_propertyId;   // +8
};

SWG_ORIGINAL_LAYOUT(sizeof(Property) == 0xc, "Property is 0xc bytes (vptr, owner, id)");

#endif
