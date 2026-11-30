// SwgCuiCharacterStringIds.h -- the StringIds the character sheet / skills / experience monitor screens of this library use.
//
// Every one is a static StringId(<table>, <text>) of the original (constructor, one 0x1c byte global each, built by a static initialiser of its translation
// unit; the original repeats the whole CuiStringIds table in every translation unit that includes the header, this library keeps one object per id).
// tests/swgCuiCharacter/swgcui_character_unit_test compares the (table, text) pairs with the strings of the
// original initialisers.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERSTRINGIDS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERSTRINGIDS_H

#include "StringId.h"

namespace SwgCuiCharacterStringIds
{
    // table "ui" -- CuiDeleteSkillConfirmation
    const StringId &skill_delete_you_requested();
    const StringId &skill_delete_skill();
    const StringId &skill_delete_confirm();
    const StringId &skill_delete_incorrect_text();
    const StringId &skill_delete_you_entered();
    const StringId &skill_delete_required_yes();

    // table "ui_charsheet" -- SwgCuiCharacterSheet (static initialisers, 258 bytes each)
    const StringId &charsheet_homeless();
    const StringId &charsheet_married();
    const StringId &charsheet_unmarried();
    const StringId &charsheet_unknown();
    const StringId &charsheet_faction_neutral();
    const StringId &charsheet_faction_rebelcovert();
    const StringId &charsheet_faction_rebeldeclared();
    const StringId &charsheet_faction_rebelonleave();
    const StringId &charsheet_faction_imperialcovert();
    const StringId &charsheet_faction_imperialdeclared();
    const StringId &charsheet_faction_imperialonleave();
    const StringId &charsheet_statmig_usealltpoints();
    const StringId &charsheet_badges_earned();
    const StringId &charsheet_badges_unearned();
    const StringId &charsheet_badges_none();
    const StringId &charsheet_badges_all();

    struct Entry
    {
        const char *table;
        const char *text;
        unsigned address;       // the global of the original
        unsigned initialiser;   // its static initialiser
    };
    // every id above, in declaration order, for the manifest test
    const Entry *entries(unsigned &count);
}

#endif
