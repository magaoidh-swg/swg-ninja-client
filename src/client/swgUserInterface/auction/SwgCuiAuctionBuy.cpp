// SwgCuiAuctionBuy.cpp -- see SwgCuiAuctionBuy.h.
#include "SwgCuiAuctionBuy.h"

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
#include "UIUtils.h"

const char *const SwgCuiAuctionBuy::MediatorName = "WS_AuctionBuy";
const char *const SwgCuiAuctionBuy::PagePath = "/Auction.AuctionBuy";

SwgCuiAuctionBuy::SwgCuiAuctionBuy(UIPage &page)
: CuiMediator("SwgCuiAuctionBuy", page),
  UIEventCallback(),
  m_textItemName(nullptr),
  m_textInstant(nullptr),
  m_buttonCancel(nullptr),
  m_buttonOk(nullptr),
  m_price(0),
  m_callback(new MessageDispatch::Callback),
  m_messageBox(nullptr)
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);

    getCodeDataObject(TUIText, m_textItemName, "textItemName", false);              // the type test (0x23), Fatal("Unable to find CodeData object")
    getCodeDataObject(TUIText, m_textInstant, "textInstant", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);

    m_textInstant->SetPreLocalized(true);
    m_textItemName->SetPreLocalized(true);

    registerMediatorObject(*m_textItemName, true);
    registerMediatorObject(*m_textInstant, true);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_buttonOk, true);
}

SwgCuiAuctionBuy::~SwgCuiAuctionBuy()
{
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiAuctionBuy::performActivate()
{
    float range = 0.0f;
    if (SwgCuiAuctionHost::get().getRangeForMenuType(SwgCuiAuctionTransactions::c_menuTypeTerminalAuctionUse, range))
    {
        setAssociatedObjectId(AuctionManagerClient::getMarketObjectId());
        setMaxRangeFromObject(range);
    }

    CuiManager::requestPointer(true);

    m_callback->connect(*this, &SwgCuiAuctionBuy::onAuctionToBidOnChanged, static_cast<AuctionManagerClient::Messages::AuctionToBidOnChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiAuctionBuy::onAuctionBuyResponse, static_cast<AuctionManagerClient::Messages::BidResponse *>(nullptr));

    onAuctionToBidOnChanged(AuctionManagerClient::getAuctionToBidOn());

    setIsUpdating(true);
}

void SwgCuiAuctionBuy::performDeactivate()
{
    CuiManager::requestPointer(false);

    m_callback->disconnect(*this, &SwgCuiAuctionBuy::onAuctionToBidOnChanged, static_cast<AuctionManagerClient::Messages::AuctionToBidOnChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAuctionBuy::onAuctionBuyResponse, static_cast<AuctionManagerClient::Messages::BidResponse *>(nullptr));

    if (m_messageBox)
        m_messageBox->closeMessageBox();
    m_messageBox = nullptr;

    setIsUpdating(false);
}

// setLastContainerItemId(NetworkId::cms_invalid), then CuiMediator::close
bool SwgCuiAuctionBuy::close()
{
    CuiAuctionManager::setLastContainerItemId(NetworkId::cms_invalid);
    return CuiMediator::close();
}

void SwgCuiAuctionBuy::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        ok();
    else if (context == m_buttonCancel)
        closeThroughWorkspace();
}

void SwgCuiAuctionBuy::ok()
{
    int cash = 0;
    int bank = 0;
    SwgCuiAuctionHost::get().getPlayerMoney(cash, bank);

    const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(AuctionManagerClient::getAuctionToBidOn());
    if (!data)
    {
        SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_bid_invalid_item().localize());
        deactivate();
        return;
    }

    if (cash + bank < m_price)
    {
        SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_buy_not_enough_money().localize());
        return;
    }

    AuctionManagerClient::makeBid(AuctionHeader::itemId(data->header), m_price, m_price, true);                            // &data->header.itemId, price, price, 1

    if (m_messageBox)
        m_messageBox->closeMessageBox();

    m_messageBox = CuiMessageBox::createMessageBox(CuiStringIdsAuction::waiting_buy().localize(), nullptr, true, false);
    if (m_messageBox)
        m_callback->connect(m_messageBox->getTransceiverClosed(), *this, &SwgCuiAuctionBuy::onMessageBoxClosed);
}

void SwgCuiAuctionBuy::onAuctionToBidOnChanged(const AuctionManagerClient::Messages::AuctionToBidOnChanged::Payload &)
{
    const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(AuctionManagerClient::getAuctionToBidOn());
    if (!data)
    {
        Warning("bad bid id");
    }
    else if (data->header.byte20 != 0)                                      // data + 0x28: only an instant sale is bought here
    {
        UIString str;
        data->constructLocalizedName(str);
        m_textItemName->SetLocalText(str);

        UIBaseObject *const parent = getPage().GetParent();
        if (parent)
            parent->MoveChild(&getPage(), UIBaseObject::Top);               // vtable +0x64 (page, 2)

        m_price = data->header.highBid;                                     // data + 0x20

        UIString priceText;
        UIUtils::FormatInteger(priceText, m_price);
        m_textInstant->SetLocalText(priceText);
        m_textInstant->SetVisible(true);                                    // vtable +0xb4
        return;
    }

    deactivate();
}

void SwgCuiAuctionBuy::onMessageBoxClosed(const CuiMessageBox &box)
{
    if (&box == m_messageBox)
        m_messageBox = nullptr;

    getPage().SetFocus();                                                   // on [this + 0x10]
}

void SwgCuiAuctionBuy::onAuctionBuyResponse(const AuctionManagerClient::Messages::BidResponse::Payload &result)
{
    if (m_messageBox)
        m_messageBox->closeMessageBox();

    SwgCuiAuctionTransactions::infoBox(result.second.second);

    if (result.second.first == 0)
        deactivate();
}

// the container warning of WS_AuctionBid, with the copy of the string id of this translation unit
void SwgCuiAuctionBuy::update(float)
{
    if (CuiAuctionManager::getLastContainerItemId() == AuctionManagerClient::getAuctionToBidOn())
        return;

    CuiAuctionManager::setLastContainerItemId(AuctionManagerClient::getAuctionToBidOn());

    const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(AuctionManagerClient::getAuctionToBidOn());
    if (data && SwgCuiAuctionTransactions::isContainerItemType(data->header.itemType))
    {
        CuiStringVariablesData variables;
        variables.targetName = data->header.itemName;
        Unicode::String text;
        CuiStringVariablesManager::process(CuiStringIdsAuction::container_warning_prose(), variables, text);
        CuiMessageBox *const box = CuiMessageBox::createInfoBox(text, nullptr, true);
        if (box)
            m_callback->connect(box->getTransceiverClosed(), *this, &SwgCuiAuctionBuy::onMessageBoxClosed);
    }
}
