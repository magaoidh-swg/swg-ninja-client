// CuiMenuInfoTypes.h -- the radial menu item type numbers (Cui::MenuInfoTypes::Type) of the pre-CU client.
#ifndef SWG_CLIENT_HUD_CUIMENUINFOTYPES_H
#define SWG_CLIENT_HUD_CUIMENUINFOTYPES_H

namespace Cui
{
    namespace MenuInfoTypes
    {
        enum Type
        {
            UNKNOWN = 0,
            COMBAT_TARGET = 1,
            COMBAT_UNTARGET = 2,
            COMBAT_ATTACK = 3,
            COMBAT_PEACE = 4,
            COMBAT_DUEL = 5,
            COMBAT_DEATH_BLOW = 6,
            EXAMINE = 7,
            TRADE_START = 8,
            TRADE_ACCEPT = 9,
            ITEM_PICKUP = 10,
            ITEM_EQUIP = 11,
            ITEM_UNEQUIP = 12,
            ITEM_DROP = 13,
            ITEM_DESTROY = 14,
            ITEM_TOKEN = 15,
            ITEM_OPEN = 16,
            ITEM_OPEN_NEW_WINDOW = 17,
            ITEM_ACTIVATE = 18,
            ITEM_DEACTIVATE = 19,
            ITEM_USE = 20,
            ITEM_USE_SELF = 21,
            ITEM_USE_OTHER = 22,
            ITEM_SIT = 23,
            ITEM_MAIL = 24,
            CONVERSE_START = 25,
            CONVERSE_RESPOND = 26,
            CONVERSE_RESPONSE = 27,
            CONVERSE_STOP = 28,
            CRAFT_OPTIONS = 29,
            CRAFT_START = 30,
            CRAFT_HOPPER_INPUT = 31,
            CRAFT_HOPPER_OUTPUT = 32,
            TERMINAL_MISSION_LIST = 33,
            MISSION_DETAILS = 34,
            LOOT = 35,
            LOOT_ALL = 36,
            GROUP_INVITE = 37,
            GROUP_JOIN = 38,
            GROUP_LEAVE = 39,
            GROUP_KICK = 40,
            GROUP_DISBAND = 41,
            GROUP_DECLINE = 42,
            EXTRACT_OBJECT = 43,
            PET_CALL = 44,
            TERMINAL_AUCTION_USE = 45,
            CREATURE_FOLLOW = 46,
            CREATURE_STOP_FOLLOW = 47,
            SPLIT = 48,
            IMAGEDESIGN = 49,
            SET_NAME = 50,
            ITEM_ROTATE = 51,
            ITEM_ROTATE_RIGHT = 52,
            ITEM_ROTATE_LEFT = 53,
            ITEM_MOVE = 54,
            ITEM_MOVE_FORWARD = 55,
            ITEM_MOVE_BACK = 56,
            ITEM_MOVE_UP = 57,
            ITEM_MOVE_DOWN = 58,
            PET_STORE = 59,
            VEHICLE_GENERATE = 60,
            VEHICLE_STORE = 61,
            MISSION_ABORT = 62,
            MISSION_END_DUTY = 63,
            SHIP_MANAGE_COMPONENTS = 64,
            WAYPOINT_AUTOPILOT = 65,
            PROGRAM_DROID = 66,
            CLIENT_MENU_LAST = 67,      // the first server menu (0x43): the client keeps labels only for the types below
            SERVER_MENU1 = CLIENT_MENU_LAST + 1
        };
    }
}

#endif
