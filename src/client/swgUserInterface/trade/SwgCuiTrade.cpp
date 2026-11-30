// SwgCuiTrade.cpp -- see SwgCuiTrade.h.
#include "SwgCuiTrade.h"

#include "ClientSecureTradeManager.h"
#include "CuiManager.h"
#include "CuiStringIdsTrade.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "SwgCuiTradeHost.h"
#include "SwgCuiTradePanel.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include "CuiMediatorFactory.h"

namespace
{
    bool s_rangeChecked = false;
    float s_containerRange = 0.0f;

    const int c_menuTypeTradeStart = 8;   // Cui::MenuInfoTypes::TRADE_START (the 2005 numbering, hud/CuiMenuInfoTypes.h)

    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
float SwgCuiTrade::getContainerRange()
{
    if (!s_rangeChecked)
    {
        s_rangeChecked = true;
        float range = 0.0f;
        if (SwgCuiTradeHost::get().getRangeForMenuType(c_menuTypeTradeStart, range))
            s_containerRange = range * 1.5f;
        else
            Warning("SwgCuiInventory RadialMenuManager::getRangeForMenuType failed");
    }
    return s_containerRange;
}

void SwgCuiTrade::resetRangeForTests()
{
    s_rangeChecked = false;
    s_containerRange = 0.0f;
}

SwgCuiTrade::SwgCuiTrade(UIPage &page)
: CuiMediator("SwgCuiTrade", page),
  UIEventCallback(),
  m_panelSelf(nullptr),
  m_panelOther(nullptr),
  m_buttonCancel(nullptr),
  m_buttonOk(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_timeSinceLastRangeCheck(0.0f),
  m_textWaiting(nullptr)
{
    getContainerRange();

    {
        UIPage *selfPage = nullptr;
        getCodeDataObject(TUIPage, selfPage, "self", false);
        m_panelSelf = new Panel(*selfPage);
        m_panelSelf->fetch();
        m_panelSelf->setIsSelf(true);
    }

    {
        UIPage *otherPage = nullptr;
        getCodeDataObject(TUIPage, otherPage, "other", true);                         // optional
        if (otherPage)
        {
            m_panelOther = new Panel(*otherPage);
            m_panelOther->fetch();
            m_panelOther->setIsSelf(false);
        }
    }

    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIText, m_textWaiting, "textWaiting", false);

    m_textWaiting->SetPreLocalized(true);
    clearText(*m_textWaiting);
    m_textWaiting->SetVisible(false);                                                 // vtable +0xb4

    setState(MS_closeable);
    setSettingsAutoSizeLocation(true, true);
}

SwgCuiTrade::~SwgCuiTrade()
{
    delete m_callback;
    m_callback = nullptr;

    m_panelSelf->release();
    m_panelSelf = nullptr;
    if (m_panelOther)
    {
        m_panelOther->release();
        m_panelOther = nullptr;
    }
    m_buttonCancel = nullptr;
    m_buttonOk = nullptr;
}

SwgCuiTrade *SwgCuiTrade::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/pda.trade");
    if (!dupe)
        return nullptr;
    dupe->Center();
    return new SwgCuiTrade(*dupe);
}

void SwgCuiTrade::performActivate()
{
    CuiManager::requestPointer(true);

    m_callback->connect(*this, &SwgCuiTrade::onAbort, static_cast<ClientSecureTradeManager::Messages::AbortTrade *>(nullptr));
    m_callback->connect(*this, &SwgCuiTrade::onBeginTrade, static_cast<ClientSecureTradeManager::Messages::BeginTrade *>(nullptr));
    m_callback->connect(*this, &SwgCuiTrade::onGiveMoney, static_cast<ClientSecureTradeManager::Messages::GiveMoney *>(nullptr));
    m_callback->connect(*this, &SwgCuiTrade::onAccept, static_cast<ClientSecureTradeManager::Messages::Accept *>(nullptr));
    m_callback->connect(*this, &SwgCuiTrade::onRequestVerify, static_cast<ClientSecureTradeManager::Messages::RequestVerify *>(nullptr));
    m_callback->connect(*this, &SwgCuiTrade::onComplete, static_cast<ClientSecureTradeManager::Messages::Complete *>(nullptr));

    m_buttonCancel->AddCallback(this);
    m_buttonOk->AddCallback(this);

    m_panelSelf->activate();
    if (m_panelOther)
        m_panelOther->activate();

    reset();
    setIsUpdating(true);
}

void SwgCuiTrade::performDeactivate()
{
    setIsUpdating(false);
    CuiManager::requestPointer(false);

    m_callback->disconnect(*this, &SwgCuiTrade::onAbort, static_cast<ClientSecureTradeManager::Messages::AbortTrade *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiTrade::onBeginTrade, static_cast<ClientSecureTradeManager::Messages::BeginTrade *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiTrade::onGiveMoney, static_cast<ClientSecureTradeManager::Messages::GiveMoney *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiTrade::onAccept, static_cast<ClientSecureTradeManager::Messages::Accept *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiTrade::onRequestVerify, static_cast<ClientSecureTradeManager::Messages::RequestVerify *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiTrade::onComplete, static_cast<ClientSecureTradeManager::Messages::Complete *>(nullptr));

    m_buttonCancel->RemoveCallback(this);
    m_buttonOk->RemoveCallback(this);

    m_panelSelf->deactivate();
    if (m_panelOther)
        m_panelOther->deactivate();
}

bool SwgCuiTrade::close()
{
    ClientSecureTradeManager::abortTrade();
    deactivate();
    return false;
}

void SwgCuiTrade::reset()
{
    SwgCuiTradeHost &host = SwgCuiTradeHost::get();

    m_textWaiting->SetVisible(false);

    int moneySelf = 0;
    int moneyOther = 0;
    bool okSelf = false;
    bool okOther = false;
    ClientSecureTradeManager::getMoney(moneySelf, moneyOther);
    ClientSecureTradeManager::getAccepted(okSelf, okOther);

    m_panelSelf->reset(moneySelf, okSelf);
    if (m_panelOther)                                                                 // the original calls reset on the other panel without a test
        m_panelOther->reset(moneyOther, okOther);

    Unicode::String name;
    host.getPlayerName(name);                                                         // Game::getClientPlayer
    m_panelSelf->setName(name);

    if (m_panelOther)
    {
        const SwgCuiTradeHost::OtherFacts other = host.getOtherFacts();
        m_panelOther->setName(other.exists ? other.name : Unicode::String());
    }

    m_buttonOk->SetEnabled(okSelf && okOther);
}

void SwgCuiTrade::onBeginTrade(const bool &)
{
    reset();
}

// only the partner's money text follows the message (the player's own text box is what the player typed)
void SwgCuiTrade::onGiveMoney(const int &)
{
    int moneySelf = 0;
    int moneyOther = 0;
    ClientSecureTradeManager::getMoney(moneySelf, moneyOther);
    if (m_panelOther)
        m_panelOther->updateMoney(moneyOther);
}

void SwgCuiTrade::onAccept(const bool &)
{
    bool okSelf = false;
    bool okOther = false;
    ClientSecureTradeManager::getAccepted(okSelf, okOther);

    m_panelSelf->updateAccepted(okSelf);
    if (m_panelOther)
        m_panelOther->updateAccepted(okOther);

    m_buttonOk->SetEnabled(okSelf && okOther);

    if (m_textWaiting->IsVisible())
        m_textWaiting->SetVisible(okSelf && okOther);
}

void SwgCuiTrade::onRequestVerify(const bool &)
{
}

// deactivate, then CuiSecureTradeManager::onCompleted = the "complete" system message
void SwgCuiTrade::onComplete(const bool &)
{
    deactivate();
    SwgCuiTradeHost::get().sendSystemMessage(CuiStringIdsTrade::complete().localize());       // this TU's copy of ui_trade:complete
}

void SwgCuiTrade::onAbort(const bool &)
{
    deactivate();
    SwgCuiTradeHost::get().showInfoBox(CuiStringIdsTrade::aborted().localize());      // this TU's copy of ui_trade:aborted
}

void SwgCuiTrade::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonCancel)
    {
        close();                                                                      // vtable slot 2
        return;
    }
    if (context != m_buttonOk)
        return;

    SwgCuiTradeHost &host = SwgCuiTradeHost::get();
    if (!m_panelSelf->isMoneyOk())
    {
        const int money = m_panelSelf->checkMoneyValidity();
        Unicode::String result;
        CuiStringVariablesManager::process(CuiStringIdsTrade::err_not_enough_money(), Unicode::String(), Unicode::String(), Unicode::String(), money, 0.0f, result);
        host.showInfoBox(CuiStringIdsTrade::err_not_enough_money().localize());
        return;
    }

    ClientSecureTradeManager::verifyTrade();

    const SwgCuiTradeHost::OtherFacts other = host.getOtherFacts();
    Unicode::String str;
    CuiStringVariablesManager::process(CuiStringIdsTrade::waiting_complete_prose(), other.exists ? other.name : Unicode::String(), Unicode::String(), Unicode::String(), str);
    m_textWaiting->SetVisible(true);
    m_textWaiting->SetLocalText(str);
}

void SwgCuiTrade::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    // fld dt; fadd [+0x9c]; fst [+0x9c]; fcomp 2.4f: the comparison uses the register sum (rounded to the precision control), not the stored float
    const X87::Rounder q;
    const double elapsed = q(static_cast<double>(deltaTimeSecs) + static_cast<double>(m_timeSinceLastRangeCheck));
    m_timeSinceLastRangeCheck = static_cast<float>(elapsed);
    if (elapsed > static_cast<double>(2.4f))
    {
        m_timeSinceLastRangeCheck = 0.0f;

        SwgCuiTradeHost &host = SwgCuiTradeHost::get();
        const SwgCuiTradeHost::OtherFacts other = host.getOtherFacts();
        if (!other.exists)
        {
            Unicode::String result;
            CuiStringVariablesManager::process(CuiStringIdsTrade::target_lost(), Unicode::String(), Unicode::String(), Unicode::String(), result);
            host.sendSystemMessage(result);
            closeThroughWorkspace();
            return;
        }

        // fld radius; fsubr distance; fcomp: the difference is a register value (rounded to the precision control) compared with the float range
        if (other.playerExists && q(static_cast<double>(other.distance) - static_cast<double>(other.appearanceRadius)) > static_cast<double>(s_containerRange))
        {
            Unicode::String result;
            CuiStringVariablesManager::process(CuiStringIdsTrade::out_of_range_prose(), Unicode::String(), other.name, Unicode::String(), result);
            host.sendSystemMessage(result);
            closeThroughWorkspace();
        }
    }
}
