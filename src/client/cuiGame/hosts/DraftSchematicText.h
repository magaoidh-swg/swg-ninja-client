// DraftSchematicText.h -- the text and rating builders of DraftSchematicInfo / DraftSchematicManager that the crafting pages show: the draft description (header, description,
// attribute list with the ingredient slots and the resource weights), the slot and option descriptions of the assembly page and the resource match rating of the resource list.
//
#ifndef SWG_CLIENT_CUIGAME_HOSTS_DRAFTSCHEMATICTEXT_H
#define SWG_CLIENT_CUIGAME_HOSTS_DRAFTSCHEMATICTEXT_H

#include "DraftSchematicInfo.h"
#include "NetworkId.h"
#include "Unicode.h"

class ClientObject;
class ManufactureSchematicObject;
class ResourceContainerObject;

namespace DraftSchematicText
{
    float calculateResourceMatch(const DraftSchematicInfo &info, const NetworkId &resourceType);

    bool formatDescription(const DraftSchematicInfo &info, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs,
                           bool minimalAttribs, ResourceContainerObject *considerResource);
    void formatAttribs(const DraftSchematicInfo &info, Unicode::String &attribs, bool minimal, ResourceContainerObject *considerResource);
    bool formatDraftAttribWeights(const DraftSchematicInfo &info, Unicode::String &draftAttribs, const Unicode::String &expNameFilter, bool showWeights,
                                  ResourceContainerObject *considerResource);

    void createSlotDescription(const DraftSlot &slot, const ManufactureSchematicObject *manufactureSchematic, Unicode::String &slotName, Unicode::String &slotDesc,
                               Unicode::String &optionDesc);
    bool createOptionDescription(const DraftSlot &slot, const ManufactureSchematicObject *manufactureSchematic, int optionIndex, Unicode::String &str, bool printName,
                                 bool printDescription);

    // the info of the draft object (DraftSchematicManager::findDraftSchematicForObject); when it has a newer frame than `frame` (or frame is 0) the three
    // strings are cleared, the info asks for its slots and weights and formatDescription runs.  false when nothing was (re)built.
    bool formatDescriptionIfNewer(const ClientObject &draftObject, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs, bool minimal, int &frame,
                                  ResourceContainerObject *considerResource);

    // test support: the resource attribute table of is built once; forget it
    void resetAttributeTableForTest();
    bool isAttributeTableBuiltForTest();
}

#endif
