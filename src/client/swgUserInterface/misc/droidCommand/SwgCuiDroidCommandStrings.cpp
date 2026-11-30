// SwgCuiDroidCommandStrings.cpp -- see SwgCuiDroidCommandStrings.h.
#include "SwgCuiDroidCommandStrings.h"

#include "UnicodeUtils.h"

namespace SwgCuiDroidCommandStrings
{
    const StringId &load_warning() { static const StringId s_id("ui_droid", "load_warning"); return s_id; }
    const StringId &unload_warning() { static const StringId s_id("ui_droid", "unload_warning"); return s_id; }
    const StringId &loaded() { static const StringId s_id("ui_droid", "loaded"); return s_id; }
    const StringId &not_enough_space() { static const StringId s_id("ui_droid", "not_enough_space"); return s_id; }
    const StringId &removed() { static const StringId s_id("ui_droid", "removed"); return s_id; }
    const StringId &no_changes() { static const StringId s_id("ui_droid", "no_changes"); return s_id; }
    const StringId &querying_chip_status() { static const StringId s_id("ui_droid", "querying_chip_status"); return s_id; }
    const StringId &changes_message_pre() { static const StringId s_id("ui_droid", "changes_message_pre"); return s_id; }
    const StringId &command_added() { static const StringId s_id("ui_droid", "command_added"); return s_id; }
    const StringId &chip_added() { static const StringId s_id("ui_droid", "chip_added"); return s_id; }
    const StringId &chip_removed() { static const StringId s_id("ui_droid", "chip_removed"); return s_id; }
    const StringId &changes_message_post() { static const StringId s_id("ui_droid", "changes_message_post"); return s_id; }

    const std::string &droidCommandPre() { static const std::string s_value("droidcommand_"); return s_value; }
    const std::string &droidProgramNameStringFile() { static const std::string s_value("space/droid_commands"); return s_value; }
    const std::string &droidIntangibleCommandChipTemplateName() { static const std::string s_value("object/intangible/data_item/shared_droid_command.iff"); return s_value; }
    const std::string &droidCommandAttributeName() { static const std::string s_value("droid_command_name"); return s_value; }
    const std::string &descriptionTable() { static const std::string s_value("cmd_d"); return s_value; }
    const Unicode::String &separator() { static const Unicode::String s_value = Unicode::narrowToWide(std::string("\n")); return s_value; }
}
