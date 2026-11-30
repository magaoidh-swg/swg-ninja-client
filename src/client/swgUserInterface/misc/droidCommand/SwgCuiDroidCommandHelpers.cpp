// SwgCuiDroidCommandHelpers.cpp -- see SwgCuiDroidCommandHelpers.h.
#include "SwgCuiDroidCommandHelpers.h"

#include "ClientObject.h"
#include "CuiDialogsUtil.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "ObjectAttributeManager.h"
#include "StringId.h"
#include "SwgCuiContainerInterface.h"
#include "SwgCuiDroidCommandStrings.h"
#include "UIData.h"
#include "UIList.h"
#include "UIText.h"
#include "UnicodeUtils.h"

namespace SwgCuiDroidCommandHelpers
{
    void setCommandDescriptionIntoText(const UIList &list, unsigned int row, UIText &text)
    {
        const std::string name = getListItemName(list, row);
        const std::string command = getDroidCommandNameFromListItemName(name);
        const StringId id(SwgCuiDroidCommandStrings::descriptionTable(), command);                  // table "cmd_d", command
        if (!id.isValid())
            CuiDialogsUtil::clearText(text);
        else
            text.SetLocalText(id.localize());
    }

    // the original copies the name of the row data, the literal "" for a row that does not exist
    std::string getListItemName(const UIList &list, unsigned int row)
    {
        const UIData *const data = list.GetDataAtRow(static_cast<long>(row));
        if (!data)
            return std::string();
        return data->GetName();
    }

    bool commandNameExistsIn(const UIList &list, const std::string &commandName)
    {
        for (int row = 0; row < list.GetRowCount(); ++row)                                          // read again every pass
        {
            const UIData *const data = list.GetDataAtRow(row);
            if (!data)
                continue;
            if (getDroidCommandNameFromListItemName(data->GetName()) == commandName)
                return true;
        }
        return false;
    }

    int getRowForCommandName(const UIList &list, const std::string &commandName)
    {
        for (int row = 0; row < list.GetRowCount(); ++row)
        {
            const UIData *const data = list.GetDataAtRow(row);
            if (!data)
                continue;
            if (getDroidCommandNameFromListItemName(data->GetName()) == commandName)
                return row;
        }
        return -1;
    }

    int getRowForListItemName(const UIList &list, const std::string &name)
    {
        for (int row = 0; row < list.GetRowCount(); ++row)
        {
            const UIData *const data = list.GetDataAtRow(row);
            if (!data)
                continue;
            if (data->GetName() == name)
                return row;
        }
        return -1;
    }

    // the object of the id (NetworkIdManager::getObjectById) through the non const asClientObject (vtable +0x40)
    bool isAChipInInventory(const std::string &networkId)
    {
        const NetworkId id(networkId);
        Object *const object = NetworkIdManager::getObjectById(id);
        if (!object)
            return false;
        const ClientObject *const clientObject = object->asClientObject();
        if (!clientObject)
            return false;
        return clientObject->getGameObjectType() == SwgCuiDroidCommandStrings::GOT_misc_droid_programming_chip;  // 0x2022
    }

    // ClientObject::getTemplateName against the string global
    bool isAChipInDatapad(const std::string &networkId)
    {
        const NetworkId id(networkId);
        Object *const object = NetworkIdManager::getObjectById(id);
        if (!object)
            return false;
        const ClientObject *const clientObject = object->asClientObject();
        if (!clientObject)
            return false;
        return SwgCuiDroidCommandStrings::droidIntangibleCommandChipTemplateName() == clientObject->getTemplateName();
    }

    bool isAChipInInventoryOrDatapad(const std::string &networkId)
    {
        return isAChipInInventory(networkId) || isAChipInDatapad(networkId);
    }

    Unicode::String getLocalizedDroidCommandName(const std::string &commandName)
    {
        const StringId id(SwgCuiDroidCommandStrings::droidProgramNameStringFile(), commandName);
        return id.localize();
    }

    std::string getDroidCommandNameFromListItemName(const std::string &rowName)
    {
        const NetworkId id(rowName);
        if (id.getValue() == 0)                                                                     // local_1c == 0 && local_18 == 0
            return rowName;
        ObjectAttributeManager::AttributeVector attributes;
        ObjectAttributeManager::getAttributes(id, attributes, true, false);                         // id, vector, forceUpdate = 1, updateIfEmpty = 0
        for (ObjectAttributeManager::AttributeVector::const_iterator i = attributes.begin(); i != attributes.end(); ++i)
        {
            if (i->first == SwgCuiDroidCommandStrings::droidCommandAttributeName())                 // the size and the bytes are compared
                return Unicode::wideToNarrow(i->second);
        }
        return std::string();
    }

    void setLocalizedListItemName(UIList &list, unsigned int row, const Unicode::String &text)
    {
        list.SetLocalText(static_cast<int>(row), text);
    }

    ClientObject *getDroidDatapad(Object &droid)
    {
        return SwgCuiContainerInterface::getObjectInSlot(droid, "datapad");
    }
}
