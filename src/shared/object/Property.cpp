// Property.cpp -- see Property.h.
#include "Property.h"

#include <cstddef>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// stores owner at +4 and id at +8
Property::Property(PropertyId propertyId, Object &owner)
: m_owner(&owner), m_propertyId(propertyId)
{
    SWG_ORIGINAL_LAYOUT(offsetof(Property, m_owner) == 0x04 && offsetof(Property, m_propertyId) == 0x08, "Property layout recovered");
}

// sets the vptr only
Property::~Property()
{
}

void Property::initializeFirstTimeObject() {}
void Property::addToWorld() {}
void Property::removeFromWorld() {}
void Property::conclude() {}
