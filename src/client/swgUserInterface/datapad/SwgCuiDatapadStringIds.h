// SwgCuiDatapadStringIds.h -- the StringIds the planet map and the quest journal of this library use.
//
// Every one is a static StringId(<table>, <text>) of the original (constructor, one 0x1c byte global each, built by a static initialiser of its translation
// unit); this package keeps one object per id.  The address of the original global and of its initialiser is given per accessor; tests/swgCuiDatapad compares the
// (table, text) pairs with the strings of the original initialisers.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADSTRINGIDS_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADSTRINGIDS_H

#include "StringId.h"

namespace SwgCuiDatapadStringIds
{
    // table "ui_planet_map" -- SwgCuiPlanetMap (static initialisers, 256 bytes each)
    const StringId &tree_all();
    const StringId &tooltip_map();
    const StringId &waiting_locations();
    const StringId &popup_waypoint_create();
    const StringId &popup_waypoint_destroy();
    const StringId &popup_waypoint_activate();
    const StringId &popup_waypoint_deactivate();
    const StringId &popup_waypoint_set_name();
    // table "ui_quest" -- SwgCuiQuestJournal
    const StringId &no_quests();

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
