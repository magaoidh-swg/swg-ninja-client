// CustomizationDataProperty.h -- the property that attaches an object's CustomizationData (the per-object appearance variables) to it.
//
#ifndef SWG_SHARED_OBJECT_CUSTOMIZATIONDATAPROPERTY_H
#define SWG_SHARED_OBJECT_CUSTOMIZATIONDATAPROPERTY_H

#include "Property.h"

class CustomizationData;

class CustomizationDataProperty : public Property
{
public:
    static PropertyId getClassPropertyId();

    explicit CustomizationDataProperty(Object &owner);
    virtual ~CustomizationDataProperty();

    CustomizationData *getCustomizationData() const;     // the caller gets its own reference

private:
    CustomizationDataProperty();
    CustomizationDataProperty(const CustomizationDataProperty &);
    CustomizationDataProperty &operator=(const CustomizationDataProperty &);

    CustomizationData *m_customizationData;   // +0xc
};

#endif
