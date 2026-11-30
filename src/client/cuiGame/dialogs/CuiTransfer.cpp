// CuiTransfer.cpp -- see CuiTransfer.h.
#include "CuiTransfer.h"

#include "CuiDialogsUtil.h"
#include "UIButton.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITextbox.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace
{
    // the two properties of the page that give the conversion ratios, the text property of the labels and the plain text property
    // of the labels and text boxes
    const char *const cs_ratioFrom = "ConversionRatioFrom";
    const char *const cs_ratioTo = "ConversionRatioTo";
    const char *const cs_localText = "LocalText";
    const char *const cs_text = "Text";

    // atoi on the narrowed text
    int atoiWide(const UIString &s)
    {
        std::string narrow;
        for (size_t i = 0; i < s.size(); ++i)
            narrow.push_back(static_cast<char>(s[i]));
        return std::atoi(narrow.c_str());
    }

    // below zero -> 0, above the limit -> the limit
    int clampTo(int value, int upper)
    {
        if (value < 0)
            return 0;
        return value > upper ? upper : value;
    }
}

CuiTransfer::CuiTransfer(UIPage &page)
: CuiMediator("CuiTransfer", page),
  UIEventCallback(),
  m_lblStartingFrom(nullptr),
  m_lblStartingTo(nullptr),
  m_txtInputFrom(nullptr),
  m_txtInputTo(nullptr),
  m_slider(nullptr),
  m_btnCancel(nullptr),
  m_btnRevert(nullptr),
  m_btnOk(nullptr),
  m_transaction(nullptr),
  m_fromAmount(0),
  m_toAmount(0),
  m_fromStart(0),
  m_toStart(0),
  m_ratioFrom(1),
  m_ratioTo(1),
  m_total(0),
  m_fromRemainder(0),
  m_toRemainder(0)
{
    getCodeDataObject(TUIButton, m_btnCancel, "btnCancel", false);
    getCodeDataObject(TUIButton, m_btnRevert, "btnRevert", false);
    getCodeDataObject(TUIButton, m_btnOk, "btnOk", false);
    getCodeDataObject(TUISliderbar, m_slider, "transaction.slider", false);
    getCodeDataObject(TUIText, m_lblStartingFrom, "transaction.lblStartingFrom", false);
    getCodeDataObject(TUIText, m_lblStartingTo, "transaction.lblStartingTo", false);
    getCodeDataObject(TUITextbox, m_txtInputFrom, "transaction.txtInputFrom", false);
    getCodeDataObject(TUITextbox, m_txtInputTo, "transaction.txtInputTo", false);        // (inline in the original: Fatal when missing)
    getCodeDataObject(TUIPage, m_transaction, "transaction", false);
    registerMediatorObject(*m_btnCancel, true);
    registerMediatorObject(*m_btnRevert, true);
    registerMediatorObject(*m_btnOk, true);
    registerMediatorObject(*m_slider, true);
    registerMediatorObject(*m_txtInputFrom, true);
    registerMediatorObject(*m_txtInputTo, true);
}

CuiTransfer::~CuiTransfer()
{
}

void CuiTransfer::performActivate()                                                      // jmp [vtable + 0x1c]
{
    handleMediatorPropertiesChanged();
}

void CuiTransfer::OnSliderbarChanged(UIWidget *context)
{
    if (context == m_slider)
        sliderMoved();
}

void CuiTransfer::OnButtonPressed(UIWidget *context)
{
    if (context == m_btnCancel)
        deactivate();
    else if (context == m_btnRevert)
        revert();
}

void CuiTransfer::OnTextboxChanged(UIWidget *context)
{
    const int currentTotal = weightedTotal(m_fromAmount, m_toAmount);
    if (context == m_txtInputFrom)
    {
        if (!isConserved(m_fromAmount, m_toAmount))
            return;
        UIString text;
        m_txtInputFrom->GetLocalText(text);
        int newFrom = atoiWide(text);
        const int remainder = newFrom % m_ratioFrom;
        if (remainder != 0)
            newFrom -= remainder;
        newFrom = clampTo(newFrom, m_ratioTo == 0 ? 0 : m_total / m_ratioTo);
        int newTo = (currentTotal - m_ratioTo * newFrom) / m_ratioFrom;
        newTo = clampTo(newTo, m_ratioFrom == 0 ? 0 : m_total / m_ratioFrom);
        if (!isConserved(newFrom, newTo))
            return;
        setAmounts(newFrom, newTo);
        updateSlider();
        return;
    }
    if (context != m_txtInputTo)
        return;
    if (!isConserved(m_fromAmount, m_toAmount))
        return;
    UIString text;
    m_txtInputTo->GetLocalText(text);
    int newTo = atoiWide(text);
    const int remainder = newTo % m_ratioTo;
    if (remainder != 0)
        newTo -= remainder;
    newTo = clampTo(newTo, m_ratioFrom == 0 ? 0 : m_total / m_ratioFrom);
    int newFrom = (currentTotal - m_ratioFrom * newTo) / m_ratioTo;
    newFrom = clampTo(newFrom, m_ratioTo == 0 ? 0 : m_total / m_ratioTo);
    if (isConserved(newFrom, newTo))
    {
        setAmounts(newFrom, newTo);
        updateSlider();
    }
}

void CuiTransfer::sliderMoved()
{
    if (!isConserved(m_fromAmount, m_toAmount))
        return;
    const int value = static_cast<int>(m_slider->GetValue());                           // +0x164
    const int upper = static_cast<int>(m_slider->GetUpperLimit());                       // +0x15c
    int newFrom = (upper - value) * m_ratioFrom;
    int newTo = m_ratioTo * value;
    newFrom = clampTo(newFrom, m_ratioTo == 0 ? 0 : m_total / m_ratioTo);
    newTo = clampTo(newTo, m_ratioFrom == 0 ? 0 : m_total / m_ratioFrom);
    if (isConserved(newFrom, newTo))
        setAmounts(newFrom, newTo);
}

void CuiTransfer::updateSlider()
{
    if (!isConserved(m_fromAmount, m_toAmount))
        return;
    const int value = m_toAmount / m_ratioTo;
    if (value < 0)
    {
        m_slider->SetValue(0, false);
        return;
    }
    const int upper = static_cast<int>(m_slider->GetUpperLimit());
    m_slider->SetValue(value > upper ? upper : value, false);
}

void CuiTransfer::setAmounts(int from, int to)
{
    if (!isConserved(from, to))
        return;
    writeFrom(from);
    m_fromAmount = from;
    writeTo(to);
    m_toAmount = to;
}

void CuiTransfer::revert()
{
    setAmounts(m_fromStart, m_toStart);
    updateSlider();
}

void CuiTransfer::writeFrom(int value)                                                   // itoa of remainder + value
{
    const std::string s = CuiDialogsUtil::itoa10(m_fromRemainder + value);
    m_txtInputFrom->SetText(UIString(s.begin(), s.end()));
}

void CuiTransfer::writeTo(int value)
{
    const std::string s = CuiDialogsUtil::itoa10(m_toRemainder + value);
    m_txtInputTo->SetText(UIString(s.begin(), s.end()));
}

void CuiTransfer::handleMediatorPropertiesChanged()
{
    int ratio = 0;
    if (!m_transaction->GetPropertyInteger(UILowerString(cs_ratioFrom), ratio) || ratio <= 0)
        ratio = 1;
    m_ratioFrom = ratio;
    ratio = m_ratioTo;
    if (!m_transaction->GetPropertyInteger(UILowerString(cs_ratioTo), ratio) || ratio <= 0)
        ratio = 1;
    m_ratioTo = ratio;

    m_lblStartingFrom->GetPropertyInteger(UILowerString(cs_localText), m_fromStart);
    m_lblStartingTo->GetPropertyInteger(UILowerString(cs_localText), m_toStart);
    m_fromAmount = m_txtInputFrom->GetNumericIntegerValue();
    m_toAmount = m_txtInputTo->GetNumericIntegerValue();
    m_fromAmount = std::max(0, m_fromAmount);
    m_toAmount = std::max(0, m_toAmount);
    m_fromStart = std::max(0, m_fromStart);
    m_toStart = std::max(0, m_toStart);

    m_lblStartingFrom->SetPropertyInteger(UILowerString(cs_text), m_fromStart);
    m_lblStartingTo->SetPropertyInteger(UILowerString(cs_text), m_toStart);
    m_txtInputFrom->SetPropertyInteger(UILowerString(cs_text), m_fromAmount);
    m_txtInputTo->SetPropertyInteger(UILowerString(cs_text), m_toAmount);

    m_fromRemainder = m_fromStart % m_ratioFrom;
    const int toRemainder = m_toStart % m_ratioTo;
    m_fromStart -= m_fromRemainder;
    m_toRemainder = toRemainder;
    m_fromAmount -= m_fromRemainder;
    m_toAmount -= toRemainder;
    m_toStart -= toRemainder;
    m_slider->SetUpperLimit(m_fromStart / m_ratioFrom + m_toStart / m_ratioTo, true);
    if (m_ratioFrom != 1 && m_ratioTo != 1)
    {
        m_txtInputFrom->SetEditable(false);
        m_txtInputTo->SetEditable(false);
    }
    m_total = weightedTotal(m_fromStart, m_toStart);
    updateSlider();
}
