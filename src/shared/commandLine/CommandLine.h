// CommandLine.h -- the shared command line parser.
//
// The program keeps every command line string it is given in one static text buffer.  parseOptions() takes a description of the
// options the program understands (an array of OptionSpec entries that nests lists, switches and options), turns it into a tree,
// scans the text into a per-option table of occurrences and then lets the tree claim those occurrences.  The accessors read the
// table afterwards.
//
#ifndef SWG_SHARED_COMMANDLINE_COMMANDLINE_H
#define SWG_SHARED_COMMANDLINE_COMMANDLINE_H

#include <cstddef>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// the two kinds of list (first int of a list entry)
enum OP_ListType
{
    OPLT_Normal,
    OPLT_MinimumMatch
};

class CommandLine
{
public:
    // entry kinds of the option description array
    enum OptionSpecType
    {
        OST_BeginList,
        OST_EndList,
        OST_BeginSwitch,
        OST_EndSwitch,
        OST_BeginListNode,
        OST_EndListNode,
        OST_BeginSwitchNode,
        OST_EndSwitchNode,
        OST_Option
    };

    // One entry of the description.  The meaning of the two ints depends on the kind:
    //   begin list:        int1 = OP_ListType, int2 = minimum number of matching nodes (minimum-match lists)
    //   begin switch:      int1 = non-zero when one branch must be present
    //   begin list node:   int1 = may repeat, int2 = must be present
    //   begin switch node: int1 = may repeat
    //   option:            int1 = argument policy (0 none, 1 required, 2 optional), char1 = short name, charp1 = long name
    // The layout is the one the original parser walks (20 bytes per entry).
    struct OptionSpec
    {
        OptionSpecType optionType;
        int int1;
        int int2;
        char char1;
        const char *charp1;
    };

    enum ArgumentPolicy
    {
        AP_None,
        AP_Required,
        AP_Optional
    };

    // results of parseOptions() (and of the tree matching inside it)
    enum MatchCode
    {
        MC_MATCH = 1,
        MC_NO_MATCH = 0,
        MC_REQUIRED_MISSING = -1,      // a node that must be present is not (after an earlier node matched)
        MC_SWITCH_CONFLICT = -2,       // two branches of one switch matched
        MC_NODE_REPEATED = -3,         // a node that may occur once occurred again
        MC_ARG_UNEXPECTED = -4,        // the tree option takes no argument but one was given
        MC_ARG_MISSING = -5,           // the tree option needs an argument and none was given
        MC_OPTIONS_LEFT_OVER = -6,     // the text holds occurrences the tree did not claim
        MC_TOO_FEW_NODES = -7,         // a minimum-match list matched fewer nodes than its minimum

        // errors found while scanning the text
        MC_UNKNOWN_OPTION = -101,
        MC_SYNTAX_ERROR = -102,
        MC_ARG_EXPECTED = -103,
        MC_ARG_NOT_ALLOWED = -104,
        MC_UNTAGGED_NOT_ALLOWED = -105
    };

    // tree classes of the original (RTTI .?AVCollection / List / Switch@CommandLine@@); defined in CommandLine.cpp
    class Collection;
    class List;
    class Switch;

    static constexpr OptionSpec makeSpec(OptionSpecType type, int first = 0, int second = 0, char shortName = 0, const char *longName = nullptr)
    {
        return OptionSpec{ type, first, second, shortName, longName };
    }

    static void install();
    static void remove();

    static void absorbString(const char *text);
    static void absorbStrings(const char **texts, int textCount);

    static const char *getPostCommandLineString();
    static MatchCode parseOptions(const OptionSpec *specs, int specCount);

    static bool getOptionExists(char shortName, int occurrence = 0);
    static bool getOptionExists(const char *longName, int occurrence = 0);
    static int getOccurrenceCount(char shortName);
    static int getOccurrenceCount(const char *longName);
    static const char *getOptionString(char shortName, int occurrence = 0);
    static const char *getOptionString(const char *longName, int occurrence = 0);
    static int getOptionInt(char shortName, int occurrence = 0);
    static int getOptionInt(const char *longName, int occurrence = 0);

    // plain arguments are recorded under the reserved short name 1
    static int getUntaggedOccurrenceCount();
    static const char *getUntaggedString(int occurrence = 0);
    static int getUntaggedInt(int occurrence = 0);
};

SWG_ORIGINAL_LAYOUT(sizeof(CommandLine::OptionSpec) == 20, "OptionSpec: 20-byte entries");
SWG_ORIGINAL_LAYOUT(offsetof(CommandLine::OptionSpec, int1) == 4 && offsetof(CommandLine::OptionSpec, int2) == 8, "OptionSpec ints");
SWG_ORIGINAL_LAYOUT(offsetof(CommandLine::OptionSpec, char1) == 12 && offsetof(CommandLine::OptionSpec, charp1) == 16, "OptionSpec names");

// ----------------------------------------------------------------------
// description helpers (each expands to one OptionSpec, the SINGLE forms to three)

#define OP_ARG_NONE 0
#define OP_ARG_REQUIRED 1
#define OP_ARG_OPTIONAL 2

#define OP_NODE_OPTIONAL 0
#define OP_NODE_REQUIRED 1

#define OP_MULTIPLE_DENIED 0
#define OP_MULTIPLE_ALLOWED 1

#define OP_SNAME_UNTAGGED 1
#define OP_LNAME_UNTAGGED nullptr

#define OP_BEGIN_LIST() CommandLine::makeSpec(CommandLine::OST_BeginList, OPLT_Normal)
#define OP_BEGIN_MINIMUM_MATCH_LIST(least) CommandLine::makeSpec(CommandLine::OST_BeginList, OPLT_MinimumMatch, (least))
#define OP_END_LIST() CommandLine::makeSpec(CommandLine::OST_EndList)
#define OP_END_MINIMUM_MATCH_LIST() OP_END_LIST()
#define OP_BEGIN_SWITCH(oneNeeded) CommandLine::makeSpec(CommandLine::OST_BeginSwitch, (oneNeeded))
#define OP_END_SWITCH() CommandLine::makeSpec(CommandLine::OST_EndSwitch)
#define OP_BEGIN_LIST_NODE(repeat, needed) CommandLine::makeSpec(CommandLine::OST_BeginListNode, (repeat), (needed))
#define OP_END_LIST_NODE() CommandLine::makeSpec(CommandLine::OST_EndListNode)
#define OP_BEGIN_SWITCH_NODE(repeat) CommandLine::makeSpec(CommandLine::OST_BeginSwitchNode, (repeat))
#define OP_END_SWITCH_NODE() CommandLine::makeSpec(CommandLine::OST_EndSwitchNode)
#define OP_OPTION(letter, word, arg) CommandLine::makeSpec(CommandLine::OST_Option, (arg), 0, (letter), (word))

#define OP_SINGLE_LIST_NODE(letter, word, arg, repeat, needed) \
    OP_BEGIN_LIST_NODE(repeat, needed), OP_OPTION(letter, word, arg), OP_END_LIST_NODE()
#define OP_SINGLE_SWITCH_NODE(letter, word, arg, repeat) \
    OP_BEGIN_SWITCH_NODE(repeat), OP_OPTION(letter, word, arg), OP_END_SWITCH_NODE()

// ----------------------------------------------------------------------

inline int CommandLine::getUntaggedOccurrenceCount()
{
    return getOccurrenceCount(static_cast<char>(OP_SNAME_UNTAGGED));
}

inline const char *CommandLine::getUntaggedString(int occurrence)
{
    return getOptionString(static_cast<char>(OP_SNAME_UNTAGGED), occurrence);
}

inline int CommandLine::getUntaggedInt(int occurrence)
{
    return getOptionInt(static_cast<char>(OP_SNAME_UNTAGGED), occurrence);
}

#endif
