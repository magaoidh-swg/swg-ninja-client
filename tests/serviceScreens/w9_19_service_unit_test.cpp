// w9_19_service_unit_test -- behaviour of the help screens (SwgCuiHolocron, SwgCuiHarassmentReport / Message, SwgCuiService with its pages and the comment window,
// SwgCuiTicketSubmission with its pages) with expectations derived by hand.
// The widgets, the knowledge base (CuiKnowledgeBaseManager on synthetic tables), the customer service manager and the message transceivers are the real
// classes; the tree view, the message boxes, the network and the action manager are recording stand-ins (SwgCuiServiceHost).  No client install needed.
#include "TestHarness.h"
#include "ServiceTestSupport.h"

#include "ClientTextManager.h"
#include "Colors.h"
#include "CuiCSManagerListener.h"
#include "CuiStringIdsCustomerService.h"
#include "SwgCuiHarassmentMessage.h"
#include "SwgCuiHarassmentReport.h"
#include "SwgCuiHolocron.h"
#include "SwgCuiService.h"
#include "SwgCuiServiceSetup.h"
#include "SwgCuiTicketSubmission.h"
#include "UIDataSource.h"
#include "UIMessage.h"
#include "UITableModelDefault.h"

#include <cstdio>
#include <ctime>

using namespace SvcTest;
namespace CS = CuiStringIdsCustomerService;

namespace
{
    typedef CuiKnowledgeBaseManager KB;

    // ---------------------------------------------------------------------------------------------------------------------------------- fixtures
    struct World
    {
        RecHost host;
        CsmHost csm;
        CmHost cm;
        World()
        {
            SwgCuiServiceHost::setHost(&host);
            CustomerServiceManager::setHost(&csm);
            CommunityManager::setHost(&cm);
            CustomerServiceManager::resetForTest();
            CustomerServiceManager::install();
            CuiCSManagerListener::install();
            CuiMediatorFactory::install();
            SwgCuiHolocron::resetStatics();
            SwgCuiTicketSubmission::NewTicket::setHarassmentCategoryRequested(true);
            SwgCuiService::TicketList::AddComment::setTicketId(0);
            csm.maxTickets = 1;
        }
        ~World()
        {
            CuiMediatorFactory::remove();
            CuiCSManagerListener::remove();
            CustomerServiceManager::remove();
            CommunityManager::setHost(nullptr);
            CustomerServiceManager::setHost(nullptr);
            SwgCuiServiceHost::setHost(nullptr);
        }
    };

    bool w_described(const World &w, const std::string &d)
    {
        for (size_t i = 0; i < w.csm.described.size(); ++i)
            if (w.csm.described[i] == d)
                return true;
        return false;
    }

    UIPage *page(const std::string &doc, const char *name)
    {
        UIPage *p = loadPage(doc, name);
        CHECK(p != nullptr);
        return p;
    }

    // a table model with five columns
    void attachModels(UIBaseObject &o)
    {
        if (UITable *const table = dynamic_cast<UITable *>(&o))
        {
            UITableModelDefault *const model = new UITableModelDefault;
            UIDataSourceContainer *const container = new UIDataSourceContainer;
            container->Attach(nullptr);
            for (int c = 0; c < 5; ++c)
            {
                UIDataSource *const column = new UIDataSource;
                column->SetName("col" + std::to_string(c));
                column->SetProperty(UILowerString("Type"), UW("text"));
                container->AddChild(column);
            }
            model->Attach(nullptr);
            model->SetDataSourceContainer(container);
            table->SetTableModel(model);
        }
        UIBaseObject::UIObjectList kids;
        o.GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
            attachModels(**i);
    }

    UIPage *pageWithModels(const std::string &doc, const char *name)
    {
        UIPage *const p = page(doc, name);
        if (p)
            attachModels(*p);
        return p;
    }

    // the tabs of the window's tabbed pane (the real pages list them in the data source of the widget)
    void addTabs(UIPage *p, int count)
    {
        UITabbedPane *const tabs = p ? dynamic_cast<UITabbedPane *>(p->GetObjectFromPath("tabs")) : nullptr;
        CHECK(tabs != nullptr);
        for (int i = 0; tabs && i < count; ++i)
            tabs->AppendTab(UW(("tab" + std::to_string(i)).c_str()), nullptr);
    }

    std::string cell(UITable *table, int row, int col)
    {
        UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(table->GetTableModel());
        UIString value;
        if (!model || !model->GetValueAtText(row, col, value))
            return "<none>";
        return UN(value);
    }

    std::string timeText(int64_t seconds)
    {
        const time_t t = static_cast<time_t>(seconds);
        std::string s = std::ctime(&t);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
            s.pop_back();
        return s;
    }

    bool containsAction(const RecHost &h, const std::string &a)
    {
        for (size_t i = 0; i < h.actions.size(); ++i)
            if (h.actions[i] == a)
                return true;
        return false;
    }

    UIMessage doubleClick()
    {
        UIMessage m;
        m.Type = UIMessage::LeftMouseDoubleClick;
        return m;
    }
    UIMessage keyUp(unsigned short key)
    {
        UIMessage m;
        m.Type = UIMessage::KeyUp;
        m.Keystroke = key;
        return m;
    }
    UIMessage keyDown(unsigned short key)
    {
        UIMessage m;
        m.Type = UIMessage::KeyDown;
        m.Keystroke = key;
        return m;
    }

    UIString localText(UIBaseObject *o, const UILowerString &name)
    {
        UIString v;
        if (o)
            o->GetProperty(name, v);
        return v;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the holocron
    const char *const kHolocronDoc =
        "<Page Name='top' Size='800,600'><Page Name='help' Size='500,400'><Data Name='CodeData'/>"
        "<Button Name='buttonBack'/><Button Name='buttonNext'/><Button Name='buttonBug'/><Button Name='buttonReportPlayer'/><Button Name='buttonServices'/><Button Name='buttonreload'/>"
        "<TreeView Name='treeTopics' Size='200,300'/><Composite Name='entrycomp' Size='280,300'/><Text Name='textsample' Size='250,20'/><Image Name='imagesample' Size='16,16'/>"
        "<Button Name='buttonsample' Size='100,20'/><Text Name='entrytitle' Size='250,20'/></Page></Page>";

    void putHolocronTables()
    {
        putFileList(std::vector<std::string>(1, "h.iff"));
        std::vector<Row> rows;
        rows.push_back({ "", "intro", "Page", "@kb:intro", "" });
        rows.push_back({ "intro", "text1", "String", "@kb:t1", "" });
        rows.push_back({ "intro", "pic", "Image", "ui_icon_foo", "" });
        rows.push_back({ "intro", "btnCmd", "CommandButton", "Label", "someCommand" });
        rows.push_back({ "intro", "btnLink", "LinkButton", "Link label", "other" });
        rows.push_back({ "intro", "btnMsg", "ScriptMessageButton", "Msg label", "scriptMessage" });
        rows.push_back({ "intro", "sub", "Page", "@kb:sub", "" });
        rows.push_back({ "intro.sub", "leaf", "String", "@kb:leaf", "" });
        rows.push_back({ "", "other", "Page", "@kb:other", "" });
        rows.push_back({ "", "Test", "Page", "@kb:test", "" });
        rows.push_back({ "Test", "child", "Page", "@kb:tc", "" });
        putTable("h.iff", rows);
        reinstallKnowledgeBase();
    }

    struct HolocronFixture
    {
        World w;
        UIPage *p;
        SwgCuiHolocron *h;
        HolocronFixture()
        {
            putHolocronTables();
            p = page(kHolocronDoc, "help");
            h = p ? new SwgCuiHolocron(*p) : nullptr;
            if (h)
                h->fetch();
        }
        ~HolocronFixture()
        {
            if (h)
                closeWindow(h);
        }
        FakeTree *tree() { return w.host.tree; }
        UIText *titleText() { return h->getEntryTitle(); }
    };

    void testHolocronConstruction()
    {
        std::printf("-- SwgCuiHolocron: constructor, the topic tree\n");
        HolocronFixture f;
        if (!f.h)
            return;
        CHECK(f.h->isCloseable() && f.h->isCloseDeactivates());
        CHECK(!f.h->getButtonReload()->IsVisible());                    // buttonreload.SetVisible(false)
        CHECK(f.h->getTreeView() != nullptr && f.tree() != nullptr);
        CHECK(f.h->getCurrentPage().empty() && f.h->getPendingPage().empty() && f.h->getBackHistory().empty() && f.h->getForwardHistory().empty());
        CHECK(SwgCuiHolocron::isFirstActivationPending());

        // the root's pages are listed, the hidden "Test" node and its subtree are not
        std::vector<const UIDataSourceBase *> rows;
        FakeTree::flatten(f.tree()->container, rows);
        CHECK(rows.size() == 3);
        if (rows.size() == 3)
        {
            CHECK(rows[0]->GetName() == "intro" && rows[1]->GetName() == "intro.sub" && rows[2]->GetName() == "other");
            const UILowerString text("LocalText");
            CHECK(UN(localText(const_cast<UIDataSourceBase *>(rows[0]), text)) == localized(StringId("kb", "intro")));
            CHECK(UN(localText(const_cast<UIDataSourceBase *>(rows[1]), text)) == localized(StringId("kb", "sub")));
            CHECK(UN(localText(const_cast<UIDataSourceBase *>(rows[2]), text)) == localized(StringId("kb", "other")));
        }
        const UIDataSourceContainer *const introNode = dynamic_cast<const UIDataSourceContainer *>(f.tree()->container->GetChild("intro"));
        CHECK(introNode != nullptr && introNode->GetDataSourceBaseList().size() == 1);          // intro has the one page below it (sub); strings and buttons are no tree rows
        CHECK(f.tree()->clears >= 1 && f.tree()->sets >= 2);                                    // one clear, then a set with null and a set with the container
        CHECK(f.p->GetObjectFromPath("treeTopics") != nullptr && f.tree()->getWidget() == f.p->GetObjectFromPath("treeTopics"));
    }

    void testHolocronNoTreeWidget()
    {
        std::printf("-- SwgCuiHolocron: a host without a tree wrapper still shows pages\n");
        World w;
        putHolocronTables();
        w.host.noTree = true;
        UIPage *p = page(kHolocronDoc, "help");
        if (!p)
            return;
        SwgCuiHolocron *h = new SwgCuiHolocron(*p);
        h->fetch();
        CHECK(h->getTreeView() == nullptr);
        h->setPendingPage("intro");
        h->activate();
        CHECK(h->getCurrentPage() == "intro" && h->getEntryComposite()->GetChildCount() == 5);
        closeWindow(h);
    }

    void testHolocronActivation()
    {
        std::printf("-- SwgCuiHolocron: performActivate / performDeactivate, the page of the next activation\n");
        HolocronFixture f;
        if (!f.h)
            return;
        f.h->setPendingPage("intro");
        CHECK(f.h->getPendingPage() == "intro");
        f.h->activate();
        CHECK(f.h->isActive());
        CHECK(f.tree()->selects >= 2 && !SwgCuiHolocron::isFirstActivationPending());        // the first activation selects row 0, the page then selects its own row
        CHECK(f.h->getPendingPage().empty() && f.h->getCurrentPage() == "intro");
        CHECK(f.h->getBackHistory().size() == 1 && f.h->getBackHistory()[0].empty());           // pushBack(current "") on the very first page: the empty stack takes anything
        CHECK(f.h->getForwardHistory().empty());
        CHECK(UN(f.titleText()->GetLocalText()) == localized(StringId("kb", "intro")));         // the page's title
        CHECK(f.h->getButtonBack()->IsEnabled() && !f.h->getButtonNext()->IsEnabled());         // SetEnabled(back stack not empty / forward stack not empty)

        // the page is on screen: one text, one image and three buttons below the entry composite, in the order of the knowledge base
        UIComposite *const comp = f.h->getEntryComposite();
        UIBaseObject::UIObjectList kidList;
        comp->GetChildren(kidList);
        const std::vector<UIBaseObject *> kids(kidList.begin(), kidList.end());
        CHECK(kids.size() == 5 && f.h->getDynamicButtonCount() == 3);
        if (kids.size() == 5)
        {
            UIText *const text = dynamic_cast<UIText *>(kids[0]);
            CHECK(text && UN(text->GetLocalText()) == localized(StringId("kb", "t1")) && text->IsVisible());
            CHECK(dynamic_cast<UIImage *>(kids[1]) != nullptr);
            for (int b = 2; b < 5; ++b)
                CHECK(dynamic_cast<UIButton *>(kids[static_cast<size_t>(b)]) != nullptr && kids[static_cast<size_t>(b)]->GetName() == "buttonsample");
            UIButton *const cmd = dynamic_cast<UIButton *>(kids[2]);
            UIButton *const link = dynamic_cast<UIButton *>(kids[3]);
            UIButton *const msg = dynamic_cast<UIButton *>(kids[4]);
            CHECK(cmd && UN(cmd->GetText()) == "Label" && link && UN(link->GetText()) == "Link label" && msg && UN(msg->GetText()) == "Msg label");
            UINarrowString value;
            CHECK(cmd && cmd->GetPropertyNarrow(UILowerString("CommandButtonCommand"), value) && value == "someCommand");
            CHECK(link && link->GetPropertyNarrow(UILowerString("LinkButtonLink"), value) && value == "other");
            CHECK(msg && msg->GetPropertyNarrow(UILowerString("ScriptMessageButtonScript"), value) && value == "scriptMessage");

            // the command button runs the command with convertPlus set
            f.h->OnButtonPressed(cmd);
            CHECK(f.w.host.commands.size() == 1 && f.w.host.commands[0].first == "someCommand" && f.w.host.commands[0].second);
            // the script message button queues "executeKnowledgeBaseMessage" with the message as parameters, without a target
            f.h->OnButtonPressed(msg);
            CHECK(f.w.host.queued.size() == 1 && f.w.host.queued[0].first == "executeKnowledgeBaseMessage" && f.w.host.queued[0].second == "scriptMessage");
            CHECK(f.w.host.lastTarget == NetworkId::cms_invalid);
            // the link button shows the page it names; the buttons of the old page go away
            f.h->OnButtonPressed(link);
            CHECK(f.h->getCurrentPage() == "other" && f.h->getDynamicButtonCount() == 0 && comp->GetChildCount() == 0);
        }

        // the row of the page was selected without a second showPage: intro was reached exactly once, so the back stack is just ("", "intro")
        CHECK(f.h->getBackHistory().size() == 2 && f.h->getBackHistory()[1] == "intro");

        // a second activation does not select row 0 again
        const int selectsBefore = f.tree()->selects;
        f.h->deactivate();
        CHECK(containsAction(f.w.host, "holocronClosed"));
        f.h->activate();
        CHECK(f.tree()->selects == selectsBefore);
    }

    void testHolocronHistory()
    {
        std::printf("-- SwgCuiHolocron: showPage and the back / next history\n");
        HolocronFixture f;
        if (!f.h)
            return;
        f.h->activate();
        const int selectsAfterActivate = f.tree()->selects;
        (void)selectsAfterActivate;
        f.h->showPage("intro", false, true);
        CHECK(f.h->getCurrentPage() == "intro" && f.h->getBackHistory().size() == 1 && f.h->getBackHistory()[0].empty());
        f.h->showPage("other", false, true);
        CHECK(f.h->getCurrentPage() == "other" && f.h->getBackHistory().size() == 2 && f.h->getBackHistory()[1] == "intro" && f.h->getForwardHistory().empty());

        // nothing happens for the shown page, an unknown page or a node that is no page
        f.h->showPage("other", false, true);
        f.h->showPage("nothing", false, true);
        f.h->showPage("intro.text1", false, true);
        f.h->showPage("", false, true);
        CHECK(f.h->getCurrentPage() == "other" && f.h->getBackHistory().size() == 2);

        // Back: the previous page is shown, the page that was left goes to the forward stack
        f.h->OnButtonPressed(f.h->getButtonBack());
        CHECK(f.h->getCurrentPage() == "intro" && f.h->getBackHistory().size() == 1 && f.h->getForwardHistory().size() == 1 && f.h->getForwardHistory()[0] == "other");
        CHECK(f.h->getButtonBack()->IsEnabled() && f.h->getButtonNext()->IsEnabled());
        // Next: back again; the page that was left goes to the back stack
        f.h->OnButtonPressed(f.h->getButtonNext());
        CHECK(f.h->getCurrentPage() == "other" && f.h->getForwardHistory().empty() && f.h->getBackHistory().size() == 2 && f.h->getBackHistory()[1] == "intro");
        CHECK(f.h->getButtonBack()->IsEnabled() && !f.h->getButtonNext()->IsEnabled());

        // a page that is not reached by the buttons drops the forward stack
        f.h->OnButtonPressed(f.h->getButtonBack());
        CHECK(f.h->getForwardHistory().size() == 1);
        f.h->showPage("intro.sub", false, true);
        CHECK(f.h->getForwardHistory().empty() && f.h->getCurrentPage() == "intro.sub" && f.h->getBackHistory().back() == "intro");
        // pushCurrent off: the page that is left is not remembered
        const size_t depth = f.h->getBackHistory().size();
        f.h->showPage("other", false, false);
        CHECK(f.h->getBackHistory().size() == depth && f.h->getCurrentPage() == "other");
        // a page left twice in a row is remembered once (pushBack compares with the top of the stack)
        f.h->showPage("intro", false, true);
        f.h->showPage("other", false, true);
        f.h->showPage("intro", false, true);
        const size_t before = f.h->getBackHistory().size();
        f.h->OnButtonPressed(f.h->getButtonBack());              // back to "other": "intro" goes to the forward stack
        CHECK(f.h->getCurrentPage() == "other" && f.h->getBackHistory().size() == before - 1);
    }

    void testHolocronButtons()
    {
        std::printf("-- SwgCuiHolocron: bug / services / report player / reload buttons\n");
        HolocronFixture f;
        if (!f.h)
            return;
        f.h->activate();
        f.h->OnButtonPressed(f.p->GetObjectFromPath("buttonBug") ? dynamic_cast<UIWidget *>(f.p->GetObjectFromPath("buttonBug")) : nullptr);
        f.h->OnButtonPressed(dynamic_cast<UIWidget *>(f.p->GetObjectFromPath("buttonServices")));
        CHECK(f.w.host.actions.size() == 2 && f.w.host.actions[0] == "bugReport" && f.w.host.actions[1] == "service");

        // report a player: without categories the server is not connected, with as many tickets as allowed no new one is possible
        UIWidget *const report = dynamic_cast<UIWidget *>(f.p->GetObjectFromPath("buttonReportPlayer"));
        f.w.host.actions.clear();
        f.h->OnButtonPressed(report);
        CHECK(f.w.host.actions.empty() && f.w.host.infoBoxes.size() == 1 && f.w.host.infoBoxes[0] == localized(CS::server_no_connection()));
        setCategories(std::vector<CustomerServiceCategory>(1, category("Bug", 1)));
        setTickets(std::vector<NetCsTicket>(1, ticket(5, 1, 1, "Luke", "x", true, false)));
        f.h->OnButtonPressed(report);
        CHECK(f.w.host.actions.empty() && f.w.host.infoBoxes.size() == 2 && f.w.host.infoBoxes[1] == localized(CS::harassment_ticket_limit()));
        setTickets(std::vector<NetCsTicket>());
        f.h->OnButtonPressed(report);
        CHECK(f.w.host.infoBoxes.size() == 2 && f.w.host.actions.size() == 1 && f.w.host.actions[0] == "harassmentMessage");

        // reload: the tables are read again and the tree is built again
        putTable("h.iff", { { "", "intro", "Page", "@kb:intro", "" }, { "", "brandNew", "Page", "@kb:new", "" } });
        f.h->OnButtonPressed(f.h->getButtonReload());
        std::vector<const UIDataSourceBase *> rows;
        FakeTree::flatten(f.tree()->container, rows);
        CHECK(rows.size() == 2 && rows[1]->GetName() == "brandNew");
    }

    void testHolocronTreeSelection()
    {
        std::printf("-- SwgCuiHolocron: OnGenericSelectionChanged, the page that selects its own row\n");
        HolocronFixture f;
        if (!f.h)
            return;
        f.h->activate();
        UIWidget *const treeWidget = f.tree()->getWidget();
        // the row 2 ("other") is selected in the tree: that page is shown (pushCurrent set)
        f.tree()->selected = 2;
        f.h->OnGenericSelectionChanged(treeWidget);
        CHECK(f.h->getCurrentPage() == "other");
        const size_t depth = f.h->getBackHistory().size();
        // no selection counts as the first row
        f.tree()->selected = -1;
        f.h->OnGenericSelectionChanged(treeWidget);
        CHECK(f.h->getCurrentPage() == "intro" && f.h->getBackHistory().size() == depth + 1);
        // other widgets are ignored
        f.tree()->selected = 2;
        f.h->OnGenericSelectionChanged(f.h->getButtonBack());
        CHECK(f.h->getCurrentPage() == "intro");
        // a row without a node is ignored
        f.tree()->selected = 17;
        f.h->OnGenericSelectionChanged(treeWidget);
        CHECK(f.h->getCurrentPage() == "intro");
    }

    void testHolocronMisc()
    {
        std::printf("-- SwgCuiHolocron: splitPageName\n");
        std::string head, tail;
        CHECK(SwgCuiHolocron::splitPageName("a.b.c", head, tail) && head == "a" && tail == "b.c");
        CHECK(!SwgCuiHolocron::splitPageName("abc", head, tail) && head == "abc" && tail.empty());
        CHECK(!SwgCuiHolocron::splitPageName("", head, tail) && head.empty() && tail.empty());
        CHECK(SwgCuiHolocron::splitPageName(".x", head, tail) && head.empty() && tail == "x");
    }
}

#include "w9_19_service_unit_test_part2.inc"

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CsTest::installFoundation();
    CsTest::installLocalization();
    FoundationDebug::setReportSink([](int, const char *) {});
    FoundationDebug::setThrowOnFatal(true);
    IffSource::setProvider(&provider());

    testHolocronConstruction();
    testHolocronNoTreeWidget();
    testHolocronActivation();
    testHolocronHistory();
    testHolocronButtons();
    testHolocronTreeSelection();
    testHolocronMisc();
    runPart2();

    if (CuiKnowledgeBaseManager::isInstalled())
        CuiKnowledgeBaseManager::remove();
    IffSource::setProvider(nullptr);
    std::printf("w9_19_service_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
