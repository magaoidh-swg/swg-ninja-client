// SwgCuiMfdStatus.cpp -- see SwgCuiMfdStatus.h.
#include "SwgCuiMfdStatus.h"

#include "Fatal.h"
#include "SwgCuiHudServices.h"
#include "UIBaseObject.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <string>

namespace
{
    UIPage *parentPage(UIWidget *w)                                  // dynamic_cast<UIPage *>(widget->GetParent)
    {
        return w ? dynamic_cast<UIPage *>(w->GetParent()) : nullptr;
    }

    UIString toUi(const char *s) { return UIUnicode::narrowToWide(s); }

    // the cast of the original's __ftol: truncation toward zero
    int ftol(float v) { return static_cast<int>(v); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwgCuiMfdStatus
SwgCuiMfdStatus::SwgCuiMfdStatus(const char *mediatorDebugName, UIPage &page)
: CuiMediator(mediatorDebugName, page), UIEventCallback(), m_target(), m_directionArrow(nullptr)
{
    // "directionArrow": an optional UIImage (typeId 0x16); anything else under that name is ignored (the original tests IsA before it stores the pointer)
    UIImage *arrow = nullptr;
    getCodeDataObject(TUIImage, arrow, "directionArrow", true);
    m_directionArrow = arrow;
}

SwgCuiMfdStatus::~SwgCuiMfdStatus()
{
    m_directionArrow = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwgCuiMfdStatusBar
SwgCuiMfdStatusBar::SwgCuiMfdStatusBar(UIPage &page, bool showName)
: CuiMediator("SwgCuiMfdStatusBar", page),
  UIEventCallback(),
  m_valueText(nullptr),
  m_current(nullptr),
  m_currentMax(nullptr),
  m_normalMax(nullptr),
  m_recentMax(nullptr),
  m_recentCurrent(nullptr),
  m_lastCurrent(0),
  m_lastCurrentMax(0),
  m_lastMax(0),
  m_recentMaxValue(0.0f),
  m_recentCurrentValue(0.0f),
  m_recentMaxEdge(0),
  m_recentCurrentEdge(0),
  m_horizontal(1),
  m_currentMargin(0, 0),
  m_currentMaxMargin(0, 0),
  m_pageSize(0, 0),
  m_showName(showName),
  m_attributeIndex(0),
  m_currentTick(nullptr),
  m_tickPosition(0)
{
    getCodeDataObject(TUIText, m_valueText, "ValueText", true);
    getCodeDataObject(TUIPage, m_current, "current", false);
    getCodeDataObject(TUIPage, m_currentMax, "currentMax", true);
    // the margins are properties of the bar's page (UIBaseObject::GetPropertyPoint)
    getPage().GetPropertyPoint(UILowerString("currentMargin"), m_currentMargin);
    getPage().GetPropertyPoint(UILowerString("currentMaxMargin"), m_currentMaxMargin);
    if (m_currentMax)
        getCodeDataObject(TUIPage, m_recentMax, "recentMax", false);
    getCodeDataObject(TUIPage, m_recentCurrent, "recentCurrent", false);
    getCodeDataObject(TUIPage, m_normalMax, "normalMax", false);

    UINarrowString orientation;
    if (getPage().GetPropertyNarrow(UILowerString("Orientation"), orientation))
    {
        if (orientation == "vertical")
            m_horizontal = 0;
        else if (orientation == "horizontal")
            m_horizontal = 1;
        else
            Warning("Invalid orientation property for SwgCuiMfdStatusBar: '%s'", orientation.c_str());
    }

    // the edge sizes of the recent bars: the size of the style fragment 3 of the image style the bar page draws with.  The bar
    // pages here are plain pages without an image style of their own (the retail pages put the style in the page's first child), so the edges stay 0 unless a
    // rectangle style supplies them.  (UNIMPLEMENTED: the rectangle style fragment size; the layout maths below do not need it.)
    getCodeDataObject(TUIPage, m_currentTick, "currentTick", true);
}

SwgCuiMfdStatusBar::~SwgCuiMfdStatusBar()
{
    deactivate();
}

int SwgCuiMfdStatusBar::axisSize(const UIWidget &w) const
{
    return m_horizontal == 0 ? static_cast<int>(w.GetSize().y) : static_cast<int>(w.GetSize().x);
}

int SwgCuiMfdStatusBar::axisPosition(const UIWidget &w, int total) const
{
    const int v = m_horizontal == 0 ? static_cast<int>(w.GetLocation().y) : static_cast<int>(w.GetLocation().x);
    return m_horizontal == 0 ? total - v : v;
}

void SwgCuiMfdStatusBar::setAxisSize(UIWidget &w, int size) const
{
    if (m_horizontal == 0)
        w.SetHeight(size);
    else
        w.SetWidth(size);
}

void SwgCuiMfdStatusBar::setAxisPosition(UIWidget &w, int total, int position) const
{
    if (m_horizontal == 0)
        w.SetLocation(w.GetLocation().x, (total - position) - axisSize(w), false);
    else
        w.SetLocation(position, w.GetLocation().y, false);
}

void SwgCuiMfdStatusBar::setValueColor(const UIColor &color)
{
    if (m_current)
        m_current->SetColor(color, false);
}

void SwgCuiMfdStatusBar::setValue(int overallMax, int max, int currentMax, int current, float deltaTime, int tick)
{
    m_pageSize = getPage().GetSize();
    const SwgCuiHudServices::Services &services = SwgCuiHudServices::services();

    if (m_valueText && current != m_lastCurrent)
    {
        char text[32];
        std::snprintf(text, sizeof(text), "%d", current);
        m_valueText->SetLocalText(toUi(text));
    }

    if (current != m_lastCurrent || currentMax != m_lastCurrentMax || max != m_lastMax)
    {
        char text[64];
        std::snprintf(text, sizeof(text), "%d/%d (%d)", current, currentMax, max);
        UIString tooltip = toUi(text);
        if (m_showName && m_attributeIndex >= 0 && m_attributeIndex < 10)
        {
            UIString name;
            UIString description;
            if (services.attributeName)
                name = services.attributeName(m_attributeIndex);
            else
                SwgCuiHudServices::unimplemented("SwgCuiMfdStatusBar::setValue: Attributes::getAttributeName / StringId::localize");
            if (services.attributeDescription)
                description = services.attributeDescription(m_attributeIndex);
            tooltip = name + toUi(": ") + tooltip;
            tooltip.push_back(static_cast<UIChar>('\n'));
            tooltip += description;
        }
        getPage().SetLocalTooltip(tooltip);
    }

    m_lastCurrent = current;
    m_lastCurrentMax = currentMax;
    m_lastMax = max;
    m_tickPosition = tick;

    // ---- normalMax: the whole bar, scaled by this bar's maximum against the largest one of the panel ---------------------------------------------------
    if (UIPage *const normalParent = parentPage(m_normalMax))
    {
        if (overallMax != 0)
        {
            const int total = axisSize(*normalParent);
            setAxisSize(*m_normalMax, (total * max) / overallMax);
            setAxisPosition(*m_normalMax, total, 0);
        }
    }

    // ---- currentMax (the maximum reduced by the wounds), recentMax (the fading difference), the tick -----------------------------------------------------
    if (m_currentMax)
    {
        UIPage *const page = parentPage(m_currentMax);
        if (page)
        {
            const int marginY = static_cast<int>(m_currentMaxMargin.y);                 // +0xcc
            const int marginX = static_cast<int>(m_currentMaxMargin.x);                 // +0xc8
            const int minimum = m_horizontal == 0 ? static_cast<int>(m_currentMax->GetMinimumSize().y) : static_cast<int>(m_currentMax->GetMinimumSize().x);
            const int total = axisSize(*page);
            if (max == 0)
            {
                setAxisSize(*m_currentMax, minimum);
                setAxisPosition(*m_currentMax, total, total - minimum);
            }
            else
            {
                const int position = ((((total - minimum) - marginY) - marginX) * currentMax) / max + marginX;
                setAxisPosition(*m_currentMax, total, position);
                setAxisSize(*m_currentMax, total - position);
            }
        }

        if (m_recentMax)
        {
            if (UIPage *const recentParent = parentPage(m_recentMax))
            {
                const float currentMaxF = static_cast<float>(m_lastCurrentMax);
                if (currentMaxF >= m_recentMaxValue || max == 0)
                {
                    m_recentMaxValue = currentMaxF;
                    m_recentMax->SetVisible(false);                                    // vtable +0xb4
                }
                else
                {
                    m_recentMax->SetVisible(true);
                    const int total = axisSize(*recentParent);
                    const int length = ftol(((m_recentMaxValue - currentMaxF) * static_cast<float>(total)) / static_cast<float>(max));
                    const int position = axisPosition(*m_currentMax, total) + axisSize(*m_currentMax);
                    setAxisPosition(*m_recentMax, 0, position);
                    setAxisSize(*m_recentMax, length);
                    m_recentMaxValue = m_recentMaxValue - ((m_recentMaxValue - currentMaxF) * deltaTime) * 4.0f;
                    if (currentMaxF - 1.0f <= m_recentMaxValue && m_recentMaxValue <= currentMaxF + 1.0f)
                        m_recentMaxValue = currentMaxF;
                }
            }
        }

        if (m_currentTick)
        {
            if (UIPage *const tickParent = parentPage(m_currentTick))
            {
                const int total = axisSize(*tickParent);
                if (overallMax != 0)
                {
                    const int half = axisSize(*m_currentTick) / 2;
                    setAxisPosition(*m_currentTick, total, (total * tick) / overallMax - half);
                }
                else
                    setAxisPosition(*m_currentTick, total, 0);
            }
        }
    }

    // ---- current (the value), recentCurrent (the fading difference) ---------------------------------------------------------------------------------------
    if (UIPage *const page = parentPage(m_current))
    {
        const int marginY = static_cast<int>(m_currentMargin.y);                       // +0xc4
        const int marginX = static_cast<int>(m_currentMargin.x);                       // +0xc0
        const int total = axisSize(*page);
        const int base = m_currentMax ? axisPosition(*m_currentMax, total) : total;
        const int available = (base - marginY) - marginX;
        if (currentMax != 0)
        {
            setAxisSize(*m_current, (available * current) / currentMax);
            setAxisPosition(*m_current, total, marginX);
        }
        else
        {
            setAxisPosition(*m_current, total, marginX);
            setAxisSize(*m_current, 0);
        }

        if (m_recentCurrent)
        {
            const float currentMaxF = static_cast<float>(m_lastCurrentMax);
            if (!(m_recentCurrentValue < currentMaxF))
                m_recentCurrentValue = currentMaxF;                                   // min(recent, currentMax)
            const float currentF = static_cast<float>(m_lastCurrent);
            if (m_recentCurrentValue <= currentF || currentMax == 0)
            {
                m_recentCurrentValue = currentF;
                m_recentCurrent->SetVisible(false);
            }
            else
            {
                const int size = axisSize(*m_current);
                const int position = axisPosition(*m_current, total);
                const int length = ftol(((m_recentCurrentValue - currentF) * static_cast<float>(available)) / static_cast<float>(currentMax));
                setAxisSize(*m_recentCurrent, length);
                setAxisPosition(*m_recentCurrent, total, position + size);
                m_recentCurrent->SetVisible(true);
                m_recentCurrentValue = m_recentCurrentValue - ((m_recentCurrentValue - currentF) * deltaTime) * 8.0f;
                if (!(currentF < m_recentCurrentValue))
                    m_recentCurrentValue = currentF;                                  // max(recent, current)
                if (currentF - 1.0f <= m_recentCurrentValue && m_recentCurrentValue <= currentF + 1.0f)
                    m_recentCurrentValue = currentF;
            }
        }
    }
}
