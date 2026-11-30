// SwgCuiCommandParserNebula.cpp -- see SwgCuiCommandParserNebula.h.
#include "SwgCuiCommandParserNebula.h"

#include "CuiPreferences.h"
#include "Game.h"
#include "NebulaManagerClient.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "Vector.h"

#include <cstdlib>
#include <string>

namespace
{
    typedef CommandParser::String_t String_t;
    typedef CommandParser::StringVector_t StringVector_t;

    // the table: one row {name, minimum arguments 0, argument help "", help}, then the terminator row
    const CommandParser::CmdInfo kTable[] = {
        { "info", 0, "", "Show Nebula info" },
        { "", 0, "", "" } };

    // the command names in the order of the comparisons
    const char *const kCommandNames[] = { "info", "orientedPercent", "density", "range", "numShells", "regenerate", "randomSeedOffset", "colorVariance", "quadGenerationRadius",
                                          "renderNear", "renderFar", "reload" };

    // argv[i] as narrow text; the image reads past the vector for a row with too few arguments (the registered row has none), the reconstruction reads an empty string there
    std::string narrowArg(const StringVector_t &argv, size_t i)
    {
        return i < argv.size() ? Unicode::wideToNarrow(argv[i]) : std::string();
    }
    float toFloat(const StringVector_t &argv, size_t i) { return static_cast<float>(std::atof(narrowArg(argv, i).c_str())); }
    int toInt(const StringVector_t &argv, size_t i) { return std::atoi(narrowArg(argv, i).c_str()); }
    bool firstCharIsNotZero(const StringVector_t &argv, size_t i) { return i < argv.size() && !argv[i].empty() ? argv[i][0] != u'0' : true; }   // `*(short *)argv[i] != 0x30` (the terminator when empty)
}

const char *const *SwgCuiCommandParserNebula::commandNames() { return kCommandNames; }
int SwgCuiCommandParserNebula::commandNameCount() { return static_cast<int>(sizeof(kCommandNames) / sizeof(kCommandNames[0])); }

SwgCuiCommandParserNebula::SwgCuiCommandParserNebula()
: CommandParser("nebula", 0, "...", "Nebula commands", nullptr)
{
    createDelegateCommands(kTable);
}

bool SwgCuiCommandParserNebula::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &, const CommandParser *)
{
    if (!Game::getPlayerCreature())
        return true;
    if (argv.empty())
        return false;

    if (isCommand(argv[0], kCommandNames[0]))                                                                    // "info": nothing to show in this build
        return true;
    if (isCommand(argv[0], kCommandNames[1]))                                                                    // orientedPercent
    {
        NebulaManagerClient::Config::setOrientedPercent(toFloat(argv, 1));
        NebulaManagerClient::Config::setRegenerate(true);
        return true;
    }
    if (isCommand(argv[0], kCommandNames[2]))                                                                    // density
    {
        CuiPreferences::setGlobalNebulaDensity(toFloat(argv, 1));
        NebulaManagerClient::Config::setRegenerate(true);
        return true;
    }
    if (isCommand(argv[0], kCommandNames[3]))                                                                    // range
    {
        CuiPreferences::setGlobalNebulaRange(toFloat(argv, 1));
        NebulaManagerClient::Config::setRegenerate(true);
        return true;
    }
    if (isCommand(argv[0], kCommandNames[4]))                                                                    // numShells
    {
        NebulaManagerClient::Config::setNumShells(toInt(argv, 1));
        NebulaManagerClient::Config::setRegenerate(true);
        return true;
    }
    if (isCommand(argv[0], kCommandNames[5]))                                                                    // regenerate
    {
        NebulaManagerClient::Config::setRegenerate(true);
        return true;
    }
    if (isCommand(argv[0], kCommandNames[6]))                                                                    // randomSeedOffset
    {
        NebulaManagerClient::Config::setRandomSeedOffset(toInt(argv, 1));
        NebulaManagerClient::Config::setRegenerate(true);
        return true;
    }
    if (isCommand(argv[0], kCommandNames[7]))                                                                    // colorVariance <r> <g> <b>
    {
        const float r = toFloat(argv, 1);
        const float g = toFloat(argv, 2);
        const float b = toFloat(argv, 3);
        NebulaManagerClient::Config::setColorVariance(VectorArgb(1.0f, r, g, b));
        NebulaManagerClient::Config::setRegenerate(true);
        return true;
    }
    if (isCommand(argv[0], kCommandNames[8]))                                                                    // quadGenerationRadius
    {
        NebulaManagerClient::Config::setQuadGenerationRadius(toFloat(argv, 1));
        NebulaManagerClient::Config::setRegenerate(true);
        return true;
    }
    if (isCommand(argv[0], kCommandNames[9]))                                                                    // renderNear <on/off>
    {
        NebulaManagerClient::Config::setRenderNear(firstCharIsNotZero(argv, 1));
        return true;
    }
    if (isCommand(argv[0], kCommandNames[10]))                                                                   // renderFar
    {
        NebulaManagerClient::Config::setRenderFar(firstCharIsNotZero(argv, 1));
        return true;
    }
    if (isCommand(argv[0], kCommandNames[11]))                                                                   // reload <scene name>
    {
        NebulaManagerClient::loadScene(narrowArg(argv, 1));
        return true;
    }
    return false;
}
