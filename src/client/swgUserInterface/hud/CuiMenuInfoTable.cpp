// CuiMenuInfoTable.cpp -- see CuiMenuInfoTable.h.
#include "CuiMenuInfoTable.h"

#include <cstddef>
#include <map>
#include <utility>

namespace Cui
{
    namespace MenuInfoTypes
    {
        const char *const cs_labelTable = "ui_radial";
        const char *const cs_unknownLabel = "err";

        namespace
        {
            // the insertions of in the order of the function (the keys are unique)
            const LabelInfo cs_entries[] = {
        { 0, 0x0, "unknown", nullptr },
        { 1, 0x0, "combat_target", nullptr },
        { 2, 0x0, "combat_untarget", nullptr },
        { 3, 0x0, "combat_attack", "/styles.cursors.attack" },
        { 4, 0x0, "combat_peace", nullptr },
        { 5, 0x0, "combat_duel", nullptr },
        { 6, 0x0, "combat_death_blow", "/styles.cursors.attack" },
        { 7, 0x0, "examine", "/styles.cursors.info" },
        { 8, 0x0, "trade_start", "/styles.cursors.trade_start" },
        { 9, 0x0, "trade_accept", "/styles.cursors.trade_accept" },
        { 10, 0x0, "item_pickup", "/styles.cursors.pickup" },
        { 11, 0x0, "item_equip", "/styles.cursors.equip" },
        { 12, 0x0, "item_unequip", "/styles.cursors.unequip" },
        { 13, 0x0, "item_drop", "/styles.cursors.drop" },
        { 14, 0x0, "item_destroy", nullptr },
        { 15, 0x0, "item_token", nullptr },
        { 16, 0x0, "item_open", "/styles.cursors.open" },
        { 17, 0x0, "item_open_new_window", "/styles.cursors.open" },
        { 18, 0x0, "item_activate", "/styles.cursors.activate" },
        { 19, 0x0, "item_deactivate", "/styles.cursors.deactivate" },
        { 20, 0x0, "item_use", "/styles.cursors.use" },
        { 21, 0x0, "item_use_self", "/styles.cursors.use" },
        { 22, 0x0, "item_use_other", "/styles.cursors.use" },
        { 23, 0x0, "item_sit", "/styles.cursors.activate" },
        { 24, 0x0, "item_mail", nullptr },
        { 20, 0x800000, "item_use_deed", "/styles.cursors.use" },
        { 20, 0x800002, "item_use_deed", "/styles.cursors.use" },
        { 20, 0x800001, "item_use_deed", "/styles.cursors.use" },
        { 20, 0x200a, "item_use_food", "/styles.cursors.use_eat" },
        { 20, 0x2018, "item_use_drink", "/styles.cursors.use_eat" },
        { 20, 0x200d, "item_use_pharmaceutical", "/styles.cursors.use" },
        { 21, 0x200d, "item_use_pharmaceutical_self", "/styles.cursors.use" },
        { 22, 0x200d, "item_use_pharmaceutical_other", "/styles.cursors.use" },
        { 20, 0x200f, "item_use_sign", "/styles.cursors.use" },
        { 20, 0x2012, "item_use_ticket_travel", "/styles.cursors.use" },
        { 20, 0x20003, "item_use_weapon_thrown", "/styles.cursors.use_throw" },
        { 20, 0x2014, "item_use_weapon_thrown", "/styles.cursors.use_throw" },
        { 20, 0x20004, "item_use_weapon_heavy", "/styles.cursors.use" },
        { 20, 0x403, "probe_droid_use", "/styles.cursors.use" },
        { 20, 0x2019, "firework_launch", "/styles.cursors.use" },
        { 20, 0x4001, "item_use_terminal_bank", "/styles.cursors.use" },
        { 20, 0x4003, "item_use_terminal_cloning", "/styles.cursors.use" },
        { 20, 0x4004, "item_use_terminal_insurance", "/styles.cursors.use" },
        { 20, 0x4006, "item_use_terminal_mission", "/styles.cursors.use" },
        { 20, 0x4008, "item_use_terminal_player_structure", "/styles.cursors.use" },
        { 20, 0x4009, "item_use_terminal_shipping", "/styles.cursors.use" },
        { 20, 0x400a, "item_use_terminal_travel", "/styles.cursors.use" },
        { 20, 0x4007, "item_use_terminal_permissions", "/styles.cursors.use" },
        { 20, 0x4005, "item_use_terminal_manage", "/styles.cursors.use" },
        { 20, 0x2021, "item_use_force_crystal", "/styles.cursors.use" },
        { 25, 0x0, "converse_start", "/styles.cursors.converse" },
        { 26, 0x0, "converse_respond", nullptr },
        { 28, 0x0, "converse_stop", "/styles.cursors.converse_stop" },
        { 29, 0x0, "craft_options", "/styles.cursors.crafting" },
        { 30, 0x0, "craft_start", "/styles.cursors.crafting" },
        { 31, 0x0, "craft_hopper_input", "/styles.cursors.open" },
        { 32, 0x0, "craft_hopper_output", "/styles.cursors.open" },
        { 33, 0x0, "terminal_mission_list", "/styles.cursors.use" },
        { 34, 0x0, "mission_details", "/styles.cursors.mission_details" },
        { 35, 0x0, "loot", "/styles.cursors.loot" },
        { 36, 0x0, "loot_all", "/styles.cursors.loot" },
        { 37, 0x0, "group_invite", nullptr },
        { 38, 0x0, "group_join", nullptr },
        { 39, 0x0, "group_leave", nullptr },
        { 40, 0x0, "group_kick", nullptr },
        { 41, 0x0, "group_disband", nullptr },
        { 42, 0x0, "group_decline", nullptr },
        { 43, 0x0, "extract_object", nullptr },
        { 45, 0x4002, "terminal_auction_use", "/styles.cursors.use" },
        { 45, 0x7, "vendor_use", "/styles.cursors.use" },
        { 45, 0x400, "vendor_use", "/styles.cursors.use" },
        { 46, 0x0, "creature_follow", nullptr },
        { 47, 0x0, "creature_stop_follow", nullptr },
        { 48, 0x400000, "split", nullptr },
        { 48, 0x2011, "split", nullptr },
        { 49, 0x0, "imagedesign", nullptr },
        { 50, 0x0, "set_name", nullptr },
        { 51, 0x0, "item_rotate", nullptr },
        { 52, 0x0, "item_rotate_right", nullptr },
        { 53, 0x0, "item_rotate_left", nullptr },
        { 54, 0x0, "item_move", nullptr },
        { 55, 0x0, "item_move_forward", nullptr },
        { 56, 0x0, "item_move_back", nullptr },
        { 57, 0x0, "item_move_up", nullptr },
        { 58, 0x0, "item_move_down", nullptr },
        { 60, 0x0, "control_call", "/styles.cursors.activate" },
        { 61, 0x0, "control_store", "/styles.cursors.deactivate" },
        { 44, 0x0, "pet_call", "/styles.cursors.use" },
        { 59, 0x0, "control_store", "/styles.cursors.deactivate" },
        { 62, 0x0, "mission_abort", "/styles.cursors.use" },
        { 63, 0x0, "mission_end_duty", "/styles.cursors.use" },
        { 64, 0x0, "ship_manage_components", "/styles.cursors.use" },
        { 65, 0x0, "waypoint_autopilot", "/styles.cursors.use" },
        { 66, 0x0, "program_droid", "/styles.cursors.use" },
            };

            typedef std::map<std::pair<int, unsigned int>, const LabelInfo *> Index;

            const Index &index()
            {
                static Index s_index;
                if (s_index.empty())
                    for (size_t i = 0; i < sizeof(cs_entries) / sizeof(cs_entries[0]); ++i)
                        s_index[std::make_pair(cs_entries[i].type, cs_entries[i].gameObjectType)] = &cs_entries[i];
                return s_index;
            }
        }

        const LabelInfo *findLabelInfo(int type, unsigned int gameObjectType)
        {
            const Index &i = index();
            Index::const_iterator it = i.find(std::make_pair(type, gameObjectType));
            if (it != i.end())
                return it->second;
            if (gameObjectType != 0)
            {
                const unsigned int category = gameObjectType & 0xffffff00u;
                if (category != 0)
                {
                    it = i.find(std::make_pair(type, category));
                    if (it != i.end())
                        return it->second;
                }
                it = i.find(std::make_pair(type, 0u));
                if (it != i.end())
                    return it->second;
            }
            return nullptr;
        }

        const char *getCursorPath(int type, unsigned int gameObjectType)
        {
            const LabelInfo *const info = findLabelInfo(type, gameObjectType);
            return info ? info->cursorPath : nullptr;
        }

        int getLabelInfoCount() { return static_cast<int>(sizeof(cs_entries) / sizeof(cs_entries[0])); }
        const LabelInfo *getLabelInfo(int index) { return index >= 0 && index < getLabelInfoCount() ? &cs_entries[index] : nullptr; }
    }
}
