// TangibleCustomization.cpp -- see TangibleCustomization.h.
#include "TangibleCustomization.h"

#include "AssetCustomizationManager.h"
#include "CrcStrings.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "RangedIntCustomizationVariable.h"
#include "SharedCreatureObjectTemplate.h"
#include "SharedShipObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"
#include "SlotRuleManager.h"
#include "SlottedContainer.h"

namespace
{
    // the start: the object is taken out of the world, gets a new CustomizationDataProperty and returns to the world
    // returns the customization data with a reference added, or NULL
    CustomizationData *createCustomizationDataProperty(Object &object)
    {
        const bool wasInWorld = object.isInWorld();
        if (wasInWorld)
            object.removeFromWorld();                                // vtable slot 3 (+0xc)
        CustomizationDataProperty *const property = new CustomizationDataProperty(object);
        object.addProperty(*property);
        if (wasInWorld)
            object.addToWorld();                                     // vtable slot 2 (+8)
        return property->getCustomizationData();
    }

    void createTangibleCustomizationData(const SharedTangibleObjectTemplate &objectTemplate, Object &object)
    {
        if (CustomizationData *const customizationData = createCustomizationDataProperty(object))
        {
            const TemporaryCrcString assetName(objectTemplate.getAppearanceFilename().c_str(), true);
            AssetCustomizationManager::addCustomizationVariablesForAsset(assetName, *customizationData, true);
            customizationData->release();
        }
    }

    // no world removal here; the asset name is the appearance file, or the portal layout file when the appearance name is empty
    void createShipCustomizationData(const SharedShipObjectTemplate &objectTemplate, Object &object)
    {
        CustomizationDataProperty *const property = new CustomizationDataProperty(object);
        object.addProperty(*property);
        CustomizationData *const customizationData = property->getCustomizationData();
        if (!customizationData)
            return;
        const std::string &appearanceName = objectTemplate.getAppearanceFilename();
        const std::string &assetFile = appearanceName.empty() ? objectTemplate.getPortalLayoutFilename() : appearanceName;
        const TemporaryCrcString assetName(assetFile.c_str(), true);
        AssetCustomizationManager::addCustomizationVariablesForAsset(assetName, *customizationData, false);
        customizationData->release();
    }

    void createCreatureCustomizationData(const SharedCreatureObjectTemplate &objectTemplate, Object &object)
    {
        CustomizationData *const customizationData = createCustomizationDataProperty(object);
        if (!customizationData)
            return;
        const TemporaryCrcString assetName(objectTemplate.getAppearanceFilename().c_str(), true);
        AssetCustomizationManager::addCustomizationVariablesForAsset(assetName, *customizationData, false);

        const int mappingCount = objectTemplate.getCustomizationVariableMappingCount();
        for (int i = 0; i < mappingCount; ++i)
        {
            const SharedTangibleObjectTemplate::_CustomizationVariableMapping *const mapping = objectTemplate.getCustomizationVariableMapping(i);
            if (!mapping)
                continue;
            // findVariable(source); the original calls on the result without a type check
            if (CustomizationVariable *const variable = customizationData->findVariable(mapping->getSourceVariable()))
                if (RangedIntCustomizationVariable *const rangedInt = dynamic_cast<RangedIntCustomizationVariable *>(variable))
                    rangedInt->setDependentVariable(mapping->getDependentVariable());
        }
        customizationData->release();
    }
}

// the template virtual (slot 17, +0x44) by the template's dynamic type: creature, ship, tangible; false for any
// other template class (no customization data).  Also the body behind ManufactureSchematicObject::Callbacks::ChangeAppearance's virtual call.
bool TangibleCustomization::createCustomizationData(Object &object, const SharedObjectTemplate &objectTemplate)
{
    if (const SharedCreatureObjectTemplate *const creatureTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(&objectTemplate))
        createCreatureCustomizationData(*creatureTemplate, object);
    else if (const SharedShipObjectTemplate *const shipTemplate = dynamic_cast<const SharedShipObjectTemplate *>(&objectTemplate))
        createShipCustomizationData(*shipTemplate, object);
    else if (const SharedTangibleObjectTemplate *const tangibleTemplate = dynamic_cast<const SharedTangibleObjectTemplate *>(&objectTemplate))
        createTangibleCustomizationData(*tangibleTemplate, object);
    else
        return false;
    return true;
}

// after the property of an earlier initialisation was removed
void TangibleCustomization::initializeFromTemplate(Object &object, const SharedObjectTemplate &objectTemplate, Appearance *appearance)
{
    (void)appearance;   // passes `appearance is a skeletal appearance` as the second argument; no template implementation reads it

    // the template virtual (slot 17)
    if (!createCustomizationData(object, objectTemplate))
        return;

    // every slot rule whose slot exists in the object's slotted container drives a variable
    SlottedContainer *const slotted = static_cast<SlottedContainer *>(object.getSlottedContainerProperty());
    if (!slotted)
        return;
    const int ruleCount = SlotRuleManager::getRuleCount();
    int ruleIndex = 0;
    for (; ruleIndex < ruleCount; ++ruleIndex)
        if (slotted->hasSlot(SlotRuleManager::getRule(ruleIndex).slotId))
            break;
    if (ruleIndex >= ruleCount)
        return;

    // the first matching rule: the property exists (it is created when the template did not)
    Property *property = object.getProperty(CustomizationDataProperty::getClassPropertyId());
    if (!property)
    {
        property = new CustomizationDataProperty(object);
        object.addProperty(*property);
    }
    CustomizationData *const customizationData = static_cast<CustomizationDataProperty *>(property)->getCustomizationData();
    if (!customizationData)
        return;
    for (int i = 0; i < ruleCount; ++i)
        if (slotted->hasSlot(SlotRuleManager::getRule(i).slotId))
            SlotRuleManager::addCustomizationVariableForRule(i, *customizationData);
    customizationData->release();
}

bool TangibleCustomization::applyAppearanceData(Object &object, const std::string &appearanceData)
{
    Property *const property = object.getProperty(CustomizationDataProperty::getClassPropertyId());
    if (!property)
        return false;
    CustomizationData *const customizationData = static_cast<CustomizationDataProperty *>(property)->getCustomizationData();
    if (!customizationData)
        return false;
    customizationData->loadLocalDataFromString(appearanceData);
    customizationData->release();
    return true;
}

CustomizationData *TangibleCustomization::fetchCustomizationData(const Object &object)
{
    const Property *const property = object.getProperty(CustomizationDataProperty::getClassPropertyId());
    return property ? static_cast<const CustomizationDataProperty *>(property)->getCustomizationData() : 0;
}
