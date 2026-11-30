// SwgCuiService.cpp -- see SwgCuiService.h.
#include "SwgCuiService.h"

#include "ClientTextManager.h"
#include "Colors.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiStringIdsCustomerService.h"
#include "CuiStringVariablesData.h"
#include "CuiUtils.h"
#include "MiscServerClientMessages.h"
#include "ServiceHost.h"
#include "ServiceUiUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UITable.h"
#include "UITableModel.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace
{
    // the ticket the comment window works on
    unsigned int s_commentTicketId = 0;

    // "%d" (_snprintf into a 256 byte buffer) widened
    Unicode::String numberText(int value)
    {
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer), "%d", value);
        return Unicode::narrowToWide(std::string(buffer));
    }

    Unicode::String processed(const StringId &id, const CuiStringVariablesData &data)
    {
        return SwgCuiServiceHost::get().process(id, data);                // CuiStringVariablesManager::process
    }

    const char *const cs_language = "en";                                  // the language of the article requests
    const Unicode::String &newline() { static const Unicode::String s = Unicode::narrowToWide("\n"); return s; }

    // the ticket of the list with this id (the entries are 0x40 bytes in the original), or null
    const NetCsTicket *findTicket(unsigned int ticketId)
    {
        const CustomerServiceManager::TicketList &tickets = CustomerServiceManager::getTicketList();
        for (CustomerServiceManager::TicketList::const_iterator it = tickets.begin(); it != tickets.end(); ++it)
            if (it->ticketId == ticketId)
                return &*it;
        return nullptr;
    }

    UITableModelDefault *tableModel(UITable *table)
    {
        return table ? dynamic_cast<UITableModelDefault *>(table->GetTableModel()) : nullptr;
    }
}

// =====================================================================================================================================================================
// SwgCuiService
// =====================================================================================================================================================================
SwgCuiService::SwgCuiService(UIPage &page)
: CuiMediator("SwgCuiService", page),
  UIEventCallback(),
  m_buttonBug(nullptr),
  m_buttonHarassment(nullptr),
  m_buttonDone(nullptr),
  m_howToSearch(nullptr),
  m_knowledgeBase(nullptr),
  m_knownIssues(nullptr),
  m_ticketList(nullptr),
  m_tabs(nullptr)
{
    for (int i = 0; i < 4; ++i)
        m_pages[i] = nullptr;

    UIPage *pagePointer = nullptr;
    getCodeDataObject(TUIPage, pagePointer, "pageHowToSearch", false);
    m_howToSearch = new HowToSearch(*pagePointer, this);
    m_howToSearch->fetch();
    m_pages[0] = m_howToSearch;

    getCodeDataObject(TUIPage, pagePointer, "pageKnow", false);
    m_knowledgeBase = new KnowledgeBase(*pagePointer, this);
    m_knowledgeBase->fetch();
    m_pages[1] = m_knowledgeBase;

    getCodeDataObject(TUIPage, pagePointer, "pageKnownIssues", false);
    m_knownIssues = new KnownIssues(*pagePointer, this);
    m_knownIssues->fetch();
    m_pages[2] = m_knownIssues;

    getCodeDataObject(TUIPage, pagePointer, "pageTickets", false);
    m_ticketList = new TicketList(*pagePointer, this);
    m_ticketList->fetch();
    m_pages[3] = m_ticketList;

    getCodeDataObject(TUIButton, m_buttonBug, "buttonBug", false);
    registerMediatorObject(*m_buttonBug, true);
    getCodeDataObject(TUIButton, m_buttonHarassment, "buttonHarassment", false);
    registerMediatorObject(*m_buttonHarassment, true);
    getCodeDataObject(TUIButton, m_buttonDone, "buttonDone", false);
    registerMediatorObject(*m_buttonDone, true);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);
    registerMediatorObject(*m_tabs, true);
    m_tabs->SetActiveTab(-1);
    m_tabs->SetActiveTab(0);

    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiService::~SwgCuiService()
{
    m_howToSearch->release();
    m_howToSearch = nullptr;
    m_knownIssues->release();
    m_knownIssues = nullptr;
    m_knowledgeBase->release();
    m_knowledgeBase = nullptr;
    m_ticketList->release();
    m_ticketList = nullptr;
    m_buttonBug = nullptr;
    m_buttonHarassment = nullptr;
    m_buttonDone = nullptr;
    m_tabs = nullptr;
}

SwgCuiService *SwgCuiService::create(UIPage &root)
{
    UIPage *const page = ServiceUiUtil::createWindowPage(root, "/PDA.Service.articleSearch");
    return page ? new SwgCuiService(*page) : nullptr;
}

void SwgCuiService::performActivate()
{
    OnTabbedPaneChanged(m_tabs);                                          // the page of the active tab starts
    CuiManager::requestPointer(true);
    if (!CustomerServiceManager::isConnected())
        CustomerServiceManager::requestConnection();
}

void SwgCuiService::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_howToSearch->deactivate();
    m_knowledgeBase->deactivate();
    m_knownIssues->deactivate();
    m_ticketList->deactivate();
}

void SwgCuiService::OnTabbedPaneChanged(UIWidget *context)
{
    if (!m_tabs || context != m_tabs)
        return;
    const long active = m_tabs->GetActiveTab();
    if (active < 0 || active >= 4)
        return;
    for (int i = 0; i < 4; ++i)
        if (i != active)
            m_pages[i]->deactivate();
    m_pages[active]->activate();
}

void SwgCuiService::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonDone)
    {
        deactivate();
        return;
    }
    if (context == m_buttonBug)
    {
        SwgCuiServiceHost::get().performAction("bugReport", Unicode::String());
        return;
    }
    if (context == m_buttonHarassment)
    {
        if (!ServiceUiUtil::checkCanReportHarassment())
            return;
        SwgCuiServiceHost::get().performAction("harassmentMessage", Unicode::String());
    }
}

void SwgCuiService::showKnowledgeBase()
{
    if (m_tabs)
        m_tabs->SetActiveTab(1);
}

void SwgCuiService::showKnownIssues()
{
    if (m_tabs)
        m_tabs->SetActiveTab(2);
}

// =====================================================================================================================================================================
// SwgCuiService::TicketList::AddComment
// =====================================================================================================================================================================
SwgCuiService::TicketList::AddComment::AddComment(UIPage &page)
: CuiMediator("SwgCuiService_TicketList_AddComment", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_buttonAdd(nullptr),
  m_buttonCancel(nullptr),
  m_textComments(nullptr),
  m_textTicketNumber(nullptr)
{
    // the receiver with the member thunk (Callback::connect)
    m_callback->connect(*this, &AddComment::onTicketsResponse, static_cast<CustomerServiceManager::Messages::RequestTicketsResponse *>(nullptr));
    setState(MS_closeable);
    setState(MS_closeDeactivates);

    getCodeDataObject(TUIButton, m_buttonAdd, "buttonAdd", false);
    registerMediatorObject(*m_buttonAdd, true);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    registerMediatorObject(*m_buttonCancel, true);
    getCodeDataObject(TUIText, m_textComments, "textboxComments", false);
    registerMediatorObject(*m_textComments, true);
    getCodeDataObject(TUIText, m_textTicketNumber, "textTicketNumber", false);
    registerMediatorObject(*m_textTicketNumber, true);
}

SwgCuiService::TicketList::AddComment::~AddComment()
{
    delete m_callback;
    m_callback = nullptr;
    m_buttonAdd = nullptr;
    m_buttonCancel = nullptr;
    m_textComments = nullptr;
    m_textTicketNumber = nullptr;
}

UIWidget *SwgCuiService::TicketList::AddComment::getButtonAdd() const { return m_buttonAdd; }
UIWidget *SwgCuiService::TicketList::AddComment::getButtonCancel() const { return m_buttonCancel; }

void SwgCuiService::TicketList::AddComment::setTicketId(unsigned int ticketId) { s_commentTicketId = ticketId; }
unsigned int SwgCuiService::TicketList::AddComment::getTicketId() { return s_commentTicketId; }

void SwgCuiService::TicketList::AddComment::performActivate()
{
    m_textTicketNumber->SetLocalText(numberText(static_cast<int>(s_commentTicketId)));
    m_textComments->SetFocus();
}

void SwgCuiService::TicketList::AddComment::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonAdd)
    {
        const Unicode::String &comment = m_textComments->GetLocalText();
        if (comment.empty())
            return;
        Unicode::String playerName;
        std::string name;
        if (SwgCuiServiceHost::get().getPlayerName(playerName))
            name = Unicode::wideToNarrow(playerName);
        const NetCsTicket *const ticket = findTicket(s_commentTicketId);
        if (ticket)
        {
            CuiStringVariablesData variables;
            variables.digit_i = static_cast<int>(s_commentTicketId);
            Unicode::String text;
            if (!ticket->closed)
            {
                CustomerServiceManager::requestAppendTicketComment(s_commentTicketId, name, comment);
                text = processed(CuiStringIdsCustomerService::comment_add_submitted(), variables);
            }
            else
                text = processed(CuiStringIdsCustomerService::comment_add_fail_closed(), variables);
            SwgCuiServiceHost::get().sendPrelocalizedChat(text);
        }
        ServiceUiUtil::clearText(*m_textComments);
        s_commentTicketId = 0;
        deactivate();
        return;
    }
    if (context == m_buttonCancel)
    {
        deactivate();
        s_commentTicketId = 0;
        ServiceUiUtil::clearText(*m_textComments);
    }
}

void SwgCuiService::TicketList::AddComment::onTicketsResponse(const bool &)
{
    if (s_commentTicketId == 0)
        return;
    const NetCsTicket *const ticket = findTicket(s_commentTicketId);
    if (ticket && !ticket->closed)
        return;                                                           // the ticket is open: nothing to say
    // a closed ticket, or a ticket the list does not have any more
    const StringId &message = ticket ? CuiStringIdsCustomerService::ticket_closed() : CuiStringIdsCustomerService::ticket_pending_closed();
    CuiMessageBox *const box = SwgCuiServiceHost::get().createInfoBox(message.localize());
    if (!box)
        return;
    m_callback->connect(box->getTransceiverClosed(), *this, &AddComment::onTicketClosedBoxClosed);   // the receiver with the thunk
}

void SwgCuiService::TicketList::AddComment::onTicketClosedBoxClosed(const CuiMessageBox &box)
{
    if (box.getCompletedButtonType() == CuiMessageBox::GBT_Yes || box.getCompletedButtonType() == CuiMessageBox::GBT_Ok)
        OnButtonPressed(m_buttonCancel);
}

// =====================================================================================================================================================================
// SwgCuiService::TicketList
// =====================================================================================================================================================================
SwgCuiService::TicketList::TicketList(UIPage &page, SwgCuiService *service)
: CuiMediator("SwgCuiService_TicketList", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_service(service),
  m_buttonDelete(nullptr),
  m_buttonEdit(nullptr),
  m_table(nullptr),
  m_textDetails(nullptr),
  m_selectedRow(-1),
  m_currentTicketId(0),
  m_details()
{
    // the tickets receiver (thunk -> fillTable) and the comments receiver
    m_callback->connect(*this, &TicketList::onTicketsResponse, static_cast<CustomerServiceManager::Messages::RequestTicketsResponse *>(nullptr));
    m_callback->connect(*this, &TicketList::onCommentsResponse, static_cast<CustomerServiceManager::Messages::RequestTicketCommentsResponse *>(nullptr));

    getCodeDataObject(TUIButton, m_buttonDelete, "buttonDelete", false);
    registerMediatorObject(*m_buttonDelete, true);
    getCodeDataObject(TUIButton, m_buttonEdit, "buttonEdit", false);
    registerMediatorObject(*m_buttonEdit, true);
    getCodeDataObject(TUITable, m_table, "table", false);
    registerMediatorObject(*m_table, true);
    getCodeDataObject(TUIText, m_textDetails, "textDetails", false);
    registerMediatorObject(*m_textDetails, true);
    ServiceUiUtil::clearText(*m_textDetails);
    m_textDetails->SetMaxLength(51200);
    if (UITableModelDefault *const model = tableModel(m_table))
        model->ClearTable();
    m_buttonEdit->SetEnabled(false);
    m_buttonDelete->SetEnabled(false);
}

SwgCuiService::TicketList::~TicketList()
{
    delete m_callback;
    m_callback = nullptr;
    m_buttonDelete = nullptr;
    m_buttonEdit = nullptr;
    m_table = nullptr;
    m_textDetails = nullptr;
}

UIWidget *SwgCuiService::TicketList::getButtonDelete() const { return m_buttonDelete; }
UIWidget *SwgCuiService::TicketList::getButtonEdit() const { return m_buttonEdit; }

void SwgCuiService::TicketList::performActivate()
{
    m_details.clear();
    showDefaultDetails();
    fillTable();
}

void SwgCuiService::TicketList::showDefaultDetails()
{
    Unicode::String text;
    if (CustomerServiceManager::getTicketList().empty())
        text += CuiStringIdsCustomerService::ticket_none().localize();
    else
        text += CuiStringIdsCustomerService::ticket_click().localize();
    text += Unicode::narrowToWide("\n\n");
    text += CuiStringIdsCustomerService::ticket_usage().localize();
    m_textDetails->SetLocalText(text);
}

void SwgCuiService::TicketList::onTicketsResponse(const bool &)
{
    fillTable();
}

void SwgCuiService::TicketList::fillTable()
{
    m_table->SelectRow(-1);
    m_buttonDelete->SetEnabled(false);
    const CustomerServiceManager::TicketList &tickets = CustomerServiceManager::getTicketList();
    bool found = false;
    if (UITableModelDefault *const model = tableModel(m_table))
    {
        model->ClearTable();
        for (CustomerServiceManager::TicketList::const_iterator it = tickets.begin(); it != tickets.end(); ++it)
        {
            const NetCsTicket &ticket = *it;
            if (ticket.ticketId == m_currentTicketId)
                m_buttonEdit->SetEnabled(!ticket.closed);
            for (int column = 0; column < 5; ++column)
            {
                Unicode::String text;
                switch (column)
                {
                case 0:
                    if (!found && m_currentTicketId == ticket.ticketId)
                        found = true;
                    if (!ticket.read)
                    {
                        CuiStringVariablesData variables;
                        variables.digit_i = static_cast<int>(ticket.ticketId);
                        text = processed(CuiStringIdsCustomerService::ticket_unread(), variables);
                    }
                    else
                        text = numberText(static_cast<int>(ticket.ticketId));
                    break;
                case 1:
                    // takes the 2005 32-bit time_t: only the low 32 bits of the 64-bit date are passed
                    CuiUtils::FormatDate(text, static_cast<time_t>(static_cast<int32_t>(static_cast<uint32_t>(ticket.modifiedDate))));
                    break;
                case 2:
                    text = Unicode::narrowToWide(ticket.characterName);
                    break;
                case 3:
                {
                    Unicode::String category;
                    Unicode::String subCategory;
                    CustomerServiceManager::getCategoryText(static_cast<int>(ticket.categoryId), category);
                    CustomerServiceManager::getSubCategoryText(static_cast<int>(ticket.categoryId), static_cast<int>(ticket.subCategoryId), subCategory);
                    text = category;
                    text += Unicode::narrowToWide("->");
                    text += subCategory;
                    break;
                }
                case 4:
                    text = ticket.closed ? CuiStringIdsCustomerService::status_closed().localize() : CuiStringIdsCustomerService::status_open().localize();
                    break;
                }
                model->AppendCell(column, nullptr, text);
            }
        }
        if (found)
            return;
    }
    m_buttonEdit->SetEnabled(false);
    m_currentTicketId = 0;
    showDefaultDetails();
}

void SwgCuiService::TicketList::OnGenericSelectionChanged(UIWidget *context)
{
    if (context != m_table)
        return;
    if (m_table->GetLastSelectedRow() != -1 && m_table->GetRowCount() > 0)
    {
        m_buttonDelete->SetEnabled(true);
        return;
    }
    m_buttonDelete->SetEnabled(false);
}

bool SwgCuiService::TicketList::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context != m_table || msg.Type != UIMessage::LeftMouseDoubleClick)
        return true;
    const int row = m_table->GetLastSelectedRow();
    UITableModel *const model = m_table->GetTableModel();
    const CustomerServiceManager::TicketList &tickets = CustomerServiceManager::getTicketList();
    if (!model || row < 0 || row >= m_table->GetRowCount() || row >= static_cast<int>(tickets.size()))
        return true;
    const NetCsTicket &ticket = tickets[static_cast<size_t>(model->GetLogicalDataRowIndex(row))];
    m_currentTicketId = ticket.ticketId;
    m_details.clear();
    CuiStringVariablesData variables;
    variables.digit_i = static_cast<int>(ticket.ticketId);
    m_details += processed(CuiStringIdsCustomerService::comment_ticket_id(), variables);
    m_details += newline();
    m_details += newline();
    m_details += ticket.details;
    m_textDetails->SetLocalText(m_details);
    m_buttonEdit->SetEnabled(!ticket.closed);
    m_buttonDelete->SetEnabled(true);
    CustomerServiceManager::requestTicketComments(ticket.ticketId);
    return false;
}

void SwgCuiService::TicketList::onCommentsResponse(const bool &success)
{
    const CustomerServiceManager::TicketCommentsList &comments = CustomerServiceManager::getTicketCommentsList();
    if (comments.empty())
        return;
    ServiceUiUtil::clearText(*m_textDetails);
    ServiceUiUtil::appendLocalText(*m_textDetails, m_details);
    if (!success)
        return;
    for (CustomerServiceManager::TicketCommentsList::const_iterator it = comments.begin(); it != comments.end(); ++it)
    {
        ServiceUiUtil::appendLocalText(*m_textDetails, newline());
        ServiceUiUtil::appendLocalText(*m_textDetails, newline());
        CuiStringVariablesData idVariables;
        idVariables.digit_i = static_cast<int>(it->commentId);
        ServiceUiUtil::appendLocalText(*m_textDetails, processed(CuiStringIdsCustomerService::comment_id(), idVariables));
        ServiceUiUtil::appendLocalText(*m_textDetails, newline());
        CuiStringVariablesData fromVariables;
        fromVariables.targetName = Unicode::narrowToWide(it->commentorName);
        ServiceUiUtil::appendLocalText(*m_textDetails, processed(CuiStringIdsCustomerService::comment_from(), fromVariables));
        ServiceUiUtil::appendLocalText(*m_textDetails, newline());
        ServiceUiUtil::appendLocalText(*m_textDetails, it->comment);
    }
}

void SwgCuiService::TicketList::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonDelete)
    {
        m_selectedRow = -1;
        UITableModel *model = nullptr;
        const int rows = m_table->GetRowCount();
        for (int row = 0; row < rows; ++row)
        {
            if (m_table->IsRowSelected(row) && (model = m_table->GetTableModel()) != nullptr)
            {
                m_selectedRow = row;
                break;
            }
        }
        const CustomerServiceManager::TicketList &tickets = CustomerServiceManager::getTicketList();
        if (model && m_selectedRow >= 0 && m_selectedRow < static_cast<int>(tickets.size()))
        {
            const NetCsTicket &ticket = tickets[static_cast<size_t>(model->GetLogicalDataRowIndex(m_selectedRow))];
            CuiStringVariablesData variables;
            variables.digit_i = static_cast<int>(ticket.ticketId);
            const Unicode::String text = processed(CuiStringIdsCustomerService::ticket_delete_confirmation(), variables);
            CuiMessageBox *const box = SwgCuiServiceHost::get().createYesNoBox(text);
            if (box)
                m_callback->connect(box->getTransceiverClosed(), *this, &TicketList::onDeleteConfirmed);   // the receiver with the thunk
        }
        return;
    }
    if (context == m_buttonEdit && m_currentTicketId != 0)
    {
        AddComment::setTicketId(m_currentTicketId);
        CuiMediatorFactory::activateInWorkspace("WS_TicketListAddComment", false, true);
    }
}

void SwgCuiService::TicketList::onDeleteConfirmed(const CuiMessageBox &box)
{
    if (box.getCompletedButtonType() != CuiMessageBox::GBT_Yes && box.getCompletedButtonType() != CuiMessageBox::GBT_Ok)
        return;
    UITableModel *const model = m_table->GetTableModel();
    const CustomerServiceManager::TicketList &tickets = CustomerServiceManager::getTicketList();
    if (model && m_selectedRow >= 0 && m_selectedRow < static_cast<int>(tickets.size()))
        CustomerServiceManager::requestTicketCancellation(tickets[static_cast<size_t>(model->GetLogicalDataRowIndex(m_selectedRow))].ticketId, true);
}

// =====================================================================================================================================================================
// SwgCuiService::KnownIssues
// =====================================================================================================================================================================
SwgCuiService::KnownIssues::KnownIssues(UIPage &page, SwgCuiService *service)
: CuiMediator("SwgCuiService_KnownIssues", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_service(service),
  m_listBoxText(nullptr)
{
    // the article receiver with the thunk (Callback::connect)
    m_callback->connect(*this, &KnownIssues::onArticleResponse, static_cast<CuiCSManagerListener::Messages::GetArticleResponse *>(nullptr));
    getCodeDataObject(TUIText, m_listBoxText, "listBoxText", false);
    registerMediatorObject(*m_listBoxText, true);
    ServiceUiUtil::clearText(*m_listBoxText);
    m_listBoxText->SetMaxLength(51200);
}

SwgCuiService::KnownIssues::~KnownIssues()
{
    delete m_callback;
    m_callback = nullptr;
    m_listBoxText = nullptr;
}

void SwgCuiService::KnownIssues::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
}

void SwgCuiService::KnownIssues::performActivate()
{
    requestArticle();
}

void SwgCuiService::KnownIssues::requestArticle()
{
    m_listBoxText->SetLocalText(CuiStringIdsCustomerService::know_article_retrieve().localize());
    const std::string article = SwgCuiServiceHost::get().getConfigString("SwgClientUserInterface/SwgCuiService", "knownIssuesArticle", "11092");
    GetArticleMessage message(article, cs_language);
    SwgCuiServiceHost::get().sendNetworkMessage(message, true);
}

void SwgCuiService::KnownIssues::onArticleResponse(const CuiCSManagerListener::Messages::GetArticleResponse::Response &response)
{
    if (!response.first)
    {
        m_listBoxText->SetLocalText(CuiStringIdsCustomerService::know_article_response_error().localize());
        return;
    }
    m_listBoxText->SetLocalText(response.second);
}

// =====================================================================================================================================================================
// SwgCuiService::KnowledgeBase
// =====================================================================================================================================================================
const unsigned int SwgCuiService::KnowledgeBase::MinimumSecondsBetweenSearches = 10;

SwgCuiService::KnowledgeBase::KnowledgeBase(UIPage &page, SwgCuiService *service)
: CuiMediator("SwgCuiService_KnowledgeBase", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_service(service),
  m_buttonArticleSearchNumber(nullptr),
  m_buttonArticleSearchString(nullptr),
  m_buttonDidNotHelp(nullptr),
  m_textBoxArticleSearchString(nullptr),
  m_textBoxArticleSearchNumber(nullptr),
  m_tableArticle(nullptr),
  m_textArticleSummary(nullptr),
  m_textArticleTitle(nullptr),
  m_results(),
  m_lastSearchSeconds(0),
  m_lastArticleSeconds(0),
  m_lastQuery(),
  m_disablePanel(nullptr),
  m_textBoxComposite(nullptr)
{
    // the search receiver (thunk, registered) and the article receiver (thunk, registered)
    m_callback->connect(*this, &KnowledgeBase::onSearchResponse, static_cast<CuiCSManagerListener::Messages::SearchKnowledgeBaseResponse *>(nullptr));
    m_callback->connect(*this, &KnowledgeBase::onArticleResponse, static_cast<CuiCSManagerListener::Messages::GetArticleResponse *>(nullptr));

    getCodeDataObject(TUIButton, m_buttonArticleSearchNumber, "buttonArticleSearchNumber", false);
    registerMediatorObject(*m_buttonArticleSearchNumber, true);
    getCodeDataObject(TUIButton, m_buttonArticleSearchString, "buttonArticleSearchString", false);
    registerMediatorObject(*m_buttonArticleSearchString, true);
    getCodeDataObject(TUITextbox, m_textBoxArticleSearchString, "textBoxArticleSearchString", false);
    registerMediatorObject(*m_textBoxArticleSearchString, true);
    m_textBoxArticleSearchString->SetLocalText(UIString());
    getCodeDataObject(TUITextbox, m_textBoxArticleSearchNumber, "textBoxArticleSearchNumber", false);
    registerMediatorObject(*m_textBoxArticleSearchNumber, true);
    m_textBoxArticleSearchNumber->SetLocalText(UIString());
    getCodeDataObject(TUITable, m_tableArticle, "tableArticle", false);
    registerMediatorObject(*m_tableArticle, true);
    getCodeDataObject(TUIText, m_textArticleSummary, "textArticleSummary", false);
    registerMediatorObject(*m_textArticleSummary, true);
    ServiceUiUtil::clearText(*m_textArticleSummary);
    m_textArticleSummary->SetEditable(false);
    m_textArticleSummary->SetMaxLength(51200);
    getCodeDataObject(TUIText, m_textArticleTitle, "textArticleTitle", false);
    registerMediatorObject(*m_textArticleTitle, true);
    m_textArticleTitle->SetEditable(false);
    getCodeDataObject(TUIButton, m_buttonDidNotHelp, "buttonDidNotHelp", false);
    registerMediatorObject(*m_buttonDidNotHelp, true);
    m_buttonDidNotHelp->SetEnabled(false);
    getCodeDataObject(TUIPage, m_disablePanel, "disablePanel", false);
    registerMediatorObject(*m_disablePanel, true);
    m_disablePanel->SetVisible(true);
    getCodeDataObject(TUIPage, m_textBoxComposite, "textBoxComposite", false);
    registerMediatorObject(*m_textBoxComposite, true);
    resetArticle();
}

SwgCuiService::KnowledgeBase::~KnowledgeBase()
{
    delete m_callback;
    m_callback = nullptr;
    m_buttonArticleSearchNumber = nullptr;
    m_buttonArticleSearchString = nullptr;
    m_buttonDidNotHelp = nullptr;
    m_textBoxArticleSearchString = nullptr;
    m_textBoxArticleSearchNumber = nullptr;
    m_tableArticle = nullptr;
    m_textArticleSummary = nullptr;
    m_textArticleTitle = nullptr;
    m_disablePanel = nullptr;
    m_textBoxComposite = nullptr;
}

UIWidget *SwgCuiService::KnowledgeBase::getButtonSearchNumber() const { return m_buttonArticleSearchNumber; }
UIWidget *SwgCuiService::KnowledgeBase::getButtonSearchString() const { return m_buttonArticleSearchString; }
UIWidget *SwgCuiService::KnowledgeBase::getButtonDidNotHelp() const { return m_buttonDidNotHelp; }

void SwgCuiService::KnowledgeBase::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
}

void SwgCuiService::KnowledgeBase::performActivate()
{
    m_textBoxArticleSearchString->SetFocus();
    ServiceUiUtil::clearText(*m_textArticleSummary);
    if (!m_textBoxArticleSearchString->GetLocalText().empty())
    {
        searchByString();
        return;
    }
    if (!m_textBoxArticleSearchNumber->GetLocalText().empty())
        searchByArticleNumber();
}

Unicode::String SwgCuiService::KnowledgeBase::titleWithoutPrefix(const Unicode::String &title)
{
    const Unicode::String prefix = Unicode::narrowToWide("Star Wars Galaxies: ");
    if (title.find(prefix) == Unicode::String::npos)
        return title;
    return title.substr(prefix.size());
}

void SwgCuiService::KnowledgeBase::disableInputs()
{
    m_textBoxArticleSearchString->SetEnabled(false);
    m_textBoxArticleSearchNumber->SetEnabled(false);
    m_buttonArticleSearchNumber->SetEnabled(false);
    m_buttonArticleSearchString->SetEnabled(false);
}

void SwgCuiService::KnowledgeBase::enableInputs()
{
    m_textBoxArticleSearchString->SetEnabled(true);
    m_textBoxArticleSearchNumber->SetEnabled(true);
    m_buttonArticleSearchNumber->SetEnabled(true);
    m_buttonArticleSearchString->SetEnabled(true);
    m_lastArticleSeconds = 0;
    m_lastSearchSeconds = 0;
}

void SwgCuiService::KnowledgeBase::resetArticle()
{
    if (UITableModelDefault *const model = tableModel(m_tableArticle))
        model->ClearTable();
    if (m_tableArticle)
        m_tableArticle->SelectRow(-1);
    CuiStringVariablesData variables;
    variables.targetName = CuiStringIdsCustomerService::know_no_article_selected().localize();
    m_textArticleTitle->SetLocalText(processed(CuiStringIdsCustomerService::know_article_id(), variables));
    m_buttonDidNotHelp->SetEnabled(false);
}

void SwgCuiService::KnowledgeBase::searchByArticleNumber()
{
    const long now = SwgCuiServiceHost::get().getSystemSeconds();
    if (m_textBoxArticleSearchNumber->GetLocalText().empty() || MinimumSecondsBetweenSearches >= static_cast<unsigned int>(now - m_lastSearchSeconds))
        return;
    disableInputs();
    m_textArticleSummary->SetLocalText(CuiStringIdsCustomerService::know_article_retrieve().localize());
    m_textBoxComposite->Pack();
    m_lastSearchSeconds = SwgCuiServiceHost::get().getSystemSeconds();
    resetArticle();
    m_lastQuery = m_textBoxArticleSearchNumber->GetLocalText();
    GetArticleMessage message(Unicode::wideToNarrow(m_textBoxArticleSearchNumber->GetLocalText()), cs_language);
    SwgCuiServiceHost::get().sendNetworkMessage(message, true);
}

void SwgCuiService::KnowledgeBase::searchByString()
{
    const long now = SwgCuiServiceHost::get().getSystemSeconds();
    if (m_textBoxArticleSearchString->GetLocalText().empty() || MinimumSecondsBetweenSearches >= static_cast<unsigned int>(now - m_lastSearchSeconds))
        return;
    disableInputs();
    m_textArticleSummary->SetLocalText(CuiStringIdsCustomerService::know_article_search().localize());
    m_textBoxComposite->Pack();
    m_lastSearchSeconds = SwgCuiServiceHost::get().getSystemSeconds();
    resetArticle();
    m_lastQuery = m_textBoxArticleSearchString->GetLocalText();
    SearchKnowledgeBaseMessage message(m_lastQuery, cs_language);
    SwgCuiServiceHost::get().sendNetworkMessage(message, true);
}

void SwgCuiService::KnowledgeBase::onSearchResponse(const SearchResponse &response)
{
    const bool success = response.first;
    m_results = response.second;                                          // the vector of the original is assigned
    if (!success)
    {
        resetArticle();
        m_textArticleSummary->SetLocalText(CuiStringIdsCustomerService::know_article_response_error().localize());
    }
    else if (!m_results.empty())
    {
        if (UITableModelDefault *const model = tableModel(m_tableArticle))
        {
            resetArticle();
            int rank = 1;
            for (std::vector<NetCsSearchResult>::const_iterator it = m_results.begin(); it != m_results.end(); ++it, ++rank)
            {
                model->AppendCell(0, nullptr, Unicode::narrowToWide(it->id));             // column 0: the article id
                model->AppendCell(1, nullptr, numberText(rank));                          // column 1: the rank
                model->AppendCell(2, nullptr, titleWithoutPrefix(it->title));             // column 2: the title
            }
            if (m_tableArticle->GetRowCount() > 0)
                m_tableArticle->SelectRow(0);
        }
        ServiceUiUtil::clearText(*m_textArticleSummary);
    }
    else
        m_textArticleSummary->SetLocalText(CuiStringIdsCustomerService::know_article_no_matches().localize());
    m_textBoxComposite->Pack();
    enableInputs();
}

void SwgCuiService::KnowledgeBase::onArticleResponse(const ArticleResponse &response)
{
    if (!response.first)
    {
        m_textArticleSummary->SetLocalText(CuiStringIdsCustomerService::know_article_response_error().localize());
        m_textBoxComposite->Pack();
        enableInputs();
        return;
    }
    Unicode::String text;
    const int row = m_tableArticle->GetLastSelectedRow();
    if (row < 0 || m_tableArticle->GetRowCount() == 0)
        resetArticle();
    else
    {
        text += ClientTextManager::getColorCode(PackedRgb::solidWhite);
        text += titleWithoutPrefix(m_results[static_cast<size_t>(row)].title);
        text += ClientTextManager::getResetTagCode();
        text += Unicode::narrowToWide("\n\n");
    }
    text += response.second;
    m_textArticleSummary->SetLocalText(text);
    CuiStringVariablesData variables;
    variables.targetName = m_lastQuery;
    m_textArticleTitle->SetLocalText(processed(CuiStringIdsCustomerService::know_article_id(), variables));
    m_buttonDidNotHelp->SetEnabled(true);
    m_textBoxComposite->Pack();
    enableInputs();
}

bool SwgCuiService::KnowledgeBase::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Keystroke == UIMessage::Enter)
    {
        if (context == m_textBoxArticleSearchNumber)
        {
            m_disablePanel->SetVisible(false);
            searchByArticleNumber();
            return false;
        }
        if (context == m_textBoxArticleSearchString)
        {
            m_disablePanel->SetVisible(false);
            searchByString();
            return false;
        }
        return true;
    }
    if (msg.Type != UIMessage::LeftMouseDoubleClick || context != m_tableArticle)
        return true;

    const long now = SwgCuiServiceHost::get().getSystemSeconds();
    if (1 >= static_cast<unsigned int>(now - m_lastArticleSeconds))
        return true;
    const int row = m_tableArticle->GetLastSelectedRow();
    if (row >= m_tableArticle->GetRowCount() || row < 0 || row >= static_cast<int>(m_results.size()))
        return true;
    const NetCsSearchResult &entry = m_results[static_cast<size_t>(row)];
    m_lastQuery = Unicode::narrowToWide(entry.id);

    CuiStringVariablesData variables;
    variables.targetName = CuiStringIdsCustomerService::know_no_article_selected().localize();
    m_textArticleTitle->SetLocalText(processed(CuiStringIdsCustomerService::know_article_id(), variables));
    m_buttonDidNotHelp->SetEnabled(false);
    if (!entry.id.empty())
    {
        m_textArticleSummary->SetLocalText(CuiStringIdsCustomerService::know_article_retrieve().localize());
        m_lastArticleSeconds = SwgCuiServiceHost::get().getSystemSeconds();
        GetArticleMessage message(entry.id, cs_language);
        SwgCuiServiceHost::get().sendNetworkMessage(message, true);
    }
    else
        m_textArticleSummary->SetLocalText(CuiStringIdsCustomerService::know_article_response_error().localize());
    m_textBoxComposite->Pack();
    return false;
}

void SwgCuiService::KnowledgeBase::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonArticleSearchNumber)
    {
        m_disablePanel->SetVisible(false);
        searchByArticleNumber();
        return;
    }
    if (context == m_buttonArticleSearchString)
    {
        m_disablePanel->SetVisible(false);
        searchByString();
        return;
    }
    if (context == m_buttonDidNotHelp)
        SwgCuiServiceHost::get().performAction("ticketSubmission", Unicode::String());
}

// =====================================================================================================================================================================
// SwgCuiService::HowToSearch
// =====================================================================================================================================================================
SwgCuiService::HowToSearch::HowToSearch(UIPage &page, SwgCuiService *service)
: CuiMediator("SwgCuiService_HowToSearch", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_service(service),
  m_buttonBug(nullptr),
  m_buttonHarassment(nullptr),
  m_buttonKnowledgeBase(nullptr),
  m_buttonKnownIssues(nullptr)
{
    getCodeDataObject(TUIButton, m_buttonBug, "buttonBug", false);
    registerMediatorObject(*m_buttonBug, true);
    getCodeDataObject(TUIButton, m_buttonHarassment, "buttonHarassment", false);
    registerMediatorObject(*m_buttonHarassment, true);
    getCodeDataObject(TUIButton, m_buttonKnowledgeBase, "buttonKnowledgeBase", false);
    registerMediatorObject(*m_buttonKnowledgeBase, true);
    getCodeDataObject(TUIButton, m_buttonKnownIssues, "buttonKnownIssues", false);
    registerMediatorObject(*m_buttonKnownIssues, true);
}

SwgCuiService::HowToSearch::~HowToSearch()
{
    m_buttonBug = nullptr;
    m_buttonHarassment = nullptr;
    m_buttonKnowledgeBase = nullptr;
    m_buttonKnownIssues = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiService::HowToSearch::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
}

void SwgCuiService::HowToSearch::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonBug)
    {
        SwgCuiServiceHost::get().performAction("bugReport", Unicode::String());
        return;
    }
    if (context == m_buttonHarassment)
    {
        if (!ServiceUiUtil::checkCanReportHarassment())
            return;
        SwgCuiServiceHost::get().performAction("harassmentMessage", Unicode::String());
        return;
    }
    if (context == m_buttonKnowledgeBase)
    {
        if (m_service)
            m_service->showKnowledgeBase();
        return;
    }
    if (context == m_buttonKnownIssues && m_service)
        m_service->showKnownIssues();
}
