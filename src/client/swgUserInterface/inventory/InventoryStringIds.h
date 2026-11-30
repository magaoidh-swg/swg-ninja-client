// InventoryStringIds.h -- the StringIds of the "ui" string table the inventory screens use.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_INVENTORYSTRINGIDS_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_INVENTORYSTRINGIDS_H

#include "StringId.h"

namespace InventoryStringIds
{
    const StringId &inv_details_icon();
    const StringId &inv_details_name();
    const StringId &inv_details_type();
    const StringId &inv_details_equipped();
    const StringId &inv_details_volume();
    const StringId &inv_details_planet();
    const StringId &inv_object_destroyed_prose();
    const StringId &inv_out_of_range_prose();
    const StringId &container_none();                 // the label of a view without a container
    const StringId &inv_container_suffix_inventory();
    const StringId &inv_container_suffix_equipped();
}

#endif
