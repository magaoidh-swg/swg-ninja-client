// SwgCuiTicketSubmission.h -- the ticket submission window: a tabbed window with the page of instructions and the page on which the player picks a topic and a sub topic,
// describes the trouble and submits a ticket (CustomerServiceManager::requestTicketCreation), plus the bug report / harassment buttons and a Done button.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUITICKETSUBMISSION_H
#define SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUITICKETSUBMISSION_H

#include "CustomerServiceManager.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <vector>

namespace MessageDispatch { class Callback; }
class UIButton;
class UIComboBox;
class UIPage;
class UITabbedPane;
class UIText;
class UIWidget;

class SwgCuiTicketSubmission : public CuiMediator, public UIEventCallback
{
public:
    class NewTicket;
    class Instructions;

    explicit SwgCuiTicketSubmission(UIPage &page);

    // a copy of the page "/PDA.Service.ticketSubmission" below `root`, made the top window of the root, and the window on it; null without the page
    static SwgCuiTicketSubmission *create(UIPage &root);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);

    void showSubmitTicket();                                                                // tab 1

    // state read-outs (tests)
    CuiMediator *getPageMediator(int tab) const { return tab >= 0 && tab < 2 ? m_pages[tab] : nullptr; }
    Instructions *getInstructions() const { return m_instructions; }
    NewTicket *getNewTicket() const { return m_newTicket; }
    UITabbedPane *getTabs() const { return m_tabs; }
    UIButton *getButtonBug() const { return m_buttonBug; }
    UIButton *getButtonHarassment() const { return m_buttonHarassment; }
    UIButton *getButtonDone() const { return m_buttonDone; }

protected:
    virtual ~SwgCuiTicketSubmission();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiTicketSubmission();
    SwgCuiTicketSubmission(const SwgCuiTicketSubmission &);
    SwgCuiTicketSubmission &operator=(const SwgCuiTicketSubmission &);

    CuiMediator *m_pages[2];                                                                // +0x88 the pages by tab: instructions, new ticket
    UIButton *m_buttonBug;                                                                  // +0x90 "buttonBug"
    UIButton *m_buttonHarassment;                                                           // +0x94 "buttonHarassment"
    UIButton *m_buttonDone;                                                                 // +0x98 "buttonDone"
    Instructions *m_instructions;                                                           // +0x9c "pageInstructions"
    NewTicket *m_newTicket;                                                                 // +0xa0 "pageSubmitTicket"
    UITabbedPane *m_tabs;                                                                   // +0xa4 "tabs"
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
class SwgCuiTicketSubmission::Instructions : public CuiMediator, public UIEventCallback
{
public:
    Instructions(UIPage &page, SwgCuiTicketSubmission *service);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void update(float deltaTimeSecs);                                               // slot 4 (CuiMediator::update)

    UIButton *getButtonBug() const { return m_buttonBug; }
    UIButton *getButtonTicket() const { return m_buttonTicket; }

protected:
    virtual ~Instructions();

private:
    Instructions();
    Instructions(const Instructions &);
    Instructions &operator=(const Instructions &);

    MessageDispatch::Callback *m_callback;                                                  // +0x88 (no connection is made)
    SwgCuiTicketSubmission *m_service;                                                      // +0x8c
    UIButton *m_buttonBug;                                                                  // +0x90 "buttonBug"
    UIButton *m_buttonTicket;                                                               // +0x94 "buttonTicket"
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
class SwgCuiTicketSubmission::NewTicket : public CuiMediator, public UIEventCallback
{
public:
    NewTicket(UIPage &page, SwgCuiTicketSubmission *service);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void update(float deltaTimeSecs);                                               // slot 4: the seconds to the next ticket count down

    // the receivers of the answers of the ticket list and of the category list (the thunks): the page is built again
    void onTicketsResponse(const CustomerServiceManager::Messages::RequestTicketsResponse::Response &success);
    void onCategoriesResponse(const CustomerServiceManager::Messages::RequestTicketCategoriesResponse::Response &success);

    // initially true: a topic of the plain kinds is selected, a ticket may be submitted.  The topic "community standard" turns it off and sends the player to the
    // harassment message; the harassment message turns it on again before it opens this window.
    static void setHarassmentCategoryRequested(bool requested);
    static bool getHarassmentCategoryRequested();

    // the category id is the one of the service category "community standard"
    static bool isCommunityStandardCategory(int categoryId);

    static const float SecondsBetweenTickets;                                               // 60.0f (0x42700000)

    // state read-outs (tests)
    UIButton *getButtonSubmit() const { return m_buttonSubmit; }
    UIComboBox *getComboTopic() const { return m_comboTopic; }
    UIComboBox *getComboSubtopic() const { return m_comboSubtopic; }
    UIText *getTextComments() const { return m_textComments; }
    float getSecondsToNextTicket() const { return m_secondsToNextTicket; }
    bool areCategoriesEnabled() const { return m_categoriesEnabled; }

protected:
    virtual ~NewTicket();
    virtual void performActivate();

private:
    NewTicket();
    NewTicket(const NewTicket &);
    NewTicket &operator=(const NewTicket &);

    void fillCategories();
    void updateSubCategories();
    void updateSubmitButton();
    static void addCategoryItems(UIComboBox &combo, const std::vector<CustomerServiceCategory> &categories);

    MessageDispatch::Callback *m_callback;                                                  // +0x88
    SwgCuiTicketSubmission *m_service;                                                      // +0x8c
    UIButton *m_buttonSubmit;                                                               // +0x90 "buttonSubmit"
    UIComboBox *m_comboTopic;                                                               // +0x94 "comboTopic"
    UIComboBox *m_comboSubtopic;                                                            // +0x98 "comboSubtopic"
    UIText *m_textComments;                                                                 // +0x9c "textboxComments"
    float m_secondsToNextTicket;                                                            // +0xa0
    bool m_categoriesEnabled;                                                               // +0xa4
};

#endif
