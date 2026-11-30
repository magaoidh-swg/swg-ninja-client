// SwgCuiAuctionBid.cpp -- see SwgCuiAuctionBid.h.
#include "SwgCuiAuctionBid.h"

#include "AuctionManagerClient.h"
#include "AuctionManagerClientData.h"
#include "CuiAuctionManager.h"
#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsAuction.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "SwgCuiAuctionHost.h"
#include "SwgCuiAuctionTransactions.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUtils.h"

#include <algorithm>

const char *const SwgCuiAuctionBid::MediatorName = "WS_AuctionBid";
const char *const SwgCuiAuctionBid::PagePath = "/Auction.AuctionBid";

SwgCuiAuctionBid::SwgCuiAuctionBid(UIPage &page)
: CuiMediator("SwgCuiAuctionBid", page),
  UIEventCallback(),
  m_textItemName(nullptr),
  m_textHighBid(nullptr),
  m_textboxBid(nullptr),
  m_textboxProxyBid(nullptr),
  m_buttonCancel(nullptr),
  m_buttonOk(nullptr),
  m_ignoreTextbox(false),
  m_highBid(0),
  m_callback(new MessageDispatch::Callback),
  m_messageBox(nullptr)
{
    setState(MS_closeable);                                                         // the constructor sets flag bits 0x4 and 0x4000 of the mediator state word
    setState(MS_closeDeactivates);

    getCodeDataObject(TUIText, m_textItemName, "textItemName", false);
    getCodeDataObject(TUIText, m_textHighBid, "textHighBid", false);
    getCodeDataObject(TUITextbox, m_textboxBid, "textboxBid", false);
    getCodeDataObject(TUITextbox, m_textboxProxyBid, "textboxProxyBid", false);     // the type test, Fatal("Unable to find CodeData object")
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);            // type 0xe
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);

    m_textHighBid->SetPreLocalized(true);
    m_textItemName->SetPreLocalized(true);

    registerMediatorObject(*m_textItemName, true);
    registerMediatorObject(*m_textHighBid, true);
    registerMediatorObject(*m_textboxBid, true);
    registerMediatorObject(*m_textboxProxyBid, true);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_buttonOk, true);
}

SwgCuiAuctionBid::~SwgCuiAuctionBid()
{
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiAuctionBid::performActivate()
{
    float range = 0.0f;
    if (SwgCuiAuctionHost::get().getRangeForMenuType(SwgCuiAuctionTransactions::c_menuTypeTerminalAuctionUse, range))
    {
        setAssociatedObjectId(AuctionManagerClient::getMarketObjectId());
        setMaxRangeFromObject(range);
    }

    CuiManager::requestPointer(true);

    m_callback->connect(*this, &SwgCuiAuctionBid::onAuctionToBidOnChanged, static_cast<AuctionManagerClient::Messages::AuctionToBidOnChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiAuctionBid::onAuctionBidResponse, static_cast<AuctionManagerClient::Messages::BidResponse *>(nullptr));

    onAuctionToBidOnChanged(AuctionManagerClient::getAuctionToBidOn());                                                    // the payload is not read

    setIsUpdating(true);
}

void SwgCuiAuctionBid::performDeactivate()
{
    CuiManager::requestPointer(false);

    m_callback->disconnect(*this, &SwgCuiAuctionBid::onAuctionToBidOnChanged, static_cast<AuctionManagerClient::Messages::AuctionToBidOnChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAuctionBid::onAuctionBidResponse, static_cast<AuctionManagerClient::Messages::BidResponse *>(nullptr));

    if (m_messageBox)
        m_messageBox->closeMessageBox();
    m_messageBox = nullptr;

    setIsUpdating(false);
}

// NetworkId::cms_invalid into CuiAuctionManager::setLastContainerItemId, then CuiMediator::close
bool SwgCuiAuctionBid::close()
{
    CuiAuctionManager::setLastContainerItemId(NetworkId::cms_invalid);
    return CuiMediator::close();
}

void SwgCuiAuctionBid::OnTextboxChanged(UIWidget *)
{
}

void SwgCuiAuctionBid::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        ok();
    else if (context == m_buttonCancel)
        closeThroughWorkspace();
}

void SwgCuiAuctionBid::ok()
{
    const int value = m_textboxBid->GetNumericIntegerValue();
    const int proxyBid = m_textboxProxyBid->GetNumericIntegerValue();

    if (value <= m_highBid)
    {
        SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_bid_invalid().localize());
        return;
    }

    const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(AuctionManagerClient::getAuctionToBidOn());
    if (!data)
    {
        SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_bid_invalid_item().localize());
        deactivate();
        return;
    }

    int cash = 0;
    int bank = 0;
    SwgCuiAuctionHost::get().getPlayerMoney(cash, bank);
    if (proxyBid > cash + bank)
    {
        SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_bid_not_enough_money().localize());
        return;
    }

    AuctionManagerClient::makeBid(AuctionHeader::itemId(data->header), value, proxyBid, false);                            // &data->header.itemId, value, proxyBid, 0

    if (m_messageBox)
        m_messageBox->closeMessageBox();

    m_messageBox = CuiMessageBox::createMessageBox(CuiStringIdsAuction::waiting_bid().localize(), nullptr, true, false);
    if (m_messageBox)                                                                                                      // (the original does not test: its /MsgBox page always exists)
        m_callback->connect(m_messageBox->getTransceiverClosed(), *this, &SwgCuiAuctionBid::onMessageBoxClosed);
}

void SwgCuiAuctionBid::onAuctionToBidOnChanged(const AuctionManagerClient::Messages::AuctionToBidOnChanged::Payload &)
{
    const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(AuctionManagerClient::getAuctionToBidOn());
    if (!data)
    {
        Warning("bad bid id");
    }
    else if (data->header.byte20 == 0)                                      // data + 0x28: the instant sale ("buy now") flag; an instant sale is bought through WS_AuctionBuy
    {
        m_highBid = data->header.highBid;                                   // data + 0x20

        UIString str;
        UIUtils::FormatInteger(str, m_highBid);
        m_textHighBid->SetLocalText(str);

        const int bid = m_highBid + std::max(10, m_highBid * 10 / 100);
        UIUtils::FormatInteger(str, bid);
        m_textboxBid->SetLocalText(str);
        m_textboxBid->MoveCaratToEndOfLine();

        const int proxyBid = m_highBid + std::max(20, m_highBid * 20 / 100);
        UIUtils::FormatInteger(str, proxyBid);
        m_textboxProxyBid->SetLocalText(str);
        m_textboxProxyBid->MoveCaratToEndOfLine();

        data->constructLocalizedName(str);
        m_textItemName->SetLocalText(str);

        UIBaseObject *const parent = getPage().GetParent();                 // [page + 0x14]
        if (parent)
            parent->MoveChild(&getPage(), UIBaseObject::Top);               // vtable +0x64 (page, 2)

        m_textboxBid->SetFocus();
        return;
    }

    deactivate();
}

void SwgCuiAuctionBid::onMessageBoxClosed(const CuiMessageBox &box)
{
    if (&box == m_messageBox)
        m_messageBox = nullptr;

    getPage().SetFocus();                                                   // on [this + 0x10]
}

void SwgCuiAuctionBid::onAuctionBidResponse(const AuctionManagerClient::Messages::BidResponse::Payload &result)
{
    if (m_messageBox)
        m_messageBox->closeMessageBox();

    SwgCuiAuctionTransactions::infoBox(result.second.second);

    if (result.second.first == 0)
        deactivate();
}

// the first time a container is offered the player is told its contents cannot be viewed before the purchase
void SwgCuiAuctionBid::update(float)
{
    if (CuiAuctionManager::getLastContainerItemId() == AuctionManagerClient::getAuctionToBidOn())
        return;

    CuiAuctionManager::setLastContainerItemId(AuctionManagerClient::getAuctionToBidOn());

    const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(AuctionManagerClient::getAuctionToBidOn());
    if (data && SwgCuiAuctionTransactions::isContainerItemType(data->header.itemType))                                     // +0x6c: 0x2005 or 0x2015
    {
        CuiStringVariablesData variables;
        variables.targetName = data->header.itemName;                                                                      // the item name (data + 0x10), copied
        Unicode::String text;
        CuiStringVariablesManager::process(CuiStringIdsAuction::container_warning_prose(), variables, text);
        CuiMessageBox *const box = CuiMessageBox::createInfoBox(text, nullptr, true);
        if (box)
            m_callback->connect(box->getTransceiverClosed(), *this, &SwgCuiAuctionBid::onMessageBoxClosed);
    }
}
