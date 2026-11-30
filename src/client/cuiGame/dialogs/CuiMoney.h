// CuiMoney.h -- the cash / bank balance read-out of a creature: two texts that follow the object's CashBalance / BankBalance.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUIMONEY_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUIMONEY_H

#include "CuiMediator.h"
#include "NetworkId.h"

class ClientObject;
class UIPage;
class UIText;

namespace MessageDispatch
{
    class Callback;
}

class CuiMoney : public CuiMediator
{
public:
    explicit CuiMoney(UIPage &page);

    // the creature to show; the read-out is refreshed at once when the window is open
    void setCreature(const NetworkId &creature);
    const NetworkId &getCreature() const { return m_creature; }

    // the ClientObject callback of both balances; only the watched creature matters
    void onMoneyChanged(const ClientObject &object);
    // unknown creature -> both texts cleared, otherwise bank and cash written in decimal
    void refresh();

    UIText *getTextCash() const { return m_textCash; }
    UIText *getTextBank() const { return m_textBank; }

protected:
    virtual ~CuiMoney();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiMoney();
    CuiMoney(const CuiMoney &);
    CuiMoney &operator=(const CuiMoney &);

    UIText *m_textCash;                       // +0x84  "textCash"
    UIText *m_textBank;                       // +0x88  "textBank"
    NetworkId m_creature;                     // +0x90
    MessageDispatch::Callback *m_callback;    // +0x98
};

#endif
