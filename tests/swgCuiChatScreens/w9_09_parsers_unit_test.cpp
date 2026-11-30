// w9_09_parsers_unit_test -- SwgCuiCommandParserChatRoom, SwgCuiCommandParserUI (+ MessageBox / Show / ChatBubble parsers) and CuiConsoleHelper with expectations derived by
// hand from the behaviour of the original client.  The room manager runs on the recording host of tests/cuiChatRooms (every string id
// localizes to "<name>"); the console helper runs on a real UIText / UITextbox without a font.  No client install needed.
#include "ChatRoomTestSupport.h"
#include "ChatScreensTestSupport.h"
#include "CommandParserHistory.h"
#include "CuiChatExternals.h"
#include "CuiConsoleHelper.h"
#include "SwgCuiCommandParserChatRoom.h"
#include "SwgCuiCommandParserUI.h"
#include "TestHarness.h"
#include "UIMessage.h"

#include <algorithm>
#include <cstring>

using namespace ChatRoomTest;
using ChatScreensTest::loadPage;

namespace
{
    typedef CuiChatRoomManager M;

    ChatAvatarId av(const char *game, const char *galaxy, const char *name)
    {
        ChatAvatarId a;
        a.game = game;
        a.galaxy = galaxy;
        a.name = name;
        return a;
    }

    ChatRoomData room(uint32_t id, const char *path, const char *title, const ChatAvatarId &owner)
    {
        ChatRoomData d;
        d.roomId = id;
        d.path = path;
        d.title = wide(title);
        d.owner = owner;
        d.creator = owner;
        return d;
    }

    bool endsWith(const std::string &s, const std::string &suffix) { return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0; }
    bool contains(const std::string &s, const std::string &part) { return s.find(part) != std::string::npos; }

    // "\@01    " (the tab stop of the lists) and the other fixed strings, as narrow text
    const std::string kTab = "\\@01    ";
    const std::string kTab2 = "\\@02    ";

    struct Fixture
    {
        TestHost host;
        CommandParser root;
        SwgCuiCommandParserChatRoom *chatRoom;

        Fixture() : root("all", 0, "", "", nullptr), chatRoom(new SwgCuiCommandParserChatRoom)
        {
            M::resetForTest();
            M::setHost(&host);
            SwgCuiCommandParserChatRoom::setCurrentChatRoom(0);
            root.addSubCommand(chatRoom);
            M::RoomDataVector rooms;
            ChatRoomData alpha = room(3, "SWG.Bria.Chat.alpha", "Alpha", host.self);
            alpha.moderated = 1;
            rooms.push_back(room(1, "SWG.Bria.system", "", av("SWG", "Bria", "Owner")));
            rooms.push_back(alpha);
            rooms.push_back(room(4, "SWG.Bria.Chat.beta", "", av("SWG", "Bria", "Owner")));
            M::receiveRoomList(rooms);
            // the player and Bob are in alpha
            M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 3, 0));
            {
                std::vector<ChatAvatarId> participants, invitees, moderators, banned;
                participants.push_back(host.self);
                participants.push_back(av("SWG", "Bria", "Bob"));
                invitees.push_back(av("SWG", "Bria", "Carol"));
                moderators.push_back(av("SWG", "Bria", "Bob"));
                M::receiveRoomQueryResults(ChatQueryRoomResults(participants, invitees, moderators, banned, 0, alpha));
            }
            host.sent.clear();
        }
        ~Fixture() { M::setHost(nullptr); M::resetForTest(); }

        std::string run(const char *line, int *err = nullptr)
        {
            Unicode::String result;
            const CommandParser::ErrorType e = root.parse(NetworkId(), wide((std::string("chatRoom ") + line).c_str()), result);
            if (err)
                *err = static_cast<int>(e);
            return narrow(result);
        }
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testChatRoomParserTable()
    {
        std::printf("-- chatRoom parser: the table\n");
        const CommandParser::CmdInfo *t = SwgCuiCommandParserChatRoom::getCommandTable();
        const char *const names[] = { "create", "destroy", "join", "leave", "list", "listAll", "refresh", "send", "who", "query", "invite", "invites", "uninvite", "info",
                                      "op", "deop", "ops", "kick", "ban", "unban" };
        const size_t minArgs[] = { 4, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1 };
        size_t n = 0;
        for (; t[n].m_cmd[0]; ++n)
        {
            CHECK_STR(t[n].m_cmd, names[n]);
            CHECK_EQ(t[n].m_minArgs, minArgs[n]);
        }
        CHECK_EQ(n, static_cast<size_t>(20));
        CHECK_STR(t[0].m_args, "<room> <moderated> <public> <title>");
        CHECK_STR(t[0].m_help, "Create a chat room");
        CHECK_STR(t[13].m_help, "Show some info about the chat room");

        SwgCuiCommandParserChatRoom parser;
        CHECK_STR(narrow(parser.getCmd()).c_str(), "chatRoom");
        CHECK_STR(narrow(parser.getHelp()).c_str(), "Chat Room commands");
    }

    void testChatRoomParser()
    {
        std::printf("-- chatRoom parser: the commands\n");
        Fixture f;
        std::string r;

        // list: the entered rooms
        r = f.run("list");
        CHECK_STR(r.c_str(), ("    3" + kTab + "SWG.Bria.Chat.alpha Alpha\n").c_str());
        // listAll: every room with an id, depth first from the last child (the tree root, SWG, Bria, then Chat's children from the last: beta before alpha)
        r = f.run("listAll");
        CHECK(contains(r, "    4" + kTab + "SWG.Bria.Chat.beta    "));
        CHECK(r.find("    4") < r.find("    3"));
        CHECK(contains(r, "    1" + kTab + "SWG.Bria.system"));
        // refresh asks the server for the room list
        f.host.sent.clear();
        r = f.run("refresh");
        CHECK(!f.host.sent.empty() && f.host.sent[0].type == "ChatRequestRoomList");

        // who / invites / ops / info
        r = f.run("who alpha");
        CHECK_STR(r.c_str(), ("<who_header>\n" + kTab + "SWG.Bria.Bob\n" + kTab + "SWG.Bria.Tester\n").c_str());
        r = f.run("who nosuch");
        CHECK_STR(r.c_str(), "<err_not_found>");
        r = f.run("ops alpha");
        CHECK_STR(r.c_str(), ("<ops_header>\n" + kTab + "SWG.Bria.Bob\n").c_str());
        int err = -1;
        r = f.run("invites alpha", &err);
        CHECK_STR(r.c_str(), ("<invitees_header>\n" + kTab + "SWG.Bria.Carol\n").c_str());
        CHECK(err != CommandParser::ERR_SUCCESS);          // the binary returns false after printing the invitees (the generic failure message follows)
        r = f.run("info alpha");
        CHECK(contains(r, "\\#pcontrast1 <info_header>\n<info_owner>\\#." + kTab2 + "SWG.Bria.Tester\n"));
        CHECK(contains(r, "<info_creator>\\#." + kTab2 + "SWG.Bria.Tester\n"));
        CHECK(contains(r, "<info_private_prefix>\\#." + kTab2));
        CHECK(contains(r, "<info_moderators>\\#.\n" + kTab + "SWG.Bria.Bob\n"));
        CHECK(contains(r, "<info_members>\\#.\n" + kTab + "SWG.Bria.Bob\n" + kTab + "SWG.Bria.Tester\n"));
        CHECK(contains(r, "<info_invitees>\\#.\n" + kTab + "SWG.Bria.Carol\n"));

        // no room given and no current room
        r = f.run("who");
        CHECK(endsWith(r, " : <err_parser_no_room_specified>\n"));
        r = f.run("leave");
        CHECK(endsWith(r, " : <err_parser_no_room_specified>\n"));
        r = f.run("kick Bob");
        CHECK(endsWith(r, " : <err_parser_no_room_specified>\n"));
        r = f.run("invites");
        CHECK(endsWith(r, " : <err_parser_no_room_specified>\n"));

        // the current room is the default
        SwgCuiCommandParserChatRoom::setCurrentChatRoom(3);
        CHECK_EQ(SwgCuiCommandParserChatRoom::getCurrentChatRoom(), 3u);
        r = f.run("who");
        CHECK(contains(r, "<who_header>"));
        f.host.sent.clear();
        r = f.run("query");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatQueryRoom");
        f.host.sent.clear();
        r = f.run("invite Dave");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatInviteAvatarToRoom");
        CHECK_STR(f.host.sent.back().avatar.name.c_str(), "Dave");
        f.host.sent.clear();
        r = f.run("uninvite Carol");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatUninviteFromRoom");
        f.host.sent.clear();
        r = f.run("ban Dave");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatBanAvatarFromRoom");
        f.host.sent.clear();
        r = f.run("unban Dave");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatUnbanAvatarFromRoom");
        f.host.sent.clear();
        r = f.run("op Bob");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatAddModeratorToRoom");
        f.host.sent.clear();
        r = f.run("deop Bob");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatRemoveModeratorFromRoom");
        f.host.sent.clear();
        r = f.run("kick Bob");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatRemoveAvatarFromRoom");
        // a room name overrides the current room
        f.host.sent.clear();
        r = f.run("kick Bob alpha");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatRemoveAvatarFromRoom");
        CHECK_STR(f.host.sent.back().text.c_str(), "SWG.Bria.Chat.alpha");
        SwgCuiCommandParserChatRoom::setCurrentChatRoom(0);

        // create: <room> <moderated> <public> <title>; the room path is the typed name, flags are '1' tests
        f.host.sent.clear();
        r = f.run("create newroom 1 0 Some");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatCreateRoom");
        CHECK(f.host.sent.back().flagB);          // moderated
        CHECK(!f.host.sent.back().flagA);         // public

        // destroy / join / leave by name answer through the manager
        f.host.sent.clear();
        r = f.run("join beta");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatEnterRoomById");
        CHECK_EQ(f.host.sent.back().roomId, 4u);
        f.host.sent.clear();
        r = f.run("leave alpha");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatRemoveAvatarFromRoom");
        f.host.sent.clear();
        r = f.run("destroy alpha");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatDestroyRoom");

        // send: "/<room> text" through the manager; an unknown room says "Bad parsing"
        f.host.sent.clear();
        r = f.run("send alpha hello there");
        CHECK(!f.host.sent.empty() && f.host.sent.back().type == "ChatSendToRoom");
        CHECK_STR(narrow(f.host.sent.back().message).c_str(), "hello there");
        r = f.run("send nosuchroom hello");
        CHECK(contains(r, "Bad parsing"));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    struct UiRecord
    {
        std::vector<std::string> calls;
        float inertia = 1.5f;
        bool pointer = true;
        int deadW = 101, deadH = 77;
    } g_ui;

    void installUiHost(UIPage *root)
    {
        SwgCuiCommandParserUI::resetHost();
        SwgCuiCommandParserUI::Host &h = SwgCuiCommandParserUI::host();
        h.getDeadZone = [](int &w, int &hh) { w = g_ui.deadW; hh = g_ui.deadH; };
        h.setDeadZone = [](int x, int y) { g_ui.calls.push_back("dead " + std::to_string(x) + "," + std::to_string(y)); };
        h.getCameraInertia = []() { return g_ui.inertia; };
        h.setCameraInertia = [](float f) { g_ui.calls.push_back("inertia " + std::to_string(static_cast<int>(f * 100.0f))); };
        h.getPointerModeMouseCamera = []() { return g_ui.pointer; };
        h.setPointerModeMouseCamera = [](bool b) { g_ui.pointer = b; g_ui.calls.push_back(std::string("pointer ") + (b ? "1" : "0")); };
        h.performAction = [](const std::string &a, const Unicode::String &p) { g_ui.calls.push_back("action " + a + "|" + narrow(p)); return a != "bad"; };
        h.resetHudSettings = []() { g_ui.calls.push_back("hudreset"); };
        h.getPaletteNames = []() { return std::vector<std::string>{ "default", "blue" }; };
        h.setPaletteName = [](const std::string &n) { g_ui.calls.push_back("palette " + n); return n == "blue"; };
        h.getInputSchemes = []() { return std::vector<std::string>{ "classic", "modern" }; };
        h.resetInputScheme = [](const std::string &n) { g_ui.calls.push_back("scheme " + n); return n == "modern"; };
        h.setReticleSelect = [](int i) { g_ui.calls.push_back("reticle " + std::to_string(i)); };
        h.setRadarSelect = [](int i) { g_ui.calls.push_back("radar " + std::to_string(i)); };
        h.createMessageBox = [](bool modal) { g_ui.calls.push_back(std::string("messagebox ") + (modal ? "modal" : "modeless")); };
        h.getBubblesDurationScale = []() { return 1.25f; };
        h.getBubblesDurationMin = []() { return 2.5f; };
        h.getBubblesDurationMax = []() { return 12.0f; };
        h.setBubblesDurationScale = [](float f) { g_ui.calls.push_back("bscale " + std::to_string(static_cast<int>(f * 100.0f))); };
        h.setBubblesDurationMin = [](float f) { g_ui.calls.push_back("bmin " + std::to_string(static_cast<int>(f * 100.0f))); };
        h.setBubblesDurationMax = [](float f) { g_ui.calls.push_back("bmax " + std::to_string(static_cast<int>(f * 100.0f))); };
        h.setBubblesEnabled = [](bool b) { g_ui.calls.push_back(std::string("benabled ") + (b ? "1" : "0")); };
        h.setBubblesMinimized = [](bool b) { g_ui.calls.push_back(std::string("bminimized ") + (b ? "1" : "0")); };
        h.getUiRoot = [root]() -> UIBaseObject * { return root; };
    }

    std::string runUi(CommandParser &root, const char *line, int *err = nullptr)
    {
        Unicode::String result;
        const CommandParser::ErrorType e = root.parse(NetworkId(), wide((std::string("ui ") + line).c_str()), result);
        if (err)
            *err = static_cast<int>(e);
        return narrow(result);
    }

    void testUiParser()
    {
        std::printf("-- ui parser\n");
        UIPage *top = loadPage("<Page Name='top' Size='400,300'><Page Name='inner' Size='100,100'><Button Name='go'/><Text Name='label'/></Page><Button Name='ok'/></Page>", nullptr);
        CHECK(top != nullptr);
        installUiHost(top);
        CommandParser root("all", 0, "", "", nullptr);
        root.addSubCommand(new SwgCuiCommandParserUI);

        // the table
        const CommandParser::CmdInfo *t = SwgCuiCommandParserUI::getCommandTable();
        size_t n = 0;
        for (; t[n].m_cmd[0]; ++n) {}
        CHECK_EQ(n, static_cast<size_t>(9));
        CHECK_STR(t[0].m_cmd, "reticleDeadZone");
        CHECK_STR(t[2].m_args, "<string>");
        CHECK_EQ(t[2].m_minArgs, static_cast<size_t>(1));
        const CommandParser::CmdInfo *bt = SwgCuiCommandParserUI::getChatBubbleCommandTable();
        n = 0;
        for (; bt[n].m_cmd[0]; ++n) {}
        CHECK_EQ(n, static_cast<size_t>(5));

        std::string r;
        r = runUi(root, "reticleDeadZone");
        CHECK_STR(r.c_str(), "SwgCui reticle deadzone is currently 101, 77.\n");
        g_ui.calls.clear();
        r = runUi(root, "reticleDeadZone 40");
        CHECK(g_ui.calls.size() == 1 && g_ui.calls[0] == "dead 40,40");
        g_ui.calls.clear();
        r = runUi(root, "reticleDeadZone 40 20");
        CHECK(g_ui.calls.size() == 1 && g_ui.calls[0] == "dead 40,20");
        r = runUi(root, "cameraInertia");
        CHECK_STR(r.c_str(), "SwgCui camera static inertia is  1.50.\n");
        g_ui.calls.clear();
        r = runUi(root, "cameraInertia 2.25");
        CHECK(g_ui.calls.size() == 1 && g_ui.calls[0] == "inertia 225");

        // pointerModeMouseCamera toggles without an argument, '0' disables, anything else enables
        g_ui.pointer = true;
        r = runUi(root, "pointerModeMouseCamera");
        CHECK_STR(r.c_str(), "SwgCui pointerModeMouseCamera is disabled");
        r = runUi(root, "pointerModeMouseCamera 1");
        CHECK_STR(r.c_str(), "SwgCui pointerModeMouseCamera is enabled");
        r = runUi(root, "pointerModeMouseCamera 0");
        CHECK_STR(r.c_str(), "SwgCui pointerModeMouseCamera is disabled");

        g_ui.calls.clear();
        int err = -1;
        r = runUi(root, "action openInventory now please", &err);
        CHECK(g_ui.calls.size() == 1 && g_ui.calls[0] == "action openInventory|now please");
        CHECK_EQ(err, static_cast<int>(CommandParser::ERR_SUCCESS));
        r = runUi(root, "action bad", &err);
        CHECK(err != CommandParser::ERR_SUCCESS);

        r = runUi(root, "hudReset");
        CHECK_STR(r.c_str(), "HUD will reset after you disconnect and reconnect.\n");
        r = runUi(root, "palette");
        CHECK_STR(r.c_str(), "Available palettes:\ndefault\nblue\n");
        r = runUi(root, "palette blue");
        CHECK_STR(r.c_str(), "Palette reset.");
        r = runUi(root, "palette nosuch");
        CHECK_STR(r.c_str(), "No such palette.\n");
        r = runUi(root, "inputScheme");
        CHECK_STR(r.c_str(), "Available input schemes:\n    classic\n    modern\n");
        r = runUi(root, "inputScheme modern");
        CHECK_STR(r.c_str(), "Input Scheme reset to modern\n");
        r = runUi(root, "inputScheme classic");
        CHECK_STR(r.c_str(), "Input Scheme failed to set classic\n");
        g_ui.calls.clear();
        r = runUi(root, "reticleSelect 3");
        r = runUi(root, "radarSelect 2");
        CHECK(g_ui.calls.size() == 2 && g_ui.calls[0] == "reticle 3" && g_ui.calls[1] == "radar 2");

        // ---- messagebox
        g_ui.calls.clear();
        r = runUi(root, "messagebox create 1");
        CHECK_STR(r.c_str(), "Messagebox created.");
        CHECK(g_ui.calls.size() == 1 && g_ui.calls[0] == "messagebox modal");
        g_ui.calls.clear();
        r = runUi(root, "messagebox create 0");
        CHECK(g_ui.calls.size() == 1 && g_ui.calls[0] == "messagebox modeless");
        r = runUi(root, "messagebox list");
        CHECK_STR(r.c_str(), "");

        // ---- chatBubble
        r = runUi(root, "chatBubble durationScale");
        CHECK_STR(r.c_str(), "Value  1.25\n");
        r = runUi(root, "chatBubble durationMin");
        CHECK_STR(r.c_str(), "Value  2.50\n");
        r = runUi(root, "chatBubble durationMax");
        CHECK_STR(r.c_str(), "Value  12.00\n");           // the maximum's format has two blanks after "Value" (the text is "Value  %5.2f\n")
        g_ui.calls.clear();
        r = runUi(root, "chatBubble durationScale 3");
        r = runUi(root, "chatBubble durationMax 9");
        r = runUi(root, "chatBubble enabled 0");
        r = runUi(root, "chatBubble minimized 1");
        CHECK(g_ui.calls.size() == 4 && g_ui.calls[0] == "bscale 300" && g_ui.calls[1] == "bmax 900" && g_ui.calls[2] == "benabled 0" && g_ui.calls[3] == "bminimized 1");

        // ---- show
        r = runUi(root, "show objects");
        CHECK(contains(r, " +--- top"));
        CHECK(contains(r, "     +--- inner"));
        CHECK(contains(r, "     o--- ok"));
        CHECK(!contains(r, "go"));                          // objects: the children only, one level
        r = runUi(root, "show tree");
        CHECK(contains(r, "          o--- go"));            // tree: the whole tree
        r = runUi(root, "show tree inner");
        CHECK(contains(r, " +--- inner"));
        r = runUi(root, "show objects nosuch");
        CHECK_STR(r.c_str(), "No such page: nosuch");
        r = runUi(root, "show properties nosuch");
        CHECK_STR(r.c_str(), "No such object: nosuch");
        r = runUi(root, "show properties inner.label");
        CHECK(contains(r, "Properties for object: label\n"));
        CHECK(contains(r, "Attributes for widget: label\n"));
        CHECK(contains(r, "           Size:  "));
        CHECK(contains(r, "      GetsInput:  "));
        SwgCuiCommandParserUI::resetHost();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    class RecordingStrategy : public CuiConsoleHelperParserStrategy
    {
    public:
        virtual bool parse(const Unicode::String &str, Unicode::String &result) const
        {
            lines.push_back(narrow(str));
            if (!answer.empty())
                result += wide(answer.c_str());
            return ok;
        }
        virtual bool tabCompleteToken(const Unicode::String &, size_t, std::vector<Unicode::String> &results, size_t &start, size_t &end) const
        {
            start = 0;
            end = 3;
            results = completions;
            return found;
        }
        mutable std::vector<std::string> lines;
        std::string answer;
        bool ok = true;
        bool found = true;
        std::vector<Unicode::String> completions;
    };

    struct ConsoleFixture
    {
        UIPage *page;
        UIText *output;
        UITextbox *input;
        RecordingStrategy strategy;
        CommandParserHistory history;
        CuiConsoleHelper *helper;
        std::vector<std::string> system, sounds;

        ConsoleFixture()
        {
            page = loadPage("<Page Name='top' Size='400,300'><Text Name='out' Size='300,100'/><Textbox Name='in' Size='300,20'/></Page>", nullptr);
            ChatScreensTest::equipWidgets(*page);
            output = ChatScreensTest::child<UIText>(*page, "out");
            input = ChatScreensTest::child<UITextbox>(*page, "in");
            CuiConsoleHelper::resetHost();
            CuiConsoleHelper::host().sendFakeSystemMessage = [this](const Unicode::String &t) { system.push_back(narrow(t)); };
            CuiConsoleHelper::host().playSound = [this](const std::string &s) { sounds.push_back(s); };
            helper = new CuiConsoleHelper(*page, *output, *input, &strategy, &history);
            CuiConsoleHelper::setActiveConsoleHelper(helper);
        }
        ~ConsoleFixture()
        {
            delete helper;
            CuiConsoleHelper::dumpPausedCommands();
            CuiConsoleHelper::resetHost();
        }
        void type(const char *s) { input->SetLocalText(wide(s)); helper->OnTextboxChanged(input); }
        std::string out() const { return narrow(output->GetLocalText()); }
        UIMessage key(unsigned short k) const
        {
            UIMessage m;
            m.Type = UIMessage::KeyDown;
            m.Keystroke = k;
            return m;
        }
    };

    void testConsoleHelper()
    {
        std::printf("-- console helper\n");
        const std::string echoPrefix = "\\#ffffff > \\#888888";
        const std::string echoSuffix = "\\#ffffff\n";
        {
            ConsoleFixture f;
            // the constructor's settings
            CHECK_EQ(f.helper->getMaxOutputTextLines(), 1500);
            CHECK(f.helper->getEcho());
            CHECK_EQ(CuiConsoleHelper::getRepeatChar(), static_cast<Unicode::unicode_char_t>('!'));
            CHECK_EQ(CuiConsoleHelper::getSubstituteChar(), static_cast<Unicode::unicode_char_t>('^'));
            CHECK_EQ(CuiConsoleHelper::getStopChar(), static_cast<Unicode::unicode_char_t>('.'));
            CHECK_EQ(f.output->GetMaxLines(), 3000);

            // Enter: the line is echoed, parsed, kept in the history and the input emptied
            f.strategy.answer = "done\n";
            f.type("hello world");
            const UIMessage enter = f.key(UIMessage::Enter);
            CHECK(!f.helper->OnMessage(f.input, enter));                 // the message is eaten
            CHECK_EQ(f.strategy.lines.size(), static_cast<size_t>(1));
            CHECK_STR(f.strategy.lines[0].c_str(), "hello world");
            CHECK_STR(f.out().c_str(), (echoPrefix + "hello world" + echoSuffix + "done").c_str());
            CHECK(f.input->GetLocalText().empty());
            CHECK_EQ(f.history.getHistoryList().size(), static_cast<size_t>(1));

            // a second line: the output ends with no newline, so one is put in front
            f.strategy.answer = "";
            f.type("second");
            f.helper->OnMessage(f.input, enter);
            CHECK_STR(f.out().c_str(), (echoPrefix + "hello world" + echoSuffix + "done" + "\n" + echoPrefix + "second" + echoSuffix.substr(0, echoSuffix.size() - 1)).c_str());

            // Up / Down walk the history; Down past the newest restores what was typed
            f.type("typing");
            f.helper->OnMessage(f.input, f.key(UIMessage::UpArrow));
            CHECK_STR(narrow(f.input->GetLocalText()).c_str(), "second");
            f.helper->OnMessage(f.input, f.key(UIMessage::UpArrow));
            CHECK_STR(narrow(f.input->GetLocalText()).c_str(), "hello world");
            f.sounds.clear();
            f.helper->OnMessage(f.input, f.key(UIMessage::UpArrow));
            CHECK(!f.sounds.empty() && f.sounds[0] == "negative");       // nothing older
            f.helper->OnMessage(f.input, f.key(UIMessage::DownArrow));
            CHECK_STR(narrow(f.input->GetLocalText()).c_str(), "second");
            f.helper->OnMessage(f.input, f.key(UIMessage::DownArrow));
            CHECK_STR(narrow(f.input->GetLocalText()).c_str(), "typing");

            // The line just typed is already the newest history entry when the "!" / "^" processing looks at it (processInput pushes first), so "!" repeats itself
            // and "^old^new" substitutes in its own text -- the binary's behaviour.  "!hel" finds the newest OTHER line that starts with "hel".
            f.strategy.lines.clear();
            f.type("!");
            f.helper->OnMessage(f.input, enter);
            CHECK_EQ(f.strategy.lines.size(), static_cast<size_t>(1));
            CHECK_STR(f.strategy.lines[0].c_str(), "!");
            f.type("!hel");
            f.helper->OnMessage(f.input, enter);
            CHECK_STR(f.strategy.lines.back().c_str(), "hello world");
            const size_t before = f.strategy.lines.size();
            f.type("!zzz");
            f.helper->OnMessage(f.input, enter);
            CHECK_EQ(f.strategy.lines.size(), before);                    // no match: not parsed
            CHECK(contains(f.out(), " :: Could not find history match for: 'zzz'"));

            f.type("^world^there");
            f.helper->OnMessage(f.input, enter);
            CHECK_STR(f.strategy.lines.back().c_str(), "^there^there");
            f.type("^^x");
            f.helper->OnMessage(f.input, enter);
            CHECK(contains(f.out(), " :: No instances of substitution token '' found in last command '^^x'"));
            f.type("^");
            f.helper->OnMessage(f.input, enter);
            CHECK(contains(f.out(), " :: Expected token(s) after substitution character."));

            // a failed parse and an empty strategy answer
            f.strategy.ok = false;
            f.type("bad one");
            f.helper->OnMessage(f.input, enter);
            CHECK(contains(f.out(), "CuiConsoleHelper::ParserStrategy parsing failed."));
            f.strategy.ok = true;

            // echo off
            f.helper->setEcho(false);
            const std::string before2 = f.out();
            f.strategy.answer = "x";
            f.type("quiet");
            f.helper->OnMessage(f.input, enter);
            CHECK(!contains(f.out().substr(before2.size()), "quiet"));
            f.helper->setEcho(true);
            f.strategy.answer = "";

            // Escape clears the input (and eats the message); an empty input lets it through
            f.type("abc");
            CHECK(!f.helper->OnMessage(f.input, f.key(UIMessage::Escape)));
            CHECK(f.input->GetLocalText().empty());
            CHECK(f.helper->OnMessage(f.input, f.key(UIMessage::Escape)));
            f.helper->setAlwaysProcessEscape(true);
            CHECK(!f.helper->OnMessage(f.input, f.key(UIMessage::Escape)));
            f.helper->setAlwaysProcessEscape(false);

            // a message that is not a key down passes
            UIMessage up = f.key(UIMessage::UpArrow);
            up.Type = UIMessage::KeyUp;
            CHECK(f.helper->OnMessage(f.input, up));
        }
        {
            // tab completion: one match replaces the token (and a blank follows), several print the list and complete the common prefix
            ConsoleFixture f;
            f.strategy.completions.push_back(wide("/help"));
            f.type("/he");
            f.helper->OnMessage(f.input, f.key(UIMessage::Tab));
            CHECK_STR(narrow(f.input->GetLocalText()).c_str(), "/help ");
            f.strategy.completions.clear();
            f.strategy.completions.push_back(wide("/alarm"));
            f.strategy.completions.push_back(wide("/alarmAddIn"));
            f.type("/al");
            f.helper->OnMessage(f.input, f.key(UIMessage::Tab));
            CHECK(contains(f.out(), " :: Possible completions:\n        \\#aaffff/alarm\n        \\#aaffff/alarmAddIn\\#ffffff"));
            f.strategy.completions.clear();
            f.sounds.clear();
            f.helper->OnMessage(f.input, f.key(UIMessage::Tab));
            CHECK(contains(f.out(), " :: No matches."));
            CHECK(!f.sounds.empty() && f.sounds.back() == "negative");
        }
        {
            // getAppendableText: the trailing newline always goes; a newline goes in front when the current text does not end with one
            Unicode::String s = wide("abc\n");
            CuiConsoleHelper::getAppendableText(wide("x"), s);
            CHECK_STR(narrow(s).c_str(), "\nabc");
            s = wide("abc");
            CuiConsoleHelper::getAppendableText(wide("x\n"), s);
            CHECK_STR(narrow(s).c_str(), "abc");
            s = wide("abc\n");
            CuiConsoleHelper::getAppendableText(Unicode::String(), s);
            CHECK_STR(narrow(s).c_str(), "abc");
        }
        {
            // "/pause 2 text": the rest of the line waits two seconds; update() runs it without a history entry
            ConsoleFixture f;
            f.type("first;/pause 2;second;third");
            f.helper->OnMessage(f.input, f.key(UIMessage::Enter));
            CHECK_EQ(f.strategy.lines.size(), static_cast<size_t>(1));
            CHECK_STR(f.strategy.lines[0].c_str(), "first");
            CHECK_EQ(CuiConsoleHelper::getPausedCommandCount(), static_cast<size_t>(1));
            CuiConsoleHelper::update(1.0f);
            CHECK_EQ(f.strategy.lines.size(), static_cast<size_t>(1));
            CuiConsoleHelper::update(1.5f);
            CHECK_EQ(f.strategy.lines.size(), static_cast<size_t>(3));
            CHECK_STR(f.strategy.lines[1].c_str(), "second");
            CHECK_STR(f.strategy.lines[2].c_str(), "third");
            CHECK_EQ(CuiConsoleHelper::getPausedCommandCount(), static_cast<size_t>(0));
            CHECK_EQ(f.history.getHistoryList().size(), static_cast<size_t>(1));   // the delayed part is not a history entry
            // dumpPausedCommands drops them
            f.type("/pause 5;later");
            f.helper->OnMessage(f.input, f.key(UIMessage::Enter));
            CHECK_EQ(CuiConsoleHelper::dumpPausedCommands(), 1);
            CHECK_EQ(CuiConsoleHelper::getPausedCommandCount(), static_cast<size_t>(0));
        }
        {
            // the alias recursion guard: a line that is already being executed stops with a system message (case insensitive)
            ConsoleFixture f;
            std::set<Unicode::String> stack;
            stack.insert(wide("Loop"));
            CHECK(!f.helper->processInput(wide("LOOP"), stack));
            CHECK(!f.system.empty() && f.system[0] == "Alias recursion guard hit.  Stopping alias execution.");
            // the alias handler re-enters processInput and answers ERR_SUCCESS / ERR_NO_HANDLER
            Unicode::String result;
            f.strategy.lines.clear();
            CuiConsoleHelper::getRecurseStackForCommandBeingParsed().clear();
            CHECK_EQ(f.helper->getAliasHandler().handleAlias(wide("do it"), result), static_cast<int>(CommandParser::ERR_SUCCESS));
            CHECK_EQ(f.strategy.lines.size(), static_cast<size_t>(1));
            CHECK_EQ(f.helper->getAliasHandler().handleAlias(Unicode::String(), result), static_cast<int>(CommandParser::ERR_NO_HANDLER));
        }
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    CuiChatExternals::resetUnimplementedLog();
    testChatRoomParserTable();
    testChatRoomParser();
    testUiParser();
    testConsoleHelper();
    std::printf("w9_09_parsers_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
