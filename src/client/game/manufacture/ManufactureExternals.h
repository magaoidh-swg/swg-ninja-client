// ManufactureExternals.h -- the seams between the manufacture schematic classes (this package) and the neighbouring packages that are NOT part of it.
//
//
// Everything else the manufacture classes need is called directly: ObjectTemplateList, AppearanceTemplateList, Object::setAppearance,
// CustomizationDataProperty / CustomizationData, Controller::appendMessage, MessageDispatch::Transceiver, and -- through ClientObjectExternals --
// Game::getPlayer and ClientCommandQueue::enqueueCommand.
#ifndef SWG_CLIENT_GAME_MANUFACTURE_MANUFACTUREEXTERNALS_H
#define SWG_CLIENT_GAME_MANUFACTURE_MANUFACTUREEXTERNALS_H

class Object;
class SharedTangibleObjectTemplate;

namespace ManufactureExternals
{
    struct Hooks
    {
        // SharedTangibleObjectTemplate vtable slot 17, called by ManufactureSchematicObject::Callbacks::ChangeAppearance
        // when the object has no CustomizationDataProperty yet: adds a CustomizationDataProperty to `target` and fills its
        // CustomizationData with the customization variables of the template's appearance (AssetCustomizationManager::addCustomizationVariablesForAsset
        // Default: TangibleCustomization::createCustomizationData, the reconstruction of that virtual (the template package cannot see Object).
        void (*createCustomizationDataPropertyAsNeeded)(Object &target, const SharedTangibleObjectTemplate &customTemplate);
    };

    Hooks &hooks();
    void resetHooks();
}

#endif
