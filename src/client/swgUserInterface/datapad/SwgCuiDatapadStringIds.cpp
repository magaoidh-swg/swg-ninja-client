// SwgCuiDatapadStringIds.cpp -- see SwgCuiDatapadStringIds.h.
#include "SwgCuiDatapadStringIds.h"

namespace
{
    const char *const cs_planetMap = "ui_planet_map";
    const char *const cs_quest = "ui_quest";

    const SwgCuiDatapadStringIds::Entry s_entries[] =
    {
        { cs_planetMap, "tree_all", 0x1964154u, 0xd6ea00u },
        { cs_planetMap, "tooltip_map", 0x1964138u, 0xd6eb30u },
        { cs_planetMap, "waiting_locations", 0x196411cu, 0xd6ec60u },
        { cs_planetMap, "popup_waypoint_create", 0x1964100u, 0xd6ed90u },
        { cs_planetMap, "popup_waypoint_destroy", 0x19640e4u, 0xd6eec0u },
        { cs_planetMap, "popup_waypoint_activate", 0x19640c8u, 0xd6eff0u },
        { cs_planetMap, "popup_waypoint_deactivate", 0x19640acu, 0xd6f120u },
        { cs_planetMap, "popup_waypoint_set_name", 0x1964090u, 0xd6f250u },
        { cs_quest, "no_quests", 0x19673a8u, 0xdb3850u },
    };

    const StringId &make(unsigned index)
    {
        static StringId *ids[sizeof(s_entries) / sizeof(s_entries[0])] = {};
        if (!ids[index])
            ids[index] = new StringId(s_entries[index].table, s_entries[index].text);
        return *ids[index];
    }
}

const StringId &SwgCuiDatapadStringIds::tree_all() { return make(0); }
const StringId &SwgCuiDatapadStringIds::tooltip_map() { return make(1); }
const StringId &SwgCuiDatapadStringIds::waiting_locations() { return make(2); }
const StringId &SwgCuiDatapadStringIds::popup_waypoint_create() { return make(3); }
const StringId &SwgCuiDatapadStringIds::popup_waypoint_destroy() { return make(4); }
const StringId &SwgCuiDatapadStringIds::popup_waypoint_activate() { return make(5); }
const StringId &SwgCuiDatapadStringIds::popup_waypoint_deactivate() { return make(6); }
const StringId &SwgCuiDatapadStringIds::popup_waypoint_set_name() { return make(7); }
const StringId &SwgCuiDatapadStringIds::no_quests() { return make(8); }

const SwgCuiDatapadStringIds::Entry *SwgCuiDatapadStringIds::entries(unsigned &count)
{
    count = static_cast<unsigned>(sizeof(s_entries) / sizeof(s_entries[0]));
    return s_entries;
}
