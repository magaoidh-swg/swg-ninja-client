// CuiKeypad.h -- the numeric keypad of a security / keycard terminal: digits are appended to a text box, the three function buttons (keycard, slice, enter) tell the
// terminal which one was used through the "ButtonPressed" property of the enter button and press it.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUIKEYPAD_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUIKEYPAD_H

#include "CuiMediator.h"
#include "Unicode.h"

class UIButton;
class UIPage;
class UITextbox;

class CuiKeypad : public CuiMediator, public UIEventCallback
{
public:
    explicit CuiKeypad(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);

    UITextbox *getTextbox() const { return m_textbox; }
    UIButton *getDigitButton(int digit) const { return digit >= 0 && digit <= 9 ? m_digits[digit] : nullptr; }
    UIButton *getButtonKeycard() const { return m_buttonKeycard; }
    UIButton *getButtonSlice() const { return m_buttonSlice; }
    UIButton *getButtonEnter() const { return m_buttonEnter; }
    bool wasFunctionButtonUsed() const { return m_functionButtonUsed; }

protected:
    virtual ~CuiKeypad();

private:
    CuiKeypad();
    CuiKeypad(const CuiKeypad &);
    CuiKeypad &operator=(const CuiKeypad &);

    UIButton *m_digits[10];          // +0x88 One .. +0xa8 Nine, +0xac Zero (index 0 is "numberZero")
    UIButton *m_buttonKeycard;       // +0xb0  "buttonKeycard"
    UIButton *m_buttonSlice;         // +0xb4  "buttonSlice"
    UIButton *m_buttonEnter;         // +0xb8  "buttonEnter"
    UITextbox *m_textbox;            // +0xbc  "textboxNumbers"
    bool m_functionButtonUsed;       // +0xc0
};

#endif
