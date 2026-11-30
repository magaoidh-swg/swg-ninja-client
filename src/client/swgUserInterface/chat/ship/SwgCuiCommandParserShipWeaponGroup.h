// SwgCuiCommandParserShipWeaponGroup.h -- the "/ship WeaponGroup" command parser: info, defaults, add, remove, clear, fire, fireProjectile, previousProjectile, nextProjectile,
// fireMissile, fireCountermeasures, previousMissile, nextMissile.  Each command is a thin front end over ShipWeaponGroupManager and the weapon groups of the piloted ship.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SHIP_SWGCUICOMMANDPARSERSHIPWEAPONGROUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SHIP_SWGCUICOMMANDPARSERSHIPWEAPONGROUP_H

#include "CommandParser.h"

class SwgCuiCommandParserShipWeaponGroup : public CommandParser
{
public:
    SwgCuiCommandParserShipWeaponGroup();
    virtual ~SwgCuiCommandParserShipWeaponGroup() {}

    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);

    // the 13 rows of the command table (the terminating row has an empty command)
    static const CmdInfo *getCommandTable();

private:
    SwgCuiCommandParserShipWeaponGroup(const SwgCuiCommandParserShipWeaponGroup &);
    SwgCuiCommandParserShipWeaponGroup &operator=(const SwgCuiCommandParserShipWeaponGroup &);
};

#endif
