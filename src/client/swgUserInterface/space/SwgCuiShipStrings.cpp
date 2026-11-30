// SwgCuiShipStrings.cpp -- see SwgCuiShipStrings.h.
#include "SwgCuiShipStrings.h"

namespace SwgCuiShipStrings
{
    namespace ShipComponent
    {
        const StringId &engine_speed_max() { static const StringId s_id("ui_shipcomponent", "engine_speed_max"); return s_id; }
        const StringId &engine_speed_accel() { static const StringId s_id("ui_shipcomponent", "engine_speed_accel"); return s_id; }
        const StringId &engine_speed_decel() { static const StringId s_id("ui_shipcomponent", "engine_speed_decel"); return s_id; }
        const StringId &engine_yaw_accel() { static const StringId s_id("ui_shipcomponent", "engine_yaw_accel"); return s_id; }
        const StringId &engine_pitch_accel() { static const StringId s_id("ui_shipcomponent", "engine_pitch_accel"); return s_id; }
        const StringId &engine_roll_accel() { static const StringId s_id("ui_shipcomponent", "engine_roll_accel"); return s_id; }
        const StringId &engine_yaw_max() { static const StringId s_id("ui_shipcomponent", "engine_yaw_max"); return s_id; }
        const StringId &engine_pitch_max() { static const StringId s_id("ui_shipcomponent", "engine_pitch_max"); return s_id; }
        const StringId &engine_roll_max() { static const StringId s_id("ui_shipcomponent", "engine_roll_max"); return s_id; }
        const StringId &chassis_hp() { static const StringId s_id("ui_shipcomponent", "chassis_hp"); return s_id; }
        const StringId &chassis_hp_max() { static const StringId s_id("ui_shipcomponent", "chassis_hp_max"); return s_id; }
        const StringId &shield_front_hp() { static const StringId s_id("ui_shipcomponent", "shield_front_hp"); return s_id; }
        const StringId &shield_front_hp_max() { static const StringId s_id("ui_shipcomponent", "shield_front_hp_max"); return s_id; }
        const StringId &shield_back_hp() { static const StringId s_id("ui_shipcomponent", "shield_back_hp"); return s_id; }
        const StringId &shield_back_hp_max() { static const StringId s_id("ui_shipcomponent", "shield_back_hp_max"); return s_id; }
        const StringId &shield_recharge_rate() { static const StringId s_id("ui_shipcomponent", "shield_recharge_rate"); return s_id; }
        const StringId &mass() { static const StringId s_id("ui_shipcomponent", "mass"); return s_id; }
        const StringId &mass_max() { static const StringId s_id("ui_shipcomponent", "mass_max"); return s_id; }
        const StringId &capacitor() { static const StringId s_id("ui_shipcomponent", "capacitor"); return s_id; }
        const StringId &capacitor_max() { static const StringId s_id("ui_shipcomponent", "capacitor_max"); return s_id; }
        const StringId &capacitor_recharge_rate() { static const StringId s_id("ui_shipcomponent", "capacitor_recharge_rate"); return s_id; }
    }

    namespace ShipComponents
    {
        const StringId &ammunition() { static const StringId s_id("ui_shipcomponents", "ammunition"); return s_id; }
        const StringId &countermeasurepacks() { static const StringId s_id("ui_shipcomponents", "countermeasurepacks"); return s_id; }
        const StringId &droidSlot() { static const StringId s_id("ui_shipcomponents", "droidSlot"); return s_id; }
        const StringId &not_certified() { static const StringId s_id("ui_shipcomponents", "not_certified"); return s_id; }
        const StringId &err_too_heavy() { static const StringId s_id("ui_shipcomponents", "err_too_heavy"); return s_id; }
        const StringId &err_component_not_certified() { static const StringId s_id("ui_shipcomponents", "err_component_not_certified"); return s_id; }
        const StringId &err_cannot_open_ship_not_certified() { static const StringId s_id("ui_shipcomponents", "err_cannot_open_ship_not_certified"); return s_id; }
        const StringId &err_cannot_open_newbie_ship() { static const StringId s_id("ui_shipcomponents", "err_cannot_open_newbie_ship"); return s_id; }
        const StringId &err_cannot_open_noncombat_ship() { static const StringId s_id("ui_shipcomponents", "err_cannot_open_noncombat_ship"); return s_id; }
        const StringId &droid() { static const StringId s_id("ui_shipcomponents", "droid"); return s_id; }
        const StringId &chassis() { static const StringId s_id("ui_shipcomponents", "chassis"); return s_id; }
        const StringId &not_near_terminal() { static const StringId s_id("ui_shipcomponents", "not_near_terminal"); return s_id; }
        const StringId &loaded() { static const StringId s_id("ui_shipcomponents", "loaded"); return s_id; }
    }

    namespace ShipView
    {
        const StringId &condition_reactor_uninstalled() { static const StringId s_id("ui_shipview", "condition_reactor_uninstalled"); return s_id; }
        const StringId &condition_reactor_disabled() { static const StringId s_id("ui_shipview", "condition_reactor_disabled"); return s_id; }
        const StringId &condition_engine_uninstalled() { static const StringId s_id("ui_shipview", "condition_engine_uninstalled"); return s_id; }
        const StringId &condition_engine_disabled() { static const StringId s_id("ui_shipview", "condition_engine_disabled"); return s_id; }
        const StringId &condition_damaged() { static const StringId s_id("ui_shipview", "condition_damaged"); return s_id; }
        const StringId &na() { static const StringId s_id("ui_shipview", "na"); return s_id; }
    }

    namespace ShipChoose
    {
        const StringId &condition_reactor_uninstalled() { static const StringId s_id("ui_shipchoose", "condition_reactor_uninstalled"); return s_id; }
        const StringId &condition_reactor_disabled() { static const StringId s_id("ui_shipchoose", "condition_reactor_disabled"); return s_id; }
        const StringId &condition_engine_uninstalled() { static const StringId s_id("ui_shipchoose", "condition_engine_uninstalled"); return s_id; }
        const StringId &condition_engine_disabled() { static const StringId s_id("ui_shipchoose", "condition_engine_disabled"); return s_id; }
        const StringId &condition_damaged() { static const StringId s_id("ui_shipchoose", "condition_damaged"); return s_id; }
        const StringId &condition_pristine() { static const StringId s_id("ui_shipchoose", "condition_pristine"); return s_id; }
        const StringId &here() { static const StringId s_id("ui_shipchoose", "here"); return s_id; }
        const StringId &no_parking_data() { static const StringId s_id("ui_shipchoose", "no_parking_data"); return s_id; }
        const StringId &fetching() { static const StringId s_id("ui_shipchoose", "fetching"); return s_id; }
        const StringId &not_parked_here() { static const StringId s_id("ui_shipchoose", "not_parked_here"); return s_id; }
        const StringId &select() { static const StringId s_id("ui_shipchoose", "select"); return s_id; }
        const StringId &godparking() { static const StringId s_id("ui_shipchoose", "godparking"); return s_id; }
        const StringId &dont_own_a_ship() { static const StringId s_id("ui_shipchoose", "dont_own_a_ship"); return s_id; }
    }

    namespace WeaponGroupAssignment
    {
        const StringId &suffix_empty() { static const StringId s_id("ui_weapongroupassignment", "suffix_empty"); return s_id; }
        const StringId &suffix_missile() { static const StringId s_id("ui_weapongroupassignment", "suffix_missile"); return s_id; }
        const StringId &suffix_projectile() { static const StringId s_id("ui_weapongroupassignment", "suffix_projectile"); return s_id; }
        const StringId &suffix_countermeasure() { static const StringId s_id("ui_weapongroupassignment", "suffix_countermeasure"); return s_id; }
    }

    namespace SpaceHud
    {
        const StringId &weapon_group() { static const StringId s_id("ui_spacehud", "weapon_group"); return s_id; }
    }

    static const Entry s_entries[] =
    {
        { "ui_shipcomponent", "engine_speed_max", 0x00DDABD0, 0x01968F44, &ShipComponent::engine_speed_max },
        { "ui_shipcomponent", "engine_speed_accel", 0x00DDAD00, 0x01968F28, &ShipComponent::engine_speed_accel },
        { "ui_shipcomponent", "engine_speed_decel", 0x00DDAE30, 0x01968F0C, &ShipComponent::engine_speed_decel },
        { "ui_shipcomponent", "engine_yaw_accel", 0x00DDAF60, 0x01968EF0, &ShipComponent::engine_yaw_accel },
        { "ui_shipcomponent", "engine_pitch_accel", 0x00DDB090, 0x01968ED4, &ShipComponent::engine_pitch_accel },
        { "ui_shipcomponent", "engine_roll_accel", 0x00DDB1C0, 0x01968EB8, &ShipComponent::engine_roll_accel },
        { "ui_shipcomponent", "engine_yaw_max", 0x00DDB2F0, 0x01968E9C, &ShipComponent::engine_yaw_max },
        { "ui_shipcomponent", "engine_pitch_max", 0x00DDB420, 0x01968E80, &ShipComponent::engine_pitch_max },
        { "ui_shipcomponent", "engine_roll_max", 0x00DDB550, 0x01968E64, &ShipComponent::engine_roll_max },
        { "ui_shipcomponent", "chassis_hp", 0x00DDB680, 0x01968E48, &ShipComponent::chassis_hp },
        { "ui_shipcomponent", "chassis_hp_max", 0x00DDB7B0, 0x01968E2C, &ShipComponent::chassis_hp_max },
        { "ui_shipcomponent", "shield_front_hp", 0x00DDB8E0, 0x01968E10, &ShipComponent::shield_front_hp },
        { "ui_shipcomponent", "shield_front_hp_max", 0x00DDBA10, 0x01968DF4, &ShipComponent::shield_front_hp_max },
        { "ui_shipcomponent", "shield_back_hp", 0x00DDBB40, 0x01968DD8, &ShipComponent::shield_back_hp },
        { "ui_shipcomponent", "shield_back_hp_max", 0x00DDBC70, 0x01968DBC, &ShipComponent::shield_back_hp_max },
        { "ui_shipcomponent", "shield_recharge_rate", 0x00DDBDA0, 0x01968DA0, &ShipComponent::shield_recharge_rate },
        { "ui_shipcomponent", "mass", 0x00DDBED0, 0x01968D84, &ShipComponent::mass },
        { "ui_shipcomponent", "mass_max", 0x00DDC000, 0x01968D68, &ShipComponent::mass_max },
        { "ui_shipcomponent", "capacitor", 0x00DDC130, 0x01968D4C, &ShipComponent::capacitor },
        { "ui_shipcomponent", "capacitor_max", 0x00DDC260, 0x01968D30, &ShipComponent::capacitor_max },
        { "ui_shipcomponent", "capacitor_recharge_rate", 0x00DDC390, 0x01968D14, &ShipComponent::capacitor_recharge_rate },
        { "ui_shipcomponents", "ammunition", 0x00DC9010, 0x019684A0, &ShipComponents::ammunition },
        { "ui_shipcomponents", "countermeasurepacks", 0x00DC9140, 0x01968484, &ShipComponents::countermeasurepacks },
        { "ui_shipcomponents", "droidSlot", 0x00DC9270, 0x01968468, &ShipComponents::droidSlot },
        { "ui_shipcomponents", "not_certified", 0x00DC93A0, 0x0196844C, &ShipComponents::not_certified },
        { "ui_shipcomponents", "err_too_heavy", 0x00DC94D0, 0x01968430, &ShipComponents::err_too_heavy },
        { "ui_shipcomponents", "err_component_not_certified", 0x00DC9600, 0x01968414, &ShipComponents::err_component_not_certified },
        { "ui_shipcomponents", "err_cannot_open_ship_not_certified", 0x00DC9730, 0x019683F8, &ShipComponents::err_cannot_open_ship_not_certified },
        { "ui_shipcomponents", "err_cannot_open_newbie_ship", 0x00DC9860, 0x019683DC, &ShipComponents::err_cannot_open_newbie_ship },
        { "ui_shipcomponents", "err_cannot_open_noncombat_ship", 0x00DC9990, 0x019683C0, &ShipComponents::err_cannot_open_noncombat_ship },
        { "ui_shipcomponents", "droid", 0x00DC9AC0, 0x019683A4, &ShipComponents::droid },
        { "ui_shipcomponents", "chassis", 0x00DC9BF0, 0x01968388, &ShipComponents::chassis },
        { "ui_shipcomponents", "not_near_terminal", 0x00DC9D20, 0x0196836C, &ShipComponents::not_near_terminal },
        { "ui_shipcomponents", "loaded", 0x00DDC4C0, 0x01968CF8, &ShipComponents::loaded },
        { "ui_shipview", "condition_reactor_uninstalled", 0x00DF5C10, 0x01969AA4, &ShipView::condition_reactor_uninstalled },
        { "ui_shipview", "condition_reactor_disabled", 0x00DF5D50, 0x01969A88, &ShipView::condition_reactor_disabled },
        { "ui_shipview", "condition_engine_uninstalled", 0x00DF5E90, 0x01969A6C, &ShipView::condition_engine_uninstalled },
        { "ui_shipview", "condition_engine_disabled", 0x00DF5FD0, 0x01969A50, &ShipView::condition_engine_disabled },
        { "ui_shipview", "condition_damaged", 0x00DF6110, 0x01969A34, &ShipView::condition_damaged },
        { "ui_shipview", "na", 0x00DF6250, 0x01969A18, &ShipView::na },
        { "ui_shipchoose", "condition_reactor_uninstalled", 0x00DE9750, 0x019690D8, &ShipChoose::condition_reactor_uninstalled },
        { "ui_shipchoose", "condition_reactor_disabled", 0x00DE9890, 0x019690BC, &ShipChoose::condition_reactor_disabled },
        { "ui_shipchoose", "condition_engine_uninstalled", 0x00DE99D0, 0x019690A0, &ShipChoose::condition_engine_uninstalled },
        { "ui_shipchoose", "condition_engine_disabled", 0x00DE9B10, 0x01969084, &ShipChoose::condition_engine_disabled },
        { "ui_shipchoose", "condition_damaged", 0x00DE9C50, 0x01969068, &ShipChoose::condition_damaged },
        { "ui_shipchoose", "condition_pristine", 0x00DE9D90, 0x0196904C, &ShipChoose::condition_pristine },
        { "ui_shipchoose", "here", 0x00DE9ED0, 0x01969030, &ShipChoose::here },
        { "ui_shipchoose", "no_parking_data", 0x00DEA010, 0x01969014, &ShipChoose::no_parking_data },
        { "ui_shipchoose", "fetching", 0x00DEA150, 0x01968FF8, &ShipChoose::fetching },
        { "ui_shipchoose", "not_parked_here", 0x00DEA290, 0x01968FDC, &ShipChoose::not_parked_here },
        { "ui_shipchoose", "select", 0x00DEA3D0, 0x01968FC0, &ShipChoose::select },
        { "ui_shipchoose", "godparking", 0x00DEA510, 0x01968FA4, &ShipChoose::godparking },
        { "ui_shipchoose", "dont_own_a_ship", 0x00DEA650, 0x01968F88, &ShipChoose::dont_own_a_ship },
        { "ui_weapongroupassignment", "suffix_empty", 0x00DD9150, 0x019688C0, &WeaponGroupAssignment::suffix_empty },
        { "ui_weapongroupassignment", "suffix_missile", 0x00DD9280, 0x019688A4, &WeaponGroupAssignment::suffix_missile },
        { "ui_weapongroupassignment", "suffix_projectile", 0x00DD93B0, 0x01968888, &WeaponGroupAssignment::suffix_projectile },
        { "ui_weapongroupassignment", "suffix_countermeasure", 0x00DD94E0, 0x0196886C, &WeaponGroupAssignment::suffix_countermeasure },
        { "ui_spacehud", "weapon_group", 0x00DD8310, 0x01968A10, &SpaceHud::weapon_group },
    };
    const Entry *getEntries(size_t &count) { count = sizeof(s_entries) / sizeof(s_entries[0]); return s_entries; }
}
