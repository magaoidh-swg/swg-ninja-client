// CuiTransfer.h -- the "transfer between two amounts" dialog: two text boxes (from / to) and a slider that move a conserved total from one side to the other, with an
// integer conversion ratio per side (for example 1 credit = 3 points).
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUITRANSFER_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUITRANSFER_H

#include "CuiMediator.h"

class UIButton;
class UIPage;
class UISliderbar;
class UIText;
class UITextbox;

class CuiTransfer : public CuiMediator, public UIEventCallback
{
public:
    explicit CuiTransfer(UIPage &page);

    virtual void OnSliderbarChanged(UIWidget *context);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnTextboxChanged(UIWidget *context);
    virtual void handleMediatorPropertiesChanged();

    int weightedTotal(int from, int to) const { return m_ratioTo * from + m_ratioFrom * to; }
    bool isConserved(int from, int to) const { return weightedTotal(from, to) == m_total; }
    void sliderMoved();
    void updateSlider();
    void setAmounts(int from, int to);
    void revert();

    int getFromAmount() const { return m_fromAmount; }
    int getToAmount() const { return m_toAmount; }
    int getFromStart() const { return m_fromStart; }
    int getToStart() const { return m_toStart; }
    int getRatioFrom() const { return m_ratioFrom; }
    int getRatioTo() const { return m_ratioTo; }
    int getTotal() const { return m_total; }
    int getFromRemainder() const { return m_fromRemainder; }
    int getToRemainder() const { return m_toRemainder; }
    UISliderbar *getSlider() const { return m_slider; }
    UITextbox *getTextFrom() const { return m_txtInputFrom; }
    UITextbox *getTextTo() const { return m_txtInputTo; }
    UIButton *getButtonOk() const { return m_btnOk; }

protected:
    virtual ~CuiTransfer();
    virtual void performActivate();

private:
    CuiTransfer();
    CuiTransfer(const CuiTransfer &);
    CuiTransfer &operator=(const CuiTransfer &);

    void writeFrom(int value);
    void writeTo(int value);

    UIText *m_lblStartingFrom;       // +0x88
    UIText *m_lblStartingTo;         // +0x8c
    UITextbox *m_txtInputFrom;       // +0x90
    UITextbox *m_txtInputTo;         // +0x94
    UISliderbar *m_slider;           // +0x98
    UIButton *m_btnCancel;           // +0x9c
    UIButton *m_btnRevert;           // +0xa0
    UIButton *m_btnOk;               // +0xa4
    UIPage *m_transaction;           // +0xa8
    int m_fromAmount;                // +0xac
    int m_toAmount;                  // +0xb0
    int m_fromStart;                 // +0xb4
    int m_toStart;                   // +0xb8
    int m_ratioFrom;                 // +0xbc
    int m_ratioTo;                   // +0xc0
    int m_total;                     // +0xc4
    int m_fromRemainder;             // +0xc8
    int m_toRemainder;               // +0xcc
};

#endif
