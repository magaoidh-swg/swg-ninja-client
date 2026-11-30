// w9_19_service_unit_test_part2.inc -- the second half of the unit test (included by w9_19_service_unit_test.cpp, which defines the fixtures): the harassment screens, the
// service window with its pages, the comment window, the ticket submission window and the registrations.

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------- the harassment report
    const char *const kReportDoc =
        "<Page Name='top' Size='800,600'><Page Name='rep' Size='400,300'><Data Name='CodeData'/>"
        "<Button Name='buttonSubmit'/><Button Name='buttonCancel'/><Button Name='buttonVerifyName'/><Text Name='textVerifyName'/><Textbox Name='textBoxPlayerName'/><Text Name='textComments'/>"
        "</Page></Page>";

    // the service categories the report looks for: "community standard" with the sub category "harassment"
    std::vector<CustomerServiceCategory> harassmentCategories()
    {
        CustomerServiceCategory community(W(localized(CS::category_community_standard()).c_str()), 7, false, true);
        community.m_subCategories.push_back(CustomerServiceCategory(W("Other"), 8, false, true));
        community.m_subCategories.push_back(CustomerServiceCategory(W(localized(CS::category_harassment()).c_str()), 9, false, true));
        std::vector<CustomerServiceCategory> list;
        list.push_back(CustomerServiceCategory(W("Bug"), 1, true, false));
        list.push_back(community);
        return list;
    }

    void testHarassmentCategory()
    {
        std::printf("-- SwgCuiHarassmentReport::findHarassmentCategory\n");
        World w;
        unsigned int cat = 99, sub = 99;
        SwgCuiHarassmentReport::findHarassmentCategory(cat, sub);
        CHECK(cat == 0 && sub == 0);                                         // no categories: both 0
        setCategories(harassmentCategories());
        SwgCuiHarassmentReport::findHarassmentCategory(cat, sub);
        CHECK(cat == 7 && sub == 9);
        // the category without the sub category: the category id only
        std::vector<CustomerServiceCategory> list;
        list.push_back(category(localized(CS::category_community_standard()).c_str(), 4));         // its only sub category is "sub"
        setCategories(list);
        SwgCuiHarassmentReport::findHarassmentCategory(cat, sub);
        CHECK(cat == 4 && sub == 0);
        // another name: nothing
        setCategories(std::vector<CustomerServiceCategory>(1, category("Something else", 5)));
        SwgCuiHarassmentReport::findHarassmentCategory(cat, sub);
        CHECK(cat == 0 && sub == 0);
    }

    void testHarassmentReport()
    {
        std::printf("-- SwgCuiHarassmentReport\n");
        World w;
        UIPage *p = page(kReportDoc, "rep");
        if (!p)
            return;
        SwgCuiHarassmentReport *r = new SwgCuiHarassmentReport(*p);
        r->fetch();
        CHECK(r->isCloseable() && r->isCloseDeactivates());
        CHECK(r->getTextBoxPlayerName()->GetLocalText().empty() && r->getTextComments()->GetLocalText().empty());
        CHECK(!r->isWaitingForVerification() && r->getVerifiedName().empty());

        // Enter in the name box verifies on the key up only, the message is consumed either way
        UIWidget *const box = r->getTextBoxPlayerName();
        r->getTextBoxPlayerName()->SetLocalText(W("  Han  "));
        CHECK(!r->OnMessage(box, keyDown(UIMessage::Enter)) && !r->isWaitingForVerification());
        CHECK(r->OnMessage(box, keyUp(UIMessage::Escape)));                  // other keys are not handled
        CHECK(r->OnMessage(r->getButtonCancel(), keyUp(UIMessage::Enter)));  // other widgets neither
        CHECK(!r->OnMessage(box, keyUp(UIMessage::Enter)));
        CHECK(r->isWaitingForVerification() && r->isUpdating() && r->getSecondsSinceRequest() == 0.0f);
        CHECK(w.cm.sent.size() == 1 && w.cm.sent[0] == "VerifyPlayerNameMessage:  Han  ");        // the text as typed goes out

        // the waiting text: a dot every half second up to three, then none again
        const std::string waiting = localized(CS::harassment_waiting_for_response());
        r->update(0.25f);                                                     // the dot timer starts at 0: it runs out at once
        CHECK(r->getDots() == W(".") && UN(r->getTextVerifyName()->GetLocalText()) == waiting + ".");
        r->update(0.25f);                                                     // 0.5 - 0.25 > 0: no change
        CHECK(r->getDots() == W("."));
        r->update(0.25f);
        CHECK(r->getDots() == W("..") && UN(r->getTextVerifyName()->GetLocalText()) == waiting + "..");
        r->update(0.5f);
        CHECK(r->getDots() == W("..."));
        r->update(0.5f);
        CHECK(r->getDots().empty() && UN(r->getTextVerifyName()->GetLocalText()) == waiting);
        CHECK(r->isWaitingForVerification());

        // the answer: valid -> the name is kept and the success text shown
        CommunityManager::requestVerifyPlayerNameResponse(true, W("Han"));
        CHECK(!r->isWaitingForVerification() && !r->isUpdating() && r->getVerifiedName() == W("Han"));
        CHECK(UN(r->getTextVerifyName()->GetLocalText()) == localized(CS::harassment_verify_success()));
        // an answer nobody asked for is ignored
        CommunityManager::requestVerifyPlayerNameResponse(true, W("Chewie"));
        CHECK(r->getVerifiedName() == W("Han"));

        // an invalid name: the failure text; the old verified name stays (the original only sets it on success)
        r->OnButtonPressed(r->getButtonVerifyName());
        CHECK(r->isWaitingForVerification() && r->getDots().empty());
        CommunityManager::requestVerifyPlayerNameResponse(false, W("Nobody"));
        CHECK(UN(r->getTextVerifyName()->GetLocalText()) == localized(CS::harassment_verify_failed()) && r->getVerifiedName() == W("Han"));

        // the request that is never answered ends after 30 seconds with the failure text
        r->OnButtonPressed(r->getButtonVerifyName());
        r->update(29.0f);
        CHECK(r->isWaitingForVerification());
        r->update(2.0f);
        CHECK(!r->isWaitingForVerification() && UN(r->getTextVerifyName()->GetLocalText()) == localized(CS::harassment_verify_failed()));

        // an empty name is answered by the manager at once: not valid (a name of blanks is not empty to getTrim and goes to the server)
        r->getTextBoxPlayerName()->SetLocalText(W(""));
        r->OnButtonPressed(r->getButtonVerifyName());
        CHECK(!r->isWaitingForVerification() && UN(r->getTextVerifyName()->GetLocalText()) == localized(CS::harassment_verify_failed()));
        r->getTextBoxPlayerName()->SetLocalText(W("   "));
        r->OnButtonPressed(r->getButtonVerifyName());
        CHECK(r->isWaitingForVerification());
        CommunityManager::requestVerifyPlayerNameResponse(false, W("   "));

        // submitting: the typed name must be the verified one
        r->getTextBoxPlayerName()->SetLocalText(W(" Han\t"));
        r->getTextComments()->SetLocalText(W("  he was rude \n"));
        setCategories(harassmentCategories());
        w.host.infoBoxes.clear();
        r->getTextBoxPlayerName()->SetLocalText(W("Chewie"));
        r->OnButtonPressed(r->getButtonSubmit());
        CHECK(w.host.infoBoxes.size() == 1 && w.host.infoBoxes[0] == localized(CS::harassment_verify_needed()) && w.csm.described.empty());
        r->getTextBoxPlayerName()->SetLocalText(W(" Han\t"));
        r->activate();
        r->OnButtonPressed(r->getButtonSubmit());
        CHECK(w.host.infoBoxes.size() == 1 && w.csm.described.size() == 1);
        // the name of the player, the ids of the category and the sub category, the trimmed text, the harassing player
        CHECK(w.csm.described.size() == 1 && w.csm.described[0] == "Create:Test Player,7,9,he was rude,Han");
        CHECK(w.csm.commands.size() == 1 && w.csm.commands[0] == "Han");        // the report command for the log server
        CHECK(r->getTextBoxPlayerName()->GetLocalText().empty() && r->getTextComments()->GetLocalText().empty() && r->getVerifiedName().empty());
        CHECK(!r->isActive());                                                    // close() closes the window

        // a verified name and nobody to speak for: nothing is sent and the window stays
        r->activate();
        r->getTextBoxPlayerName()->SetLocalText(W("Han"));
        r->OnButtonPressed(r->getButtonVerifyName());
        CommunityManager::requestVerifyPlayerNameResponse(true, W("Han"));
        w.host.playerKnown = false;
        r->OnButtonPressed(r->getButtonSubmit());
        CHECK(w.csm.described.size() == 1 && r->isActive() && w.host.infoBoxes.size() == 1);
        w.host.playerKnown = true;

        // cancel closes
        r->OnButtonPressed(r->getButtonCancel());
        CHECK(!r->isActive());
        closeWindow(r);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the harassment message
    const char *const kMessageDoc =
        "<Page Name='root' Size='800,600'><Page Name='PDA'><Page Name='Service'><Page Name='harassmentMessage' Size='300,200'><Data Name='CodeData'/>"
        "<Button Name='buttonCancel'/><Button Name='buttonContinue'/></Page></Page></Page></Page>";

    void testHarassmentMessage()
    {
        std::printf("-- SwgCuiHarassmentMessage\n");
        World w;
        UIPage *root = page(kMessageDoc, nullptr);
        if (!root)
            return;
        UIBaseObject *const template_ = root->GetObjectFromPath("PDA.Service.harassmentMessage");
        CHECK(template_ != nullptr);
        const unsigned long before = root->GetChildCount();
        UIPage *p = dynamic_cast<UIPage *>(template_);
        if (!p)
            return;
        SwgCuiHarassmentMessage *m = new SwgCuiHarassmentMessage(*p);
        m->fetch();
        CHECK(m->isCloseable() && m->isCloseDeactivates() && !m->isFromKnowledgeBaseSearch());
        (void)before;

        // Continue from the plain notice: the report opens (no workspace here: nothing opens) and the notice closes
        m->activate();
        m->OnButtonPressed(m->getButtonContinue());
        CHECK(!m->isActive() && w.host.actions.empty());
        // Continue from the knowledge base search: the ticket submission window comes (the "community standard" topic must stay selectable again)
        SwgCuiTicketSubmission::NewTicket::setHarassmentCategoryRequested(false);
        m->setFromKnowledgeBaseSearch(true);
        m->activate();
        m->OnButtonPressed(m->getButtonContinue());
        CHECK(!m->isActive() && w.host.actions.size() == 1 && w.host.actions[0] == "ticketSubmission" && SwgCuiTicketSubmission::NewTicket::getHarassmentCategoryRequested());
        // Cancel only closes
        m->activate();
        m->OnButtonPressed(m->getButtonCancel());
        CHECK(!m->isActive() && w.host.actions.size() == 1);
        closeWindow(m);

        // create: a copy of the page below the root, the top child, linked
        SwgCuiHarassmentMessage *c = SwgCuiHarassmentMessage::create(*root);
        CHECK(c != nullptr);
        if (c)
        {
            c->fetch();
            CHECK(&c->getPage() != p && root->GetChildCount() == before + 1);
            CHECK(c->getButtonCancel() != nullptr && c->getButtonContinue() != nullptr);
            closeWindow(c);
        }
        UIPage *const noRoot = page("<Page Name='empty'/>", nullptr);
        CHECK(noRoot && SwgCuiHarassmentMessage::create(*noRoot) == nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the service window
    const char *const kServiceDoc =
        "<Page Name='top' Size='800,600'><Page Name='svc' Size='500,400'><Data Name='CodeData'/>"
        "<Page Name='pageHowToSearch'><Data Name='CodeData'/><Button Name='buttonBug'/><Button Name='buttonHarassment'/><Button Name='buttonKnowledgeBase'/><Button Name='buttonKnownIssues'/></Page>"
        "<Page Name='pageKnow'><Data Name='CodeData'/><Button Name='buttonArticleSearchNumber'/><Button Name='buttonArticleSearchString'/><Textbox Name='textBoxArticleSearchString'/>"
        "<Textbox Name='textBoxArticleSearchNumber'/><Table Name='tableArticle' Size='300,100'/><Text Name='textArticleSummary'/><Text Name='textArticleTitle'/><Button Name='buttonDidNotHelp'/>"
        "<Page Name='disablePanel'/><Page Name='textBoxComposite'/></Page>"
        "<Page Name='pageKnownIssues'><Data Name='CodeData'/><Text Name='listBoxText'/></Page>"
        "<Page Name='pageTickets'><Data Name='CodeData'/><Button Name='buttonDelete'/><Button Name='buttonEdit'/><Table Name='table' Size='300,100'/><Text Name='textDetails'/></Page>"
        "<Button Name='buttonBug'/><Button Name='buttonHarassment'/><Button Name='buttonDone'/><TabbedPane Name='tabs' Size='400,30' DataSource='tabData'/><DataSource Name='tabData'/></Page></Page>";

    struct ServiceFixture
    {
        World w;
        UIPage *p;
        SwgCuiService *s;
        ServiceFixture()
        {
            p = pageWithModels(kServiceDoc, "svc");
            addTabs(p, 4);
            s = p ? new SwgCuiService(*p) : nullptr;
            if (s)
                s->fetch();
        }
        ~ServiceFixture()
        {
            if (s)
                closeWindow(s);
        }
    };

    void testServiceWindow()
    {
        std::printf("-- SwgCuiService: constructor, pages, tabs, buttons\n");
        ServiceFixture f;
        if (!f.s)
            return;
        CHECK(f.s->isCloseable() && f.s->isCloseDeactivates());
        CHECK(f.s->getHowToSearch() && f.s->getKnowledgeBase() && f.s->getKnownIssues() && f.s->getTicketList());
        CHECK(f.s->getPageMediator(0) == f.s->getHowToSearch() && f.s->getPageMediator(1) == f.s->getKnowledgeBase() && f.s->getPageMediator(2) == f.s->getKnownIssues() &&
              f.s->getPageMediator(3) == f.s->getTicketList() && f.s->getPageMediator(4) == nullptr);
        CHECK(f.s->getTabs()->GetActiveTab() == 0);                         // SetActiveTab(-1), SetActiveTab(0)

        // activation: the page of the active tab starts, the connection to the customer service server is asked for (once the request timer, which starts at 0, has run)
        CHECK(!CustomerServiceManager::isConnected());
        CustomerServiceManager::alter(1.0f);
        f.s->activate();
        CHECK(f.s->isActive() && f.s->getHowToSearch()->isActive() && !f.s->getKnowledgeBase()->isActive() && !f.s->getKnownIssues()->isActive() && !f.s->getTicketList()->isActive());
        CHECK(f.w.csm.described.size() == 1 && f.w.csm.described[0] == "ConnectPlayerMessage");     // requestConnection
        CustomerServiceManager::requestConnectionResponse(true);
        f.s->deactivate();
        CHECK(!f.s->getHowToSearch()->isActive());                          // performDeactivate deactivates the four pages
        const size_t sentBefore = f.w.csm.sent.size();
        f.s->activate();
        CHECK(f.w.csm.sent.size() == sentBefore && CustomerServiceManager::isConnected());          // connected: no new request

        // the how-to buttons switch tabs
        f.s->getHowToSearch()->OnButtonPressed(f.s->getHowToSearch()->getButtonKnownIssues());
        CHECK(f.s->getTabs()->GetActiveTab() == 2 && f.s->getKnownIssues()->isActive() && !f.s->getHowToSearch()->isActive());
        f.s->getHowToSearch()->OnButtonPressed(f.s->getHowToSearch()->getButtonKnowledgeBase());
        CHECK(f.s->getTabs()->GetActiveTab() == 1 && f.s->getKnowledgeBase()->isActive() && !f.s->getKnownIssues()->isActive());
        f.s->showKnownIssues();
        CHECK(f.s->getTabs()->GetActiveTab() == 2);
        f.s->getTabs()->SetActiveTab(3);
        f.s->OnTabbedPaneChanged(f.s->getTabs());
        CHECK(f.s->getTicketList()->isActive() && !f.s->getKnownIssues()->isActive());
        f.s->OnTabbedPaneChanged(f.s->getButtonDone());                      // another widget: nothing

        // the bug button, the Done button
        f.w.host.actions.clear();
        f.s->OnButtonPressed(f.s->getButtonBug());
        CHECK(f.w.host.actions.size() == 1 && f.w.host.actions[0] == "bugReport");
        // the harassment button needs a connection (the categories) and a free ticket
        f.s->OnButtonPressed(f.s->getButtonHarassment());
        CHECK(f.w.host.infoBoxes.size() == 1 && f.w.host.infoBoxes[0] == localized(CS::server_no_connection()) && f.w.host.actions.size() == 1);
        setCategories(std::vector<CustomerServiceCategory>(1, category("Bug", 1)));
        setTickets(std::vector<NetCsTicket>(1, ticket(5, 1, 1, "Luke", "x", true, false)));
        f.s->OnButtonPressed(f.s->getButtonHarassment());
        CHECK(f.w.host.infoBoxes.size() == 2 && f.w.host.infoBoxes[1] == localized(CS::harassment_ticket_limit()) && f.w.host.actions.size() == 1);
        setTickets(std::vector<NetCsTicket>());
        f.s->OnButtonPressed(f.s->getButtonHarassment());
        CHECK(f.w.host.actions.size() == 2 && f.w.host.actions[1] == "harassmentMessage");
        f.s->OnButtonPressed(f.s->getButtonDone());
        CHECK(!f.s->isActive() && !f.s->getTicketList()->isActive());
    }

    void testServiceCreate()
    {
        std::printf("-- SwgCuiService::create\n");
        World w;
        UIPage *root = page("<Page Name='root' Size='800,600'><Page Name='PDA'><Page Name='Service'><Page Name='articleSearch' Size='300,200'><Data Name='CodeData'/></Page></Page></Page></Page>", nullptr);
        CHECK(root != nullptr);
        if (!root)
            return;
        // the template page does not have the widgets: the window cannot be built, but the missing page is a plain null
        UIPage *const empty = page("<Page Name='nothing'/>", nullptr);
        CHECK(empty && SwgCuiService::create(*empty) == nullptr);
        UIBaseObject *const articleSearch = root->GetObjectFromPath("PDA.Service.articleSearch");
        CHECK(articleSearch != nullptr);
        CHECK(root->GetObjectFromPath("/PDA.Service.articleSearch", TUIPage) != nullptr || root->GetObjectFromPath("PDA.Service.articleSearch", TUIPage) != nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the ticket list
    void testTicketList()
    {
        std::printf("-- SwgCuiService::TicketList\n");
        ServiceFixture f;
        if (!f.s)
            return;
        SwgCuiService::TicketList *const tl = f.s->getTicketList();
        CHECK(!tl->getButtonEdit()->IsEnabled() && !tl->getButtonDelete()->IsEnabled() && tl->getCurrentTicketId() == 0 && tl->getSelectedTicketRow() == -1);
        CHECK(tl->getTextDetails()->GetLocalText().empty());

        // the categories and tickets the server sent; the table is built when the list arrives
        CustomerServiceCategory bug(W("Bug"), 1, true, false);
        bug.m_subCategories.push_back(CustomerServiceCategory(W("UI"), 2, true, false));
        std::vector<CustomerServiceCategory> categories;
        categories.push_back(bug);
        categories.push_back(category("Billing", 3));
        setCategories(categories);
        std::vector<NetCsTicket> tickets;
        tickets.push_back(ticket(11, 1, 2, "Luke", "My window is broken.", false, false, 1000000000));
        tickets.push_back(ticket(12, 3, 0, "Han", "I was charged twice.", true, true, 1100000000));
        setTickets(tickets);
        UITable *const table = tl->getTable();
        CHECK(table->GetRowCount() == 2);
        CHECK(cell(table, 0, 0) == "<ticket_unread 11 >" && cell(table, 0, 1) == timeText(1000000000) && cell(table, 0, 2) == "Luke" && cell(table, 0, 3) == "Bug->UI" &&
              cell(table, 0, 4) == localized(CS::status_open()));
        CHECK(cell(table, 1, 0) == "12" && cell(table, 1, 1) == timeText(1100000000) && cell(table, 1, 2) == "Han" && cell(table, 1, 4) == localized(CS::status_closed()));
        // nothing was open: the default text (none yet -> "ticket_click", the blank line, the usage text), the edit button off
        const std::string usage = localized(CS::ticket_click()) + "\n\n" + localized(CS::ticket_usage());
        CHECK(UN(tl->getTextDetails()->GetLocalText()) == usage);
        CHECK(!tl->getButtonEdit()->IsEnabled() && tl->getCurrentTicketId() == 0);

        // the selection enables the delete button
        table->SelectRow(0);
        tl->OnGenericSelectionChanged(table);
        CHECK(tl->getButtonDelete()->IsEnabled());
        table->SelectRow(-1);
        tl->OnGenericSelectionChanged(table);
        CHECK(!tl->getButtonDelete()->IsEnabled());
        tl->OnGenericSelectionChanged(tl->getButtonEdit());              // other widgets: nothing
        CHECK(!tl->getButtonDelete()->IsEnabled());

        // a double click opens the ticket: its text, the comments are requested, the ticket counts as read
        table->SelectRow(1);
        CHECK(!tl->OnMessage(table, doubleClick()));
        CHECK(tl->getCurrentTicketId() == 12 && UN(tl->getTextDetails()->GetLocalText()) == "<comment_ticket_id 12 >\n\nI was charged twice.");
        // requesting the comments marks the ticket read and sends the ticket list round again: the table is built anew, nothing is selected, delete is off again
        CHECK(!tl->getButtonEdit()->IsEnabled() && !tl->getButtonDelete()->IsEnabled() && table->GetLastSelectedRow() == -1);       // closed: no comments any more
        CHECK(w_described(f.w, "Comments:12"));
        CHECK(cell(table, 1, 0) == "12");
        // another message, another widget, an empty selection: not handled
        CHECK(tl->OnMessage(table, keyUp(UIMessage::Enter)));
        CHECK(tl->OnMessage(tl->getButtonEdit(), doubleClick()));
        table->SelectRow(-1);
        CHECK(tl->OnMessage(table, doubleClick()));

        // the comments of the server are added behind the ticket text
        std::vector<NetCsComment> comments;
        NetCsComment c;
        c.ticketId = 12; c.commentId = 5; c.fromCsr = 1; c.comment = std::u16string(W("We refunded you.")); c.commentorName = "CSR Bob";
        comments.push_back(c);
        setComments(comments);
        CHECK(UN(tl->getTextDetails()->GetLocalText()) == "<comment_ticket_id 12 >\n\nI was charged twice.\n\n<comment_id 5 >\n<comment_from 0 CSR Bob>\nWe refunded you.");

        // the open ticket can be edited; its table is rebuilt when the list changes and the ticket is still there
        table->SelectRow(0);
        CHECK(!tl->OnMessage(table, doubleClick()));
        CHECK(tl->getCurrentTicketId() == 11 && tl->getButtonEdit()->IsEnabled());
        tickets[0].read = 1;
        setTickets(tickets);
        CHECK(tl->getCurrentTicketId() == 11 && tl->getButtonEdit()->IsEnabled() && cell(table, 0, 0) == "11");
        tl->OnButtonPressed(tl->getButtonEdit());
        CHECK(SwgCuiService::TicketList::AddComment::getTicketId() == 11);
        // the ticket disappears: the page starts over
        tickets.erase(tickets.begin());
        setTickets(tickets);
        CHECK(tl->getCurrentTicketId() == 0 && !tl->getButtonEdit()->IsEnabled() && table->GetRowCount() == 1 && UN(tl->getTextDetails()->GetLocalText()) == usage);
        // no tickets at all: "ticket_none"
        setTickets(std::vector<NetCsTicket>());
        CHECK(table->GetRowCount() == 0 && UN(tl->getTextDetails()->GetLocalText()) == localized(CS::ticket_none()) + "\n\n" + localized(CS::ticket_usage()));

        // cancelling a ticket asks first
        tickets.clear();
        tickets.push_back(ticket(21, 1, 2, "Luke", "again", true, false));
        tickets.push_back(ticket(22, 1, 2, "Luke", "more", true, false));
        setTickets(tickets);
        f.w.host.yesNoBox = new FakeBox;
        table->SelectRow(1);
        tl->OnButtonPressed(tl->getButtonDelete());
        CHECK(tl->getSelectedTicketRow() == 1 && f.w.host.yesNoBoxes.size() == 1 && f.w.host.yesNoBoxes[0] == "<ticket_delete_confirmation 22 >");
        f.w.host.yesNoBox->OnButtonPressed(f.w.host.yesNoBox->no);            // "No": nothing is cancelled
        CHECK(!w_described(f.w, "Cancel:22"));
        FakeBox *const second = new FakeBox;
        f.w.host.yesNoBox = second;
        tl->OnButtonPressed(tl->getButtonDelete());
        second->OnButtonPressed(second->yes);
        CHECK(w_described(f.w, "Cancel:22"));
        // nothing selected: no question
        table->SelectRow(-1);
        const size_t asked = f.w.host.yesNoBoxes.size();
        tl->OnButtonPressed(tl->getButtonDelete());
        CHECK(f.w.host.yesNoBoxes.size() == asked && tl->getSelectedTicketRow() == -1);
    }
}

#include "w9_19_service_unit_test_part3.inc"
#include "w9_19_service_unit_test_part4.inc"
