// SwgCuiAuctionBid.h -- the "place a bid" window of the bazaar ("WS_AuctionBid", page "/Auction.AuctionBid"): the item name, the current high bid, the bid and the proxy
// (maximum) bid text boxes with their suggested values, Ok / Cancel, and the waiting box while the server answers.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONBID_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONBID_H

#include "AuctionManagerClient.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"

class CuiMessageBox;
class UIButton;
class UIText;
class UITextbox;
namespace MessageDispatch { class Callback; }

class SwgCuiAuctionBid : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "WS_AuctionBid"
    static const char *const PagePath;          // "/Auction.AuctionBid"

    explicit SwgCuiAuctionBid(UIPage &page);

    virtual bool close();                       // slot 2: forget the container warning item, then CuiMediator::close
    virtual void update(float deltaTimeSecs);
    virtual void OnTextboxChanged(UIWidget *context);   // UIEventCallback slot 20: empty
    virtual void OnButtonPressed(UIWidget *context);    // UIEventCallback slot 11

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------
    void ok();
    void onAuctionToBidOnChanged(const AuctionManagerClient::Messages::AuctionToBidOnChanged::Payload &payload);
    void onMessageBoxClosed(const CuiMessageBox &box);
    void onAuctionBidResponse(const AuctionManagerClient::Messages::BidResponse::Payload &result);

    int getHighBid() const { return m_highBid; }
    UIText *getTextItemName() const { return m_textItemName; }
    UIText *getTextHighBid() const { return m_textHighBid; }
    UITextbox *getTextboxBid() const { return m_textboxBid; }
    UITextbox *getTextboxProxyBid() const { return m_textboxProxyBid; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    CuiMessageBox *getMessageBox() const { return m_messageBox; }

protected:
    virtual ~SwgCuiAuctionBid();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAuctionBid(const SwgCuiAuctionBid &);
    SwgCuiAuctionBid &operator=(const SwgCuiAuctionBid &);

    UIText *m_textItemName;                     // +0x88
    UIText *m_textHighBid;                      // +0x8c
    UITextbox *m_textboxBid;                    // +0x90
    UITextbox *m_textboxProxyBid;               // +0x94
    UIButton *m_buttonCancel;                   // +0x98
    UIButton *m_buttonOk;                       // +0x9c
    bool m_ignoreTextbox;                       // +0xa0
    int m_highBid;                              // +0xa4
    MessageDispatch::Callback *m_callback;      // +0xa8
    CuiMessageBox *m_messageBox;                // +0xac
};

#endif
