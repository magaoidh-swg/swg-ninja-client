#ifndef SWG_CREATION_CUSTOMIZATION_BINDINGS_H
#define SWG_CREATION_CUSTOMIZATION_BINDINGS_H
#include "SwgCuiAvatarCustomizationBase.h"
class CustomizationData;
class Object;
namespace CreationCustomizationBindings
{
    // Install after the application has supplied its viewer services.
    void install();
    void remove();
    bool createGroup(Object *object, CustomizationData &data, const std::string &speciesGender, const std::string &name,
                     const CustomizationManager::CustomizationVector &customizations, SwgCuiAvatarCustomizationBase::CustomizationGroup &out);
    void randomizeGroup(SwgCuiAvatarCustomizationBase::CustomizationGroup &group, bool groupOnly);
    int incrementGroup(SwgCuiAvatarCustomizationBase::CustomizationGroup &group, const Object &object, float increment);
}
#endif
