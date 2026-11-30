// SwgCuiResourceStringIds.h -- the StringIds ("ui" table) of the survey, sampling and harvester screens.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCESTRINGIDS_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCESTRINGIDS_H

#include "StringId.h"

namespace SwgCuiResourceStringIds
{
    const StringId &survey_notool();                   // "ui", "survey_notool"
    const StringId &survey_noresource();               // "ui", "survey_noresource"
    const StringId &res_waiting();                     // "ui", "res_waiting"
    const StringId &res_activatedwithoutresource();    // "ui", "res_activatedwithoutresource"
    const StringId &res_noresourceselected();          // "ui", "res_noresourceselected"
    const StringId &res_pleaseselectresource();        // "ui", "res_pleaseselectresource"
    const StringId &res_confirm_dumpall_hopper();      // "ui", "res_confirm_dumpall_hopper"
    const StringId &res_wait_empty_hopper();           // "ui", "res_wait_empty_hopper"
    const StringId &res_confirm_dump_hopper();         // "ui", "res_confirm_dump_hopper"
    const StringId &res_err_empty_hopper();            // "ui", "res_err_empty_hopper"
    const StringId &res_extract_active_off();          // "ui", "res_extract_active_off" (read by no function of this library; kept for the manifest test)
    const StringId &res_extract_active_on();           // "ui", "res_extract_active_on"
    const StringId &res_resource_depleted();           // "ui", "res_resource_depleted"
}

#endif
