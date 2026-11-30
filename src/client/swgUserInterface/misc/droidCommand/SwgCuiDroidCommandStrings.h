// SwgCuiDroidCommandStrings.h -- the file-scope constants of the SwgCuiDroidCommand translation unit: the twelve StringIds of the "ui_droid"
// table and the std::string / Unicode::String statics the screen compares and formats with.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMANDSTRINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMANDSTRINGS_H

#include "StringId.h"
#include "Unicode.h"

#include <string>

namespace SwgCuiDroidCommandStrings
{
    // ---- the StringIds, table "ui_droid" (global address, initialiser) ---------------------------------------------------------------------------------------------------
    const StringId &load_warning();                                                                 // confirmation text of loading a program chip
    const StringId &unload_warning();                                                               // confirmation text of unloading a command the player does not own
    const StringId &loaded();                                                                       // the marker appended to a left list row whose command is on the droid
    const StringId &not_enough_space();                                                             // the info box "the droid has no room for this program"
    const StringId &removed();                                                                      // the marker of a command unloaded in this session
    const StringId &no_changes();                                                                   // the info box when OK would change nothing
    const StringId &querying_chip_status();                                                         // the row text of a chip whose attributes have not arrived
    const StringId &changes_message_pre();                                                          // the head of the confirmation of the changes
    const StringId &command_added();                                                                // a plain command added
    const StringId &chip_added();                                                                   // a program chip loaded
    const StringId &chip_removed();                                                                 // a program removed
    const StringId &changes_message_post();                                                         // the tail of the confirmation of the changes

    // ---- the strings ---------------------------------------------------------------------------------------------------------------------------------------------------
    const std::string &droidCommandPre();                                                           // "droidcommand_": the player commands that program a droid contain it
    const std::string &droidProgramNameStringFile();                                                // "space/droid_commands": the table of the command names
    const std::string &droidIntangibleCommandChipTemplateName();                                    // "object/intangible/data_item/shared_droid_command.iff"
    const std::string &droidCommandAttributeName();                                                 // "droid_command_name": the attribute of a chip / command item that names the command
    const std::string &descriptionTable();                                                          // "cmd_d" (a shared literal): the table of the command descriptions (StringId("cmd_d", <command>))
    const Unicode::String &separator();                                                             // "\n"

    // the game object type of a droid program chip ("misc_droid_programming_chip", ClientObject::getGameObjectType ...)
    enum { GOT_misc_droid_programming_chip = 0x2022, GOT_tool_crafting = 0x8001 };
}

#endif
