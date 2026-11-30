// SwgCuiCommandParserShip.h -- the "/ship" command parser: info (the name of the ship in the look at target, the piloted ship or the ship with the given id) and the debug commands
// of the ship objects (destroyComponent, destroyShip, startShipDestruction, chassisSetHp, componentSetHp, componentSetFlags, pseudoInstallComponent, purgeComponent, projectileMe,
// hit), plus the "WeaponGroup" sub parser.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SHIP_SWGCUICOMMANDPARSERSHIP_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SHIP_SWGCUICOMMANDPARSERSHIP_H

#include "CommandParser.h"

class SwgCuiCommandParserShip : public CommandParser
{
public:
    SwgCuiCommandParserShip();
    virtual ~SwgCuiCommandParserShip() {}

    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);

    // the table: the "info" row and the terminator
    static const CmdInfo *getCommandTable();

    // the names performParsing compares with (the pointer array, in this order)
    struct CommandNames
    {
        static const char *const info;
        static const char *const destroyComponent;
        static const char *const destroyShip;
        static const char *const chassisSetHp;
        static const char *const componentSetHp;
        static const char *const componentSetFlags;
        static const char *const pseudoInstallComponent;
        static const char *const purgeComponent;
        static const char *const startShipDestruction;
        static const char *const projectileMe;
        static const char *const hit;
    };

private:
    SwgCuiCommandParserShip(const SwgCuiCommandParserShip &);
    SwgCuiCommandParserShip &operator=(const SwgCuiCommandParserShip &);
};

#endif
