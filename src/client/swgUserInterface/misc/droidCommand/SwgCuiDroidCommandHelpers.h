// SwgCuiDroidCommandHelpers.h -- the helper unit of the droid command screen: list row text and name accessors, the
// "is this id a program chip / a command item" tests, the command name of a list row and its localized text.
//
// A row of the two lists is named by the thing it stands for: the decimal NetworkId of a program chip or of a command item (a data item of the droid), or the plain name of a
// command the player has ("droidcommand_<x>").  The functions of this unit resolve such a name:
//   setCommandDescriptionIntoText getListItemName commandNameExistsIn getRowForCommandName getRowForListItemName
//   isAChipInInventory isAChipInDatapad isAChipInInventoryOrDatapad getLocalizedDroidCommandName getDroidCommandNameFromListItemName
//   setLocalizedListItemName getDroidDatapad
// the static initialisers of the globals, and their atexit stubs belong to SwgCuiDroidCommand.cpp / the strings.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMANDHELPERS_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMANDHELPERS_H

#include "Unicode.h"

#include <string>

class ClientObject;
class Object;
class UIList;
class UIText;

namespace SwgCuiDroidCommandHelpers
{
    // the description of the command a row stands for.  StringId("cmd_d", getDroidCommandNameFromListItemName(getListItemName(list, row))): without a valid id (an empty command name) the
    // text is cleared (UIText::Clear), else it shows the localized description (UIText::SetLocalText)
    void setCommandDescriptionIntoText(const UIList &list, unsigned int row, UIText &text);
    // the name of the row (UIBaseObject +8 of the row data); the empty string for a row without data
    std::string getListItemName(const UIList &list, unsigned int row);
    // some row of the list stands for the command (getDroidCommandNameFromListItemName of the row name equals it)
    bool commandNameExistsIn(const UIList &list, const std::string &commandName);
    // the first such row, -1 (0xFFFFFFFF) when there is none
    int getRowForCommandName(const UIList &list, const std::string &commandName);
    // the first row whose RAW name equals `name`, -1 when there is none
    int getRowForListItemName(const UIList &list, const std::string &name);
    // the NetworkId written in the string is an object of the game object type misc_droid_programming_chip (0x2022)
    bool isAChipInInventory(const std::string &networkId);
    // an object whose template is "object/intangible/data_item/shared_droid_command.iff"
    bool isAChipInDatapad(const std::string &networkId);
    // either of the two
    bool isAChipInInventoryOrDatapad(const std::string &networkId);
    // StringId("space/droid_commands", commandName).localize
    Unicode::String getLocalizedDroidCommandName(const std::string &commandName);
    // the command a row name stands for.  A name that is not a NetworkId (NetworkId::NetworkId(string) reads 0) is the command itself; a NetworkId
    // names the "droid_command_name" attribute of the object (ObjectAttributeManager::getAttributes with forceUpdate, narrowed), the empty string while
    // the attributes are unknown.
    std::string getDroidCommandNameFromListItemName(const std::string &rowName);
    // UIList::SetLocalText
    void setLocalizedListItemName(UIList &list, unsigned int row, const Unicode::String &text);
    // the object in the "datapad" slot of the droid (ContainerInterface::getObjectInSlot)
    ClientObject *getDroidDatapad(Object &droid);
}

#endif
