// CuiStringIdsMission.cpp -- see CuiStringIdsMission.h.
#include "CuiStringIdsMission.h"

#include "CuiStringIdsOverlays.h"

namespace
{
    const char *const cs_table = "ui_mission";

    const CuiStringIdsMission::Entry s_entries[] =
    {
        { cs_table, "wait_list", 0x1932240u, 0x9760b0u },
        { cs_table, "wait_details", 0x193225cu, 0x975f80u },
        { cs_table, "wait_accept", 0x1932294u, 0x975d20u },
        { cs_table, "wait_remove", 0x1932224u, 0x9761e0u },
        { cs_table, "confirm_accept", 0x19325c0u, 0x973ab0u },
        { cs_table, "confirm_remove", 0x1932588u, 0x973d10u },
        { cs_table, "recon_tab", 0x1955f20u, 0xc92a60u },
        { cs_table, "assassin_tab", 0x1955f3cu, 0xc92920u },
        { cs_table, "hunting_tab", 0x1955f58u, 0xc927e0u },
        { cs_table, "survey_tab", 0x1955f74u, 0xc926a0u },
        { cs_table, "crafting_tab", 0x1955f90u, 0xc92560u },
        { cs_table, "dancer_tab", 0x1955facu, 0xc92420u },
        { cs_table, "musician_tab", 0x1955fc8u, 0xc922e0u },
        { cs_table, "bounty_tab", 0x1955fe4u, 0xc921a0u },
        { cs_table, "deliver_tab", 0x1956000u, 0xc92060u },
        { cs_table, "destroy_tab", 0x195601cu, 0xc91f20u },
        { cs_table, "err_no_mission_selected", 0x195632cu, 0xc8fc80u },
        { cs_table, "waypoint_deactivate", 0x1956818u, 0xca2a60u },
        { cs_table, "waypoint_activate", 0x1956834u, 0xca2920u },
        { cs_table, "dynamic_mission", 0x1956850u, 0xca27e0u },
        { cs_table, "unknown_planet", 0x1956888u, 0xca2560u },
        { cs_table, "success_rate", 0x1956a48u, 0xca1160u },
        { cs_table, "table_title", 0x1973510u, 0xe8b530u },
        { cs_table, "table_start", 0x1973564u, 0xe8b1a0u },
        { cs_table, "table_payment", 0x1973580u, 0xe8b070u },
        { cs_table, "table_creator", 0x197359cu, 0xe8af40u },
        { cs_table, "unknown_planet", 0x1973468u, 0xe8bc50u },
    };

}

// The objects are the ones of CuiStringIdsMissionUi (cuiGame/overlays/CuiStringIdsOverlays): every TU copy of the original holds the same (table, text) pair,
// so one object per id serves all of them; the per-TU globals and initialisers above stay as the manifest the differential test runs.
const StringId &CuiStringIdsMission::wait_list() { return CuiStringIdsMissionUi::wait_list(); }
const StringId &CuiStringIdsMission::wait_details() { return CuiStringIdsMissionUi::wait_details(); }
const StringId &CuiStringIdsMission::wait_accept() { return CuiStringIdsMissionUi::wait_accept(); }
const StringId &CuiStringIdsMission::wait_remove() { return CuiStringIdsMissionUi::wait_remove(); }
const StringId &CuiStringIdsMission::confirm_accept() { return CuiStringIdsMissionUi::confirm_accept(); }
const StringId &CuiStringIdsMission::confirm_remove() { return CuiStringIdsMissionUi::confirm_remove(); }
const StringId &CuiStringIdsMission::recon_tab() { return CuiStringIdsMissionUi::recon_tab(); }
const StringId &CuiStringIdsMission::assassin_tab() { return CuiStringIdsMissionUi::assassin_tab(); }
const StringId &CuiStringIdsMission::hunting_tab() { return CuiStringIdsMissionUi::hunting_tab(); }
const StringId &CuiStringIdsMission::survey_tab() { return CuiStringIdsMissionUi::survey_tab(); }
const StringId &CuiStringIdsMission::crafting_tab() { return CuiStringIdsMissionUi::crafting_tab(); }
const StringId &CuiStringIdsMission::dancer_tab() { return CuiStringIdsMissionUi::dancer_tab(); }
const StringId &CuiStringIdsMission::musician_tab() { return CuiStringIdsMissionUi::musician_tab(); }
const StringId &CuiStringIdsMission::bounty_tab() { return CuiStringIdsMissionUi::bounty_tab(); }
const StringId &CuiStringIdsMission::deliver_tab() { return CuiStringIdsMissionUi::deliver_tab(); }
const StringId &CuiStringIdsMission::destroy_tab() { return CuiStringIdsMissionUi::destroy_tab(); }
const StringId &CuiStringIdsMission::err_no_mission_selected() { return CuiStringIdsMissionUi::err_no_mission_selected(); }
const StringId &CuiStringIdsMission::waypoint_deactivate() { return CuiStringIdsMissionUi::waypoint_deactivate(); }
const StringId &CuiStringIdsMission::waypoint_activate() { return CuiStringIdsMissionUi::waypoint_activate(); }
const StringId &CuiStringIdsMission::dynamic_mission() { return CuiStringIdsMissionUi::dynamic_mission(); }
const StringId &CuiStringIdsMission::unknown_planet() { return CuiStringIdsMissionUi::unknown_planet(); }
const StringId &CuiStringIdsMission::success_rate() { return CuiStringIdsMissionUi::success_rate(); }
const StringId &CuiStringIdsMission::table_title() { return CuiStringIdsMissionUi::table_title(); }
const StringId &CuiStringIdsMission::table_start() { return CuiStringIdsMissionUi::table_start(); }
const StringId &CuiStringIdsMission::table_payment() { return CuiStringIdsMissionUi::table_payment(); }
const StringId &CuiStringIdsMission::table_creator() { return CuiStringIdsMissionUi::table_creator(); }
const StringId &CuiStringIdsMission::table_unknown_planet() { return CuiStringIdsMissionUi::unknown_planet(); }

const CuiStringIdsMission::Entry *CuiStringIdsMission::entries(unsigned &count)
{
    count = static_cast<unsigned>(sizeof(s_entries) / sizeof(s_entries[0]));
    return s_entries;
}
