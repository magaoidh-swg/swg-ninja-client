// SwgCuiVendorSetPrice.h -- the vendor "set price" window ("WS_VendorSetPrice", page "/Auction.AuctionsetPrice"): the item name and a price text box.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIVENDORSETPRICE_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIVENDORSETPRICE_H

#include "AuctionManagerClient.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"

class UIButton;
class UIText;
class UITextbox;
namespace MessageDispatch { class Callback; }

class SwgCuiVendorSetPrice : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "WS_VendorSetPrice"
    static const char *const PagePath;          // "/Auction.AuctionsetPrice"

    explicit SwgCuiVendorSetPrice(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);    // UIEventCallback slot 11

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------
    void onAuctionToSetPriceOnChanged(const AuctionManagerClient::Messages::AuctionToSetPriceOnChanged::Payload &payload);

    UIText *getTextItemName() const { return m_textItemName; }
    UITextbox *getTextboxPrice() const { return m_textboxPrice; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonOk() const { return m_buttonOk; }

protected:
    virtual ~SwgCuiVendorSetPrice();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiVendorSetPrice(const SwgCuiVendorSetPrice &);
    SwgCuiVendorSetPrice &operator=(const SwgCuiVendorSetPrice &);

    UIText *m_textItemName;                     // +0x88
    UITextbox *m_textboxPrice;                  // +0x8c
    UIButton *m_buttonCancel;                   // +0x90
    UIButton *m_buttonOk;                       // +0x94
    MessageDispatch::Callback *m_callback;      // +0x98
};

#endif
