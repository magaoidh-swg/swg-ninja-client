// CraftSlotMatch.h -- which options of a draft schematic slot an object can fill, and the helpers the assembly page builds on it.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTSLOTMATCH_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTSLOTMATCH_H

#include "Unicode.h"

#include <string>
#include <vector>

class ClientObject;
class ResourceContainerObject;

namespace CraftSlotMatch
{
    // Appends to `validOptions` the index of every option of slot `slotIndex` the object can fill; returns whether something was appended (false for a slot index
    // outside the slot vector, and for a template ingredient whose object has no template at all).
    bool getValidSlotOptions(const ClientObject &objectToInsert, int slotIndex, std::vector<int> &validOptions);

    // the container holds the resource named `resourceClass` or one that derives from that class (Universe::derivesFromResource over the parent class name)
    bool resourceDerivesFrom(const ResourceContainerObject &container, const Unicode::String &resourceClass);

    // CuiCraftManager::objectDerivesFromTemplate: the object's own template derives from the named one
    bool objectDerivesFromTemplate(const ClientObject &object, const std::string &potentialAncestorName);

    // the bit of TangibleObject::getCondition that marks a crafted item ((condition >> 13) & 1)
    const unsigned int cs_craftedCondition = 0x2000;
}

#endif
