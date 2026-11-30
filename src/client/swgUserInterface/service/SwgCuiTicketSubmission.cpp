// SwgCuiTicketSubmission.cpp -- see SwgCuiTicketSubmission.h.
#include "SwgCuiTicketSubmission.h"

#include "CuiManager.h"
#include "CuiStringIdsCustomerService.h"
#include "ServiceHost.h"
#include "ServiceUiUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIComboBox.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    // initially true in the original
    bool s_harassmentCategoryRequested = true;

    const float cs_secondsBetweenTickets = 60.0f;       // 0x42700000

    // the value as "%d" (_snprintf into a 256 byte buffer)
    std::string numberString(int value)
    {
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer), "%d", value);
        return std::string(buffer);
    }

    // the id of a combo box entry: the entries carry the category id as their name (atoi)
    int selectedId(const UIComboBox &combo)
    {
        std::string name;
        combo.GetSelectedIndexName(name);
        return std::atoi(name.c_str());
    }
}

// =====================================================================================================================================================================
// SwgCuiTicketSubmission
// =====================================================================================================================================================================
SwgCuiTicketSubmission::SwgCuiTicketSubmission(UIPage &page)
: CuiMediator("SwgCuiTicketSubmission", page),
  UIEventCallback(),
  m_buttonBug(nullptr),
  m_buttonHarassment(nullptr),
  m_buttonDone(nullptr),
  m_instructions(nullptr),
  m_newTicket(nullptr),
  m_tabs(nullptr)
{
    m_pages[0] = nullptr;
    m_pages[1] = nullptr;

    UIPage *pagePointer = nullptr;
    getCodeDataObject(TUIPage, pagePointer, "pageInstructions", false);
    m_instructions = new Instructions(*pagePointer, this);
    m_instructions->fetch();
    m_pages[0] = m_instructions;

    getCodeDataObject(TUIPage, pagePointer, "pageSubmitTicket", false);
    m_newTicket = new NewTicket(*pagePointer, this);
    m_newTicket->fetch();
    m_pages[1] = m_newTicket;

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

SwgCuiTicketSubmission::~SwgCuiTicketSubmission()
{
    m_instructions->release();
    m_instructions = nullptr;
    m_newTicket->release();
    m_newTicket = nullptr;
    m_buttonBug = nullptr;
    m_buttonHarassment = nullptr;
    m_buttonDone = nullptr;
    m_tabs = nullptr;
}

SwgCuiTicketSubmission *SwgCuiTicketSubmission::create(UIPage &root)
{
    UIPage *const page = ServiceUiUtil::createWindowPage(root, "/PDA.Service.ticketSubmission");
    return page ? new SwgCuiTicketSubmission(*page) : nullptr;
}

void SwgCuiTicketSubmission::performActivate()
{
    OnTabbedPaneChanged(m_tabs);
    CuiManager::requestPointer(true);
}

void SwgCuiTicketSubmission::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_instructions->deactivate();
    m_newTicket->deactivate();
}

void SwgCuiTicketSubmission::OnTabbedPaneChanged(UIWidget *context)
{
    if (!m_tabs || context != m_tabs)
        return;
    const long active = m_tabs->GetActiveTab();
    if (active < 0 || active >= 2)
        return;
    for (int i = 0; i < 2; ++i)
        if (i != active)
            m_pages[i]->deactivate();
    m_pages[active]->activate();
}

void SwgCuiTicketSubmission::showSubmitTicket()
{
    if (m_tabs)
        m_tabs->SetActiveTab(1);
}

void SwgCuiTicketSubmission::OnButtonPressed(UIWidget *context)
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

// =====================================================================================================================================================================
// SwgCuiTicketSubmission::Instructions
// =====================================================================================================================================================================
SwgCuiTicketSubmission::Instructions::Instructions(UIPage &page, SwgCuiTicketSubmission *service)
: CuiMediator("SwgCuiTicketSubmission_Instructions", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_service(service),
  m_buttonBug(nullptr),
  m_buttonTicket(nullptr)
{
    getCodeDataObject(TUIButton, m_buttonBug, "buttonBug", false);
    registerMediatorObject(*m_buttonBug, true);
    getCodeDataObject(TUIButton, m_buttonTicket, "buttonTicket", false);
    registerMediatorObject(*m_buttonTicket, true);
}

SwgCuiTicketSubmission::Instructions::~Instructions()
{
    m_buttonBug = nullptr;
    m_buttonTicket = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiTicketSubmission::Instructions::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
}

void SwgCuiTicketSubmission::Instructions::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonBug)
    {
        SwgCuiServiceHost::get().performAction("bugReport", Unicode::String());
        return;
    }
    if (context == m_buttonTicket && m_service)
        m_service->showSubmitTicket();
}

// =====================================================================================================================================================================
// SwgCuiTicketSubmission::NewTicket
// =====================================================================================================================================================================
const float SwgCuiTicketSubmission::NewTicket::SecondsBetweenTickets = cs_secondsBetweenTickets;

void SwgCuiTicketSubmission::NewTicket::setHarassmentCategoryRequested(bool requested) { s_harassmentCategoryRequested = requested; }
bool SwgCuiTicketSubmission::NewTicket::getHarassmentCategoryRequested() { return s_harassmentCategoryRequested; }

SwgCuiTicketSubmission::NewTicket::NewTicket(UIPage &page, SwgCuiTicketSubmission *service)
: CuiMediator("SwgCuiTicketSubmission_NewTicket", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_service(service),
  m_buttonSubmit(nullptr),
  m_comboTopic(nullptr),
  m_comboSubtopic(nullptr),
  m_textComments(nullptr),
  m_secondsToNextTicket(0.0f),
  m_categoriesEnabled(false)
{
    // the two receivers: the tickets and the categories answers both rebuild the page
    m_callback->connect(*this, &NewTicket::onTicketsResponse, static_cast<CustomerServiceManager::Messages::RequestTicketsResponse *>(nullptr));
    m_callback->connect(*this, &NewTicket::onCategoriesResponse, static_cast<CustomerServiceManager::Messages::RequestTicketCategoriesResponse *>(nullptr));

    getCodeDataObject(TUIButton, m_buttonSubmit, "buttonSubmit", false);
    registerMediatorObject(*m_buttonSubmit, true);
    getCodeDataObject(TUIComboBox, m_comboTopic, "comboTopic", false);
    registerMediatorObject(*m_comboTopic, true);
    m_comboTopic->Clear();
    m_comboTopic->SetSelectedIndex(-1, true);
    getCodeDataObject(TUIComboBox, m_comboSubtopic, "comboSubtopic", false);
    registerMediatorObject(*m_comboSubtopic, true);
    m_comboSubtopic->Clear();
    m_comboSubtopic->SetSelectedIndex(-1, true);
    getCodeDataObject(TUIText, m_textComments, "textboxComments", false);
    registerMediatorObject(*m_textComments, true);
    ServiceUiUtil::clearText(*m_textComments);
    setIsUpdating(true);
}

SwgCuiTicketSubmission::NewTicket::~NewTicket()
{
    delete m_callback;
    m_callback = nullptr;
    m_buttonSubmit = nullptr;
    m_comboTopic = nullptr;
    m_comboSubtopic = nullptr;
    m_textComments = nullptr;
}

void SwgCuiTicketSubmission::NewTicket::onTicketsResponse(const bool &)  // thunk: this->performActivate
{
    performActivate();
}

void SwgCuiTicketSubmission::NewTicket::onCategoriesResponse(const bool &)
{
    performActivate();
}

void SwgCuiTicketSubmission::NewTicket::performActivate()
{
    m_categoriesEnabled = false;
    m_textComments->SetLocalText(UIString());
    if (CustomerServiceManager::getServiceCategoryList().empty())                           // no categories yet
    {
        m_comboTopic->Clear();
        m_comboTopic->AddItem(CuiStringIdsCustomerService::querying_server().localize(), std::string());
        m_comboTopic->SetSelectedIndex(0, true);
    }
    else if (CustomerServiceManager::getTicketList().size() < static_cast<unsigned int>(CustomerServiceManager::getMaximumNumberOfCustomerServiceTicketsAllowed()))
    {
        if (m_comboTopic->GetItemCount() < 2)
            fillCategories();
    }
    else
    {
        m_categoriesEnabled = false;                                     // the player has as many tickets as the server allows
        m_comboTopic->Clear();
        m_comboTopic->AddItem(CuiStringIdsCustomerService::category_ticket_limit().localize(), std::string());
        m_textComments->SetLocalText(CuiStringIdsCustomerService::ticket_limit_message().localize());
        m_comboTopic->SetSelectedIndex(0, true);
    }
    if (m_comboTopic->GetItemCount() > 1)
        m_categoriesEnabled = true;
    m_comboTopic->SetEnabled(m_categoriesEnabled);
    m_comboSubtopic->SetEnabled(m_categoriesEnabled);
    m_textComments->SetEnabled(m_categoriesEnabled);
    if (!m_categoriesEnabled)
    {
        m_comboSubtopic->Clear();
        m_comboSubtopic->SetSelectedIndex(-1, true);
    }
}

void SwgCuiTicketSubmission::NewTicket::addCategoryItems(UIComboBox &combo, const std::vector<CustomerServiceCategory> &categories)
{
    combo.Clear();
    for (std::vector<CustomerServiceCategory>::const_iterator it = categories.begin(); it != categories.end(); ++it)
        combo.AddItem(it->getCategoryName(), numberString(static_cast<int>(it->getCategoryId())));
    if (combo.GetItemCount() > 0)
        combo.SetSelectedIndex(0, true);
}

void SwgCuiTicketSubmission::NewTicket::fillCategories()
{
    const std::vector<CustomerServiceCategory> &categories = CustomerServiceManager::getServiceCategoryList();
    if (!categories.empty())
    {
        addCategoryItems(*m_comboTopic, categories);
        m_textComments->SetLocalText(UIString());
        OnGenericSelectionChanged(m_comboTopic);
        return;
    }
    m_comboTopic->Clear();
    m_comboTopic->AddItem(CuiStringIdsCustomerService::no_categories_found().localize(), std::string());
    m_comboTopic->SetSelectedIndex(0, true);
    m_comboSubtopic->Clear();
    m_comboSubtopic->SetSelectedIndex(-1, true);
    m_textComments->SetLocalText(CuiStringIdsCustomerService::server_no_connection().localize());
}

void SwgCuiTicketSubmission::NewTicket::updateSubCategories()
{
    if (m_comboTopic->GetItemCount() <= 0)
        return;
    const std::vector<CustomerServiceCategory> &categories = CustomerServiceManager::getServiceCategoryList();
    if (m_comboTopic->GetItemCount() != static_cast<int>(categories.size()))
        return;
    const long selected = m_comboTopic->GetSelectedIndex();
    if (selected < 0 || selected >= static_cast<long>(categories.size()))
        return;
    addCategoryItems(*m_comboSubtopic, categories[static_cast<size_t>(selected)].getSubCategories());
}

bool SwgCuiTicketSubmission::NewTicket::isCommunityStandardCategory(int categoryId)
{
    const std::vector<CustomerServiceCategory> &categories = CustomerServiceManager::getServiceCategoryList();
    for (std::vector<CustomerServiceCategory>::const_iterator it = categories.begin(); it != categories.end(); ++it)
        if (it->getCategoryName() == CuiStringIdsCustomerService::category_community_standard().localize() && categoryId == static_cast<int>(it->getCategoryId()))
            return true;
    return false;
}

void SwgCuiTicketSubmission::NewTicket::OnGenericSelectionChanged(UIWidget *context)
{
    if (context != m_comboTopic)
        return;
    updateSubCategories();
    const int categoryId = selectedId(*m_comboTopic);
    setHarassmentCategoryRequested(true);
    if (isCommunityStandardCategory(categoryId))
    {
        setHarassmentCategoryRequested(false);
        SwgCuiServiceHost::get().performAction("harassmentMessageFromKBSearch", Unicode::String());
    }
}

void SwgCuiTicketSubmission::NewTicket::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonSubmit)
        return;
    if (CustomerServiceManager::getTicketList().size() >= static_cast<unsigned int>(CustomerServiceManager::getMaximumNumberOfCustomerServiceTicketsAllowed()))
        return;
    const Unicode::String comments = Unicode::getTrim(m_textComments->GetLocalText());         // trims L" \n\r\t"
    if (comments.empty())
        return;
    Unicode::String playerName;
    if (!SwgCuiServiceHost::get().getPlayerName(playerName))             // dynamic_cast to ClientObject
        return;
    const int topic = selectedId(*m_comboTopic);
    const int subtopic = selectedId(*m_comboSubtopic);
    CustomerServiceManager::requestTicketCreation(Unicode::wideToNarrow(playerName), static_cast<unsigned int>(topic), static_cast<unsigned int>(subtopic), comments, Unicode::String());
    m_secondsToNextTicket = cs_secondsBetweenTickets;
    SwgCuiServiceHost::get().sendPrelocalizedChat(CuiStringIdsCustomerService::create_ticket_submitted().localize());
    ServiceUiUtil::clearText(*m_textComments);
}

void SwgCuiTicketSubmission::NewTicket::update(float deltaTimeSecs)
{
    if (0.0f < m_secondsToNextTicket)
        m_secondsToNextTicket = m_secondsToNextTicket - deltaTimeSecs;
    updateSubmitButton();
}

void SwgCuiTicketSubmission::NewTicket::updateSubmitButton()
{
    const bool room = CustomerServiceManager::getTicketList().size() < static_cast<unsigned int>(CustomerServiceManager::getMaximumNumberOfCustomerServiceTicketsAllowed());
    const bool enabled = getHarassmentCategoryRequested() && room && m_categoriesEnabled && m_secondsToNextTicket <= 0.0f;
    m_buttonSubmit->SetEnabled(enabled);
}
