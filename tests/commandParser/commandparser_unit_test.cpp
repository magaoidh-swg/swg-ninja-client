// commandparser_unit_test.cpp -- behaviour of CommandParser / CommandParserHistory with expectations taken from the original
// (the texts of the message table, the help layouts, the return codes).
#include "TestHarness.h"

#include "CommandParser.h"
#include "CommandParserHistory.h"
#include "CommandPermissionManager.h"
#include "NetworkId.h"
#include "UnicodeUtils.h"

#include <string>
#include <vector>

typedef CommandParser::String_t S;
typedef CommandParser::StringVector_t SV;

namespace
{
    S W(const char *s) { return Unicode::narrowToWide(s); }
    std::string N(const S &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r.push_back(static_cast<char>(s[i]));
        return r;
    }

    // a node that records how it was called
    struct Recorder : CommandParser
    {
        Recorder(const char *c, size_t m, const char *a, const char *h) : CommandParser(c, m, a, h, nullptr), calls(0) {}
        bool performParsing(const NetworkId &, const StringVector_t &argv, const String_t &orig, String_t &result, const CommandParser *node) override
        {
            ++calls;
            lastArgs.clear();
            for (size_t i = 0; i < argv.size(); ++i)
                lastArgs += (i ? "|" : "") + N(argv[i]);
            lastOrig = N(orig);
            lastNode = node;
            result += W("handled");
            return handlerResult;
        }
        int calls;
        std::string lastArgs, lastOrig;
        const CommandParser *lastNode = nullptr;
        bool handlerResult = true;
    };

    struct Deny : CommandPermissionManager
    {
        bool isCommandAllowed(const NetworkId &, const Unicode::String &path) const override
        {
            lastPath = N(path);
            return allow;
        }
        mutable std::string lastPath;
        bool allow = true;
    };
}

int main()
{
    const NetworkId user(5);

    // ---- message table (texts and numbering) ---------------------------------------------------------------------------------
    {
        CommandParser root("root", 0, "", "", nullptr);
        CHECK_EQ(CommandParser::ERR_NOT_ENOUGH_ARGUMENTS, 12);
        CHECK_EQ(CommandParser::ERR_NO_NODES, 14);
        CHECK_EQ(CommandParser::ERR_NO_SUBCOMMAND_SPECIFIED, 15);
        CHECK_EQ(CommandParser::ERR_PERMISSION_DENIED, 28);
        CHECK_EQ(CommandParser::ERR_NUM_ERRS, 50);
        CHECK(N(root.getErrorMessage(CommandParser::ERR_SUCCESS)) == "Command completed succesfully.");
        CHECK(N(root.getErrorMessage(CommandParser::ERR_NO_SUBCOMMAND_SPECIFIED)) == "No subcommand specified.  Subcommands:\n");
        CHECK(N(root.getErrorMessage(CommandParser::ERR_SCRIPTING_DISABLED)) == "Scripting is disabled.");
        // ERR_NO_USER_OBJECT (32) and values outside the table have no entry -> the "no error message" text
        CHECK(N(root.getErrorMessage(CommandParser::ERR_NO_USER_OBJECT)) == "No error message available!");
        CHECK(N(root.getErrorMessage(static_cast<CommandParser::ErrorType>(99))) == "No error message available!");
        CHECK(N(root.getErrorMessage(S(), CommandParser::ERR_FAIL)) == ": Command failed!");
        CHECK(N(root.getErrorMessage(W("pre"), CommandParser::ERR_FAIL)) == "pre: Command failed!");
    }

    // ---- abbreviation / equality ----------------------------------------------------------------------------------------------
    CHECK(CommandParser::isAbbrev(S(), W("anything")));
    CHECK(CommandParser::isAbbrev(W("HEL"), W("help")));
    CHECK(CommandParser::isAbbrev(W("help"), W("help")));
    CHECK(!CommandParser::isAbbrev(W("helpx"), W("help")));
    CHECK(!CommandParser::isAbbrev(W("hex"), W("help")));
    CHECK(CommandParser::isAbbrev(W("l"), "LOOK"));
    CHECK(CommandParser::isCommand(W("look"), "look"));
    CHECK(!CommandParser::isCommand(W("Look"), "look"));

    // ---- tree walk, return codes, arguments ----------------------------------------------------------------------------------
    {
        CommandParser root("root", 0, "", "", nullptr);
        CHECK_EQ(root.getInstanceCount(), 1u);
        Recorder *look = new Recorder("look", 1, "<what>", "look at something");
        Recorder *list = new Recorder("list", 0, "", "list things");
        CommandParser *group = new CommandParser("group", 0, "", "group commands", nullptr);
        Recorder *add = new Recorder("add", 2, "<a> <b>", "add");
        root.addSubCommand(look);
        root.addSubCommand(list);
        root.addSubCommand(group);
        group->addSubCommand(add);
        CHECK(look->getParent() == &root);
        CHECK(N(add->constructFullPath()) == "root group add");
        CHECK(N(add->constructFullPath(W("x"))) == "root group add x");
        CHECK(N(root.constructFullPath()) == "root");

        S result;
        CHECK_EQ(root.parse(user, W("look   the   tree"), result), CommandParser::ERR_SUCCESS);
        CHECK(N(result) == "handled");
        CHECK(look->lastArgs == "look|the|tree");
        CHECK(look->lastOrig == "look   the   tree");
        CHECK(look->lastNode == look);

        // abbreviation, case-insensitive, first match in sorted order ("list" < "look")
        result.clear();
        CHECK_EQ(root.parse(user, W("L"), result), CommandParser::ERR_SUCCESS);
        CHECK_EQ(list->calls, 1);
        CHECK_EQ(look->calls, 1);

        // not enough arguments
        result.clear();
        CHECK_EQ(root.parse(user, W("look"), result), CommandParser::ERR_NOT_ENOUGH_ARGUMENTS);
        CHECK(N(result) == "root look: Not enough arguments.\nUsage:  look <what>");
        result.clear();
        CHECK_EQ(root.parse(user, W("group add one"), result), CommandParser::ERR_NOT_ENOUGH_ARGUMENTS);
        CHECK(N(result) == "root group add: Not enough arguments.\nUsage:  add <a> <b>");

        // unknown (sub)commands
        result.clear();
        CHECK_EQ(root.parse(user, W("nope"), result), CommandParser::ERR_CMD_NOT_FOUND);
        CHECK(N(result) == "root nope: Command not found.");
        result.clear();
        CHECK_EQ(root.parse(user, W("group zz"), result), CommandParser::ERR_SUBCMD_NOT_FOUND);
        CHECK(N(result) == "root group zz: Subcommand not found.");

        // inner node without further tokens: list the sub-commands, success
        result.clear();
        CHECK_EQ(root.parse(user, W("group"), result), CommandParser::ERR_SUCCESS);
        CHECK(N(result) ==
              "root group: No subcommand specified.  Subcommands:\n"
              "Commands:         | Options                 | Info\n-------------------------------------------------------\n"
              "group\\@03\\@06group commands\n"
              "  add\\@03<a> <b>\\@06add\n");

        // a handler that returns false -> ERR_NO_HANDLER
        look->handlerResult = false;
        result.clear();
        CHECK_EQ(root.parse(user, W("look x"), result), CommandParser::ERR_NO_HANDLER);
        look->handlerResult = true;

        // ';' separates lines, a missing newline is inserted between the result of two lines
        result.clear();
        CHECK_EQ(root.parse(user, W("look a ; list"), result), CommandParser::ERR_SUCCESS);
        CHECK(N(result) == "handled\nhandled");
        // "alias" keeps the remaining text whole
        {
            Recorder *alias = new Recorder("alias", 0, "", "");
            root.addSubCommand(alias);
            result.clear();
            alias->calls = 0;
            CHECK_EQ(root.parse(user, W("alias foo look a;list"), result), CommandParser::ERR_SUCCESS);
            CHECK_EQ(alias->calls, 1);
            CHECK(alias->lastArgs == "alias|foo|look|a;list");
        }
        // empty input
        result.clear();
        CHECK_EQ(root.parse(user, S(), result), CommandParser::ERR_NONE);

        // chopInputStrings
        SV sv;
        CommandParser::chopInputStrings(W(" a ;b;; c d "), sv);
        CHECK_EQ(sv.size(), 3u);
        CHECK(N(sv[0]) == "a" && N(sv[1]) == "b" && N(sv[2]) == "c d");
        sv.clear();
        CommandParser::chopInputStrings(W("x;/Alias y;z"), sv);
        CHECK_EQ(sv.size(), 2u);
        CHECK(N(sv[1]) == "/Alias y;z");
    }

    // ---- default sub-command, delegate, permission manager ----------------------------------------------------------------
    {
        Recorder handler("handler", 0, "", "");
        CommandParser root("root", 0, "", "", nullptr);
        CommandParser *tools = root.addSubCommand(new CommandParser("tools", 0, "", "", nullptr));
        CommandParser *a = tools->addSubCommand(new CommandParser("a", 0, "", "", &handler));
        CommandParser *b = tools->addSubCommand(new CommandParser("b", 0, "", "", nullptr));
        b->setDefault(true);
        S result;
        // no token after "tools": the default sub-command "b" is run (no handler -> base text)
        CHECK_EQ(root.parse(user, W("tools"), result), CommandParser::ERR_SUCCESS);
        CHECK(N(result) == "root tools b: No parser implemented!");
        result.clear();
        CHECK_EQ(root.parse(user, W("tools a x y"), result), CommandParser::ERR_SUCCESS);
        CHECK_EQ(handler.calls, 1);
        CHECK(handler.lastArgs == "a|x|y");
        CHECK(handler.lastNode == a);

        Deny deny;
        CommandParser::setPermissionManager(&deny);
        result.clear();
        CHECK_EQ(root.parse(user, W("tools a"), result), CommandParser::ERR_SUCCESS);
        CHECK(deny.lastPath == "tools.a");
        deny.allow = false;
        result.clear();
        CHECK_EQ(root.parse(user, W("tools a"), result), CommandParser::ERR_PERMISSION_DENIED);
        CHECK(N(result) == "a: Permission denied.");
        CommandParser::setPermissionManager(nullptr);
    }

    // ---- tab completion, help ------------------------------------------------------------------------------------------------
    {
        CommandParser root("root", 0, "", "", nullptr);
        root.addSubCommand(new CommandParser("help", 0, "[cmd]", "show help", nullptr));
        root.addSubCommand(new CommandParser("heal", 0, "", "", nullptr));
        root.addSubCommand(new CommandParser("quit", 0, "", "", nullptr));
        SV results;
        size_t st = 0, en = 0;
        CHECK(root.tabCompleteToken(W("he"), 2, results, st, en));
        CHECK_EQ(results.size(), 2u);
        CHECK(N(results[0]) == "heal" && N(results[1]) == "help");
        results.clear();
        CHECK(root.tabCompleteToken(W("heal "), 5, results, st, en));   // behind a space: an empty token below "heal"
        CHECK_EQ(results.size(), 0u);                                    // "heal" has no sub-commands
        results.clear();
        CHECK(root.tabCompleteToken(W(""), 0, results, st, en));
        CHECK_EQ(results.size(), 3u);

        S h;
        root.showHelp(h);
        CHECK(N(h) ==
              "Commands:         | Options                 | Info\n-------------------------------------------------------\n"
              "  heal\\@03\\@06\n  help\\@03[cmd]\\@06show help\n  quit\\@03\\@06\n");
        S leaf;
        root.addSubCommand(new CommandParser("leaf", 1, "<x>", "a leaf", nullptr));
        SV argv;
        argv.push_back(W("leaf"));
        CommandParser *found = root.findParser(argv, 0);
        CHECK(found != nullptr);
        if (found)
        {
            found->showHelp(leaf);
            CHECK(N(leaf) == "Usage: leaf <x>   : a leaf\n");
        }
        SV bad;
        bad.push_back(W("zz"));
        CHECK(root.findParser(bad, 0) == nullptr);

        S rec;
        SV args;
        args.push_back(W("a"));
        args.push_back(W("b c"));
        args.push_back(W("d\"e"));
        CommandParser::reconstructString(args, 0, 10, true, rec);
        CHECK(N(rec) == "a b c \"d\"e\"");
        CommandParser::reconstructString(args, 1, 2, false, rec);
        CHECK(N(rec) == "b c");
    }

    // ---- instance counting / replacement --------------------------------------------------------------------------------------
    {
        const size_t base = CommandParser::getInstanceCount();
        {
            CommandParser root("root", 0, "", "", nullptr);
            root.addSubCommand(new CommandParser("x", 0, "", "", nullptr));
            CommandParser *second = new CommandParser("x", 0, "", "second", nullptr);
            root.addSubCommand(second);    // replaces (and deletes) the first
            CHECK_EQ(CommandParser::getInstanceCount(), base + 2);
            CHECK_EQ(root.getSubCommandCount(), 1u);
        }
        CHECK_EQ(CommandParser::getInstanceCount(), base);
    }

    // ---- history -----------------------------------------------------------------------------------------------------------------
    {
        CommandParserHistory h;
        CHECK_EQ(h.getMaxSize(), 50u);
        S r;
        CHECK(!h.back(r));
        CHECK(!h.forward(r));
        CHECK(!h.front(r));
        h.push(W("one"));
        h.push(W("two"));
        h.push(W("two"));    // identical to the newest: ignored
        h.push(W("three"));
        CHECK_EQ(h.getHistoryList().size(), 3u);
        CHECK(h.back(r) && N(r) == "three");
        CHECK(h.back(r) && N(r) == "two");
        CHECK(h.back(r) && N(r) == "one");
        CHECK(!h.back(r));
        CHECK(h.forward(r) && N(r) == "two");
        CHECK(h.forward(r) && N(r) == "three");
        CHECK(!h.forward(r));          // steps off the newest entry: index -1
        CHECK(h.back(r) && N(r) == "three");
        h.resetIndex();
        CHECK(h.front(r) && N(r) == "three");
        CHECK(h.getHistoryCommandByAbbrev(W("t"), r) && N(r) == "three");
        CHECK(h.getHistoryCommandByAbbrev(W("on"), r) && N(r) == "one");
        CHECK(!h.getHistoryCommandByAbbrev(W("T"), r));   // case-sensitive
        h.setMaxSize(2);
        h.push(W("four"));
        // only ONE entry is dropped per push, so a lowered maximum is reached gradually
        CHECK_EQ(h.getHistoryList().size(), 3u);
        CHECK(N(h.getHistoryList().back()) == "two");
    }

    std::printf("commandparser_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
