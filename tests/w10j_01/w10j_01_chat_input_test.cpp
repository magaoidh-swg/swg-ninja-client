// w10j_01_chat_input_test -- the chat window's command line as the live chain drives it.
//   * the Enter that reaches the PAGE (UIPage::ProcessMessage -> the CuiConsoleHelper callback, then SwgCuiChatWindow::OnMessage) sends the typed line and gives the
//     keyboard back -- before the page route dropped the focus without sending ("text stays")
//   * the 23 chat actions of SwgCuiChatWindowAction (chatCursor*, chatHistory*, chatBackspace / chatDelete, chatEnter, chatCollapse, chatTabNext / Prev)
//   * startChatWithText (the HUD routes startChat*), the root window's CommandParserRequest receiver (CuiChatParserStrategy ctor)
// No assets: the page is built from text, like tests/hudGroundChat/w8_21_chat_window_test.
#include "AbstractFile.h"
#include "CrashTrace.h"
#include "CuiManager.h"
#include "CuiMediator.h"
#include "CuiWorkspace.h"
#include "Emitter.h"
#include "Fatal.h"
#include "LocalizationManager.h"
#include "NetworkId.h"
#include "PerThreadData.h"
#include "SwgCuiChatWindowMediator.h"
#include "TestHarness.h"
#include "UIDataSource.h"
#include "UIMessage.h"
#include "UITabbedPane.h"
#include "UnicodeUtils.h"
#include "W821Support.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace W821;

namespace
{
    std::vector<std::string> s_reports;
    void collectReport(int, const char *text) { s_reports.push_back(text); }
    void fatalHook(const char *text) { s_reports.push_back(std::string("FATAL ") + text); }

    class EmptyFactory : public AbstractFileFactory
    {
    public:
        virtual AbstractFile *createFile(const char *, const char *) { return nullptr; }
    };

    class ChatLoader : public Loader
    {
    public:
        ChatLoader()
        {
            AddToken("TabbedPane", &m_tabs);
            AddToken("DataSource", &m_source);
        }

    private:
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIDataSource> m_source;
    };

    const char *const kChatDoc =
        "<Page Name='top' Size='800,600'><Page Name='chat' Size='400,200'>"
        "<Data Name='CodeData' Input='Input' Output='Output' Tabs='tabs' buttonCollapse='buttonCollapse' buttonExpand='buttonExpand' textChannel='textChannel' "
        "collapsingPage='collapsing' persistentPage='persistent'/>"
        "<Textbox Name='Input' Size='300,20'/><Text Name='Output' Size='400,150'/><TabbedPane Name='tabs' Size='400,20' DataSource='tabData'/><DataSource Name='tabData'/>"
        "<Button Name='buttonCollapse'/><Button Name='buttonExpand'/><Text Name='textChannel'/>"
        "<Page Name='collapsing' Size='400,150'/><Page Name='persistent' Size='400,50'/></Page></Page>";

    UIPage *loadChat()
    {
        ChatLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(kChatDoc, tops) || tops.empty())
            return nullptr;
        tops.front()->Link();
        return dynamic_cast<UIPage *>(tops.front()->GetObjectFromPath("chat"));
    }

    bool contains(const UIString &haystack, const char *needle) { return N(haystack).find(needle) != std::string::npos; }

    // the hooks the ground HUD bindings install
    std::map<std::string, ActionHandler *> s_actions;
    int s_removed = 0;
    int s_connects = 0;
    CuiChatParserStrategy *s_connectedStrategy = nullptr;
    bool s_modal = false;

    void installHooks()
    {
        SwgCuiChatWindowMediator::resetHooks();
        SwgCuiChatWindowMediator::Hooks &h = SwgCuiChatWindowMediator::hooks();
        h.getModalChat = []() { return s_modal; };
        h.addAction = [](const std::string &id, ActionHandler *action) { s_actions[id] = action; };
        h.removeAction = [](ActionHandler *) { ++s_removed; };
        h.connectCommandParser = [](CuiChatParserStrategy &strategy) -> std::shared_ptr<void> {
            ++s_connects;
            s_connectedStrategy = &strategy;
            return std::shared_ptr<void>(new int(1), [](void *p) { delete static_cast<int *>(p); s_connectedStrategy = nullptr; });
        };
    }

    bool act(const char *id)
    {
        std::map<std::string, ActionHandler *>::iterator i = s_actions.find(id);
        return i != s_actions.end() && i->second->performAction(id, Unicode::String());
    }
}

int main()
{
    CrashTrace::install();
    FoundationDebug::setReportSink(&collectReport);
    FoundationDebug::setFatalHook(&fatalHook);
    PerThreadData::install();
    Unicode::UnicodeNarrowStringVector locales;
    locales.push_back("en");
    LocalizationManager::install(new EmptyFactory, locales, false, 0, false);
    SwgCuiCommandParserDefault::resetHost();
    SwgCuiCommandParserDefault::resetAliasesForTests();
    installHooks();

    UIPage *page = loadChat();
    CHECK(page != nullptr);
    if (!page)
        return 1;
    SwgCuiChatWindowMediator *chat = new SwgCuiChatWindowMediator(*page, 0, true);
    chat->fetch();
    CHECK(chat->getConsole() != nullptr);                                         // creates the CuiConsoleHelper (+0xbc)
    CHECK(chat->getCommandHistory() != nullptr);

    // ---- the registrations of the root window ------------------------------------------------------------------------------------------------------------------
    {
        static const char *const ids[] = { "chatTabNext", "chatTabPrev", "chatTabEdit", "chatTabNew", "chatTabKill", "chatCollapse", "chatIconify", "chatMaximize", "chatTab",
            "chatCursorLeftOneWord", "chatCursorRightOneWord", "chatCursorLeft", "chatCursorRight", "chatCursorHome", "chatCursorEnd", "chatHistoryUp", "chatHistoryDown",
            "chatCommandCompletion", "chatFontBigger", "chatFontSmaller", "chatBackspace", "chatDelete", "chatEnter" };
        CHECK_EQ(static_cast<int>(sizeof(ids) / sizeof(ids[0])), 23);
        for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
            CHECK(s_actions.find(ids[i]) != s_actions.end());
        CHECK_EQ(static_cast<int>(s_actions.size()), 23);
        CHECK_EQ(s_connects, 1);                                                   // the root strategy connects to the command parser request transceiver
        CHECK(s_connectedStrategy == chat->getStrategy());
        // a window torn off the root one registers nothing
        UIPage *page2 = loadChat();
        SwgCuiChatWindowMediator *second = new SwgCuiChatWindowMediator(*page2, 0, false);
        second->fetch();
        CHECK_EQ(s_connects, 1);
        CHECK_EQ(static_cast<int>(s_actions.size()), 23);
        second->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CHECK_EQ(s_removed, 0);
    }

    // startChatWithText and the page route of Enter -
    chat->activate();
    CHECK(chat->isActive());
    // (a non empty text also moves the caret to the end of the line, which needs the text style's font metrics: the real-widget replay checks that part)
    chat->startChatWithText(Unicode::String());
    chat->getInput()->SetLocalText(W("/version"));
    CHECK(contains(chat->getInput()->GetLocalText(), "/version"));
    CHECK(chat->getInput()->IsSelected());                                        // the command line has the keyboard
    CHECK(page->IsEnabled());
    {
        UIMessage enter;
        enter.Type = UIMessage::KeyDown;
        enter.Keystroke = UIMessage::Enter;
        page->ProcessMessage(enter);                                              // what CuiIoWin hands the UI: the page's callbacks, the helper's first
        CHECK(chat->getInput()->GetLocalText().empty());                          // sent ...
        CHECK(contains(chat->getOutput()->GetLocalText(), "stage.119798"));       // ... "/version" was answered ...
        CHECK(!chat->getInput()->IsSelected());                                   // ... and the keyboard is back with the world
        CHECK(!page->IsEnabled());                                                // non modal chat, no pointer: the page is disabled again
        CHECK_EQ(static_cast<int>(chat->getInputHistory().size()), 1);
    }

    // ---- the actions ------------------------------------------------------------------------------------------------------------------------------------------------
    // (the caret routes -- chatCursor*, chatHistory*, chatBackspace, chatDelete -- measure the text with the style's font: they run in the replay with the real widgets)
    chat->startChatWithText(Unicode::String());
    CHECK(chat->getInput()->IsSelected());                                         // every console route ends in updateInput(true, true, false)
    chat->getInput()->SetLocalText(W("/version"));
    CHECK(act("chatEnter"));                                                       // the line goes to the parser, the keyboard is released
    CHECK(chat->getInput()->GetLocalText().empty());
    CHECK(!chat->getInput()->IsSelected());
    CHECK_EQ(static_cast<int>(chat->getInputHistory().size()), 1);                 // the same line twice in a row is stored once (CommandParserHistory::push)
    CHECK(!act("chatTabEdit"));                                                    // answered false by the original's performAction as well

    // ---- tabs and collapse ----------------------------------------------------------------------------------------------------------------------------------------
    {
        CHECK_EQ(static_cast<int>(chat->getTabs()->GetActiveTab()), 0);
        CHECK(act("chatTabNext"));
        CHECK_EQ(static_cast<int>(chat->getTabs()->GetActiveTab()), 1);
        CHECK(act("chatTabNext"));
        CHECK(act("chatTabNext"));
        CHECK_EQ(static_cast<int>(chat->getTabs()->GetActiveTab()), 3);
        CHECK(act("chatTabNext"));                                                 // after the last tab: the first
        CHECK_EQ(static_cast<int>(chat->getTabs()->GetActiveTab()), 0);
        CHECK(act("chatTabPrev"));                                                 // before the first: the last
        CHECK_EQ(static_cast<int>(chat->getTabs()->GetActiveTab()), 3);
        CHECK(!chat->isCollapsed());
        // the collapse toggle does nothing outside a workspace (it tests +0x2c first), so the window joins one over its parent page for the toggle
        CuiWorkspace workspace(*dynamic_cast<UIPage *>(chat->getPage().GetParent()), false);
        workspace.addMediator(*chat);
        CHECK(act("chatCollapse"));
        CHECK(chat->isCollapsed());
        CHECK(act("chatCollapse"));
        CHECK(!chat->isCollapsed());
        workspace.removeMediator(*chat);
    }

    // the CommandParserRequest receiver: onCommand
    {
        CuiChatParserStrategy::CommandRequest request;
        request.command = "/version";
        CHECK(s_connectedStrategy != nullptr);
        if (s_connectedStrategy)
            s_connectedStrategy->onCommand(request);
        CHECK(request.handled);
    }

    // ---- the connection and the actions go with the window -------------------------------------------------------------------------------------------------------
    chat->release();
    CuiMediator::updateAll(0.0f);
    CuiMediator::garbageCollect(true);
    CHECK_EQ(s_removed, 1);
    CHECK(s_connectedStrategy == nullptr);

    for (size_t i = 0; i < s_reports.size(); ++i)
        if (s_reports[i].find("FATAL") == 0)
            std::printf("report: %s\n", s_reports[i].c_str());
    std::printf("w10j_01_chat_input_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
