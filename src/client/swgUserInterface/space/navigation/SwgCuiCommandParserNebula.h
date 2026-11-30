// SwgCuiCommandParserNebula.h -- the "nebula" console command parser ("/nebula info", below the default command parser): the nebula manager's tuning commands.
//
// `#if PRODUCTION==0` and are compiled out, while their branches in performParsing (orientedPercent, density, range, numShells, regenerate, randomSeedOffset, colorVariance,
// quadGenerationRadius, renderNear, renderFar, reload) are still in the image.  They can only be reached by calling performParsing directly (what the tests do), never through the
// command line.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_NAVIGATION_SWGCUICOMMANDPARSERNEBULA_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_NAVIGATION_SWGCUICOMMANDPARSERNEBULA_H

#include "CommandParser.h"

class SwgCuiCommandParserNebula : public CommandParser
{
public:
    SwgCuiCommandParserNebula();

    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);

    // the commands of performParsing, in its order (the strings): the first is the only registered one
    static const char *const *commandNames();
    static int commandNameCount();

private:
    SwgCuiCommandParserNebula(const SwgCuiCommandParserNebula &);
    SwgCuiCommandParserNebula &operator=(const SwgCuiCommandParserNebula &);
};

#endif
