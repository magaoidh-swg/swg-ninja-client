// w9_19_service_unit_test_part4.inc -- the ticket submission window with its pages, the registrations and the entry of the second half (included by the part 2 file).

namespace
{
    const char *const kSubmissionDoc =
        "<Page Name='top' Size='800,600'><Page Name='ts' Size='500,400'><Data Name='CodeData'/>"
        "<Page Name='pageInstructions'><Data Name='CodeData'/><Button Name='buttonBug'/><Button Name='buttonTicket'/></Page>"
        "<Page Name='pageSubmitTicket'><Data Name='CodeData'/><Button Name='buttonSubmit'/><DataSource Name='topicData'/><DataSource Name='subtopicData'/><ComboBox Name='comboTopic' Size='200,20' DataSource='topicData'/><ComboBox Name='comboSubtopic' Size='200,20' DataSource='subtopicData'/>"
        "<Text Name='textboxComments'/></Page>"
        "<Button Name='buttonBug'/><Button Name='buttonHarassment'/><Button Name='buttonDone'/><TabbedPane Name='tabs' Size='400,30' DataSource='tabData'/><DataSource Name='tabData'/></Page></Page>";

    struct SubmissionFixture
    {
        World w;
        UIPage *p;
        SwgCuiTicketSubmission *s;
        SubmissionFixture()
        {
            p = page(kSubmissionDoc, "ts");
            addTabs(p, 2);
            s = p ? new SwgCuiTicketSubmission(*p) : nullptr;
            if (s)
                s->fetch();
        }
        ~SubmissionFixture()
        {
            if (s)
                closeWindow(s);
        }
    };

    std::string itemName(UIComboBox *combo, int index)
    {
        UINarrowString name;
        // the entries carry the category id as their name; the selected entry's name is what the window reads
        const long saved = combo->GetSelectedIndex();
        combo->SetSelectedIndex(index, true);
        combo->GetSelectedIndexName(name);
        combo->SetSelectedIndex(saved, true);
        return name;
    }

    void testTicketSubmissionWindow()
    {
        std::printf("-- SwgCuiTicketSubmission, Instructions\n");
        SubmissionFixture f;
        if (!f.s)
            return;
        CHECK(f.s->isCloseable() && f.s->isCloseDeactivates());
        CHECK(f.s->getInstructions() && f.s->getNewTicket() && f.s->getPageMediator(0) == f.s->getInstructions() && f.s->getPageMediator(1) == f.s->getNewTicket() && f.s->getPageMediator(2) == nullptr);
        CHECK(f.s->getTabs()->GetActiveTab() == 0);
        f.s->activate();
        CHECK(f.s->getInstructions()->isActive() && !f.s->getNewTicket()->isActive());
        // the buttons of the instructions: bug report, and the ticket button goes to the second tab
        f.s->getInstructions()->OnButtonPressed(f.s->getInstructions()->getButtonBug());
        CHECK(f.w.host.actions.size() == 1 && f.w.host.actions[0] == "bugReport");
        f.s->getInstructions()->OnButtonPressed(f.s->getInstructions()->getButtonTicket());
        CHECK(f.s->getTabs()->GetActiveTab() == 1 && f.s->getNewTicket()->isActive() && !f.s->getInstructions()->isActive());
        f.s->showSubmitTicket();
        CHECK(f.s->getTabs()->GetActiveTab() == 1);
        f.s->getTabs()->SetActiveTab(0);
        f.s->OnTabbedPaneChanged(f.s->getTabs());
        CHECK(f.s->getInstructions()->isActive() && !f.s->getNewTicket()->isActive());
        f.s->OnTabbedPaneChanged(f.s->getButtonDone());                      // another widget: nothing
        f.s->getInstructions()->update(0.1f);

        // the window's own buttons
        f.w.host.actions.clear();
        f.s->OnButtonPressed(f.s->getButtonBug());
        CHECK(f.w.host.actions.size() == 1 && f.w.host.actions[0] == "bugReport");
        f.s->OnButtonPressed(f.s->getButtonHarassment());
        CHECK(f.w.host.infoBoxes.size() == 1 && f.w.host.infoBoxes[0] == localized(CS::server_no_connection()));
        setCategories(std::vector<CustomerServiceCategory>(1, category("Bug", 1)));
        setTickets(std::vector<NetCsTicket>(1, ticket(5, 1, 1, "Luke", "x", true, false)));
        f.s->OnButtonPressed(f.s->getButtonHarassment());
        CHECK(f.w.host.infoBoxes.size() == 2 && f.w.host.infoBoxes[1] == localized(CS::harassment_ticket_limit()));
        setTickets(std::vector<NetCsTicket>());
        f.s->OnButtonPressed(f.s->getButtonHarassment());
        CHECK(f.w.host.actions.size() == 2 && f.w.host.actions[1] == "harassmentMessage");
        f.s->OnButtonPressed(f.s->getButtonDone());
        CHECK(!f.s->isActive() && !f.s->getInstructions()->isActive() && !f.s->getNewTicket()->isActive());
    }

    void testNewTicket()
    {
        std::printf("-- SwgCuiTicketSubmission::NewTicket\n");
        SubmissionFixture f;
        if (!f.s)
            return;
        typedef SwgCuiTicketSubmission::NewTicket NT;
        NT *const nt = f.s->getNewTicket();
        UIComboBox *const topic = nt->getComboTopic();
        UIComboBox *const sub = nt->getComboSubtopic();
        CHECK(topic->GetItemCount() == 0 && sub->GetItemCount() == 0 && topic->GetSelectedIndex() == -1 && nt->isUpdating());
        CHECK(NT::getHarassmentCategoryRequested());

        // without categories the page waits for the server: one entry, everything disabled
        f.s->activate();
        f.s->showSubmitTicket();
        CHECK(nt->isActive() && topic->GetItemCount() == 1 && !nt->areCategoriesEnabled());
        CHECK(!topic->IsEnabled() && !sub->IsEnabled() && !nt->getTextComments()->IsEnabled() && sub->GetItemCount() == 0);

        // the categories arrive; the manager sorts them and their sub categories by name, so the positions are looked up
        CustomerServiceCategory bug(W("Bug"), 1, false, true);
        bug.m_subCategories.push_back(CustomerServiceCategory(W("UI"), 2, false, true));
        bug.m_subCategories.push_back(CustomerServiceCategory(W("Crash"), 3, false, true));
        std::vector<CustomerServiceCategory> categories;
        CustomerServiceCategory community(W(localized(CS::category_community_standard()).c_str()), 7, false, true);
        community.m_subCategories.push_back(CustomerServiceCategory(W("Harassment"), 9, false, true));
        categories.push_back(community);
        categories.push_back(bug);
        setCategories(categories);
        CHECK(topic->GetItemCount() == 2 && nt->areCategoriesEnabled() && topic->IsEnabled() && sub->IsEnabled() && nt->getTextComments()->IsEnabled());
        const int bugAt = itemName(topic, 0) == "1" ? 0 : 1;
        const int communityAt = 1 - bugAt;
        CHECK(itemName(topic, bugAt) == "1" && itemName(topic, communityAt) == "7");
        CHECK(topic->GetSelectedIndex() == 0 && sub->GetItemCount() >= 1);            // the first topic is selected and its sub topics are listed
        CHECK(NT::isCommunityStandardCategory(7) && !NT::isCommunityStandardCategory(1) && !NT::isCommunityStandardCategory(99));
        nt->OnGenericSelectionChanged(sub);                                  // other widgets: nothing

        // the community standard topic: the harassment message is shown and a ticket cannot be submitted
        f.w.host.actions.clear();
        topic->SetSelectedIndex(communityAt, true);                         // the combo box tells its callbacks (the window reacts at once)
        CHECK(sub->GetItemCount() == 1 && itemName(sub, 0) == "9");
        CHECK(f.w.host.actions.size() == 1 && f.w.host.actions[0] == "harassmentMessageFromKBSearch" && !NT::getHarassmentCategoryRequested());
        // the bug topic: its sub topics (sorted: Crash before UI), a ticket may be submitted again
        topic->SetSelectedIndex(bugAt, true);
        CHECK(NT::getHarassmentCategoryRequested() && f.w.host.actions.size() == 1);
        CHECK(sub->GetItemCount() == 2 && itemName(sub, 0) == "3" && itemName(sub, 1) == "2" && sub->GetSelectedIndex() == 0);

        // submit: needs text, a player, a free ticket
        sub->SetSelectedIndex(1, true);
        nt->OnButtonPressed(nt->getButtonSubmit());
        CHECK(f.w.csm.described.empty());                                    // no text yet
        nt->getTextComments()->SetLocalText(W("  it crashes  "));
        f.w.host.playerKnown = false;
        nt->OnButtonPressed(nt->getButtonSubmit());
        CHECK(f.w.csm.described.empty());
        f.w.host.playerKnown = true;
        nt->OnButtonPressed(nt->getButtonSubmit());
        CHECK(f.w.csm.described.size() == 1 && f.w.csm.described[0] == "Create:Test Player,1,2,it crashes,");
        CHECK(f.w.host.chat.size() == 1 && f.w.host.chat[0] == localized(CS::create_ticket_submitted()));
        CHECK(nt->getSecondsToNextTicket() == 60.0f && nt->getTextComments()->GetLocalText().empty());
        // the submit button is off for a minute (the page updates every frame)
        nt->update(1.0f);
        CHECK(nt->getSecondsToNextTicket() == 59.0f && !nt->getButtonSubmit()->IsEnabled());
        nt->update(70.0f);
        CHECK(nt->getSecondsToNextTicket() < 0.0f && nt->getButtonSubmit()->IsEnabled());
        nt->update(1.0f);
        CHECK(nt->getSecondsToNextTicket() < 0.0f);                          // no more counting once it is over
        // the ticket exists now: the page shows the limit
        setTickets(std::vector<NetCsTicket>(1, ticket(31, 1, 3, "Luke", "it crashes", false, false)));
        CHECK(topic->GetItemCount() == 1 && !nt->areCategoriesEnabled() && UN(nt->getTextComments()->GetLocalText()) == localized(CS::ticket_limit_message()) && !topic->IsEnabled());
        nt->update(0.1f);
        CHECK(!nt->getButtonSubmit()->IsEnabled());
        nt->getTextComments()->SetLocalText(W("another one"));
        nt->OnButtonPressed(nt->getButtonSubmit());
        CHECK(f.w.csm.described.size() == 1);                                // the limit stops the request even if the button is pressed
        // the ticket is gone again: the topics are filled again
        setTickets(std::vector<NetCsTicket>());
        CHECK(topic->GetItemCount() == 2 && nt->areCategoriesEnabled());

        // the harassment topic switches the submit button off
        topic->SetSelectedIndex(communityAt, true);                         // the combo box tells its callbacks (the window reacts at once)
        CHECK(!NT::getHarassmentCategoryRequested());
        nt->update(0.1f);
        CHECK(!nt->getButtonSubmit()->IsEnabled());
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the registrations
    void testRegistrations()
    {
        std::printf("-- SwgCuiServiceSetup::installMediators\n");
        CuiMediatorFactory::install();
        SwgCuiServiceSetup::installMediators();
        SwgCuiServiceSetup::installMediators();                              // an existing name keeps its constructor
        struct Row { const char *name; const char *path; const std::type_info *type; };
        const Row rows[] = { { "WS_Holocron", "/pda.help", &typeid(SwgCuiHolocron) },
                             { "WS_TicketListAddComment", "/PDA.Service.edit", &typeid(SwgCuiService::TicketList::AddComment) },
                             { "WS_HarassmentReport", "/pda.Service.harassment", &typeid(SwgCuiHarassmentReport) } };
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
        {
            CuiMediatorFactory::ConstructorBase *const c = CuiMediatorFactory::findConstructor(rows[i].name);
            CHECK(c != nullptr);
            if (c)
                CHECK(c->getPath() == rows[i].path && c->isDuplicateOnly() && c->getTypeId() == *rows[i].type);
        }
        CHECK(std::string(SwgCuiServiceSetup::MediatorNames::Holocron) == "WS_Holocron" && std::string(SwgCuiServiceSetup::MediatorNames::HarassmentReport) == "WS_HarassmentReport" &&
              std::string(SwgCuiServiceSetup::MediatorNames::TicketListAddComment) == "WS_TicketListAddComment");
        CuiMediatorFactory::remove();
    }

    void runPart2()
    {
        testHarassmentCategory();
        testHarassmentReport();
        testHarassmentMessage();
        testServiceWindow();
        testServiceCreate();
        testTicketList();
        testKnownIssues();
        testHowToSearchHarassment();
        testKnowledgeBasePage();
        testTitleWithoutPrefix();
        testAddComment();
        testTicketSubmissionWindow();
        testNewTicket();
        testRegistrations();
    }
}
