// SwgCuiAuctionDetails.h -- the item details window of the bazaar and the vendors ("WS_AuctionDetails", page "/Auction.AuctionDetails"): the price, the buttons for the
// actions that fit the auction (bid / buy, retrieve, withdraw / reject, accept, sell from the stockroom, next / previous), the item name, location, seller, remaining time,
// type, the description and attribute list and the 3D preview of the item.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONDETAILS_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONDETAILS_H

#include "AuctionManagerClient.h"
#include "AuctionManagerClientData.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

class CuiWidget3dObjectListViewer;
class UIButton;
class UIComposite;
class UIText;
namespace MessageDispatch { class Callback; }

class SwgCuiAuctionDetails : public CuiMediator, public UIEventCallback
{
public:
    typedef AuctionManagerClientData Data;

    static const char *const MediatorName;      // "WS_AuctionDetails"
    static const char *const PagePath;          // "/Auction.AuctionDetails"

    explicit SwgCuiAuctionDetails(UIPage &page);

    virtual void update(float deltaTimeSecs);
    virtual void OnButtonPressed(UIWidget *context);    // UIEventCallback slot 11

    void setBuyButtonEnabled(bool enabled);             // SwgCuiAuctionListPane::showDetails of the "location" tab turns it off

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------
    void populate(const Data &data);
    void populateDetails(const Data &data);
    void onDetailsReceived(const Data &data);
    void onAuctionToViewChanged(const AuctionManagerClient::Messages::AuctionToViewChanged::Payload &payload);
    void updateTimeRemaining(int secsRemaining);

    const NetworkId &getItemId() const { return m_itemId; }
    int getLastSecsRemaining() const { return m_lastSecsRemaining; }
    bool getBuyButtonEnabled() const { return m_buyButtonEnabled; }
    UIButton *getButtonExit() const { return m_buttonExit; }
    UIButton *getButtonBid() const { return m_buttonBid; }
    UIButton *getButtonRetrieve() const { return m_buttonRetrieve; }
    UIButton *getButtonSell() const { return m_buttonSell; }
    UIButton *getButtonWithdraw() const { return m_buttonWithdraw; }
    UIButton *getButtonAccept() const { return m_buttonAccept; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIButton *getButtonPrev() const { return m_buttonPrev; }
    UIText *getLabelPrice() const { return m_labelPrice; }
    UIText *getTextPrice() const { return m_textPrice; }
    UIText *getTextItemName() const { return m_textItemName; }
    UIText *getTextLocation() const { return m_textLocation; }
    UIText *getTextSeller() const { return m_textSeller; }
    UIText *getTextTime() const { return m_textTime; }
    UIText *getTextType() const { return m_textType; }
    UIText *getTextDesc() const { return m_textDesc; }
    UIText *getTextAttribs() const { return m_textAttribs; }
    CuiWidget3dObjectListViewer *getViewer() const { return m_viewer; }

protected:
    virtual ~SwgCuiAuctionDetails();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAuctionDetails(const SwgCuiAuctionDetails &);
    SwgCuiAuctionDetails &operator=(const SwgCuiAuctionDetails &);

    UIButton *m_buttonExit;                     // +0x88
    UIButton *m_buttonBid;                      // +0x8c
    UIButton *m_buttonRetrieve;                 // +0x90
    UIButton *m_buttonSell;                     // +0x94
    UIButton *m_buttonWithdraw;                 // +0x98
    UIButton *m_buttonAccept;                   // +0x9c
    UIButton *m_buttonNext;                     // +0xa0
    UIButton *m_buttonPrev;                     // +0xa4
    UIComposite *m_compositeText;               // +0xa8
    UIComposite *m_compositeDesc;               // +0xac
    UIText *m_labelPrice;                       // +0xb0
    UIText *m_textPrice;                        // +0xb4
    UIText *m_textItemName;                     // +0xb8
    UIText *m_textLocation;                     // +0xbc
    UIText *m_textSeller;                       // +0xc0
    UIText *m_textTime;                         // +0xc4
    UIText *m_textType;                         // +0xc8
    UIText *m_textDesc;                         // +0xcc
    UIText *m_textAttribs;                      // +0xd0
    CuiWidget3dObjectListViewer *m_viewer;      // +0xd4
    MessageDispatch::Callback *m_callback;      // +0xd8
    NetworkId m_itemId;                         // +0xe0
    int m_lastSecsRemaining;                    // +0xe8
    float m_elapsedTime;                        // +0xec
    bool m_buyButtonEnabled;                    // +0xf0
};

#endif
