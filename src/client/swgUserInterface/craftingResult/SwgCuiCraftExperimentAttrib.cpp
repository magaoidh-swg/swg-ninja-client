// SwgCuiCraftExperimentAttrib.cpp -- see SwgCuiCraftExperimentAttrib.h.
#include "SwgCuiCraftExperimentAttrib.h"

#include "CraftResultHost.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "Fatal.h"
#include "Ftol.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <algorithm>

namespace
{
    const char *const cs_innerButtonName = "b";         // the button inside a percent page
}

SwgCuiCraftExperiment::Attrib::Attrib(UIPage &page, SwgCuiCraftExperiment &mediatorExperiment)
: CuiMediator("SwgCuiCraftExperiment::Attrib", page),
  UIEventCallback(),
  m_pageInner(nullptr),
  m_pageCur(nullptr),
  m_pageExp(nullptr),
  m_pageMax(nullptr),
  m_pageResourceMax(nullptr),
  m_textLabel(nullptr),
  m_textValue(nullptr),
  m_index(0),
  m_min(0.0f),
  m_max(0.0f),
  m_cur(0.0f),
  m_resourceMax(0.0f),
  m_exp(0),
  m_name(),
  m_mediatorExperiment(mediatorExperiment),
  m_expBegin(0),
  m_expEnd(0),
  m_expPointsAvailable(0),
  m_mouseDown(false)
{
    for (int i = 0; i < NumPercents; ++i)
    {
        m_percentPages[i] = nullptr;
        m_percentButtons[i] = nullptr;
    }

    getCodeDataObject(TUIPage, m_pageCur, "pageCur", false);
    getCodeDataObject(TUIPage, m_pageMax, "pageMax", false);
    getCodeDataObject(TUIPage, m_pageResourceMax, "pageResourceMax", false);
    getCodeDataObject(TUIPage, m_pageExp, "pageExp", false);
    getCodeDataObject(TUIPage, m_pageInner, "pageInner", false);
    getCodeDataObject(TUIText, m_textLabel, "textName", false);
    getCodeDataObject(TUIText, m_textValue, "textValue", false);

    m_textLabel->SetPreLocalized(true);
    m_textValue->SetPreLocalized(true);

    registerMediatorObject(*m_pageMax, true);
    registerMediatorObject(*m_pageInner, true);

    // the percent boxes: the child pages of pageExp, each with an inner button "b"
    {
        int index = 0;
        const UIBaseObject::UIObjectList &children = m_pageExp->GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end() && index < NumPercents; ++it)
        {
            UIBaseObject *const child = *it;
            if (child->IsA(TUIPage))
            {
                m_percentPages[index] = static_cast<UIPage *>(child);
                m_percentButtons[index] = static_cast<UIButton *>(child->GetChild(cs_innerButtonName));     // vtable +0x4c
                registerMediatorObject(*m_percentPages[index], true);
                ++index;
            }
        }
    }
}

SwgCuiCraftExperiment::Attrib::~Attrib()
{
    // the StringId member (a heap StringId in the original) is released by its destructor
}

void SwgCuiCraftExperiment::Attrib::performActivate()
{
    setExp(0);
    m_mouseDown = false;
}

void SwgCuiCraftExperiment::Attrib::performDeactivate()
{
}

bool SwgCuiCraftExperiment::Attrib::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context->GetParent() == m_pageExp)
    {
        // an exp box
        if (msg.Type == UIMessage::LeftMouseDown)
        {
            const int expIndex = findExpIndex(context);
            if (expIndex >= 0 && expIndex < NumPercents)
            {
                setExp(expIndex - m_expBegin + 1);
                return false;
            }
            Warning("bad exp widget");
        }
    }
    else if (context == m_pageInner)
    {
        if (msg.Type == UIMessage::LeftMouseDown || (msg.Type == UIMessage::MouseMove && m_mouseDown))
        {
            // the x offset of the value bar inside the inner page
            UIWidget *const valueWidget = m_pageCur->GetParentWidget();
            long x = valueWidget->GetLocation().x;
            for (UIWidget *parent = valueWidget->GetParentWidget(); parent && parent != m_pageInner; parent = parent->GetParentWidget())
                x += parent->GetLocation().x;

            const long relpos = msg.MouseCoords.x - x;
            const long end = valueWidget->GetWidth();
            if (relpos < 0)
                setExp(0);
            else if (end < relpos)
                setExp(m_expEnd - m_expBegin);
            else if (end == 0)
                setExp(0);          // the original divides by the width here (a zero width page cannot be hit by a click)
            else
                setExp((relpos * 10) / end - m_expBegin + 1);

            m_mouseDown = true;
            return false;
        }
        if (msg.Type == UIMessage::LeftMouseUp)
            m_mouseDown = false;
    }
    return true;
}

void SwgCuiCraftExperiment::Attrib::setTextLabel(const StringId &name)
{
    m_name = name;                                                              // the table, the text and the index
    // the attribute names may contain upper case characters: localize the lower case text
    const StringId lowerName(m_name.getTable(), Unicode::toLower(m_name.getText()));     // toLower, StringId
    UIString label;
    lowerName.localize(label);
    m_textLabel->SetLocalText(label);
}

void SwgCuiCraftExperiment::Attrib::setAttrib(int index, const StringId &name, float minValue, float maxValue, float curValue, float resourceMaxValue)
{
    m_min = minValue;
    m_max = maxValue;
    m_index = index;
    m_resourceMax = resourceMaxValue;
    m_exp = 0;
    m_cur = curValue;

    setTextLabel(name);

    // the tooltip: the weights of the draft schematic that is being crafted
    UIString tooltip;
    const DraftSchematicInfo *const dsi = DraftSchematicManager::findDraftSchematic(CraftResultHost::host().getCurrentDraftSchematicCrc());
    if (dsi)
        CraftResultHost::host().formatDraftAttribWeights(*dsi, tooltip, name.localize());
    getPage().SetLocalTooltip(tooltip);

    // convert to the percent range (x87 at the precision of the process: every fsub / fmul is rounded, the float stores keep 24 bits)
    const X87::Rounder r;
    const double relativeMaxExt = r(static_cast<double>(maxValue) - static_cast<double>(minValue));
    const float relativeMax = static_cast<float>(relativeMaxExt);
    const float relativeCur = static_cast<float>(r(static_cast<double>(curValue) - static_cast<double>(minValue)));
    const float relativeResourceMax = static_cast<float>(r(static_cast<double>(resourceMaxValue) - static_cast<double>(minValue)));

    if (relativeMaxExt == 0.0)
        return;

    const int resourceMaxPercent = SharedMath::ftolLow32(r(static_cast<double>(relativeResourceMax) * 100.0));
    const int curPercent = SharedMath::ftolLow32(r(static_cast<double>(relativeCur) * 100.0));

    const long maxParentLength = m_pageMax->GetParentWidget()->GetWidth();
    const long usableLength = m_pageCur->GetParentWidget()->GetWidth();

    m_pageMax->SetWidth(SharedMath::ftolLow32(r.mul(static_cast<double>(maxParentLength), static_cast<double>(relativeMax))));
    m_pageCur->SetWidth(SharedMath::ftolLow32(r.mul(static_cast<double>(static_cast<float>(usableLength)), static_cast<double>(relativeCur))));
    m_pageResourceMax->SetWidth(SharedMath::ftolLow32(r.mul(static_cast<double>(static_cast<float>(usableLength)), static_cast<double>(relativeResourceMax))));

    UIString percentText;
    UIUtils::FormatLong(percentText, curPercent);
    percentText.push_back(static_cast<UIString::value_type>('%'));              // 0x25
    m_textValue->SetLocalText(percentText);

    m_expBegin = curPercent / 10;
    m_expEnd = resourceMaxPercent / 10;
    if (m_expEnd * 10 < resourceMaxPercent)
        ++m_expEnd;
    if (curPercent == resourceMaxPercent)
        m_expBegin = m_expEnd;
    m_expEnd = std::min(static_cast<int>(NumPercents), m_expEnd);

    updateExpBoxes();
}

void SwgCuiCraftExperiment::Attrib::setExp(int exp)
{
    const int maxExp = m_expEnd - m_expBegin;
    const int curMaxExp = std::min(maxExp, m_expPointsAvailable + m_exp);
    exp = std::min(exp, curMaxExp);

    if (exp < 0)
        return;

    int diff = exp - m_exp;
    if (diff < 1)
        diff = -m_mediatorExperiment.releasePoints(-diff);
    else
        diff = m_mediatorExperiment.fetchPoints(diff);

    m_exp += diff;
    setExpPointsAvailable(m_expPointsAvailable - diff);
}

void SwgCuiCraftExperiment::Attrib::updateExpBoxes()
{
    const int maxExp = m_expEnd - m_expBegin;
    const int curMaxExp = std::min(maxExp, m_expPointsAvailable + m_exp);

    for (int i = 0; i < NumPercents; ++i)
    {
        UIPage *const page = m_percentPages[i];
        UIButton *const button = m_percentButtons[i];

        page->SetVisible(true);

        if (i < m_expBegin)
        {
            button->SetVisible(true);
            button->SetEnabled(false);
            button->SetIsToggleDown(false);
        }
        else if (i < m_expEnd)
        {
            button->SetVisible(true);
            button->SetEnabled(true);
            button->SetIsToggleDown(i < m_expBegin + m_exp);
        }
        else
        {
            button->SetVisible(false);
            button->SetEnabled(false);
        }

        page->SetEnabled(i < m_expBegin + curMaxExp);
    }

    m_pageExp->SetPackDirty(true);
}

int SwgCuiCraftExperiment::Attrib::findExpIndex(UIWidget *widget) const
{
    if (widget->IsA(TUIButton))
    {
        for (int i = 0; i < NumPercents; ++i)
            if (static_cast<UIWidget *>(m_percentButtons[i]) == widget)
                return i;
    }
    else
    {
        for (int i = 0; i < NumPercents; ++i)
            if (static_cast<UIWidget *>(m_percentPages[i]) == widget)
                return i;
    }
    return -1;
}

void SwgCuiCraftExperiment::Attrib::setExpPointsAvailable(int points)
{
    m_expPointsAvailable = points;
    updateExpBoxes();
}
