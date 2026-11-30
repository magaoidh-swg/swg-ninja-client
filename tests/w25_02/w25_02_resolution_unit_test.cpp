// w25_02_resolution_unit_test -- how the chat window resolves a typed "/word", with expectations derived by hand from the original's behaviour:
//   * CuiChatParserStrategy::parse hands the line without its '/' to the parser at [this+0xc] (the command table's "commands" parser), then [this+4] (the default
//     parser: built-ins and user aliases), then [this+8] (the socials); the first answer other than "command not found" ends the search; the result text is cleared between the
//     parsers; when all three do not know the word the chat rooms and then the chat line parser get the line
//   * CuiChatParserStrategy::tabCompleteToken asks the same three in the same order and collects the matches of all of them
//   * a parser takes the FIRST of its nodes, in the code unit order of the names, that starts with the typed word without regard to ASCII case (CommandParser::isAbbrev), so a
//     name that is a prefix of the others ("t" before "tell") and an upper case name ("TMI" before "tap") win.
// The regression these tests guard against: "/t" ran the social "TMI" because the strategy asked the socials before the command table, whose row "t" (cppHook instantMessageTell)
// is the original's /tell.
#include "CommandParser.h"
#include "CuiChatHost.h"
#include "CuiChatParserStrategy.h"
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
    Unicode::String W(const char *s) { return Unicode::narrowToWide(s); }
    std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    std::vector<std::string> g_handled;       // "tree/node" in the order the leaves ran

    // a parser tree whose nodes all end in the root (the way the production parsers delegate)
    class Tree : public CommandParser
    {
    public:
        Tree(const char *name, const char *tree) : CommandParser(name, 0, "...", "", nullptr), m_tree(tree) {}
        Tree *add(const char *name, size_t minArgs = 0)
        {
            addSubCommand(new CommandParser(name, minArgs, "<a>", "does it", this));
            return this;
        }
        bool performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *node) override
        {
            g_handled.push_back(m_tree + "/" + N(node->getCmd()));
            std::string s = "[" + m_tree + ":" + N(node->getCmd());
            for (size_t i = 0; i < argv.size(); ++i)
                s += (i ? "," : ":") + N(argv[i]);
            result += W((s + "]").c_str());
            return true;
        }

    private:
        std::string m_tree;
    };

    // a sub command tree: "sub" with the children "one" and "two"
    Tree *withSub(Tree *t)
    {
        CommandParser *const sub = new CommandParser("sub", 0, "...", "", t);
        t->addSubCommand(sub);
        sub->addSubCommand(new CommandParser("one", 0, "", "", t));
        sub->addSubCommand(new CommandParser("two", 0, "", "", t));
        return t;
    }

    int g_roomCalls = 0;
    std::string g_roomCommand;
    size_t g_roomResultSize = 99;
    bool g_roomClaims = false;
    int g_socialCalls = 0;
    bool g_socialClaims = false;

    void installHooks()
    {
        g_roomCalls = 0;
        g_roomCommand.clear();
        g_roomResultSize = 99;
        g_roomClaims = false;
        g_socialCalls = 0;
        g_socialClaims = false;
        g_handled.clear();
        CuiChatParserStrategy::Host &h = CuiChatParserStrategy::host();
        h.trySocial = [](const Unicode::String &, Unicode::String &) { ++g_socialCalls; return g_socialClaims; };
        h.sendToChatRoom = [](const Unicode::String &command, Unicode::String &result) -> bool
        {
            ++g_roomCalls;
            g_roomCommand = N(command);
            g_roomResultSize = result.size();
            return g_roomClaims;
        };
    }

    // commands (the command table), default parser, socials -- shaped like the real ones: "t" and "tell" in the table, "TMI" and "tap" in the socials
    CuiChatParserStrategy *makeStrategy(Tree **commands = nullptr, Tree **def = nullptr, Tree **socials = nullptr)
    {
        Tree *const c = new Tree("commands", "commands");
        c->add("t")->add("tell")->add("ttell")->add("target")->add("sit")->add("zap");
        withSub(c);
        Tree *const d = new Tree("", "default");
        d->add("tx")->add("help")->add("who")->add("zap")->add("sub");
        Tree *const s = new Tree("socials", "socials");
        s->add("TMI")->add("tap")->add("hug")->add("zap")->add("sub")->add("need", 1);
        if (commands)
            *commands = c;
        if (def)
            *def = d;
        if (socials)
            *socials = s;
        return new CuiChatParserStrategy(d, s, c);            // (default, socials, commands)
    }

    std::string parseHandled(CuiChatParserStrategy &strategy, const char *line, std::string *resultText = nullptr)
    {
        g_handled.clear();
        Unicode::String result;
        const bool ok = strategy.parse(W(line), result);
        CHECK(ok);
        if (resultText)
            *resultText = N(result);
        return g_handled.empty() ? std::string("-") : g_handled.front();
    }

    // the chat host of the tests: the default host's answers, except that there is a scene and the spatial chat command is recorded
    class RecordingHost : public CuiChatHost
    {
    public:
        explicit RecordingHost(CuiChatHost &b) : base(b) {}
        CuiChat::ObjectHandle getObjectById(int64_t id) override { return base.getObjectById(id); }
        Unicode::String getLocalizedName(CuiChat::ObjectHandle o) override { return base.getLocalizedName(o); }
        int64_t getNetworkId(CuiChat::ObjectHandle o) override { return base.getNetworkId(o); }
        CuiChat::ObjectHandle asCreature(CuiChat::ObjectHandle o) override { return base.asCreature(o); }
        bool creatureHasPlayerObject(CuiChat::ObjectHandle o) override { return base.creatureHasPlayerObject(o); }
        bool creatureIsAwayFromKeyBoard(CuiChat::ObjectHandle o) override { return base.creatureIsAwayFromKeyBoard(o); }
        uint32_t getCreatureMood(CuiChat::ObjectHandle o) override { return base.getCreatureMood(o); }
        void clientSetMoodTemporary(CuiChat::ObjectHandle o, uint32_t mood, float seconds) override { base.clientSetMoodTemporary(o, mood, seconds); }
        CuiChat::ObjectHandle getLookAtTarget(CuiChat::ObjectHandle o) override { return base.getLookAtTarget(o); }
        CuiChat::ObjectHandle getPlayer() override { return base.getPlayer(); }
        CuiChat::ObjectHandle getPlayerCreature() override { return base.getPlayerCreature(); }
        CuiChat::ObjectHandle getPlayerPilotedShip() override { return base.getPlayerPilotedShip(); }
        CuiChat::ObjectHandle getClientPlayer() override { return base.getClientPlayer(); }
        bool isNetworkScene() override { return true; }
        bool getSinglePlayer() override { return false; }
        bool isSpaceScene() override { return false; }
        bool isProfanityFiltered() override { return false; }
        Unicode::String filterText(const Unicode::String &t) override { return t; }
        bool getPlayerPath(std::string &a, std::string &b, Unicode::String &c, int64_t &d) override { return base.getPlayerPath(a, b, c, d); }
        std::string getGameChatCode() override { return "SWG"; }
        bool hasPlayerObject() override { return false; }
        bool playerComprehendsLanguage(uint32_t) override { return true; }
        bool playerSpeaksLanguage(uint32_t) override { return true; }
        uint32_t getPlayerSpokenLanguage() override { return 0; }
        bool getShowAFKSpeech() override { return true; }
        bool getShowNPCSpeech() override { return true; }
        bool getChatAutoEmote() override { return false; }
        uint32_t getChatBubbleFlags() override { return 0; }
        std::string getUiLocale() override { return "en"; }
        Unicode::String processRaw(const Unicode::String &t, CuiChat::ObjectHandle, CuiChat::ObjectHandle, CuiChat::ObjectHandle) override { return t; }
        Unicode::String processStringId(const StringId &id, const Unicode::String &a, const Unicode::String &b, const Unicode::String &c) override { return base.processStringId(id, a, b, c); }
        Unicode::String localize(const StringId &id) override { return base.localize(id); }
        void enqueueSpatialChatCommand(uint32_t, int64_t, const Unicode::String &params) override { spatial.push_back(N(params)); }
        void sendFakeSystemMessage(const Unicode::String &m) override { base.sendFakeSystemMessage(m); }
        void sendSocial(int64_t t, uint32_t s, bool a, bool x) override { base.sendSocial(t, s, a, x); }
        void processWhisperMessage(int64_t s, int64_t t, bool o) override { base.processWhisperMessage(s, t, o); }
        void sendToRoom(uint32_t r, const Unicode::String &t, const Unicode::String &oob) override { base.sendToRoom(r, t, oob); }
        CuiChat::ObjectHandle findObjectByLocalizedAbbrev(CuiChat::ObjectHandle a, const Unicode::String &b) override { return base.findObjectByLocalizedAbbrev(a, b); }
        void enqueueChatBubble(CuiChat::ObjectHandle s, const Unicode::String &t, uint32_t c, uint32_t m, uint32_t v) override { base.enqueueChatBubble(s, t, c, m, v); }
        bool findChatRoomShortPath(const std::string &a, std::string &b) override { return base.findChatRoomShortPath(a, b); }
        void enterChatRoom(const std::string &a, const Unicode::String &b) override { base.enterChatRoom(a, b); }
        void getLocalTime(int &h, int &m, int &s) override { h = 12; m = 0; s = 0; }
        void settingsSaveInteger(const std::string &, const std::string &, int) override {}
        void settingsSaveData(const std::string &, const std::string &, const std::string &) override {}
        void settingsSaveBoolean(const std::string &, const std::string &, bool) override {}
        void settingsSaveString(const std::string &, const std::string &, const Unicode::String &) override {}
        bool settingsLoadInteger(const std::string &, const std::string &, int &) override { return false; }
        bool settingsLoadData(const std::string &, const std::string &, std::string &) override { return false; }
        bool settingsLoadBoolean(const std::string &, const std::string &, bool &) override { return false; }
        bool settingsLoadString(const std::string &, const std::string &, Unicode::String &) override { return false; }

        std::vector<std::string> spatial;

    private:
        CuiChatHost &base;
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const size_t baselineInstances = CommandParser::getInstanceCount();

    // ---- the order: commands, default, socials ------------------------------------------------------------------------------------------------------------------
    {
        installHooks();
        CuiChatParserStrategy *const strategy = makeStrategy();
        std::string text;
        // "t" is a row of the command table, "TMI" a social: the table wins ("/t" must not run /tmi)
        CHECK_STR(parseHandled(*strategy, "/t hello", &text).c_str(), "commands/t");
        CHECK_STR(text.c_str(), "[commands:t:t,hello]");                                   // the leaf gets its own name and the typed arguments
        CHECK_STR(parseHandled(*strategy, "/T hello").c_str(), "commands/t");              // ASCII case does not matter
        CHECK_STR(parseHandled(*strategy, "/tel Bob hi", &text).c_str(), "commands/tell");  // "t" is no abbreviation of itself for "tel": the next name in order
        CHECK_STR(text.c_str(), "[commands:tell:tell,Bob,hi]");
        CHECK_STR(parseHandled(*strategy, "/tell").c_str(), "commands/tell");
        CHECK_STR(parseHandled(*strategy, "/tt").c_str(), "commands/ttell");
        CHECK_STR(parseHandled(*strategy, "/ta").c_str(), "commands/target");              // before "tap" of the socials
        CHECK_STR(parseHandled(*strategy, "/si").c_str(), "commands/sit");
        // nothing in the table starts with "tm": the socials answer, "TMI" is found without regard to case
        CHECK_STR(parseHandled(*strategy, "/tm").c_str(), "socials/TMI");
        CHECK_STR(parseHandled(*strategy, "/tmi").c_str(), "socials/TMI");
        CHECK_STR(parseHandled(*strategy, "/TMI").c_str(), "socials/TMI");
        CHECK_STR(parseHandled(*strategy, "/hug Han").c_str(), "socials/hug");
        // the default parser sits between the two
        CHECK_STR(parseHandled(*strategy, "/tx").c_str(), "default/tx");                   // "tx" is no abbreviation of any table name
        CHECK_STR(parseHandled(*strategy, "/hel").c_str(), "default/help");
        CHECK_STR(parseHandled(*strategy, "/h").c_str(), "default/help");                  // before the social "hug"
        CHECK_STR(parseHandled(*strategy, "/wh").c_str(), "default/who");
        // the same name in all three: the table first
        CHECK_STR(parseHandled(*strategy, "/zap").c_str(), "commands/zap");
        CHECK_EQ(g_roomCalls, 0);
        CHECK(g_socialCalls > 0);                                                         // the emoticon pre-parse ran on every line, before the parsers
        delete strategy;
    }

    // ---- the same name in the default parser and the socials: the default parser; in the socials only: the socials ------------------------------------------------
    {
        installHooks();
        Tree *commands = nullptr, *def = nullptr, *socials = nullptr;
        CuiChatParserStrategy *const strategy = makeStrategy(&commands, &def, &socials);
        (void)commands;
        // "sub" is in all three trees, but "/sub" is answered by the commands tree (where it has sub commands: no leaf runs, the help is listed)
        std::string text;
        parseHandled(*strategy, "/sub", &text);
        CHECK(text.find("No subcommand specified") != std::string::npos);
        CHECK_EQ(g_roomCalls, 0);                                                         // an answer other than "command not found" ends the search
        // "/need" is only in the socials, with a minimum of one argument
        parseHandled(*strategy, "/need", &text);
        CHECK(text.find("Not enough arguments") != std::string::npos);
        CHECK_EQ(g_roomCalls, 0);
        CHECK(g_handled.empty());
        parseHandled(*strategy, "/need now", &text);
        CHECK_STR(text.c_str(), "[socials:need:need,now]");
        delete strategy;
    }

    // ---- a sub command that the first parser does not know ends the search with its error ------------------------------------------------------------------------
    {
        installHooks();
        CuiChatParserStrategy *const strategy = makeStrategy();
        std::string text;
        parseHandled(*strategy, "/sub three", &text);
        CHECK(text.find("Subcommand not found") != std::string::npos);                     // ERR_SUBCMD_NOT_FOUND (5) is not "command not found" (4): the default parser's "sub" is not asked
        CHECK(g_handled.empty());
        CHECK_EQ(g_roomCalls, 0);
        parseHandled(*strategy, "/sub one", &text);
        CHECK_STR(text.c_str(), "[commands:one:one]");
        delete strategy;
    }

    // ---- a commands parser without a single node answers ERR_NO_NODES ("No CommandParser nodes attached."), which is not "command not found": the search ends there --------
    {
        installHooks();
        Tree *const commands = new Tree("commands", "commands");            // the command table is empty (before the tables are loaded)
        Tree *const def = new Tree("", "default");
        def->add("version");
        Tree *const socials = new Tree("socials", "socials");
        CuiChatParserStrategy *const strategy = new CuiChatParserStrategy(def, socials, commands);
        std::string text;
        parseHandled(*strategy, "/version", &text);
        CHECK(text.find("No CommandParser nodes attached") != std::string::npos);
        CHECK(g_handled.empty());                                           // the default parser's "version" was never asked
        CHECK_EQ(g_roomCalls, 0);
        delete strategy;
    }

    // ---- nobody knows the word: the result is cleared between the parsers, then the chat rooms, then the chat line parser -----------------------------------------
    {
        installHooks();
        RecordingHost host(CuiChatHost::get());
        CuiChatHost::set(&host);
        CuiChatParserStrategy *const strategy = makeStrategy();
        Unicode::String result;
        CHECK(strategy->parse(W("/zzz arg"), result));
        CHECK_EQ(g_roomCalls, 1);
        CHECK_STR(g_roomCommand.c_str(), "zzz arg");                                       // the line without its '/'
        CHECK_EQ(g_roomResultSize, static_cast<size_t>(0));                                // the three "not found" messages were erased
        CHECK(N(result).find("No such command, mood, chat type: zzz") != std::string::npos);   // CuiChatParser::parse answered ("zzz" is no chat type, no mood)
        CHECK(host.spatial.empty());

        // the chat rooms take it
        g_roomClaims = true;
        result.clear();
        g_roomCalls = 0;
        CHECK(strategy->parse(W("/zzz"), result));
        CHECK_EQ(g_roomCalls, 1);
        CHECK(N(result).find("Command not found") == std::string::npos);

        // a line that is not a command is chat: the parsers are not asked at all
        g_roomCalls = 0;
        result.clear();
        CHECK(strategy->parse(W("hello there"), result));
        CHECK_EQ(g_roomCalls, 0);
        CHECK(g_handled.empty());
        CHECK_EQ(static_cast<int>(host.spatial.size()), 1);
        if (!host.spatial.empty())
            CHECK(host.spatial[0].find("hello there") != std::string::npos);

        // the emoticon pre-parse comes before everything, even for a line that is a command
        g_socialClaims = true;
        g_socialCalls = 0;
        result.clear();
        g_handled.clear();
        CHECK(strategy->parse(W("/t hi"), result));
        CHECK_EQ(g_socialCalls, 1);
        CHECK(g_handled.empty());

        // the empty line (the only false answer)
        result.clear();
        CHECK(!strategy->parse(Unicode::String(), result));
        CHECK_STR(N(result).c_str(), "Empty command string.");
        delete strategy;
        CuiChatHost::set(nullptr);
    }

    // ---- tab completion: the same three parsers in the same order; the matches of all of them -------------------------------------------------------------------
    {
        installHooks();
        CuiChatParserStrategy *const strategy = makeStrategy();
        CommandParser::StringVector_t results;
        size_t start = 0, end = 0;
        // the strategy hands (cursor + 1) to the parsers as the cursor in the line without its '/': cursor 0 is the 't'
        CHECK(strategy->tabCompleteToken(W("/t"), 0, results, start, end));
        std::string joined;
        for (size_t i = 0; i < results.size(); ++i)
            joined += (i ? " " : "") + N(results[i]);
        // commands (in name order: t tell ttell target? -> "t" "target" "tell" "ttell"), then the default parser ("tx"), then the socials ("TMI" sorts before "tap")
        CHECK_STR(joined.c_str(), "t target tell ttell tx TMI tap");
        // the token bounds of the line without its '/', moved by one: the last token has no end (npos), npos + 1 wraps to 0 -- CuiConsoleHelper::commandComplete then replaces
        // from the start to the end of the line (the length tokenEnd - tokenStart wraps as well)
        CHECK_EQ(static_cast<int>(start), 1);
        CHECK_EQ(static_cast<int>(end), 0);
        results.clear();
        CHECK(strategy->tabCompleteToken(W("/tell Bob"), 0, results, start, end));        // the first of two tokens: it has an end
        CHECK_EQ(static_cast<int>(start), 1);
        CHECK_EQ(static_cast<int>(end), 5);                                               // "tell" ends at 4 in the line without '/'
        results.clear();
        CHECK(strategy->tabCompleteToken(W("/t"), 0, results, start, end));

        results.clear();
        CHECK(strategy->tabCompleteToken(W("/h"), 0, results, start, end));
        joined.clear();
        for (size_t i = 0; i < results.size(); ++i)
            joined += (i ? " " : "") + N(results[i]);
        CHECK_STR(joined.c_str(), "help hug");                                             // default, then socials

        // a word nobody completes: the parsers answer true (CommandParser::tabCompleteToken only fails for a missing token), the vector stays empty
        results.clear();
        CHECK(strategy->tabCompleteToken(W("/qq"), 0, results, start, end));
        CHECK(results.empty());

        // not a command line: true and untouched; the empty line: false
        results.clear();
        start = 7;
        end = 9;
        CHECK(strategy->tabCompleteToken(W("t"), 1, results, start, end));
        CHECK(results.empty() && start == 7 && end == 9);
        CHECK(!strategy->tabCompleteToken(Unicode::String(), 0, results, start, end));
        delete strategy;
    }

    // ---- the strategy owns its parsers ---------------------------------------------------------------------------------------------------------------------------
    CHECK_EQ(CommandParser::getInstanceCount(), baselineInstances);

    // ---- an alias is a node of the default parser: it runs after the command table and before the socials, and its text goes through the whole chain again ---------
    {
        installHooks();
        SwgCuiCommandParserDefault::resetAliasesForTests();
        SwgCuiCommandParserDefault *const def = new SwgCuiCommandParserDefault(nullptr);
        Tree *const commands = new Tree("commands", "commands");
        commands->add("tell")->add("t");
        Tree *const socials = new Tree("socials", "socials");
        socials->add("TMI")->add("tx");
        CuiChatParserStrategy *const strategy = new CuiChatParserStrategy(def, socials, commands);
        def->setStrategy(strategy);
        CHECK(SwgCuiCommandParserDefault::setAlias(W("tx"), W("/tell")));
        CHECK(SwgCuiCommandParserDefault::setAlias(W("tm"), W("/t")));
        std::string text;
        // "/tx hi": no table name is an abbreviation of "tx", the alias (default parser) beats the social "tx"; its text "/tell" runs through the chain again
        parseHandled(*strategy, "/tx hi", &text);
        CHECK(text.find("Executing alias 'tx'") != std::string::npos);
        CHECK(text.find("[commands:tell:tell,hi]") != std::string::npos);
        // "/tm" is the alias too (the default parser comes before the socials' "TMI"), and the table row "t" is what the alias runs
        parseHandled(*strategy, "/tm", &text);
        CHECK(text.find("Executing alias 'tm'") != std::string::npos);
        CHECK(text.find("[commands:t:t]") != std::string::npos);
        // a command table name wins over an alias of the same word
        SwgCuiCommandParserDefault::setAlias(W("tell"), W("/tx"));
        parseHandled(*strategy, "/tell", &text);
        CHECK(text.find("Executing alias") == std::string::npos);
        CHECK_STR(text.c_str(), "[commands:tell:tell]");
        delete strategy;
        SwgCuiCommandParserDefault::resetAliasesForTests();
    }

    CHECK_EQ(CommandParser::getInstanceCount(), baselineInstances);
    CuiChatParserStrategy::resetHost();
    std::printf("w25_02_resolution_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
