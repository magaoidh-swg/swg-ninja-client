// w8_21_command_parser_test -- SwgCuiCommandParserDefault and CuiChatParserStrategy with expectations derived from the
// behaviour of the original: the sub command table (the 33 rows the static initialiser builds), the alias table (set / replace / remove / save / load / execute and
// the recursion guard), the "help" / "history" / "version" / "resize" / "unalias" / "alias" output texts and the strategy's routing of "/command" lines.
#include "CuiChatParserStrategy.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "SwgCuiCommandParserDefault.h"
#include "TestHarness.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    typedef SwgCuiCommandParserDefault P;

    Unicode::String wide(const char *s) { return Unicode::narrowToWide(s); }
    std::string narrow(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    class History : public P::HistorySource
    {
    public:
        void getHistory(std::vector<Unicode::String> &lines) const override
        {
            lines.push_back(wide("first"));
            lines.push_back(wide("second"));
            lines.push_back(wide("third"));
        }
    };

    class RecordingStrategy : public P::Strategy
    {
    public:
        std::vector<std::string> lines;
        bool parse(const Unicode::String &line, Unicode::String &result) override
        {
            lines.push_back(narrow(line));
            result += wide("[strategy]");
            return true;
        }
    };

    class Reenter : public P::Strategy
    {
    public:
        explicit Reenter(P &p) : parser(p), depth(0) {}
        bool parse(const Unicode::String &line, Unicode::String &result) override
        {
            ++depth;
            if (depth > 3)
                return true;
            Unicode::String inner;
            parser.parse(NetworkId::cms_invalid, line, inner);
            result += inner;
            return true;
        }
        P &parser;
        int depth;
    };

    struct Run
    {
        CommandParser::ErrorType error;
        std::string text;
    };

    Run run(P &parser, const char *line)
    {
        Run r;
        Unicode::String result;
        r.error = parser.parse(NetworkId::cms_invalid, wide(line), result);
        r.text = narrow(result);
        return r;
    }

    std::vector<std::string> s_reports;
    void collectReport(int, const char *text) { s_reports.push_back(text); }
    void fatalHook(const char *text) { s_reports.push_back(std::string("FATAL ") + text); }

    // the dispatch chain of performParsing also knows commands that are not rows of the sub command table (resize, serverhelp, createMail ...): a node that
    // delegates to the parser reaches it with the node's argv, so the test calls performParsing the way the delegate call does
    Run direct(P &parser, const char *line)
    {
        CommandParser::StringVector_t argv;
        std::string rest(line);
        size_t pos = 0;
        while (pos < rest.size())
        {
            const size_t end = rest.find(' ', pos);
            argv.push_back(wide(rest.substr(pos, end == std::string::npos ? std::string::npos : end - pos).c_str()));
            if (end == std::string::npos)
                break;
            pos = end + 1;
        }
        Run r;
        Unicode::String result;
        r.error = parser.performParsing(NetworkId::cms_invalid, argv, wide(line), result, nullptr) ? CommandParser::ERR_SUCCESS : CommandParser::ERR_FAIL;
        r.text = narrow(result);
        return r;
    }

    // a unique file name so the test can run next to others
    const char *const kAliasFile = "w8_21_aliases_test.txt";
}

int main()
{
    FoundationDebug::setReportSink(&collectReport);
    FoundationDebug::setFatalHook(&fatalHook);
    std::remove(kAliasFile);
    std::remove("aliases.txt");
    P::resetHost();
    P::resetAliasesForTests();

    // ---- the command table -------------------------------------------------------------------------------------------------------------------------
    {
        const CommandParser::CmdInfo *const table = P::getCommandTable();
        int rows = 0;
        while (table[rows].m_cmd[0] != 0)
            ++rows;
        CHECK_EQ(rows, 33);
        CHECK_STR(table[0].m_cmd, "help");
        CHECK_STR(table[6].m_cmd, "spatialChat");
        CHECK_EQ(static_cast<int>(table[6].m_minArgs), 1);
        CHECK_STR(table[16].m_cmd, "brightnessContrastGamma");
        CHECK_EQ(static_cast<int>(table[16].m_minArgs), 3);
        CHECK_STR(table[32].m_cmd, "reloadTextures");
    }

    History history;
    P *parser = new P(&history);
    CHECK_EQ(static_cast<int>(P::getInstanceCount()), 1);
    CHECK_EQ(static_cast<int>(parser->getSubCommandCount()), 33);
    CHECK_STR(parser->getAliasFileName().c_str(), "aliases.txt");

    // ---- history: newest first, numbered from the oldest line -----------------------------------------------------------------------------------------
    {
        const Run r = run(*parser, "history");
        CHECK_EQ(r.error, CommandParser::ERR_SUCCESS);
        CHECK_STR(r.text.c_str(), "History:\n-----------------------------------------------\n  2 ]  third\n  1 ]  second\n  0 ]  first\n");
    }

    // ---- version -----------------------------------------------------------------------------------------------------------------------------------
    {
        const Run r = run(*parser, "version");
        CHECK_STR(r.text.c_str(), "stage.119798");
    }

    // ---- resize with a resolution that does not exist -----------------------------------------------------------------------------------------------
    {
        const Run r = direct(*parser, "resize 100 100");
        CHECK_STR(r.text.c_str(), "Valid resolutions are:\n  800 600\n  1024 768\n  1280 960\n  1280 1024\n  1600 1200\n");
    }
    {
        int resizedW = 0, resizedH = 0;
        P::host().resizeWindow = [&](int w, int h) { resizedW = w; resizedH = h; };
        const Run r = direct(*parser, "resize 1024 768");
        CHECK_EQ(resizedW, 1024);
        CHECK_EQ(resizedH, 768);
        CHECK_STR(r.text.c_str(), "");
        P::host().resizeWindow = nullptr;
    }

    // ---- serverhelp goes out as ConGenericMessage text: every word followed by a blank -------------------------------------------------------------
    {
        std::string sent;
        P::host().sendConGenericMessage = [&](const std::string &s) { sent = s; };
        direct(*parser, "serverhelp who now");
        CHECK_STR(sent.c_str(), "serverhelp who now ");
        P::host().sendConGenericMessage = nullptr;
    }

    // ---- aliases -------------------------------------------------------------------------------------------------------------------------------------
    {
        Run r = run(*parser, "alias greet spatialChat hello there");
        CHECK_STR(r.text.c_str(), "Alias set.");
        CHECK_EQ(static_cast<int>(P::getAliases().size()), 1);
        // the value keeps a blank after every word (the original appends one after each argument)
        CHECK(!P::getAliases().empty());
        if (!P::getAliases().empty())
            CHECK_STR(narrow(P::getAliases().begin()->second).c_str(), "spatialChat hello there ");
        CHECK_EQ(static_cast<int>(parser->getSubCommandCount()), 34);

        // the file was written ("alias" saves after a successful set): key, one blank, value, newline
        std::FILE *f = std::fopen("aliases.txt", "rb");
        CHECK(f != nullptr);
        if (f)
        {
            char buffer[256] = {};
            const size_t n = std::fread(buffer, 1, sizeof(buffer) - 1, f);
            buffer[n] = 0;
            std::fclose(f);
            CHECK_STR(buffer, "greet spatialChat hello there \n");
        }

        // listing
        r = run(*parser, "alias");
        CHECK_STR(r.text.c_str(), "Aliases:\ngreet  \\@02 - spatialChat hello there \n");
        r = run(*parser, "alias g");
        CHECK_STR(r.text.c_str(), "Matching aliases (abbrev):\ngreet  \\@02 - spatialChat hello there \n");
        r = run(*parser, "alias x");
        CHECK_STR(r.text.c_str(), "Matching aliases (abbrev):\n");

        // an argument with a blank is quoted
        r = run(*parser, "alias qalias say \"two words\"");
        CHECK_STR(r.text.c_str(), "Alias set.");
        CHECK_EQ(static_cast<int>(P::getAliases().size()), 2);
    }

    // ---- executing an alias: the text that goes through the strategy is the value followed by the arguments, each followed by a blank --------------------
    {
        RecordingStrategy strategy;
        parser->setStrategy(&strategy);
        const Run r = run(*parser, "greet world");
        CHECK_EQ(r.error, CommandParser::ERR_SUCCESS);
        CHECK_EQ(static_cast<int>(strategy.lines.size()), 1);
        if (!strategy.lines.empty())
            CHECK_STR(strategy.lines[0].c_str(), "spatialChat hello there  world ");
        CHECK_STR(r.text.c_str(), "Executing alias 'greet' -> 'spatialChat hello there '...\n[strategy]");
        parser->setStrategy(nullptr);
    }

    // ---- the recursion guard ---------------------------------------------------------------------------------------------------------------------------
    {
        run(*parser, "alias loop loop");
        Reenter reenter(*parser);
        parser->setStrategy(&reenter);
        const Run r = run(*parser, "loop");
        CHECK(r.text.find("Alias recursion guard hit.  Stopping alias execution.") != std::string::npos);
        parser->setStrategy(nullptr);
    }

    // ---- unalias removes the table row and the command node of every parser ----------------------------------------------------------------------------
    {
        const size_t before = parser->getSubCommandCount();
        const Run r = run(*parser, "unalias greet");
        CHECK_STR(r.text.c_str(), "Alias 'greet' removed.\n");                     // "Alias '" + key + "' removed" + ".\n"
        CHECK_EQ(static_cast<int>(parser->getSubCommandCount()), static_cast<int>(before) - 1);
        const Run again = run(*parser, "greet");
        CHECK(again.error != CommandParser::ERR_SUCCESS);
    }

    // ---- a second parser sees the same table (and the aliases are added to it) -------------------------------------------------------------------------
    {
        P *second = new P(nullptr);
        CHECK_EQ(static_cast<int>(P::getInstanceCount()), 2);
        run(*parser, "alias shared hello");
        CHECK_EQ(static_cast<int>(second->getSubCommandCount()), static_cast<int>(parser->getSubCommandCount()));
        delete second;
        CHECK_EQ(static_cast<int>(P::getInstanceCount()), 1);
    }

    // ---- save_alias / load_alias ---------------------------------------------------------------------------------------------------------------------
    {
        Run r = run(*parser, "save_alias w8_21_aliases_test.txt");
        CHECK_STR(r.text.c_str(), "Aliases saved to: w8_21_aliases_test.txt");
        const size_t count = P::getAliases().size();
        P::resetAliasesForTests();
        CHECK_EQ(static_cast<int>(P::getAliases().size()), 0);
        r = run(*parser, "load_alias w8_21_aliases_test.txt");
        CHECK_STR(r.text.c_str(), "Aliases loaded from: w8_21_aliases_test.txt");
        CHECK_EQ(static_cast<int>(P::getAliases().size()), static_cast<int>(count));
        r = run(*parser, "load_alias no_such_file_w8_21.txt");
        CHECK_STR(r.text.c_str(), "FAILED to load aliases from: no_such_file_w8_21.txt");
    }

    // ---- help -------------------------------------------------------------------------------------------------------------------------------------------
    {
        const Run r = run(*parser, "help version");
        CHECK(r.text.find("Show version info.") != std::string::npos);
        const Run missing = run(*parser, "help nosuchcommand");
        CHECK(missing.text.find("nosuchcommand") != std::string::npos);
    }

    // emoticons: this version of the client prints the header only, with or without a filter
    {
        CHECK_STR(run(*parser, "emoticons").text.c_str(), "--- Emoticon Types: ---\n");
        CHECK_STR(run(*parser, "emoticons sm").text.c_str(), "--- Emoticon Types: ---\n");
    }

    // createMail: nothing is sent without a player creature; the subjects count up across calls
    {
        int sent = 0;
        bool havePlayer = false;
        std::vector<std::string> subjects;
        P::host().hasPlayerCreature = [&]() { return havePlayer; };
        P::host().getPlayerCreatureName = []() { return std::string("Han"); };
        P::host().sendMail = [&](const std::string &to, const Unicode::String &subject, const Unicode::String &) {
            ++sent;
            subjects.push_back(to + "|" + narrow(subject));
        };
        direct(*parser, "createMail 2");
        CHECK_EQ(sent, 0);
        havePlayer = true;
        direct(*parser, "createMail 2");
        CHECK_EQ(sent, 2);
        if (subjects.size() == 2)
        {
            CHECK_STR(subjects[0].c_str(), "Han|subject: 1");
            CHECK_STR(subjects[1].c_str(), "Han|subject: 2");
        }
        direct(*parser, "createMail 0");                                            // a count below 1 sends one mail
        CHECK_EQ(sent, 3);
        P::host().hasPlayerCreature = nullptr;
        P::host().getPlayerCreatureName = nullptr;
        P::host().sendMail = nullptr;
    }

    delete parser;
    CHECK_EQ(static_cast<int>(P::getInstanceCount()), 0);

    // ---- CuiChatParserStrategy: a "/command" goes to the parsers in order, the first answer other than "command not found" wins ----------------------------------
    {
        P::resetAliasesForTests();
        P *root = new P(nullptr);
        CuiChatParserStrategy strategy(root, nullptr, nullptr);
        Unicode::String result;
        CHECK(strategy.parse(wide("/version"), result));
        CHECK_STR(narrow(result).c_str(), "stage.119798");

        result.clear();
        CHECK(!strategy.parse(Unicode::String(), result));
        CHECK_STR(narrow(result).c_str(), "Empty command string.");

        // a line that is not a command goes to the chat line parser; the strategy answers true whatever that parser returns
        result.clear();
        CHECK(strategy.parse(wide("hello there"), result));

        // the tab completion needs a leading '/'
        CommandParser::StringVector_t results;
        size_t start = 0, end = 0;
        CHECK(strategy.tabCompleteToken(wide("no slash"), 0, results, start, end));
        CHECK(!strategy.tabCompleteToken(Unicode::String(), 0, results, start, end));

        // the console's command request: a handled request is flagged and its non-empty answer goes to the chat window; a failed one
        // (the empty line) is not flagged, and its answer ("Empty command string.") is printed as well
        std::vector<std::string> printed;
        CuiChatParserStrategy::host().sendPrelocalizedChat = [&printed](const Unicode::String &text) { printed.push_back(narrow(text)); };
        CuiChatParserStrategy::CommandRequest request;
        request.command = "/version";
        strategy.onCommand(request);
        CHECK(request.handled);
        CHECK(printed.size() == 1 && printed[0] == "stage.119798");
        CuiChatParserStrategy::CommandRequest empty;
        strategy.onCommand(empty);
        CHECK(!empty.handled);
        CHECK(printed.size() == 2 && printed[1] == "Empty command string.");
        CuiChatParserStrategy::resetHost();
    }

    std::remove(kAliasFile);
    std::remove("aliases.txt");

    std::printf("w8_21_command_parser_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
