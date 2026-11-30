// CuiKeypad.cpp -- see CuiKeypad.h.
#include "CuiKeypad.h"

#include "UIButton.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UITextbox.h"

namespace
{
    const char *const cs_digitNames[10] = { "numberZero", "numberOne", "numberTwo", "numberThree", "numberFour", "numberFive", "numberSix", "numberSeven", "numberEight", "numberNine" };
    const char16_t cs_digitChars[10] = { u'0', u'1', u'2', u'3', u'4', u'5', u'6', u'7', u'8', u'9' };

    void setButtonPressed(UIButton &enter, const char *value)
    {
        UIString v;
        for (; *value; ++value)
            v.push_back(static_cast<UIChar>(static_cast<unsigned char>(*value)));
        enter.SetProperty(UILowerString("ButtonPressed"), v);                       // vtable +0x2c with the property name
    }
}

CuiKeypad::CuiKeypad(UIPage &page)
: CuiMediator("CuiKeypad", page),
  UIEventCallback(),
  m_buttonKeycard(nullptr),
  m_buttonSlice(nullptr),
  m_buttonEnter(nullptr),
  m_textbox(nullptr),
  m_functionButtonUsed(false)
{
    for (int i = 0; i < 10; ++i)
        m_digits[i] = nullptr;
    // the original looks the objects up in the order One .. Nine, Zero, Keycard, Slice, Enter, textbox; every one is required (Fatal otherwise)
    for (int i = 1; i <= 9; ++i)
        getCodeDataObject(TUIButton, m_digits[i], cs_digitNames[i], false);
    getCodeDataObject(TUIButton, m_digits[0], cs_digitNames[0], false);
    getCodeDataObject(TUIButton, m_buttonKeycard, "buttonKeycard", false);
    getCodeDataObject(TUIButton, m_buttonSlice, "buttonSlice", false);
    getCodeDataObject(TUIButton, m_buttonEnter, "buttonEnter", false);
    getCodeDataObject(TUITextbox, m_textbox, "textboxNumbers", false);
    m_textbox->SetLocalText(UIString());
    for (int i = 1; i <= 9; ++i)
        registerMediatorObject(*m_digits[i], true);
    registerMediatorObject(*m_digits[0], true);
    registerMediatorObject(*m_buttonKeycard, true);
    registerMediatorObject(*m_buttonSlice, true);
    registerMediatorObject(*m_buttonEnter, true);
    registerMediatorObject(*m_textbox, true);
}

CuiKeypad::~CuiKeypad()
{
    for (int i = 0; i < 10; ++i)
        m_digits[i] = nullptr;
    m_buttonKeycard = nullptr;
    m_buttonSlice = nullptr;
    m_buttonEnter = nullptr;
    m_textbox = nullptr;
}

void CuiKeypad::OnButtonPressed(UIWidget *context)
{
    for (int digit = 0; digit < 10; ++digit)
        if (context == m_digits[digit])
        {
            UIString text;
            m_textbox->GetLocalText(text);
            text.push_back(cs_digitChars[digit]);                                    // appends the digit
            m_textbox->SetLocalText(text);
            return;
        }

    if (context == m_buttonKeycard || context == m_buttonSlice)
    {
        if (!m_functionButtonUsed)
        {
            setButtonPressed(*m_buttonEnter, context == m_buttonKeycard ? "keycard" : "slice");
            m_functionButtonUsed = true;
        }
        m_buttonEnter->Press();
    }
    else if (context == m_buttonEnter && !m_functionButtonUsed)
    {
        setButtonPressed(*m_buttonEnter, "enter");
        m_functionButtonUsed = true;
    }
}
