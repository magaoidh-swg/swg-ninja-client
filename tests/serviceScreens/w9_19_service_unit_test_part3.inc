// w9_19_service_unit_test_part3.inc -- the pages' network answers: known issues, how to search, the knowledge base page, the comment window (included by the part 2 file).

namespace
{
    void deliverArticle(int result, const char *text)
    {
        CsTest::deliver(CuiCSManagerListener::getReceiver(), GetArticleResponseMessage(result, std::u16string(W(text))));
    }
    void deliverSearch(int result, const std::vector<NetCsSearchResult> &results)
    {
        CsTest::deliver(CuiCSManagerListener::getReceiver(), SearchKnowledgeBaseResponseMessage(result, results));
    }
    NetCsSearchResult searchResult(const char *title, const char *id, unsigned short percent)
    {
        NetCsSearchResult r;
        r.title = std::u16string(W(title));
        r.id = id;
        r.matchPercent = percent;
        return r;
    }

    void testKnownIssues()
    {
        std::printf("-- SwgCuiService::KnownIssues\n");
        ServiceFixture f;
        if (!f.s)
            return;
        SwgCuiService::KnownIssues *const ki = f.s->getKnownIssues();
        CHECK(ki->getTextListBox()->GetLocalText().empty());
        CustomerServiceManager::requestConnectionResponse(true);
        f.s->activate();
        f.s->showKnownIssues();
        CHECK(ki->isActive());
        // the article named by the configuration (default 11092) is asked for, in English, reliably
        CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].name == "GetArticleMessage" && f.w.host.sent[0].a == "11092" && f.w.host.sent[0].b == "en" && f.w.host.sent[0].reliable);
        CHECK(UN(ki->getTextListBox()->GetLocalText()) == localized(CS::know_article_retrieve()));
        // the answer replaces the text; a failure shows the error text
        deliverArticle(0, "Known issue: the moon is cheese.");
        CHECK(UN(ki->getTextListBox()->GetLocalText()) == "Known issue: the moon is cheese.");
        deliverArticle(1, "ignored");
        CHECK(UN(ki->getTextListBox()->GetLocalText()) == localized(CS::know_article_response_error()));
        // the configuration key is read every time
        f.w.host.config["SwgClientUserInterface/SwgCuiService|knownIssuesArticle"] = "777";
        ki->requestArticle();
        CHECK(f.w.host.sent.size() == 2 && f.w.host.sent[1].a == "777");
        ki->update(0.1f);                                                    // CuiMediator::update only
    }

    void testHowToSearchHarassment()
    {
        std::printf("-- SwgCuiService::HowToSearch buttons\n");
        ServiceFixture f;
        if (!f.s)
            return;
        SwgCuiService::HowToSearch *const h = f.s->getHowToSearch();
        h->OnButtonPressed(h->getButtonBug());
        CHECK(f.w.host.actions.size() == 1 && f.w.host.actions[0] == "bugReport");
        h->OnButtonPressed(h->getButtonHarassment());
        CHECK(f.w.host.infoBoxes.size() == 1 && f.w.host.infoBoxes[0] == localized(CS::server_no_connection()));
        setCategories(std::vector<CustomerServiceCategory>(1, category("Bug", 1)));
        h->OnButtonPressed(h->getButtonHarassment());
        CHECK(f.w.host.actions.size() == 2 && f.w.host.actions[1] == "harassmentMessage");
        h->OnButtonPressed(nullptr);
        CHECK(f.w.host.actions.size() == 2);
    }

    void testKnowledgeBasePage()
    {
        std::printf("-- SwgCuiService::KnowledgeBase\n");
        ServiceFixture f;
        if (!f.s)
            return;
        SwgCuiService::KnowledgeBase *const kb = f.s->getKnowledgeBase();
        UITextbox *const num = kb->getTextBoxSearchNumber();
        UITextbox *const str = kb->getTextBoxSearchString();
        UITable *const table = kb->getTable();
        const std::string noArticleTitle = "<know_article_id 0 " + localized(CS::know_no_article_selected()) + ">";

        CHECK(num->GetLocalText().empty() && str->GetLocalText().empty() && kb->getTextArticleSummary()->GetLocalText().empty());
        CHECK(UN(kb->getTextArticleTitle()->GetLocalText()) == noArticleTitle && !kb->getButtonDidNotHelp()->IsEnabled() && kb->getDisablePanel()->IsVisible());

        // a search by article number: asks the server, locks the inputs, remembers the number
        f.w.host.now = 1000;
        num->SetLocalText(W("12345"));
        kb->OnButtonPressed(kb->getButtonSearchNumber());
        CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].name == "GetArticleMessage" && f.w.host.sent[0].a == "12345" && f.w.host.sent[0].b == "en" && f.w.host.sent[0].reliable);
        CHECK(kb->getLastQuery() == W("12345") && kb->getLastSearchSeconds() == 1000 && !kb->getDisablePanel()->IsVisible());
        CHECK(!num->IsEnabled() && !str->IsEnabled() && !kb->getButtonSearchNumber()->IsEnabled() && !kb->getButtonSearchString()->IsEnabled());
        CHECK(UN(kb->getTextArticleSummary()->GetLocalText()) == localized(CS::know_article_retrieve()));
        kb->OnButtonPressed(kb->getButtonSearchNumber());                    // within the ten seconds: nothing
        CHECK(f.w.host.sent.size() == 1);
        // the answer: the text, the title with the number, the "did not help" button, the inputs back
        deliverArticle(0, "How to loot a corpse.");
        CHECK(UN(kb->getTextArticleSummary()->GetLocalText()) == "How to loot a corpse." && UN(kb->getTextArticleTitle()->GetLocalText()) == "<know_article_id 0 12345>");
        CHECK(kb->getButtonDidNotHelp()->IsEnabled() && num->IsEnabled() && str->IsEnabled() && kb->getButtonSearchNumber()->IsEnabled() && kb->getLastSearchSeconds() == 0 && kb->getLastArticleSeconds() == 0);

        // a search by words
        f.w.host.now = 2000;
        str->SetLocalText(W("force"));
        kb->OnButtonPressed(kb->getButtonSearchString());
        CHECK(f.w.host.sent.size() == 2 && f.w.host.sent[1].name == "SearchKnowledgeBaseMessage" && f.w.host.sent[1].a == "force" && f.w.host.sent[1].b == "en");
        CHECK(UN(kb->getTextArticleSummary()->GetLocalText()) == localized(CS::know_article_search()) && kb->getLastQuery() == W("force"));
        CHECK(UN(kb->getTextArticleTitle()->GetLocalText()) == noArticleTitle && !kb->getButtonDidNotHelp()->IsEnabled());
        std::vector<NetCsSearchResult> results;
        results.push_back(searchResult("Star Wars Galaxies: Using the Force", "1001", 90));
        results.push_back(searchResult("Combat", "1002", 40));
        deliverSearch(0, results);
        CHECK(table->GetRowCount() == 2 && kb->getResults().size() == 2);
        CHECK(cell(table, 0, 0) == "1001" && cell(table, 0, 1) == "1" && cell(table, 0, 2) == "Using the Force");              // the title loses its "Star Wars Galaxies: "
        CHECK(cell(table, 1, 0) == "1002" && cell(table, 1, 1) == "2" && cell(table, 1, 2) == "Combat");
        CHECK(table->GetLastSelectedRow() == 0 && kb->getTextArticleSummary()->GetLocalText().empty() && str->IsEnabled());

        // a double click on a result asks for the article (not more often than every two seconds)
        f.w.host.now = 3000;
        table->SelectRow(1);
        CHECK(!kb->OnMessage(table, doubleClick()));
        CHECK(f.w.host.sent.size() == 3 && f.w.host.sent[2].name == "GetArticleMessage" && f.w.host.sent[2].a == "1002" && kb->getLastQuery() == W("1002"));
        CHECK(kb->getLastArticleSeconds() == 3000 && UN(kb->getTextArticleSummary()->GetLocalText()) == localized(CS::know_article_retrieve()));
        CHECK(UN(kb->getTextArticleTitle()->GetLocalText()) == noArticleTitle && !kb->getButtonDidNotHelp()->IsEnabled());
        f.w.host.now = 3001;
        CHECK(kb->OnMessage(table, doubleClick()) && f.w.host.sent.size() == 3);                // 1 >= now - last: ignored
        // the answer of the selected result: the title in white, the text behind it
        deliverArticle(0, "Fighting tips.");
        const Unicode::String expected = ClientTextManager::getColorCode(PackedRgb::solidWhite) + W("Combat") + ClientTextManager::getResetTagCode() + W("\n\n") + W("Fighting tips.");
        CHECK(kb->getTextArticleSummary()->GetLocalText() == expected);
        CHECK(UN(kb->getTextArticleTitle()->GetLocalText()) == "<know_article_id 0 1002>" && kb->getButtonDidNotHelp()->IsEnabled());
        // an error answer
        f.w.host.now = 4000;
        kb->OnMessage(table, doubleClick());
        deliverArticle(3, "ignored");
        CHECK(UN(kb->getTextArticleSummary()->GetLocalText()) == localized(CS::know_article_response_error()) && num->IsEnabled());

        // the other double click rules: another widget, another message, nothing selected
        f.w.host.now = 6000;
        CHECK(kb->OnMessage(kb->getButtonDidNotHelp(), doubleClick()) && kb->OnMessage(table, keyUp(UIMessage::Escape)));
        table->SelectRow(-1);
        const size_t sentBefore = f.w.host.sent.size();
        CHECK(kb->OnMessage(table, doubleClick()) && f.w.host.sent.size() == sentBefore);

        // empty and failed searches
        f.w.host.now = 7000;
        str->SetLocalText(W("zzz"));
        kb->OnButtonPressed(kb->getButtonSearchString());
        deliverSearch(0, std::vector<NetCsSearchResult>());
        CHECK(UN(kb->getTextArticleSummary()->GetLocalText()) == localized(CS::know_article_no_matches()) && kb->getResults().empty());
        f.w.host.now = 8000;
        kb->OnButtonPressed(kb->getButtonSearchString());
        deliverSearch(5, results);
        CHECK(UN(kb->getTextArticleSummary()->GetLocalText()) == localized(CS::know_article_response_error()) && table->GetRowCount() == 0 && str->IsEnabled());

        // Enter in a box searches, other keys and widgets do not
        f.w.host.now = 9000;
        num->SetLocalText(W("42"));
        CHECK(!kb->OnMessage(num, keyDown(UIMessage::Enter)));
        CHECK(f.w.host.sent.back().name == "GetArticleMessage" && f.w.host.sent.back().a == "42");
        deliverArticle(0, "x");
        f.w.host.now = 10000;
        str->SetLocalText(W("jedi"));
        CHECK(!kb->OnMessage(str, keyDown(UIMessage::Enter)));
        CHECK(f.w.host.sent.back().name == "SearchKnowledgeBaseMessage" && f.w.host.sent.back().a == "jedi");
        deliverSearch(0, std::vector<NetCsSearchResult>());
        CHECK(kb->OnMessage(kb->getButtonSearchString(), keyDown(UIMessage::Enter)));            // Enter anywhere else: not handled

        // "did not help" opens the ticket submission
        f.w.host.actions.clear();
        kb->OnButtonPressed(kb->getButtonDidNotHelp());
        CHECK(f.w.host.actions.size() == 1 && f.w.host.actions[0] == "ticketSubmission");

        // activating the page searches for what is typed (the string first)
        f.w.host.now = 20000;
        str->SetLocalText(W("again"));
        num->SetLocalText(W("7"));
        const size_t n = f.w.host.sent.size();
        f.s->activate();
        f.s->showKnowledgeBase();
        CHECK(f.w.host.sent.size() == n + 1 && f.w.host.sent.back().name == "SearchKnowledgeBaseMessage" && f.w.host.sent.back().a == "again");
        kb->update(0.1f);
    }

    void testTitleWithoutPrefix()
    {
        std::printf("-- SwgCuiService::KnowledgeBase::titleWithoutPrefix\n");
        typedef SwgCuiService::KnowledgeBase KBP;
        CHECK(KBP::titleWithoutPrefix(W("Star Wars Galaxies: Combat")) == W("Combat"));
        CHECK(KBP::titleWithoutPrefix(W("Combat")) == W("Combat"));
        CHECK(KBP::titleWithoutPrefix(W("Star Wars Galaxies: ")).empty());
        CHECK(KBP::titleWithoutPrefix(W("Star Wars Galaxies:")) == W("Star Wars Galaxies:"));
        CHECK(KBP::titleWithoutPrefix(Unicode::String()).empty());
        // the prefix anywhere removes that many characters from the front (the function uses find, not a prefix test): "My Star Wars Galaxies: x" has 24 characters, 20 go
        CHECK(KBP::titleWithoutPrefix(W("My Star Wars Galaxies: x")) == W("s: x"));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the comment window
    const char *const kCommentDoc =
        "<Page Name='top' Size='800,600'><Page Name='ac' Size='400,300'><Data Name='CodeData'/><Button Name='buttonAdd'/><Button Name='buttonCancel'/>"
        "<Text Name='textboxComments'/><Text Name='textTicketNumber'/></Page></Page>";

    void testAddComment()
    {
        std::printf("-- SwgCuiService::TicketList::AddComment\n");
        World w;
        UIPage *p = page(kCommentDoc, "ac");
        if (!p)
            return;
        SwgCuiService::TicketList::AddComment *c = new SwgCuiService::TicketList::AddComment(*p);
        c->fetch();
        typedef SwgCuiService::TicketList::AddComment AC;
        CHECK(c->isCloseable() && c->isCloseDeactivates());
        AC::setTicketId(11);
        c->activate();
        CHECK(UN(c->getTextTicketNumber()->GetLocalText()) == "11");

        // no text: nothing happens
        c->OnButtonPressed(c->getButtonAdd());
        CHECK(c->isActive() && w.csm.described.empty() && w.host.chat.empty());

        // an open ticket: the comment goes out as it was typed, the chat says so, the window goes
        setTickets(std::vector<NetCsTicket>(1, ticket(11, 1, 1, "Luke", "x", true, false)));
        c->getTextComments()->SetLocalText(W("  hi there "));
        c->OnButtonPressed(c->getButtonAdd());
        CHECK(w.csm.described.size() == 1 && w.csm.described[0] == "Append:11,Test Player,  hi there ");
        CHECK(w.host.chat.size() == 1 && w.host.chat[0] == "<comment_add_submitted 11 >");
        CHECK(c->getTextComments()->GetLocalText().empty() && AC::getTicketId() == 0 && !c->isActive());

        // a closed ticket cannot take a comment
        setTickets(std::vector<NetCsTicket>(1, ticket(11, 1, 1, "Luke", "x", true, true)));
        AC::setTicketId(11);
        c->activate();
        c->getTextComments()->SetLocalText(W("late"));
        c->OnButtonPressed(c->getButtonAdd());
        CHECK(w.csm.described.size() == 1 && w.host.chat.size() == 2 && w.host.chat[1] == "<comment_add_fail_closed 11 >" && !c->isActive());

        // a ticket the list does not have: no chat line, the window still goes
        setTickets(std::vector<NetCsTicket>());
        AC::setTicketId(11);
        c->activate();
        c->getTextComments()->SetLocalText(W("nobody home"));
        w.host.playerKnown = false;
        c->OnButtonPressed(c->getButtonAdd());
        CHECK(w.csm.described.size() == 1 && w.host.chat.size() == 2 && !c->isActive() && AC::getTicketId() == 0);
        w.host.playerKnown = true;

        // cancel
        AC::setTicketId(13);
        c->activate();
        c->getTextComments()->SetLocalText(W("never mind"));
        c->OnButtonPressed(c->getButtonCancel());
        CHECK(!c->isActive() && AC::getTicketId() == 0 && c->getTextComments()->GetLocalText().empty());

        // the list changes under the window: an open ticket changes nothing, a closed one shows a box whose Ok / Yes cancels the window
        w.host.box = new FakeBox;
        AC::setTicketId(14);
        c->activate();
        setTickets(std::vector<NetCsTicket>(1, ticket(14, 1, 1, "Luke", "x", true, false)));
        CHECK(w.host.infoBoxes.empty() && c->isActive());
        setTickets(std::vector<NetCsTicket>(1, ticket(14, 1, 1, "Luke", "x", true, true)));
        CHECK(w.host.infoBoxes.size() == 1 && w.host.infoBoxes[0] == localized(CS::ticket_closed()));
        w.host.box->OnButtonPressed(w.host.box->no);                        // No: the window stays
        CHECK(c->isActive() && AC::getTicketId() == 14);
        FakeBox *second = new FakeBox;
        w.host.box = second;
        setTickets(std::vector<NetCsTicket>());                             // the ticket is gone: the "pending closed" text
        CHECK(w.host.infoBoxes.size() == 2 && w.host.infoBoxes[1] == localized(CS::ticket_pending_closed()));
        second->OnButtonPressed(second->ok);
        CHECK(!c->isActive() && AC::getTicketId() == 0);
        // without a ticket the list changes do not concern the window
        setTickets(std::vector<NetCsTicket>(1, ticket(14, 1, 1, "Luke", "x", true, true)));
        CHECK(w.host.infoBoxes.size() == 2);
        closeWindow(c);
    }
}
