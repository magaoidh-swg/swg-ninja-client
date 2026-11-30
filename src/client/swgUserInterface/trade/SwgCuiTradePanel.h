// SwgCuiTradePanel.h -- SwgCuiTrade::Panel: one side of the trade window (the offered object grid, the object info, the "accepted" check box, the owner's name and the money
// text box).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUITRADEPANEL_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUITRADEPANEL_H

#include "SwgCuiTrade.h"
#include "UITypes.h"
#include "Unicode.h"

class ClientObject;
class SwgCuiContainerProviderTrade;
class SwgCuiTradeContainerView;
class SwgCuiTradeInfoView;
class UICheckbox;
class UIText;
class UITextbox;

class SwgCuiTrade::Panel : public CuiMediator, public UIEventCallback
{
public:
    explicit Panel(UIPage &page);

    virtual void update(float deltaTimeSecs);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);       // UIEventCallback slot 0
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnTextboxChanged(UIWidget *context);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);

    void reset(int money, bool ok);
    void updateMoney(int money);
    void updateAccepted(bool ok);
    void setIsSelf(bool self);
    void setName(const Unicode::String &name);
    void setAccepted(bool accepted);
    bool isMoneyOk() const { return m_moneyOk; }
    int checkMoneyValidity();

    // the CashBalance receiver: the money is rechecked when this is the player's side
    void onBalanceChanged(const ClientObject &obj);

    bool isSelf() const { return m_isSelf; }
    SwgCuiContainerProviderTrade *getContainerProvider() const { return m_containerProvider; }
    SwgCuiTradeContainerView *getContainerView() const { return m_container; }
    UICheckbox *getCheckbox() const { return m_checkbox; }
    UIText *getText() const { return m_text; }
    UITextbox *getTextboxMoney() const { return m_textboxMoney; }
    const UIColor &getColorTextboxMoney() const { return m_colorTextboxMoney; }

protected:
    virtual ~Panel();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    Panel(const Panel &);
    Panel &operator=(const Panel &);

    void updateAcceptedFromControl(bool accepted);

    SwgCuiTradeInfoView *m_info;                                           // +0x88
    UICheckbox *m_checkbox;                                                // +0x8c
    UIText *m_text;                                                        // +0x90
    UITextbox *m_textboxMoney;                                             // +0x94
    bool m_isSelf;                                                         // +0x98
    bool m_ignoreCheck;                                                    // +0x99
    bool m_ignoreMoney;                                                    // +0x9a
    MessageDispatch::Callback *m_callback;                                 // +0x9c
    SwgCuiContainerProviderTrade *m_containerProvider;                     // +0xa0
    SwgCuiTradeContainerView *m_container;                                 // +0xa4
    UIColor m_colorTextboxMoney;                                           // +0xa8
    bool m_moneyOk;                                                        // +0xac
};

#endif
