// CuiArcGuage.cpp -- see CuiArcGuage.h.
#include "CuiArcGuage.h"

#include "SpaceHudUtil.h"
#include "UIEllipse.h"
#include "UIPage.h"
#include "UIText.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    const float cs_epsilon = 1e-05f;                    // also the "maximum is zero" threshold of updateArc
    const float cs_percentBias = 0.005f;
    const float cs_tickWidth = 0.015f;
    const float cs_tickHalfWidth = cs_tickWidth * 0.5f; // fld; fmul (0.5); fstp
}

float CuiArcGuage::getTickHalfWidth() { return cs_tickHalfWidth; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiArcGuage::CuiArcGuage(UIPage &page)
: CuiMediator("CuiArcGuage", page),
  UIEventCallback(),
  m_gauge(nullptr),
  m_overdrive(nullptr),
  m_tick(nullptr),
  m_overlay(nullptr),
  m_text(nullptr),
  m_unused(),
  m_value(0.0f),
  m_maxValue(1.0f),
  m_textScale(1.0f),
  m_tickValue(1.0f),
  m_dirty(true),
  m_showTick(true),
  m_unusedFlag(false)
{
    getCodeDataObject(TUIEllipse, m_gauge, "ArcGauge", false);                  // this, page, 0x13, +0x88, "ArcGauge", 0
    getCodeDataObject(TUIEllipse, m_overdrive, "ArcGaugeOverdrive", false);
    // the three optional ones go through (optional) and keep the member null unless the object IsA the type
    SpaceHudUtil::findOptional(*this, TUIEllipse, "ArcTick", m_tick);
    SpaceHudUtil::findOptional(*this, TUIEllipse, "ArcOverlay", m_overlay);
    SpaceHudUtil::findOptional(*this, TUIText, "Text", m_text);                 // the name "Text"
}

CuiArcGuage::~CuiArcGuage()
{
    m_tick = nullptr;
    m_gauge = nullptr;
    m_overlay = nullptr;
    m_text = nullptr;
}

void CuiArcGuage::performActivate()
{
    m_dirty = true;
    setIsUpdating(true);
}

void CuiArcGuage::performDeactivate()
{
    setIsUpdating(false);
}

void CuiArcGuage::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (deltaTimeSecs > 1.1754944e-38f)                                         // FLT_MIN: a zero frame time leaves the widgets alone
    {
        updateArc();
        updateText();
        m_dirty = false;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// `fld old; fsub 1e-5; fcomp new` -> set when new < old - 1e-5 (or unordered); else `fld 1e-5; fadd old; fcomp new` -> set when
// old + 1e-5 < new.  Both sums are rounded to the precision control (the comparison is against the float operand).
bool CuiArcGuage::valueChanges(float oldValue, float newValue)
{
    const X87::Rounder q;
    const double low = q(static_cast<double>(oldValue) - static_cast<double>(cs_epsilon));
    if (!(low <= static_cast<double>(newValue)))                                // `test ah, 0x41; jp`: C0 = C3 = 0 (greater) or unordered
        return true;
    const double high = q(static_cast<double>(cs_epsilon) + static_cast<double>(oldValue));
    return high < static_cast<double>(newValue);                                // `test ah, 1; je`: set only when C0 (high < new)
}

void CuiArcGuage::setValue(float value)
{
    if (valueChanges(m_value, value))
    {
        m_value = value;
        m_dirty = true;
    }
}

void CuiArcGuage::setTextScale(float scale)
{
    if (valueChanges(m_textScale, scale))
    {
        m_textScale = scale;
        m_dirty = true;
    }
}

void CuiArcGuage::setMaxValue(float maximum)
{
    if (valueChanges(m_maxValue, maximum))
    {
        m_maxValue = maximum;
        m_dirty = true;
    }
}

void CuiArcGuage::setTickValue(float value)
{
    if (valueChanges(m_tickValue, value))
    {
        m_tickValue = value;
        m_dirty = true;
    }
}

void CuiArcGuage::setShowTick(bool show)
{
    if (m_showTick == show)
        return;
    m_showTick = show;
    m_dirty = true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
int CuiArcGuage::computeTextValue(float textScale, float value)
{
    const X87::Rounder q;
    return SpaceHudUtil::ftol(q(static_cast<double>(textScale) * static_cast<double>(value)));   // fld +0xa8; fmul +0xa0; __ftol
}

void CuiArcGuage::updateText()
{
    if (!m_text || !m_dirty)
        return;
    char buffer[0x80];
    std::snprintf(buffer, sizeof(buffer), "%d", computeTextValue(m_textScale, m_value));
    m_text->SetText(UIUnicode::narrowToWide(buffer));                           // UIText::SetText
}

void CuiArcGuage::computeLayout(float value, float maximum, float tickValue, bool showTick, float arcBegin, float arcEnd, ArcLayout &out)
{
    const X87::Rounder q;
    // value above the maximum: the gauge is full against the value itself and the excess is the overdrive
    double filled = value;                                                      // st0
    float localMax = maximum;                                                   // [ebp-4]
    float overdrive = 0.0f;                                                     // [ebp-0xc]
    if (value > maximum)                                                        // fld +0xa0; fcomp +0xa4; test ah, 0x41; jne (taken while value <= maximum)
    {
        localMax = value;
        overdrive = static_cast<float>(q(static_cast<double>(value) - static_cast<double>(maximum)));   // fsub +0xa4; fstp [ebp-0xc]
        filled = maximum;                                                       // fld +0xa4
    }
    const float span = static_cast<float>(q(static_cast<double>(arcEnd) - static_cast<double>(arcBegin)));   // fld [ebp-0x14]; fsub [ebp-8]; fstp [ebp-0x18]

    const double inverse = localMax > cs_epsilon ? q(1.0 / static_cast<double>(localMax)) : 0.0;          // fld 1.0; fdiv [ebp-4] (else fld 0.0)
    double ratio = q(filled * inverse);                                         // fmulp
    if (ratio < 0.0)                                                            // fcom 0.0; test ah, 5; jp: below zero -> 0
        ratio = 0.0;
    else if (ratio > 1.0)                                                       // fcom 1.0; test ah, 0x41; jne: above one -> 1
        ratio = 1.0;
    out.gaugePercent = static_cast<float>(q(ratio + static_cast<double>(cs_percentBias)));       // fadd; fstp [ebp-0x10]

    out.overdriveVisible = overdrive > 0.0f;                                    // fld [ebp-0xc]; fcomp 0.0; test ah, 0x41; jne (hidden while <= 0)
    out.overdrivePercent = static_cast<float>(q(1.0 - static_cast<double>(out.gaugePercent)));   // fld 1.0; fsub [ebp-0x10]; fstp [esp]

    out.tickBegin = 0.0f;
    out.tickEnd = 0.0f;
    if (showTick)
    {
        const double tickRatio = localMax > cs_epsilon ? q(static_cast<double>(tickValue) / static_cast<double>(localMax)) : 0.0;     // fld +0xac; fdiv [ebp-4]
        const double t = q(q(tickRatio * static_cast<double>(span)) + static_cast<double>(arcBegin));   // fmul [ebp-0x18]; fadd [ebp-8]
        out.tickBegin = static_cast<float>(q(t - static_cast<double>(cs_tickHalfWidth)));          // fld; fsubr st(1); fstp +0x124
        out.tickEnd = static_cast<float>(q(static_cast<double>(cs_tickHalfWidth) + t));            // fld; fadd st(1); fstp +0x128
    }
}

void CuiArcGuage::updateArc()
{
    if (!m_dirty || !m_gauge)
        return;
    const float arcBegin = m_gauge->GetArcBegin();                              // ArcGauge +0x124
    const float arcEnd = m_gauge->GetArcEnd();                                  // ArcGauge +0x128
    ArcLayout layout;
    computeLayout(m_value, m_maxValue, m_tickValue, m_showTick, arcBegin, arcEnd, layout);
    m_gauge->SetPercent(layout.gaugePercent);

    if (m_overdrive)
    {
        if (layout.overdriveVisible)
        {
            m_overdrive->SetVisible(true);                                      // vtable +0xb4(1)
            m_overdrive->SetPercent(layout.overdrivePercent);
            m_overdrive->SetArcBegin(arcEnd);                                   // +0x124 = the gauge's end, +0x14c = 1
            m_overdrive->SetArcEnd(arcBegin);                                   // +0x128 = the gauge's begin, +0x14c = 1
        }
        else
            m_overdrive->SetVisible(false);
    }

    if (m_tick)
    {
        m_tick->SetVisible(m_showTick);                                         // vtable +0xb4(+0xb1)
        if (m_showTick)
        {
            m_tick->SetArcBegin(layout.tickBegin);
            m_tick->SetArcEnd(layout.tickEnd);
        }
    }

    if (m_overlay)
        m_overlay->SetVisible(getPage().IsVisible());                           // the mediator page's visible flag (+0x7c bit 0)
}
