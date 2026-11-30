// SwgCuiTradePanel.cpp -- SwgCuiTrade::Panel, see SwgCuiTradePanel.h.
#include "SwgCuiTradePanel.h"

#include "ClientObject.h"
#include "ClientSecureTradeManager.h"
#include "CuiDragInfo.h"
#include "CuiStringIdsTrade.h"
#include "SwgCuiContainerProviderTrade.h"
#include "SwgCuiTradeHost.h"
#include "Transceiver.h"
#include "UICheckbox.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

SwgCuiTrade::Panel::Panel(UIPage &page)
: CuiMediator("SwgCuiTrade::Panel", page),
  UIEventCallback(),
  m_info(nullptr),
  m_checkbox(nullptr),
  m_text(nullptr),
  m_textboxMoney(nullptr),
  m_isSelf(false),
  m_ignoreCheck(false),
  m_ignoreMoney(false),
  m_callback(new MessageDispatch::Callback),
  m_containerProvider(new SwgCuiContainerProviderTrade),
  m_container(nullptr),
  m_colorTextboxMoney(),
  m_moneyOk(false)
{
    SwgCuiTradeHost &host = SwgCuiTradeHost::get();

    {
        UIPage *containerPage = nullptr;
        getCodeDataObject(TUIPage, containerPage, "container", false);
        m_container = host.createContainerView(*containerPage);              // new SwgCuiInventoryContainer(page, 0) + fetch
        if (m_container)
            m_container->setContainerProvider(m_containerProvider);
    }

    {
        UIPage *infoPage = nullptr;
        getCodeDataObject(TUIPage, infoPage, "info", false);
        m_info = host.createInfoView(*infoPage);                             // new SwgCuiInventoryInfo(page, 0) + fetch
    }

    getCodeDataObject(TUICheckbox, m_checkbox, "checkbox", false);           // FATAL when missing
    getCodeDataObject(TUIText, m_text, "text", false);
    getCodeDataObject(TUITextbox, m_textboxMoney, "textboxMoney", false);

    if (m_container && m_container->getVolumePage())
        registerMediatorObject(*m_container->getVolumePage(), true);
    registerMediatorObject(*m_checkbox, true);
    registerMediatorObject(*m_textboxMoney, true);

    if (m_info && m_container)
        m_info->connectToSelection(*m_container);

    m_checkbox->SetEnabled(false);
    m_textboxMoney->SetEnabled(false);

    m_colorTextboxMoney = m_textboxMoney->GetTextColor();                     // +0x19c
}

SwgCuiTrade::Panel::~Panel()
{
    if (m_info && m_container)
        m_info->disconnectFromSelection(*m_container);

    delete m_container;                                                       // release
    m_container = nullptr;
    delete m_containerProvider;                                               // deleting destructor (slot 7)
    m_containerProvider = nullptr;
    delete m_callback;
    m_callback = nullptr;
    delete m_info;
    m_info = nullptr;
    m_checkbox = nullptr;
    m_text = nullptr;
    m_textboxMoney = nullptr;
}

void SwgCuiTrade::Panel::performActivate()
{
    m_moneyOk = true;
    checkMoneyValidity();
    if (m_info)
        m_info->activate();
    if (m_container)
        m_container->activate();

    if (m_isSelf)
        m_callback->connect(*this, &SwgCuiTrade::Panel::onBalanceChanged, static_cast<ClientObject::Messages::CashBalance *>(nullptr));

    reset(0, false);
}

void SwgCuiTrade::Panel::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiTrade::Panel::onBalanceChanged, static_cast<ClientObject::Messages::CashBalance *>(nullptr));
    if (m_info)
        m_info->deactivate();
    if (m_container)
        m_container->deactivate();
}

void SwgCuiTrade::Panel::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
}

// the money the player typed is offered (clamped by the balance test)
void SwgCuiTrade::Panel::OnTextboxChanged(UIWidget *context)
{
    if (context == m_textboxMoney && !m_ignoreMoney && m_isSelf)
    {
        const int val = checkMoneyValidity();
        ClientSecureTradeManager::giveMoney(val);
    }
}

void SwgCuiTrade::Panel::OnVolumePageSelectionChanged(UIWidget *)
{
}

void SwgCuiTrade::Panel::OnCheckboxSet(UIWidget *context)
{
    if (context == m_checkbox)
        updateAcceptedFromControl(m_checkbox->IsChecked());
}

void SwgCuiTrade::Panel::OnCheckboxUnset(UIWidget *context)
{
    if (context == m_checkbox)
        updateAcceptedFromControl(m_checkbox->IsChecked());
}

// a double click on an offered object examines it
bool SwgCuiTrade::Panel::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (m_container && context && context->GetParent() == m_container->getVolumePage() && msg.Type == UIMessage::LeftMouseDoubleClick)
    {
        const CuiDragInfo cdinfo(*context);
        if (cdinfo.type == CuiDragInfoTypes::CDIT_object)
        {
            const ClientObject *const obj = cdinfo.getClientObject();
            if (obj)
                SwgCuiTradeHost::get().performAction("examine", Unicode::narrowToWide(obj->getNetworkId().getValueString()));   // CuiActions::examine
        }
    }
    return true;
}

void SwgCuiTrade::Panel::reset(int money, bool ok)
{
    m_containerProvider->setContentDirty(true);
    updateMoney(money);
    updateAccepted(ok);
}

void SwgCuiTrade::Panel::updateMoney(int money)
{
    m_ignoreMoney = true;
    UIString str;
    UIUtils::FormatInteger(str, money);
    m_textboxMoney->SetLocalText(str);
    m_ignoreMoney = false;
}

void SwgCuiTrade::Panel::updateAccepted(bool ok)
{
    m_ignoreCheck = true;
    m_checkbox->SetChecked(ok, true);
    m_ignoreCheck = false;
}

void SwgCuiTrade::Panel::setIsSelf(bool self)
{
    m_checkbox->SetEnabled(self);
    m_textboxMoney->SetEnabled(self);
    if (m_isSelf != self)
        m_isSelf = self;
    m_containerProvider->setIsSelf(self);
    if (!self)
        m_checkbox->SetText(CuiStringIdsTrade::acceptable_other().localize());
}

void SwgCuiTrade::Panel::updateAcceptedFromControl(bool b)
{
    if (!m_ignoreCheck && m_isSelf)
    {
        if (b)
            ClientSecureTradeManager::acceptTrade();
        else
            ClientSecureTradeManager::unacceptTrade();
    }
}

void SwgCuiTrade::Panel::setName(const Unicode::String &name)
{
    m_text->SetText(name);
}

void SwgCuiTrade::Panel::setAccepted(bool b)
{
    m_checkbox->SetChecked(b, true);
}

int SwgCuiTrade::Panel::checkMoneyValidity()
{
    const int val = m_textboxMoney->GetNumericIntegerValue();

    if (m_isSelf)
    {
        int cash = 0;
        int bank = 0;
        SwgCuiTradeHost &host = SwgCuiTradeHost::get();
        host.getPlayerMoney(cash, bank);

        if (cash < val)
        {
            m_checkbox->SetChecked(false, true);
            m_checkbox->SetEnabled(false);
            if (m_moneyOk)
            {
                host.sendSystemMessage(CuiStringIdsTrade::err_not_enough_money().localize());
                m_textboxMoney->Ding();
                m_moneyOk = false;
            }
        }
        else
        {
            m_checkbox->SetEnabled(true);
            m_textboxMoney->SetTextColorOverride(false);
            m_moneyOk = true;
        }
    }
    return val;
}

void SwgCuiTrade::Panel::onBalanceChanged(const ClientObject &)
{
    if (m_isSelf)
        checkMoneyValidity();
}
