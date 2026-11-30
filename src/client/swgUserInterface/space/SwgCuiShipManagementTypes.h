// SwgCuiShipManagementTypes.h -- the constants the ship management screens compare with.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPMANAGEMENTTYPES_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPMANAGEMENTTYPES_H

namespace SwgCuiShipManagementTypes
{
    enum GameObjectType
    {
        GOT_data_droid_control_device = 0x80b,             // isADroidControlDevice: 0x80b answers 0x801, the data item family
        GOT_tool_crafting = 0x8001,                        // the contents of a crafting tool are not searched
        GOT_terminal_space = 0x400b,
        GOT_ship_component = 0x40000000,
        GOT_ship_component_missilepack = 0x4000000d,
        GOT_ship_component_countermeasurepack = 0x4000000e
    };

    const int ChassisSlotInvalid = 112;                    // ShipChassisSlotType::SCST_num_types, the "no slot" value of getTypeFromName
}

#endif
