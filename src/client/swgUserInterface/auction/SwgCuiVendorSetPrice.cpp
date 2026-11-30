// SwgCuiVendorSetPrice.cpp -- see SwgCuiVendorSetPrice.h.
#include "SwgCuiVendorSetPrice.h"

#include "AuctionManagerClient.h"
#include "AuctionManagerClientData.h"
#include "Fatal.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUtils.h"

const char *const SwgCuiVendorSetPrice::MediatorName = "WS_VendorSetPrice";
const char *const SwgCuiVendorSetPrice::PagePath = "/Auction.AuctionsetPrice";

SwgCuiVendorSetPrice::SwgCuiVendorSetPrice(UIPage &page)
: CuiMediator("SwgCuiVendorSetPrice", page),
  UIEventCallback(),
  m_textItemName(nullptr),
  m_textboxPrice(nullptr),
  m_buttonCancel(nullptr),
  m_buttonOk(nullptr),
  m_callback(new MessageDispatch::Callback)
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);

    getCodeDataObject(TUIText, m_textItemName, "textItemName", false);
    getCodeDataObject(TUITextbox, m_textboxPrice, "textboxPrice", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);

    m_textItemName->SetPreLocalized(true);

    registerMediatorObject(*m_buttonCancel, true);                                  // only the two buttons
    registerMediatorObject(*m_buttonOk, true);
}

SwgCuiVendorSetPrice::~SwgCuiVendorSetPrice()
{
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiVendorSetPrice::performActivate()
{
    getPage().Center();

    m_callback->connect(*this, &SwgCuiVendorSetPrice::onAuctionToSetPriceOnChanged, static_cast<AuctionManagerClient::Messages::AuctionToSetPriceOnChanged *>(nullptr));

    onAuctionToSetPriceOnChanged(AuctionManagerClient::getAuctionToSetPriceOn());
}

// only the callback is removed (no pointer request, no update flag)
void SwgCuiVendorSetPrice::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiVendorSetPrice::onAuctionToSetPriceOnChanged, static_cast<AuctionManagerClient::Messages::AuctionToSetPriceOnChanged *>(nullptr));
}

// Ok runs (a lone ret in this build) and deactivates; Cancel closes through the workspace
void SwgCuiVendorSetPrice::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        deactivate();
    else if (context == m_buttonCancel)
        closeThroughWorkspace();
}

void SwgCuiVendorSetPrice::onAuctionToSetPriceOnChanged(const AuctionManagerClient::Messages::AuctionToSetPriceOnChanged::Payload &)
{
    const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(AuctionManagerClient::getAuctionToSetPriceOn());
    if (!data)
    {
        Warning("bad bid id");
    }
    else if (data->header.byte20 != 0)                                      // data + 0x28
    {
        UIString str;
        data->constructLocalizedName(str);
        m_textItemName->SetLocalText(str);

        UIBaseObject *const parent = getPage().GetParent();
        if (parent)
            parent->MoveChild(&getPage(), UIBaseObject::Top);               // vtable +0x64 (page, 2)

        UIString priceText;
        UIUtils::FormatInteger(priceText, data->header.highBid);
        m_textboxPrice->SetLocalText(priceText);
        m_textboxPrice->SetVisible(true);                                   // vtable +0xb4
        return;
    }

    deactivate();
}
