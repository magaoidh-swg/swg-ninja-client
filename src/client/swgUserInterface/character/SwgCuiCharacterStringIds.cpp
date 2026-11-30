// SwgCuiCharacterStringIds.cpp -- see SwgCuiCharacterStringIds.h.
#include "SwgCuiCharacterStringIds.h"

namespace
{
    const char *const cs_ui = "ui";
    const char *const cs_charsheet = "ui_charsheet";

    const SwgCuiCharacterStringIds::Entry s_entries[] =
    {
        { cs_ui, "skill_delete_you_requested", 0x19354e4u, 0x9d1210u },
        { cs_ui, "skill_delete_skill", 0x19354c8u, 0x9d1340u },
        { cs_ui, "skill_delete_confirm", 0x19354acu, 0x9d1470u },
        { cs_ui, "skill_delete_incorrect_text", 0x1935538u, 0x9d0e40u },
        { cs_ui, "skill_delete_you_entered", 0x193551cu, 0x9d0f70u },
        { cs_ui, "skill_delete_required_yes", 0x1935500u, 0x9d10a0u },
        { cs_charsheet, "homeless", 0x1983ba0u, 0xf9dd20u },
        { cs_charsheet, "married", 0x1983b84u, 0xf9de60u },
        { cs_charsheet, "unmarried", 0x1983b68u, 0xf9dfa0u },
        { cs_charsheet, "unknown", 0x1983b4cu, 0xf9e0e0u },
        { cs_charsheet, "faction_neutral", 0x1983b30u, 0xf9e220u },
        { cs_charsheet, "faction_rebelcovert", 0x1983b14u, 0xf9e360u },
        { cs_charsheet, "faction_rebeldeclared", 0x1983af8u, 0xf9e4a0u },
        { cs_charsheet, "faction_rebelonleave", 0x1983adcu, 0xf9e5e0u },
        { cs_charsheet, "faction_imperialcovert", 0x1983ac0u, 0xf9e720u },
        { cs_charsheet, "faction_imperialdeclared", 0x1983aa4u, 0xf9e860u },
        { cs_charsheet, "faction_imperialonleave", 0x1983a88u, 0xf9e9a0u },
        { cs_charsheet, "statmig_usealltpoints", 0x1983a6cu, 0xf9eae0u },
        { cs_charsheet, "badges_earned", 0x1983a50u, 0xf9ec20u },
        { cs_charsheet, "badges_unearned", 0x1983a34u, 0xf9ed60u },
        { cs_charsheet, "badges_none", 0x1983a18u, 0xf9eea0u },
        { cs_charsheet, "badges_all", 0x19839fcu, 0xf9efe0u },
    };

    const StringId &make(unsigned index)
    {
        static StringId *ids[sizeof(s_entries) / sizeof(s_entries[0])] = {};
        if (!ids[index])
            ids[index] = new StringId(s_entries[index].table, s_entries[index].text);
        return *ids[index];
    }
}

const StringId &SwgCuiCharacterStringIds::skill_delete_you_requested() { return make(0); }
const StringId &SwgCuiCharacterStringIds::skill_delete_skill() { return make(1); }
const StringId &SwgCuiCharacterStringIds::skill_delete_confirm() { return make(2); }
const StringId &SwgCuiCharacterStringIds::skill_delete_incorrect_text() { return make(3); }
const StringId &SwgCuiCharacterStringIds::skill_delete_you_entered() { return make(4); }
const StringId &SwgCuiCharacterStringIds::skill_delete_required_yes() { return make(5); }
const StringId &SwgCuiCharacterStringIds::charsheet_homeless() { return make(6); }
const StringId &SwgCuiCharacterStringIds::charsheet_married() { return make(7); }
const StringId &SwgCuiCharacterStringIds::charsheet_unmarried() { return make(8); }
const StringId &SwgCuiCharacterStringIds::charsheet_unknown() { return make(9); }
const StringId &SwgCuiCharacterStringIds::charsheet_faction_neutral() { return make(10); }
const StringId &SwgCuiCharacterStringIds::charsheet_faction_rebelcovert() { return make(11); }
const StringId &SwgCuiCharacterStringIds::charsheet_faction_rebeldeclared() { return make(12); }
const StringId &SwgCuiCharacterStringIds::charsheet_faction_rebelonleave() { return make(13); }
const StringId &SwgCuiCharacterStringIds::charsheet_faction_imperialcovert() { return make(14); }
const StringId &SwgCuiCharacterStringIds::charsheet_faction_imperialdeclared() { return make(15); }
const StringId &SwgCuiCharacterStringIds::charsheet_faction_imperialonleave() { return make(16); }
const StringId &SwgCuiCharacterStringIds::charsheet_statmig_usealltpoints() { return make(17); }
const StringId &SwgCuiCharacterStringIds::charsheet_badges_earned() { return make(18); }
const StringId &SwgCuiCharacterStringIds::charsheet_badges_unearned() { return make(19); }
const StringId &SwgCuiCharacterStringIds::charsheet_badges_none() { return make(20); }
const StringId &SwgCuiCharacterStringIds::charsheet_badges_all() { return make(21); }

const SwgCuiCharacterStringIds::Entry *SwgCuiCharacterStringIds::entries(unsigned &count)
{
    count = static_cast<unsigned>(sizeof(s_entries) / sizeof(s_entries[0]));
    return s_entries;
}
