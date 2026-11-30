// SwgCuiService.h -- the service window ("Help"): a tabbed window with the pages "how to search", "knowledge base", "known issues" and "tickets", the bug report and harassment
// buttons and a Done button; the pages are CuiMediators of their own (SwgCuiService::HowToSearch, KnowledgeBase, KnownIssues, TicketList) that are activated as the tabs change.
// TicketList::AddComment is the small window that appends a comment to a ticket.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUISERVICE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUISERVICE_H

#include "CommerceTypes.h"
#include "CuiMediator.h"
#include "CuiMessageBox.h"
#include "CuiCSManagerListener.h"
#include "CustomerServiceManager.h"
#include "UIEventCallback.h"

#include <string>
#include <utility>
#include <vector>

namespace MessageDispatch { class Callback; }
class UIButton;
class UIPage;
class UITabbedPane;
class UIText;
class UITextbox;
class UITable;
class UIWidget;

class SwgCuiService : public CuiMediator, public UIEventCallback
{
public:
    class TicketList;
    class KnownIssues;
    class KnowledgeBase;
    class HowToSearch;

    explicit SwgCuiService(UIPage &page);

    // a copy of the page "/PDA.Service.articleSearch" below `root`, made the top window of the root, and the service window on it; null without the page
    static SwgCuiService *create(UIPage &root);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);                                    // slot 22: the page of the active tab is activated, the others deactivated

    void showKnowledgeBase();                                                               // tab 1
    void showKnownIssues();                                                                 // tab 2

    // state read-outs (tests)
    CuiMediator *getPageMediator(int tab) const { return tab >= 0 && tab < 4 ? m_pages[tab] : nullptr; }
    HowToSearch *getHowToSearch() const { return m_howToSearch; }
    KnowledgeBase *getKnowledgeBase() const { return m_knowledgeBase; }
    KnownIssues *getKnownIssues() const { return m_knownIssues; }
    TicketList *getTicketList() const { return m_ticketList; }
    UITabbedPane *getTabs() const { return m_tabs; }
    UIButton *getButtonBug() const { return m_buttonBug; }
    UIButton *getButtonHarassment() const { return m_buttonHarassment; }
    UIButton *getButtonDone() const { return m_buttonDone; }

protected:
    virtual ~SwgCuiService();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiService();
    SwgCuiService(const SwgCuiService &);
    SwgCuiService &operator=(const SwgCuiService &);

    CuiMediator *m_pages[4];                                                                // +0x88 the pages by tab: how to search, knowledge base, known issues, tickets
    UIButton *m_buttonBug;                                                                  // +0x98 "buttonBug"
    UIButton *m_buttonHarassment;                                                           // +0x9c "buttonHarassment"
    UIButton *m_buttonDone;                                                                 // +0xa0 "buttonDone"
    HowToSearch *m_howToSearch;                                                             // +0xa4 "pageHowToSearch"
    KnowledgeBase *m_knowledgeBase;                                                         // +0xa8 "pageKnow"
    KnownIssues *m_knownIssues;                                                             // +0xac "pageKnownIssues"
    TicketList *m_ticketList;                                                               // +0xb0 "pageTickets"
    UITabbedPane *m_tabs;                                                                   // +0xb4 "tabs"
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the page with the list of the player's tickets and the text of the selected ticket
class SwgCuiService::TicketList : public CuiMediator, public UIEventCallback
{
public:
    // the small window that appends a comment to the ticket that was chosen with setTicketId
    class AddComment : public CuiMediator, public UIEventCallback
    {
    public:
        explicit AddComment(UIPage &page);

        virtual void OnButtonPressed(UIWidget *context);

        static void setTicketId(unsigned int ticketId);
        static unsigned int getTicketId();
        // the ticket list changed: a ticket that is closed (or gone) ends the comment window with a message box
        void onTicketsResponse(const CustomerServiceManager::Messages::RequestTicketsResponse::Response &success);
        void onTicketClosedBoxClosed(const CuiMessageBox &box);                              // the box was answered with Ok / Yes: the window is cancelled

        UIText *getTextComments() const { return m_textComments; }
        UIText *getTextTicketNumber() const { return m_textTicketNumber; }
        UIWidget *getButtonAdd() const;
        UIWidget *getButtonCancel() const;

    protected:
        virtual ~AddComment();
        virtual void performActivate();

    private:
        AddComment();
        AddComment(const AddComment &);
        AddComment &operator=(const AddComment &);

        MessageDispatch::Callback *m_callback;                                              // +0x88
        UIButton *m_buttonAdd;                                                              // +0x8c "buttonAdd"
        UIButton *m_buttonCancel;                                                           // +0x90 "buttonCancel"
        UIText *m_textComments;                                                             // +0x94 "textboxComments"
        UIText *m_textTicketNumber;                                                         // +0x98 "textTicketNumber"
    };

    TicketList(UIPage &page, SwgCuiService *service);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);                        // slot 0: double click on a ticket
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    void onTicketsResponse(const CustomerServiceManager::Messages::RequestTicketsResponse::Response &success);              // thunk -> fillTable
    void onCommentsResponse(const CustomerServiceManager::Messages::RequestTicketCommentsResponse::Response &success);
    void onDeleteConfirmed(const CuiMessageBox &box);

    void fillTable();
    void showDefaultDetails();

    // state read-outs (tests)
    UITable *getTable() const { return m_table; }
    UIText *getTextDetails() const { return m_textDetails; }
    UIWidget *getButtonDelete() const;
    UIWidget *getButtonEdit() const;
    unsigned int getCurrentTicketId() const { return m_currentTicketId; }
    int getSelectedTicketRow() const { return m_selectedRow; }
    const Unicode::String &getDetails() const { return m_details; }

protected:
    virtual ~TicketList();
    virtual void performActivate();

private:
    TicketList();
    TicketList(const TicketList &);
    TicketList &operator=(const TicketList &);

    MessageDispatch::Callback *m_callback;                                                  // +0x88
    SwgCuiService *m_service;                                                               // +0x8c
    UIButton *m_buttonDelete;                                                               // +0x90 "buttonDelete"
    UIButton *m_buttonEdit;                                                                 // +0x94 "buttonEdit"
    UITable *m_table;                                                                       // +0x98 "table"
    UIText *m_textDetails;                                                                  // +0x9c "textDetails"
    int m_selectedRow;                                                                      // +0xa0 the row of the ticket that is to be cancelled (-1: none)
    unsigned int m_currentTicketId;                                                         // +0xa4 the ticket whose text is shown (0: none)
    Unicode::String m_details;                                                              // +0xa8 the ticket's own text, the comments are added behind it
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the page with the article of the known issues
class SwgCuiService::KnownIssues : public CuiMediator, public UIEventCallback
{
public:
    KnownIssues(UIPage &page, SwgCuiService *service);

    virtual void update(float deltaTimeSecs);                                               // slot 4 (CuiMediator::update)

    // the answer to the article request; the text of the article, or the "no article" text
    void onArticleResponse(const CuiCSManagerListener::Messages::GetArticleResponse::Response &response);
    void requestArticle();                                                                  // asks for the article of the configuration key "knownIssuesArticle" (default 11092)

    UIText *getTextListBox() const { return m_listBoxText; }

protected:
    virtual ~KnownIssues();
    virtual void performActivate();

private:
    KnownIssues();
    KnownIssues(const KnownIssues &);
    KnownIssues &operator=(const KnownIssues &);

    MessageDispatch::Callback *m_callback;                                                  // +0x88
    SwgCuiService *m_service;                                                               // +0x8c
    UIText *m_listBoxText;                                                                  // +0x90 "listBoxText"
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the page for searching the knowledge base by article number or by words
class SwgCuiService::KnowledgeBase : public CuiMediator, public UIEventCallback
{
public:
    typedef CuiCSManagerListener::Messages::SearchKnowledgeBaseResponse::Response SearchResponse;
    typedef CuiCSManagerListener::Messages::GetArticleResponse::Response ArticleResponse;

    KnowledgeBase(UIPage &page, SwgCuiService *service);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);                        // slot 0: Enter in a search box, double click on a result
    virtual void OnButtonPressed(UIWidget *context);
    virtual void update(float deltaTimeSecs);                                               // slot 4 (CuiMediator::update)

    void onSearchResponse(const SearchResponse &response);
    void onArticleResponse(const ArticleResponse &response);

    void searchByArticleNumber();
    void searchByString();
    void disableInputs();
    void enableInputs();                                                                    // also forgets the time of the last search
    void resetArticle();                                                                    // no result selected, no article

    // an article title without the leading "Star Wars Galaxies: "
    static Unicode::String titleWithoutPrefix(const Unicode::String &title);

    static const unsigned int MinimumSecondsBetweenSearches;

    // state read-outs (tests)
    UITable *getTable() const { return m_tableArticle; }
    UIText *getTextArticleSummary() const { return m_textArticleSummary; }
    UIText *getTextArticleTitle() const { return m_textArticleTitle; }
    UITextbox *getTextBoxSearchString() const { return m_textBoxArticleSearchString; }
    UITextbox *getTextBoxSearchNumber() const { return m_textBoxArticleSearchNumber; }
    UIWidget *getButtonSearchNumber() const;
    UIWidget *getButtonSearchString() const;
    UIWidget *getButtonDidNotHelp() const;
    UIPage *getDisablePanel() const { return m_disablePanel; }
    const std::vector<NetCsSearchResult> &getResults() const { return m_results; }
    const Unicode::String &getLastQuery() const { return m_lastQuery; }
    long getLastSearchSeconds() const { return m_lastSearchSeconds; }
    long getLastArticleSeconds() const { return m_lastArticleSeconds; }

protected:
    virtual ~KnowledgeBase();
    virtual void performActivate();

private:
    KnowledgeBase();
    KnowledgeBase(const KnowledgeBase &);
    KnowledgeBase &operator=(const KnowledgeBase &);

    MessageDispatch::Callback *m_callback;                                                  // +0x88
    SwgCuiService *m_service;                                                               // +0x8c
    UIButton *m_buttonArticleSearchNumber;                                                  // +0x90
    UIButton *m_buttonArticleSearchString;                                                  // +0x94
    UIButton *m_buttonDidNotHelp;                                                           // +0x98 "buttonDidNotHelp"
    UITextbox *m_textBoxArticleSearchString;                                                // +0x9c
    UITextbox *m_textBoxArticleSearchNumber;                                                // +0xa0
    UITable *m_tableArticle;                                                                // +0xa4 "tableArticle"
    UIText *m_textArticleSummary;                                                           // +0xa8 "textArticleSummary"
    UIText *m_textArticleTitle;                                                             // +0xac "textArticleTitle"
    std::vector<NetCsSearchResult> m_results;                                               // +0xb0 (a pointer to a heap vector in the original)
    long m_lastSearchSeconds;                                                               // +0xb4 the time of the last search request (0: none)
    long m_lastArticleSeconds;                                                              // +0xb8 the time of the last article request by double click (0: none)
    Unicode::String m_lastQuery;                                                            // +0xbc the text of the last search / the id of the last article
    UIPage *m_disablePanel;                                                                 // +0xc8 "disablePanel"
    UIPage *m_textBoxComposite;                                                             // +0xcc "textBoxComposite"
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the first page: how to search, with buttons to the other pages
class SwgCuiService::HowToSearch : public CuiMediator, public UIEventCallback
{
public:
    HowToSearch(UIPage &page, SwgCuiService *service);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void update(float deltaTimeSecs);                                               // slot 4 (CuiMediator::update)

    UIButton *getButtonBug() const { return m_buttonBug; }
    UIButton *getButtonHarassment() const { return m_buttonHarassment; }
    UIButton *getButtonKnowledgeBase() const { return m_buttonKnowledgeBase; }
    UIButton *getButtonKnownIssues() const { return m_buttonKnownIssues; }

protected:
    virtual ~HowToSearch();

private:
    HowToSearch();
    HowToSearch(const HowToSearch &);
    HowToSearch &operator=(const HowToSearch &);

    MessageDispatch::Callback *m_callback;                                                  // +0x88 (no connection is made)
    SwgCuiService *m_service;                                                               // +0x8c
    UIButton *m_buttonBug;                                                                  // +0x90
    UIButton *m_buttonHarassment;                                                           // +0x94
    UIButton *m_buttonKnowledgeBase;                                                        // +0x98
    UIButton *m_buttonKnownIssues;                                                          // +0x9c
};

#endif
