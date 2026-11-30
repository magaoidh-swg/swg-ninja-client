// w8_21_chat_window_test -- SwgCuiChatWindowMediator: the page binding, the default tab set, the tab strip over a UITabbedPane, the routing of a received
// spatial chat line into the output, the Enter of the command line through the strategy / default parser, collapse / expand.
#include "AbstractFile.h"
#include "CuiMediator.h"
#include "CuiSpatialChatManager.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "LocalizationManager.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "NetworkId.h"
#include "PerThreadData.h"
#include "SwgCuiChatWindowMediator.h"
#include "TestHarness.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIMessage.h"
#include "UITabbedPane.h"
#include "UnicodeUtils.h"
#include "W821Support.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W821;

namespace
{
    std::vector<std::string> s_reports;
    void collectReport(int, const char *text) { s_reports.push_back(text); }
    void fatalHook(const char *text) { s_reports.push_back(std::string("FATAL ") + text); }

    // no string table is available: every StringId localizes to nothing, the channel display names stay empty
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
        tops.front()->Link();                                                       // resolves the path properties (the data source of the tab pane)
        return dynamic_cast<UIPage *>(tops.front()->GetObjectFromPath("chat"));
    }

    bool contains(const UIString &haystack, const char *needle) { return N(haystack).find(needle) != std::string::npos; }
}

int main()
{
    FoundationDebug::setReportSink(&collectReport);
    FoundationDebug::setFatalHook(&fatalHook);
    PerThreadData::install();
    Unicode::UnicodeNarrowStringVector locales;
    locales.push_back("en");
    LocalizationManager::install(new EmptyFactory, locales, false, 0, false);
    SwgCuiCommandParserDefault::resetHost();
    SwgCuiCommandParserDefault::resetAliasesForTests();

    UIPage *page = loadChat();
    CHECK(page != nullptr);
    if (!page)
        return 1;

    SwgCuiChatWindowMediator *chat = new SwgCuiChatWindowMediator(*page, 0, true);
    chat->fetch();
    CHECK(chat->getInput() != nullptr);
    CHECK(chat->getOutput() != nullptr);
    CHECK(chat->getTabs() != nullptr);
    CHECK(chat->getParser() != nullptr);
    CHECK(chat->getStrategy() != nullptr);

    // the four tabs of the ground scene; the default channels are spatial (2), combat (4), planet (3) and quest (11)
    SwgCuiChatWindow &core = chat->getCore();
    CHECK_EQ(core.getTabCount(), 4);
    CHECK_EQ(static_cast<int>(core.getTab(0)->getDefaultChannel().type), 2);
    CHECK_EQ(static_cast<int>(core.getTab(1)->getDefaultChannel().type), 4);
    CHECK_EQ(static_cast<int>(core.getTab(2)->getDefaultChannel().type), 3);
    CHECK_EQ(static_cast<int>(core.getTab(3)->getDefaultChannel().type), 11);
    CHECK(core.getTab(0)->hasChannel(SwgCuiChatWindow::ChannelId(SwgCuiChatWindow::CT_instantMessage)));      // the first tab also shows instant messages, system messages, group, ...
    CHECK(core.getTab(0)->hasChannel(SwgCuiChatWindow::ChannelId(SwgCuiChatWindow::CT_systemMessage)));
    CHECK(!core.getTab(1)->hasChannel(SwgCuiChatWindow::ChannelId(SwgCuiChatWindow::CT_spatial)));
    CHECK_EQ(static_cast<int>(SwgCuiChatWindow::getWindows(0).size()), 1);
    if (chat->getTabs()->GetDataSource())
        CHECK_EQ(static_cast<int>(chat->getTabs()->GetDataSource()->GetChildCount()), 4);          // one data object per tab
    CHECK_EQ(static_cast<int>(chat->getTabs()->GetActiveTab()), 0);

    // a spatial chat line arrives: it joins the spatial tab, which is the active one, so it shows in the output
    {
        MessageDispatch::Emitter emitter;
        CuiSpatialChatManager::Messages::ChatReceived message(CuiSpatialChatManager::Messages::CHAT_RECEIVED, Unicode::narrowToWide("Han says hello"));
        chat->receiveMessage(emitter, message);
        CHECK(core.getTab(0)->getText().find(Unicode::narrowToWide("Han says hello")) != Unicode::String::npos);
        CHECK(contains(chat->getOutput()->GetLocalText(), "Han says hello"));
        // the other tabs do not show spatial chat
        CHECK(core.getTab(1)->getText().find(Unicode::narrowToWide("Han says hello")) == Unicode::String::npos);
    }

    // ConGenericMessage text (the server's console answers) is shown: the constructor sets the flag +0xc0 to 1, the text goes to every tab
    {
        MessageDispatch::Emitter emitter;
        const ConGenericMessage generic("server console answer", 0);
        const GameMessageEnvelope envelope(generic);                                 // the packed form the network dispatch hands to the receivers
        chat->receiveMessage(emitter, envelope);
        CHECK(core.getTab(0)->getText().find(Unicode::narrowToWide("server console answer")) != Unicode::String::npos);
        CHECK(core.getTab(1)->getText().find(Unicode::narrowToWide("server console answer")) != Unicode::String::npos);
    }

    // a torn-off window (the scene already has its root window): no command line, no collapse buttons, the next free window id of the scene
    {
        UIPage *page2 = loadChat();
        UIPage *page3 = loadChat();
        UIPage *page4 = loadChat();
        CHECK(page2 && page3 && page4);
        if (page2 && page3 && page4)
        {
            SwgCuiChatWindowMediator *second = new SwgCuiChatWindowMediator(*page2, 0, false);
            second->fetch();
            CHECK_EQ(second->getWindowId(), 1);
            CHECK(second->getInput() && !second->getInput()->IsEnabled());
            CHECK(!dynamic_cast<UIWidget *>(page2->GetObjectFromPath("buttonCollapse"))->IsVisible());
            CHECK(!dynamic_cast<UIWidget *>(page2->GetObjectFromPath("buttonExpand"))->IsVisible());
            CHECK(!dynamic_cast<UIWidget *>(page2->GetObjectFromPath("persistent"))->IsVisible());
            SwgCuiChatWindowMediator *third = new SwgCuiChatWindowMediator(*page3, 0, false, 5);      // an explicit id raises the next free one past it
            third->fetch();
            CHECK_EQ(third->getWindowId(), 5);
            SwgCuiChatWindowMediator *fourth = new SwgCuiChatWindowMediator(*page4, 0, false);
            fourth->fetch();
            CHECK_EQ(fourth->getWindowId(), 6);
            CHECK_EQ(static_cast<int>(SwgCuiChatWindow::getWindows(0).size()), 4);
            CHECK_EQ(chat->getWindowId(), 0);                                         // the root window keeps 0
            second->release();
            third->release();
            fourth->release();
            CuiMediator::updateAll(0.0f);
            CuiMediator::garbageCollect(true);
            CHECK_EQ(static_cast<int>(SwgCuiChatWindow::getWindows(0).size()), 1);
        }
    }

    // the command line: "/version" is answered by the default parser and the answer joins the active tab
    {
        chat->getInput()->SetLocalText(W("/version"));
        UIMessage enter;
        enter.Type = UIMessage::KeyDown;
        enter.Keystroke = UIMessage::Enter;
        const bool passOn = chat->OnMessage(chat->getInput(), enter);
        CHECK(!passOn);
        CHECK(chat->getInput()->GetLocalText().empty());
        CHECK(contains(chat->getOutput()->GetLocalText(), "stage.119798"));
        CHECK_EQ(static_cast<int>(chat->getInputHistory().size()), 1);
        // the command history is the parser's "history" source
        Unicode::String result;
        chat->getParser()->parse(NetworkId::cms_invalid, Unicode::narrowToWide("history"), result);
        CHECK(Unicode::wideToNarrow(result).find("/version") != std::string::npos);
    }

    // switching the active tab shows that tab's text and clears its modified mark
    {
        chat->getTabs()->SetActiveTab(1);
        chat->refreshActiveTab();
        CHECK(!contains(chat->getOutput()->GetLocalText(), "Han says hello"));
        chat->getTabs()->SetActiveTab(0);
        chat->refreshActiveTab();
        CHECK(contains(chat->getOutput()->GetLocalText(), "Han says hello"));
    }

    // collapse / expand
    {
        UIPage *collapsing = child(*page, "collapsing");
        CHECK(!chat->isCollapsed());
        UIButton *collapse = dynamic_cast<UIButton *>(page->GetObjectFromPath("buttonCollapse"));
        UIButton *expand = dynamic_cast<UIButton *>(page->GetObjectFromPath("buttonExpand"));
        CHECK(collapse && expand);
        chat->OnButtonPressed(collapse);
        CHECK(chat->isCollapsed());
        CHECK(collapsing && !collapsing->IsVisible());
        CHECK(expand && expand->IsVisible());
        chat->OnButtonPressed(expand);
        CHECK(!chat->isCollapsed());
        CHECK(collapsing && collapsing->IsVisible());
    }

    chat->release();
    CuiMediator::updateAll(0.0f);
    CuiMediator::garbageCollect(true);
    CHECK_EQ(static_cast<int>(SwgCuiChatWindow::getWindows(0).size()), 0);

    for (size_t i = 0; i < s_reports.size(); ++i)
        if (s_reports[i].find("FATAL") == 0)
            std::printf("report: %s\n", s_reports[i].c_str());
    std::printf("w8_21_chat_window_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
