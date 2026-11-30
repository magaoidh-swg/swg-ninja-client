// SwgCuiHarassmentReport.cpp -- see SwgCuiHarassmentReport.h.
#include "SwgCuiHarassmentReport.h"

#include "CuiStringIdsCustomerService.h"
#include "CustomerServiceManager.h"
#include "ServiceHost.h"
#include "ServiceUiUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

namespace
{
    const float cs_dotInterval = 0.5f;
    const float cs_verifyTimeout = 30.0f;
}

SwgCuiHarassmentReport::SwgCuiHarassmentReport(UIPage &page)
: CuiMediator("SwgCuiHarassmentReport", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),                          // a 0x10 byte object
  m_buttonSubmit(nullptr),
  m_buttonCancel(nullptr),
  m_buttonVerifyName(nullptr),
  m_textVerifyName(nullptr),
  m_textBoxPlayerName(nullptr),
  m_textComments(nullptr),
  m_verifiedName(),
  m_verifying(false),
  m_dotTimer(0.0f),
  m_dots(),
  m_elapsed(0.0f)
{
    // the verification answer: the receiver with the member thunk -> onVerifyResponse (Callback::connect)
    m_callback->connect(*this, &SwgCuiHarassmentReport::onVerifyResponse, static_cast<CommunityManager::Messages::RequestVerifyPlayerNameResponse *>(nullptr));

    getCodeDataObject(TUIButton, m_buttonSubmit, "buttonSubmit", false);
    registerMediatorObject(*m_buttonSubmit, true);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    registerMediatorObject(*m_buttonCancel, true);
    getCodeDataObject(TUIButton, m_buttonVerifyName, "buttonVerifyName", false);
    registerMediatorObject(*m_buttonVerifyName, true);
    getCodeDataObject(TUIText, m_textVerifyName, "textVerifyName", false);
    registerMediatorObject(*m_textVerifyName, true);
    getCodeDataObject(TUITextbox, m_textBoxPlayerName, "textBoxPlayerName", false);
    registerMediatorObject(*m_textBoxPlayerName, true);
    m_textBoxPlayerName->SetLocalText(UIString());                       // textbox, the empty static
    getCodeDataObject(TUIText, m_textComments, "textComments", false);
    registerMediatorObject(*m_textComments, true);
    ServiceUiUtil::clearText(*m_textComments);

    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiHarassmentReport::~SwgCuiHarassmentReport()
{
    delete m_callback;                                                  // vtable +0 (deleting)
    m_callback = nullptr;
    m_buttonSubmit = nullptr;
    m_buttonCancel = nullptr;
    m_buttonVerifyName = nullptr;
    m_textVerifyName = nullptr;
    m_textBoxPlayerName = nullptr;
    m_textComments = nullptr;
}

UIWidget *SwgCuiHarassmentReport::getButtonSubmit() const { return m_buttonSubmit; }
UIWidget *SwgCuiHarassmentReport::getButtonCancel() const { return m_buttonCancel; }
UIWidget *SwgCuiHarassmentReport::getButtonVerifyName() const { return m_buttonVerifyName; }

void SwgCuiHarassmentReport::performActivate()                          // tail call UIWidget::SetFocus on the name box
{
    if (m_textBoxPlayerName)
        m_textBoxPlayerName->SetFocus();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHarassmentReport::findHarassmentCategory(unsigned int &categoryId, unsigned int &subCategoryId)
{
    categoryId = 0;
    subCategoryId = 0;
    const CustomerServiceManager::TicketCategoryList &categories = CustomerServiceManager::getServiceCategoryList();
    for (CustomerServiceManager::TicketCategoryList::const_iterator it = categories.begin(); it != categories.end(); ++it)
    {
        if (it->getCategoryName() != CuiStringIdsCustomerService::category_community_standard().localize())
            continue;
        categoryId = it->getCategoryId();
        const Unicode::String harassment = CuiStringIdsCustomerService::category_harassment().localize();
        for (std::vector<CustomerServiceCategory>::const_iterator sub = it->getSubCategories().begin(); sub != it->getSubCategories().end(); ++sub)
        {
            if (sub->getCategoryName() == harassment)
            {
                subCategoryId = sub->getCategoryId();
                return;
            }
        }
        return;
    }
}

void SwgCuiHarassmentReport::verifyName()
{
    m_verifying = true;
    m_elapsed = 0.0f;
    m_dotTimer = 0.0f;
    m_dots.clear();                                                     // assigned the empty static
    if (m_textBoxPlayerName)
        CommunityManager::requestVerifyPlayerName(m_textBoxPlayerName->GetLocalText());
    setIsUpdating(true);
}

void SwgCuiHarassmentReport::onVerifyResponse(const CommunityManager::Messages::RequestVerifyPlayerNameResponse::Response &response)
{
    if (!m_verifying)
        return;
    setIsUpdating(false);
    m_verifying = false;
    if (!response.first)
    {
        m_textVerifyName->SetLocalText(CuiStringIdsCustomerService::harassment_verify_failed().localize());
        return;
    }
    m_verifiedName = response.second;
    m_textVerifyName->SetLocalText(CuiStringIdsCustomerService::harassment_verify_success().localize());
}

void SwgCuiHarassmentReport::update(float deltaTimeSecs)
{
    m_elapsed = deltaTimeSecs + m_elapsed;
    const float remaining = m_dotTimer - deltaTimeSecs;
    m_dotTimer = remaining;
    if (remaining <= 0.0f)
    {
        m_dotTimer = cs_dotInterval;
        if (m_dots.size() < 3)
            m_dots += Unicode::narrowToWide(".");                       // a function-local static "." in the original, appended
        else
            m_dots.clear();
        m_textVerifyName->SetLocalText(CuiStringIdsCustomerService::harassment_waiting_for_response().localize() + m_dots);
    }
    if (cs_verifyTimeout < m_elapsed)
        onVerifyResponse(CommunityManager::Messages::RequestVerifyPlayerNameResponse::Response(false, Unicode::String()));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiHarassmentReport::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Keystroke == UIMessage::Enter && context == m_textBoxPlayerName)
    {
        if (msg.Type == UIMessage::KeyUp)
            verifyName();
        return false;
    }
    return true;
}

void SwgCuiHarassmentReport::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonSubmit)
    {
        if (!m_verifiedName.empty())
        {
            if (Unicode::getTrim(m_textBoxPlayerName->GetLocalText()) == m_verifiedName)
            {
                Unicode::String playerName;
                if (SwgCuiServiceHost::get().getPlayerName(playerName))   // dynamic_cast to ClientObject
                {
                    unsigned int categoryId = 0;
                    unsigned int subCategoryId = 0;
                    findHarassmentCategory(categoryId, subCategoryId);
                    CustomerServiceManager::requestTicketCreation(Unicode::wideToNarrow(playerName), categoryId, subCategoryId,
                                                                  Unicode::getTrim(m_textComments->GetLocalText()), m_verifiedName);
                    m_textBoxPlayerName->SetLocalText(UIString());
                    m_textComments->SetLocalText(UIString());
                    m_verifiedName.clear();
                    close();                                              // vtable +8
                }
                return;
            }
        }
        SwgCuiServiceHost::get().createInfoBox(CuiStringIdsCustomerService::harassment_verify_needed().localize());
        return;
    }
    if (context == m_buttonVerifyName)
    {
        verifyName();
        return;
    }
    if (context == m_buttonCancel)
        close();
}
