#include "CuiCharacterHairManager.h"
#include "ClientObject.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "CustomizationData.h"
#include "DataTable.h"
#include "IffSource.h"
#include "Object.h"
#include "ObjectTemplateList.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "TangibleCustomization.h"
#include "Fatal.h"

namespace
{
    Object *getHair(Object &object)
    {
        SlottedContainer *slots = ContainerInterface::getSlottedContainer(object);
        Container::ContainerErrorCode error = Container::CEC_Success;
        return slots ? slots->getObjectInSlot(SlotIdManager::findSlotId("hair"), error).getObject() : nullptr;
    }
}
bool CuiCharacterHairManager::loadHairStyles(const std::string &playerTemplate, std::vector<std::string> &styles, std::string &defaultHair, int skillModValue)
{
    if (playerTemplate.empty()) return false;
    Iff tableIff;
    if (!IffSource::open("datatables/customization/hair_assets_skill_mods.iff", tableIff, false)) return false;
    DataTable table;
    table.load(tableIff);
    for (int row = 0; row < table.getNumRows(); ++row)
        if (table.getStringValue(1, row) == playerTemplate &&
            (skillModValue ? table.getIntValue(2, row) <= skillModValue : table.getIntValue(3, row) != 0))
            styles.push_back(table.getStringValue(0, row));
    Iff iff;
    if (!IffSource::open("creation/default_pc_hairstyles.iff", iff, true))
    {
        WarningStrictFatal("Specified default hairstyle file 'creation/default_pc_hairstyles.iff' could not be opened.");
        return false;
    }
    if (!iff.enterForm(TAG_STR("HAIR")))
    {
        WarningStrictFatal("default hairstyle file 'creation/default_pc_hairstyles.iff' no HAIR form");
        return false;
    }
    if (!iff.enterForm(TAG_STR("0000")))
    {
        WarningStrictFatal("default hairstyle file 'creation/default_pc_hairstyles.iff' no 0000 form");
        return false;
    }
    bool found = false;
    while (!found && iff.enterForm(TAG_STR("PTMP")))
    {
        std::string name;
        if (iff.enterChunk(TAG_STR("NAME")))
        {
            name = iff.read_string();
            iff.exitChunk();
        }
        if (name == playerTemplate)
        {
            found = true;
            if (iff.enterChunk(TAG_STR("DEFA")))
            {
                defaultHair = iff.read_string();
                iff.exitChunk();
            }
            if (iff.enterChunk(TAG_STR("ITMS")))
            {
                while (iff.getChunkLengthLeft())
                    iff.read_string();
                iff.exitChunk();
            }
        }
        iff.exitForm();
    }
    // Original returns true for an absent PTMP after warning; it does not clear a caller's output.
    if (!found) Warning("Hairstyles: No PTMP form for '%s'", playerTemplate.c_str());
    return true;
}
bool CuiCharacterHairManager::setupDefaultHair(Object &object)
{
    std::vector<std::string> styles;
    std::string name;
    if (!loadHairStyles(object.getObjectTemplateName(), styles, name, 0)) return false;
    if (name.empty()) return true;
    ClientObject *hair = dynamic_cast<ClientObject *>(ObjectTemplateList::createObject(name));
    if (!hair)
    {
        Warning("Invalid hair template: '%s'", name.c_str());
        return false;
    }
    hair->endBaselines();
    SlottedContainer *slots = ContainerInterface::getSlottedContainer(object);
    if (slots)
    {
        int arrangement = -1;
        Container::ContainerErrorCode error = Container::CEC_Success;
        if (!slots->getFirstUnoccupiedArrangement(*hair, arrangement, error))
        {
            Warning("Unable to equip hair: '%s'", name.c_str());
            return false;
        }
        ClientObject *client = dynamic_cast<ClientObject *>(&object);
        if (!client || !ContainerInterface::transferItemToSlottedContainer(*client, *hair, arrangement))
        {
            Warning("Unable to equip hair: '%s'", name.c_str());
            return false;
        }
    }
    return true;
}
void CuiCharacterHairManager::replaceHair(Object &object, Object *hair, bool destroyOldHair)
{
    Object *old = getHair(object);
    if (old)
    {
        Container *container = ContainerInterface::getContainer(object);
        Container::ContainerErrorCode error = Container::CEC_Success;
        if (container && container->remove(*old, error))
        {
            if (old->alter(1.0f) != 0.0f) old->conclude();
        }
        else if (container) Warning("Unable to remove dest hair");
    }
    if (hair)
    {
        SlottedContainer *slots = ContainerInterface::getSlottedContainer(object);
        if (slots)
        {
            int arrangement = -1;
            Container::ContainerErrorCode error = Container::CEC_Success;
            if (!slots->getFirstUnoccupiedArrangement(*hair, arrangement, error)) Warning("Unable to attach new hair to clone");
            slots->add(*hair, arrangement, error);
        }
    }
    if (old)
    {
        if (object.alter(1.0f) != 0.0f) object.conclude();
        if (destroyOldHair) delete old;
    }
}
void CuiCharacterHairManager::copyHair(Object &source, Object &destination)
{
    Object *old = getHair(source);
    Object *copy = old ? ObjectTemplateList::createObject(old->getObjectTemplateName()) : nullptr;
    if (copy)
    {
        CustomizationData *data = TangibleCustomization::fetchCustomizationData(*old);
        if (data)
        {
            std::string appearance;
            appearance = data->writeLocalDataToString();
            data->release();
            TangibleCustomization::applyAppearanceData(*copy, appearance);
        }
        if (ClientObject *client = dynamic_cast<ClientObject *>(copy)) client->endBaselines();
    }
    replaceHair(destination, copy, true);
}
