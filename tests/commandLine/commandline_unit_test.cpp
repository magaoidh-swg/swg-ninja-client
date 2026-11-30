// commandline_unit_test.cpp -- hand-derived behaviour cases of CommandLine.  Return codes are the values the original
// returns (1 match, -102 parse error, -101 unknown option, -103 expecting argument, -104 unexpected argument, -105 untagged argument
// denied; list matching: 0 no match, -1 required missing, -3 too many node matches, -7 too few children; -6 unmatched options).
#include "CommandLine.h"
#include "ExitChain.h"
#include "PerThreadData.h"
#include "TestHarness.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    int run(const CommandLine::OptionSpec *spec, int count, const char *line)
    {
        CommandLine::remove();
        CommandLine::install();
        CommandLine::absorbString(line);
        return static_cast<int>(CommandLine::parseOptions(spec, count));
    }
}

int main()
{
    PerThreadData::install();
    CommandLine::install();

    // list: -v/--verbose (optional, once), -f/--file=<arg> (required node, repeatable), untagged strings (optional, repeatable)
    const CommandLine::OptionSpec listSpec[] = {
        OP_BEGIN_LIST(),
        OP_SINGLE_LIST_NODE('v', "verbose", OP_ARG_NONE, OP_MULTIPLE_DENIED, OP_NODE_OPTIONAL),
        OP_SINGLE_LIST_NODE('f', "file", OP_ARG_REQUIRED, OP_MULTIPLE_ALLOWED, OP_NODE_REQUIRED),
        OP_SINGLE_LIST_NODE(OP_SNAME_UNTAGGED, OP_LNAME_UNTAGGED, OP_ARG_REQUIRED, OP_MULTIPLE_ALLOWED, OP_NODE_OPTIONAL),
        OP_END_LIST()
    };
    const int n = static_cast<int>(sizeof(listSpec) / sizeof(listSpec[0]));

    CHECK_EQ(run(listSpec, n, "-v -f one.txt --file=two.txt"), 1);
    CHECK(CommandLine::getOptionExists('v'));
    CHECK(CommandLine::getOptionExists("verbose"));
    CHECK_EQ(CommandLine::getOccurrenceCount('f'), 2);
    CHECK_STR(CommandLine::getOptionString('f', 0), "one.txt");
    CHECK_STR(CommandLine::getOptionString("file", 1), "two.txt");
    CHECK(!CommandLine::getOptionExists('x'));

    CHECK_EQ(run(listSpec, n, "--file = \"with space.txt\" loose1 loose2"), 1);
    CHECK_STR(CommandLine::getOptionString('f', 0), "with space.txt");
    CHECK_EQ(CommandLine::getUntaggedOccurrenceCount(), 2);
    CHECK_STR(CommandLine::getUntaggedString(1), "loose2");

    CHECK_EQ(run(listSpec, n, "-f 7 -- anything --goes -here"), 1);
    CHECK_EQ(CommandLine::getOptionInt('f', 0), 7);
    CHECK_STR(CommandLine::getPostCommandLineString(), "anything --goes -here");

    CHECK_EQ(run(listSpec, n, "-v"), -1);                 // required -f missing
    CHECK_EQ(run(listSpec, n, "-v -v -f a"), -3);         // -v given twice but not repeatable (too many node matches)
    CHECK_EQ(run(listSpec, n, "-f a -z"), -101);          // unknown short option
    CHECK_EQ(run(listSpec, n, "-f a --nope"), -101);      // unknown long option
    CHECK_EQ(run(listSpec, n, "-f a --verbose=yes"), -104);   // argument for an option without one
    CHECK_EQ(run(listSpec, n, "--file"), -103);           // required argument missing

    // switch: exactly one of -a / -b
    const CommandLine::OptionSpec switchSpec[] = {
        OP_BEGIN_SWITCH(1),
        OP_SINGLE_SWITCH_NODE('a', "alpha", OP_ARG_NONE, OP_MULTIPLE_DENIED),
        OP_SINGLE_SWITCH_NODE('b', "beta", OP_ARG_OPTIONAL, OP_MULTIPLE_ALLOWED),
        OP_END_SWITCH()
    };
    const int sn = static_cast<int>(sizeof(switchSpec) / sizeof(switchSpec[0]));
    CHECK_EQ(run(switchSpec, sn, "-a"), 1);
    CHECK_EQ(run(switchSpec, sn, "--beta=3 -b"), 1);
    CHECK_EQ(CommandLine::getOccurrenceCount('b'), 2);
    CHECK(CommandLine::getOptionString('b', 1) == 0);     // an occurrence without an argument has no string
    CHECK_EQ(run(switchSpec, sn, "x"), -105);             // no untagged option in the tree

    // minimum-match list: at least two of the three nodes
    const CommandLine::OptionSpec minSpec[] = {
        OP_BEGIN_MINIMUM_MATCH_LIST(2),
        OP_SINGLE_LIST_NODE('a', "alpha", OP_ARG_NONE, OP_MULTIPLE_DENIED, OP_NODE_OPTIONAL),
        OP_SINGLE_LIST_NODE('b', "beta", OP_ARG_NONE, OP_MULTIPLE_DENIED, OP_NODE_OPTIONAL),
        OP_SINGLE_LIST_NODE('c', "gamma", OP_ARG_NONE, OP_MULTIPLE_DENIED, OP_NODE_OPTIONAL),
        OP_END_MINIMUM_MATCH_LIST()
    };
    const int mn = static_cast<int>(sizeof(minSpec) / sizeof(minSpec[0]));
    CHECK_EQ(run(minSpec, mn, "-a -c"), 1);
    CHECK_EQ(run(minSpec, mn, "-a"), -7);
    CHECK_EQ(run(minSpec, mn, ""), 0);

    ExitChain::run();
    std::printf("commandline_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
