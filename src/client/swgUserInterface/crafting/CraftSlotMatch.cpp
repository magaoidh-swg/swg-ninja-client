// CraftSlotMatch.cpp -- see CraftSlotMatch.h (CuiCraftManager::getValidSlotOptions).
#include "CraftSlotMatch.h"

#include "ClientObject.h"
#include "CraftingHost.h"
#include "Fatal.h"
#include "FactoryObject.h"
#include "ObjectTemplate.h"
#include "ResourceContainerObject.h"
#include "TangibleObject.h"
#include "Universe.h"
#include "UnicodeUtils.h"

namespace
{
    // the Warning of the original passes the narrowed localized name
    std::string narrowName(const ClientObject &object) { return Unicode::wideToNarrow(object.getLocalizedName()); }
}

bool CraftSlotMatch::getValidSlotOptions(const ClientObject &objectToInsert, int slotIndex, std::vector<int> &validOptions)
{
    const DraftSlot *const slot = CraftingHost::get().getSlot(slotIndex);
    if (!slot)
        return false;

    const size_t oldSize = validOptions.size();

    int index = 0;
    for (std::vector<DraftSlotOption>::const_iterator it = slot->options.begin(); it != slot->options.end(); ++it, ++index)
    {
        const DraftSlotOption &option = *it;
        const ResourceContainerObject *const resourceContainer = dynamic_cast<const ResourceContainerObject *>(&objectToInsert);

        switch (option.type)
        {
        case Crafting::IT_resourceType:
            if (resourceContainer && resourceContainer->getResourceName() == option.ingredient)
                validOptions.push_back(index);
            break;

        case Crafting::IT_resourceClass:
            if (resourceContainer && resourceDerivesFrom(*resourceContainer, option.ingredient))
                validOptions.push_back(index);
            break;

        case Crafting::IT_item:
            if (objectToInsert.getLocalizedName() == option.ingredient)
                validOptions.push_back(index);
            break;

        case Crafting::IT_template:
        case Crafting::IT_templateGeneric:
        case Crafting::IT_schematic:
        case Crafting::IT_schematicGeneric:
        {
            if (option.type != Crafting::IT_templateGeneric)
            {
                // only a crafted item can be used
                const TangibleObject *const tangible = objectToInsert.asTangibleObject();
                if (tangible && !tangible->hasCondition(cs_craftedCondition))
                    continue;
            }

            const ObjectTemplate *objectTemplateToInsert = nullptr;
            const FactoryObject *const factory = dynamic_cast<const FactoryObject *>(&objectToInsert);
            if (factory)
            {
                objectTemplateToInsert = factory->getContainedObjectTemplate();
                if (!objectTemplateToInsert)
                {
                    Warning("factory object [%s] has null template", narrowName(objectToInsert).c_str());
                    return false;
                }
            }
            else
                objectTemplateToInsert = objectToInsert.getObjectTemplate();

            if (!objectTemplateToInsert)
            {
                Warning("crafting ingredient [%s] has null template", narrowName(objectToInsert).c_str());
                return false;
            }

            if (objectTemplateToInsert->derivesFrom(Unicode::wideToNarrow(option.ingredient)))
                validOptions.push_back(index);
            break;
        }

        default:
            break;
        }
    }

    return oldSize < validOptions.size();
}

bool CraftSlotMatch::resourceDerivesFrom(const ResourceContainerObject &container, const Unicode::String &resourceClass)
{
    if (container.getResourceName().empty())
        return false;

    if (container.getParentName().empty())
    {
        Warning("resource container of [%s] has an empty parent string", Unicode::wideToNarrow(container.getResourceName()).c_str());
        return false;
    }

    if (container.getResourceName() == resourceClass)
        return true;

    return Universe::getInstance().derivesFromResource(Unicode::wideToNarrow(resourceClass), container.getParentName());
}

bool CraftSlotMatch::objectDerivesFromTemplate(const ClientObject &object, const std::string &potentialAncestorName)
{
    const ObjectTemplate *const testTemplate = object.getObjectTemplate();
    if (testTemplate)
        return testTemplate->derivesFrom(potentialAncestorName);
    return false;
}
