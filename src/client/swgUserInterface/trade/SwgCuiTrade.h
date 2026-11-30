// SwgCuiTrade.h -- the secure trade window ("/pda.trade", mediator name "WS_Trade"): two SwgCuiTrade::Panel (the player's side "self" and the partner's side "other"), the
// Ok / Cancel buttons and the "waiting for the partner" text; it follows ClientSecureTradeManager through its message transceivers.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUITRADE_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUITRADE_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

namespace MessageDispatch { class Callback; }

class UIButton;
class UIPage;
class UIText;

class SwgCuiTrade : public CuiMediator, public UIEventCallback
{
public:
    class Panel;

    explicit SwgCuiTrade(UIPage &page);

    virtual bool close();                                  // slot 2: abortTrade and deactivate; false
    virtual void update(float deltaTimeSecs);
    virtual void OnButtonPressed(UIWidget *context);       // UIEventCallback slot 11

    static SwgCuiTrade *createInto(UIPage &parent);        // a copy of "/pda.trade" below the parent, centred

    // the trade-start radial menu range * 1.5, read once into the file static (it stays 0.0 with a warning when the radial menu has no such range)
    static float getContainerRange();
    static void resetRangeForTests();

    Panel *getPanelSelf() const { return m_panelSelf; }
    Panel *getPanelOther() const { return m_panelOther; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIText *getTextWaiting() const { return m_textWaiting; }

    // the trade manager's messages (the handlers connected by performActivate; public so a test can feed them directly)
    void onAbort(const bool &payload);
    void onBeginTrade(const bool &payload);                // reset
    void onGiveMoney(const int &payload);
    void onAccept(const bool &payload);
    void onRequestVerify(const bool &payload);
    void onComplete(const bool &payload);

    void reset();

protected:
    virtual ~SwgCuiTrade();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiTrade(const SwgCuiTrade &);
    SwgCuiTrade &operator=(const SwgCuiTrade &);

    Panel *m_panelSelf;                                    // +0x88
    Panel *m_panelOther;                                   // +0x8c
    UIButton *m_buttonCancel;                              // +0x90
    UIButton *m_buttonOk;                                  // +0x94
    MessageDispatch::Callback *m_callback;                 // +0x98
    float m_timeSinceLastRangeCheck;                       // +0x9c
    UIText *m_textWaiting;                                 // +0xa0
};

#endif
