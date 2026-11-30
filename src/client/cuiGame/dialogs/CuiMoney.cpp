// CuiMoney.cpp -- see CuiMoney.h.
#include "CuiMoney.h"

#include "ClientObject.h"
#include "CuiDialogsUtil.h"
#include "CuiManagersHost.h"
#include "Transceiver.h"
#include "UIPage.h"
#include "UIText.h"

CuiMoney::CuiMoney(UIPage &page)
: CuiMediator("CuiMoney", page),
  m_textCash(nullptr),
  m_textBank(nullptr),
  m_creature(),
  m_callback(new MessageDispatch::Callback)
{
    getCodeDataObject(TUIText, m_textCash, "textCash", false);       // Fatal "Unable to find CodeData object '%s' from '%s'"
    getCodeDataObject(TUIText, m_textBank, "textBank", false);
    m_textCash->SetPreLocalized(true);
    m_textBank->SetPreLocalized(true);
}

CuiMoney::~CuiMoney()
{
    delete m_callback;
    m_callback = nullptr;
    m_creature = NetworkId::cms_invalid;
    m_textCash = nullptr;
    m_textBank = nullptr;
}

void CuiMoney::performActivate()
{
    m_callback->connect(*this, &CuiMoney::onMoneyChanged, static_cast<ClientObject::Messages::BankBalance *>(nullptr));
    m_callback->connect(*this, &CuiMoney::onMoneyChanged, static_cast<ClientObject::Messages::CashBalance *>(nullptr));
    refresh();
}

void CuiMoney::performDeactivate()
{
    m_callback->disconnect(*this, &CuiMoney::onMoneyChanged, static_cast<ClientObject::Messages::BankBalance *>(nullptr));
    m_callback->disconnect(*this, &CuiMoney::onMoneyChanged, static_cast<ClientObject::Messages::CashBalance *>(nullptr));
}

void CuiMoney::onMoneyChanged(const ClientObject &object)
{
    if (object.getNetworkId() == m_creature)
        refresh();
}

void CuiMoney::refresh()
{
    ClientObject *const object = CuiManagersHost::get().findClientObject(m_creature);
    if (!object)
    {
        CuiDialogsUtil::clearText(*m_textBank);
        CuiDialogsUtil::clearText(*m_textCash);
        return;
    }
    const std::string bank = CuiDialogsUtil::itoa10(object->getBankBalance());
    m_textBank->SetLocalText(UIString(bank.begin(), bank.end()));
    const std::string cash = CuiDialogsUtil::itoa10(object->getCashBalance());
    m_textCash->SetLocalText(UIString(cash.begin(), cash.end()));
    getPage().ForcePackChildren();
}

void CuiMoney::setCreature(const NetworkId &creature)
{
    m_creature = creature;
    if (hasState(MS_active))                                                         // states & 0x800
        refresh();
}
