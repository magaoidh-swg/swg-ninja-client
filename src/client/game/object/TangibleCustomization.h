// TangibleCustomization.h -- the customization data of tangible objects: creation from the shared object template (TangibleObject::initializeFromTemplate
// and the template virtual createCustomizationData, vtable slot 17) and the application of the appearance data string.
//
#ifndef SWG_CLIENT_GAME_OBJECT_TANGIBLECUSTOMIZATION_H
#define SWG_CLIENT_GAME_OBJECT_TANGIBLECUSTOMIZATION_H

#include <string>

class Appearance;
class CustomizationData;
class Object;
class SharedObjectTemplate;

namespace TangibleCustomization
{
    // the template virtual createCustomizationData(Object *) (slot 17): for a tangible template, for a creature template (public, the
    // manufacture schematics call it through the template); false when the template class has no customization data
    bool createCustomizationData(Object &object, const SharedObjectTemplate &objectTemplate);

    // the part after the old property was removed: template customization + the slot rule variables
    void initializeFromTemplate(Object &object, const SharedObjectTemplate &objectTemplate, Appearance *appearance);

    // true when the object has a CustomizationDataProperty (the string was applied and the caller schedules the object for alter)
    bool applyAppearanceData(Object &object, const std::string &appearanceData);

    // the caller owns one reference (CustomizationData::release); NULL when the object has no CustomizationDataProperty.  The original also has a non-const
    // twin (Object::getProperty + CustomizationDataProperty::getCustomizationData, the same reference added): the same function here
    CustomizationData *fetchCustomizationData(const Object &object);
}

#endif
