// CuiStringIdsMission.h -- the StringIds of the string table "ui_mission" that the mission terminal screens and CuiMissionManager use.
//
// Every one is a static StringId(<table>, <text>) of the original (constructor, one 0x1c byte global each, built by a static initialiser of its translation
// unit; the original repeats the whole CuiStringIdsMission table in every translation unit that includes the header and every copy is initialised; the accessors return
// the one object per id of CuiStringIdsMissionUi (CuiStringIdsOverlays.h), the copies differ only in their address).
//
// The copy of the TU that is named in the comment is the one the function at the given address reads
//   CuiMissionManager TU (wait / confirm texts), SwgCuiMissionBrowser TU (tabs, no-selection error)
//   SwgCuiMissionDetails TU (waypoint buttons, dynamic mission, unknown planet, success rate), SwgCuiMissionBrowser::TableModel TU.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_CUISTRINGIDSMISSION_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_CUISTRINGIDSMISSION_H

#include "StringId.h"

namespace CuiStringIdsMission
{
    // CuiMissionManager (requestList, requestDetails, acceptMission, removeMission)
    const StringId &wait_list();
    const StringId &wait_details();
    const StringId &wait_accept();
    const StringId &wait_remove();
    const StringId &confirm_accept();
    const StringId &confirm_remove();

    // SwgCuiMissionBrowser (onClientMissionObjectReadyForDisplay, displayNoSelection)
    const StringId &recon_tab();
    const StringId &assassin_tab();
    const StringId &hunting_tab();
    const StringId &survey_tab();
    const StringId &crafting_tab();
    const StringId &dancer_tab();
    const StringId &musician_tab();
    const StringId &bounty_tab();
    const StringId &deliver_tab();
    const StringId &destroy_tab();
    const StringId &err_no_mission_selected();

    // SwgCuiMissionDetails
    const StringId &waypoint_deactivate();
    const StringId &waypoint_activate();
    const StringId &dynamic_mission();
    const StringId &unknown_planet();
    const StringId &success_rate();

    // SwgCuiMissionBrowser::TableModel (column names, cell text)
    const StringId &table_title();
    const StringId &table_start();
    const StringId &table_payment();
    const StringId &table_creator();
    const StringId &table_unknown_planet();       // the TableModel TU's own copy of unknown_planet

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
