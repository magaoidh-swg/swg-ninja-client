// SwgCuiShipStrings.h -- the StringIds of the ship management screens: the tables "ui_shipcomponent" / "ui_shipcomponents" (CuiStringIdsShipComponent), "ui_shipview",
// "ui_shipchoose", "ui_weapongroupassignment" and the one id of "ui_spacehud" the weapon group screen uses ("weapon_group").
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPSTRINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPSTRINGS_H

#include "StringId.h"

#include <cstddef>
#include <cstdint>

namespace SwgCuiShipStrings
{
    namespace ShipComponent   // table "ui_shipcomponent"
    {
        const StringId &engine_speed_max();
        const StringId &engine_speed_accel();
        const StringId &engine_speed_decel();
        const StringId &engine_yaw_accel();
        const StringId &engine_pitch_accel();
        const StringId &engine_roll_accel();
        const StringId &engine_yaw_max();
        const StringId &engine_pitch_max();
        const StringId &engine_roll_max();
        const StringId &chassis_hp();
        const StringId &chassis_hp_max();
        const StringId &shield_front_hp();
        const StringId &shield_front_hp_max();
        const StringId &shield_back_hp();
        const StringId &shield_back_hp_max();
        const StringId &shield_recharge_rate();
        const StringId &mass();
        const StringId &mass_max();
        const StringId &capacitor();
        const StringId &capacitor_max();
        const StringId &capacitor_recharge_rate();
    }

    namespace ShipComponents   // table "ui_shipcomponents"
    {
        const StringId &ammunition();
        const StringId &countermeasurepacks();
        const StringId &droidSlot();
        const StringId &not_certified();
        const StringId &err_too_heavy();
        const StringId &err_component_not_certified();
        const StringId &err_cannot_open_ship_not_certified();
        const StringId &err_cannot_open_newbie_ship();
        const StringId &err_cannot_open_noncombat_ship();
        const StringId &droid();
        const StringId &chassis();
        const StringId &not_near_terminal();
        const StringId &loaded();
    }

    namespace ShipView   // table "ui_shipview"
    {
        const StringId &condition_reactor_uninstalled();
        const StringId &condition_reactor_disabled();
        const StringId &condition_engine_uninstalled();
        const StringId &condition_engine_disabled();
        const StringId &condition_damaged();
        const StringId &na();
    }

    namespace ShipChoose   // table "ui_shipchoose"
    {
        const StringId &condition_reactor_uninstalled();
        const StringId &condition_reactor_disabled();
        const StringId &condition_engine_uninstalled();
        const StringId &condition_engine_disabled();
        const StringId &condition_damaged();
        const StringId &condition_pristine();
        const StringId &here();
        const StringId &no_parking_data();
        const StringId &fetching();
        const StringId &not_parked_here();
        const StringId &select();
        const StringId &godparking();
        const StringId &dont_own_a_ship();
    }

    namespace WeaponGroupAssignment   // table "ui_weapongroupassignment"
    {
        const StringId &suffix_empty();
        const StringId &suffix_missile();
        const StringId &suffix_projectile();
        const StringId &suffix_countermeasure();
    }

    namespace SpaceHud   // table "ui_spacehud"
    {
        const StringId &weapon_group();
    }

    // test support: every id above with the address of its first static initialiser in the image and the global it fills
    struct Entry
    {
        const char *table;
        const char *text;
        uint32_t initializer;
        uint32_t global;
        const StringId &(*accessor)();
    };
    const Entry *getEntries(size_t &count);
}

#endif
