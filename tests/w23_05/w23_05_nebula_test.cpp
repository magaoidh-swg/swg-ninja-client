// w23_05_nebula_test -- the "/nebula" command parser (SwgCuiCommandParserNebula constructor, performParsing) on a real player
// creature in a NetworkScene: the sub-parser table (only "info" is registered, as in the original), every branch of performParsing against NebulaManagerClient::Config and
// CuiPreferences, the argument rules (atof / atoi, the "0" test of renderNear / renderFar) and the answers for no player, no argument and unknown commands.
#include "TestHarness.h"

#include "W2305Support.h"

#include "CuiPreferences.h"
#include "NebulaManagerClient.h"
#include "SwgCuiCommandParserNebula.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W2305;

namespace
{
    bool sameBits(float a, float b) { return std::memcmp(&a, &b, 4) == 0; }

    CommandParser::StringVector_t args(std::initializer_list<const char *> list)
    {
        CommandParser::StringVector_t v;
        for (const char *s : list)
            v.push_back(W(s));
        return v;
    }

    bool parse(SwgCuiCommandParserNebula &parser, std::initializer_list<const char *> list)
    {
        CommandParser::String_t result;
        const CommandParser::StringVector_t vector = args(list);
        return parser.performParsing(NetworkId(1), vector, W(""), result, &parser);
    }

    void resetConfig()
    {
        NebulaManagerClient::Config::setRegenerate(false);
        NebulaManagerClient::Config::setOrientedPercent(0.0f);
        NebulaManagerClient::Config::setNumShells(0);
        NebulaManagerClient::Config::setRandomSeedOffset(0);
        NebulaManagerClient::Config::setColorVariance(VectorArgb(0.0f, 0.0f, 0.0f, 0.0f));
        NebulaManagerClient::Config::setQuadGenerationRadius(0.0f);
        NebulaManagerClient::Config::setRenderNear(false);
        NebulaManagerClient::Config::setRenderFar(false);
        CuiPreferences::setGlobalNebulaDensity(-1.0f);
        CuiPreferences::setGlobalNebulaRange(-1.0f);
    }

    void testTable()
    {
        std::printf("-- the constructor and the table\n");
        SwgCuiCommandParserNebula parser;
        CHECK(parser.getCmd() == W("nebula"));
        CHECK_EQ(parser.getMinArgs(), static_cast<size_t>(0));
        CHECK(parser.getArgs() == W("..."));
        CHECK(parser.getHelp() == W("Nebula commands"));
        CHECK_EQ(SwgCuiCommandParserNebula::commandNameCount(), 12);
        const char *const *names = SwgCuiCommandParserNebula::commandNames();
        const char *const expected[12] = { "info", "orientedPercent", "density", "range", "numShells", "regenerate", "randomSeedOffset", "colorVariance", "quadGenerationRadius",
                                           "renderNear", "renderFar", "reload" };
        for (int i = 0; i < 12; ++i)
            CHECK_STR(names[i], expected[i]);

        // Through the tree (this node is the root of the parse) only the registered row "info" is reachable: the other names are not sub-commands, so the command line
        // "regenerate" never reaches performParsing (the branches below are the image's dead code behind the single table row, kept as they are)
        resetConfig();
        CommandParser::String_t result;
        CHECK_EQ(static_cast<int>(parser.parse(NetworkId(1), W("info"), result)), static_cast<int>(CommandParser::ERR_SUCCESS));
        result.clear();
        const CommandParser::ErrorType missing = parser.parse(NetworkId(1), W("regenerate"), result);
        CHECK(missing != CommandParser::ERR_SUCCESS);
        CHECK(!NebulaManagerClient::Config::getRegenerate());
    }

    void testBranches()
    {
        std::printf("-- performParsing\n");
        SwgCuiCommandParserNebula parser;
        resetConfig();

        // no argument: false (the caller prints the help)
        CHECK(!parse(parser, {}));
        CHECK(!parse(parser, { "unknown" }));
        CHECK(!parse(parser, { "Regenerate" }));                              // an exact, case sensitive comparison
        CHECK(!NebulaManagerClient::Config::getRegenerate());

        CHECK(parse(parser, { "info" }));                                     // nothing to show, still handled
        CHECK(!NebulaManagerClient::Config::getRegenerate());

        CHECK(parse(parser, { "orientedPercent", "0.25" }));
        CHECK(sameBits(NebulaManagerClient::Config::getOrientedPercent(), 0.25f));
        CHECK(NebulaManagerClient::Config::getRegenerate());

        NebulaManagerClient::Config::setRegenerate(false);
        CHECK(parse(parser, { "density", "12.5" }));
        CHECK(sameBits(CuiPreferences::getGlobalNebulaDensity(), 12.5f));
        CHECK(NebulaManagerClient::Config::getRegenerate());

        NebulaManagerClient::Config::setRegenerate(false);
        CHECK(parse(parser, { "range", "3000" }));
        CHECK(sameBits(CuiPreferences::getGlobalNebulaRange(), 3000.0f));
        CHECK(NebulaManagerClient::Config::getRegenerate());

        NebulaManagerClient::Config::setRegenerate(false);
        CHECK(parse(parser, { "numShells", "7" }));
        CHECK_EQ(NebulaManagerClient::Config::getNumShells(), 7);
        CHECK(NebulaManagerClient::Config::getRegenerate());

        NebulaManagerClient::Config::setRegenerate(false);
        CHECK(parse(parser, { "regenerate" }));
        CHECK(NebulaManagerClient::Config::getRegenerate());

        NebulaManagerClient::Config::setRegenerate(false);
        CHECK(parse(parser, { "randomSeedOffset", "-42" }));
        CHECK_EQ(NebulaManagerClient::Config::getRandomSeedOffset(), -42);
        CHECK(NebulaManagerClient::Config::getRegenerate());

        NebulaManagerClient::Config::setRegenerate(false);
        CHECK(parse(parser, { "colorVariance", "0.1", "0.2", "0.3" }));
        const VectorArgb &variance = NebulaManagerClient::Config::getColorVariance();
        CHECK(sameBits(variance.a, 1.0f));                                    // the alpha is the constant 1 (0x3f800000)
        CHECK(sameBits(variance.r, 0.1f) && sameBits(variance.g, 0.2f) && sameBits(variance.b, 0.3f));
        CHECK(NebulaManagerClient::Config::getRegenerate());

        NebulaManagerClient::Config::setRegenerate(false);
        CHECK(parse(parser, { "quadGenerationRadius", "250.5" }));
        CHECK(sameBits(NebulaManagerClient::Config::getQuadGenerationRadius(), 250.5f));
        CHECK(NebulaManagerClient::Config::getRegenerate());

        // renderNear / renderFar: on unless the argument starts with '0' (the image compares the first wide character with 0x30; no regenerate)
        NebulaManagerClient::Config::setRegenerate(false);
        CHECK(parse(parser, { "renderNear", "1" }));
        CHECK(NebulaManagerClient::Config::getRenderNear());
        CHECK(parse(parser, { "renderNear", "0" }));
        CHECK(!NebulaManagerClient::Config::getRenderNear());
        CHECK(parse(parser, { "renderNear", "0abc" }));
        CHECK(!NebulaManagerClient::Config::getRenderNear());
        CHECK(parse(parser, { "renderNear", "yes" }));
        CHECK(NebulaManagerClient::Config::getRenderNear());
        CHECK(parse(parser, { "renderFar", "1" }));
        CHECK(NebulaManagerClient::Config::getRenderFar());
        CHECK(parse(parser, { "renderFar", "0" }));
        CHECK(!NebulaManagerClient::Config::getRenderFar());
        CHECK(!NebulaManagerClient::Config::getRegenerate());

        // a missing argument reads as the empty string: 0 / 0.0 (the original reads past the vector, this implementation does not)
        CHECK(parse(parser, { "numShells" }));
        CHECK_EQ(NebulaManagerClient::Config::getNumShells(), 0);
        CHECK(parse(parser, { "orientedPercent" }));
        CHECK(sameBits(NebulaManagerClient::Config::getOrientedPercent(), 0.0f));
        CHECK(parse(parser, { "renderFar" }));
        CHECK(NebulaManagerClient::Config::getRenderFar());                   // an empty argument does not start with '0'

        // reload with an empty scene name leaves the nebula manager empty
        CHECK(parse(parser, { "reload" }));
    }

    void testNoPlayer()
    {
        std::printf("-- without a player creature\n");
        SwgCuiCommandParserNebula parser;
        resetConfig();
        CHECK(Game::getPlayerCreature() == nullptr);
        CHECK(parse(parser, { "regenerate" }));                               // true and nothing done
        CHECK(parse(parser, {}));
        CHECK(parse(parser, { "density", "9" }));
        CHECK(!NebulaManagerClient::Config::getRegenerate());
        CHECK(sameBits(CuiPreferences::getGlobalNebulaDensity(), -1.0f));
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    installCrashFilter();
    setUpObjectEnvironment();
    installPlayerEnvironment();
    testNoPlayer();
    {
        PlayerScene player("w23_05_nebula", 9400);
        CHECK(Game::getPlayerCreature() == player.creature);
        testTable();
        testBranches();
    }
    std::printf("w23_05_nebula_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
