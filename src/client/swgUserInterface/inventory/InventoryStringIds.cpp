// InventoryStringIds.cpp -- see InventoryStringIds.h.
#include "InventoryStringIds.h"

namespace InventoryStringIds
{
    const StringId &inv_details_icon() { static const StringId s_id("ui", "inv_details_icon"); return s_id; }
    const StringId &inv_details_name() { static const StringId s_id("ui", "inv_details_name"); return s_id; }
    const StringId &inv_details_type() { static const StringId s_id("ui", "inv_details_type"); return s_id; }
    const StringId &inv_details_equipped() { static const StringId s_id("ui", "inv_details_equipped"); return s_id; }
    const StringId &inv_details_volume() { static const StringId s_id("ui", "inv_details_volume"); return s_id; }
    const StringId &inv_details_planet() { static const StringId s_id("ui", "inv_details_planet"); return s_id; }
    const StringId &inv_object_destroyed_prose() { static const StringId s_id("ui", "inv_object_destroyed_prose"); return s_id; }
    const StringId &inv_out_of_range_prose() { static const StringId s_id("ui", "inv_out_of_range_prose"); return s_id; }
    const StringId &container_none() { static const StringId s_id("ui", "container_none"); return s_id; }
    const StringId &inv_container_suffix_inventory() { static const StringId s_id("ui", "inv_container_suffix_inventory"); return s_id; }
    const StringId &inv_container_suffix_equipped() { static const StringId s_id("ui", "inv_container_suffix_equipped"); return s_id; }
}
