// SwgCuiAuctionBuy.h -- the "buy now" confirmation of the bazaar ("WS_AuctionBuy", page "/Auction.AuctionBuy"): the item name, the instant sale price, Ok / Cancel and the
// waiting box while the server answers.  The details window opens it for an instant sale (the "buy now" flag of the auction header), WS_AuctionBid for an auction.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONBUY_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONBUY_H

#include "AuctionManagerClient.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"

class CuiMessageBox;
class UIButton;
class UIText;
namespace MessageDispatch { class Callback; }

class SwgCuiAuctionBuy : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "WS_AuctionBuy"
    static const char *const PagePath;          // "/Auction.AuctionBuy"

    explicit SwgCuiAuctionBuy(UIPage &page);

    virtual bool close();
    virtual void update(float deltaTimeSecs);
    virtual void OnButtonPressed(UIWidget *context);    // UIEventCallback slot 11

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------
    void ok();
    void onAuctionToBidOnChanged(const AuctionManagerClient::Messages::AuctionToBidOnChanged::Payload &payload);
    void onMessageBoxClosed(const CuiMessageBox &box);
    void onAuctionBuyResponse(const AuctionManagerClient::Messages::BidResponse::Payload &result);

    int getPrice() const { return m_price; }
    UIText *getTextItemName() const { return m_textItemName; }
    UIText *getTextInstant() const { return m_textInstant; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    CuiMessageBox *getMessageBox() const { return m_messageBox; }

protected:
    virtual ~SwgCuiAuctionBuy();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAuctionBuy(const SwgCuiAuctionBuy &);
    SwgCuiAuctionBuy &operator=(const SwgCuiAuctionBuy &);

    UIText *m_textItemName;                     // +0x88
    UIText *m_textInstant;                      // +0x8c
    UIButton *m_buttonCancel;                   // +0x90
    UIButton *m_buttonOk;                       // +0x94
    int m_price;                                // +0x98
    MessageDispatch::Callback *m_callback;      // +0x9c
    CuiMessageBox *m_messageBox;                // +0xa0
};

#endif
