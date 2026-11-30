// CuiWidget3dLabel.cpp -- see CuiWidget3dLabel.h.
#include "CuiWidget3dLabel.h"

#include "UICanvas.h"
#include "UIRenderState.h"
#include "UITextStyle.h"

CuiWidget3dLabel::CuiWidget3dLabel() : m_style(nullptr), m_width(0), m_color(UIColor::white), m_opacity(1.0f), m_fading(false)
{
}

CuiWidget3dLabel::~CuiWidget3dLabel()
{
    setStyle(nullptr);
}

void CuiWidget3dLabel::setStyle(UITextStyle *style)
{
    if (style == m_style)
        return;
    if (style)
        style->Attach(nullptr);         // vtable +0x10
    if (m_style)
        m_style->Detach(nullptr);       // vtable +0x14
    m_style = style;
    recompute();
}

void CuiWidget3dLabel::recompute()
{
    if (m_style && !m_text.empty())
    {
        int leading = 0;
        m_style->GetTextExtent(m_text, m_width, leading, true, true);
        return;
    }
    m_width = 0;
}

void CuiWidget3dLabel::setText(const UIString &text, const UIColor &color)
{
    if (m_text != text)
    {
        m_text = text;
        recompute();
    }
    m_color = color;
}

void CuiWidget3dLabel::setFading(bool fading)
{
    m_fading = fading;
    if (!fading)
        m_opacity = 1.0f;
}

void CuiWidget3dLabel::update(float time)
{
    if (m_fading)
        m_opacity -= time;
    if (m_opacity < 0.0f)
    {
        m_opacity = 0.0f;
        m_fading = false;
    }
}

void CuiWidget3dLabel::render(const UISize &widgetSize, UICanvas &canvas, int index) const
{
    if (!m_style || m_text.empty())
        return;

    UIPoint origin(0, 0);
    int alignment = UITextStyle::A_Right;      // local_c = 2
    bool wrapped = false;
    if (index == 0)
        wrapped = true;
    else if (index == 2)
    {
        if (m_width < widgetSize.x)
        {
            origin.y = widgetSize.y - static_cast<int>(m_style->GetLeading());
            alignment = UITextStyle::A_Center;
        }
        else
        {
            origin.y = widgetSize.y + static_cast<int>(m_style->GetLeading()) * -2;
            wrapped = true;
            alignment = UITextStyle::A_Center;
        }
    }
    else if (index == 1)
        alignment = UITextStyle::A_Left;

    const bool dropShadows = UIRenderState::GetDropShadowsEnabled();
    UIRenderState::SetDropShadowsEnabled(true);
    canvas.PushState();
    canvas.ModifyOpacity(m_opacity);                          // opacity *= m_opacity, the alpha byte re-derived
    canvas.SetColor(m_color);                                 // the three colour bytes
    if (!wrapped)
    {
        UITextStyle::LineState state;
        state.canvas = &canvas;
        state.alignment = alignment;
        state.begin = m_text.data();
        state.end = m_text.data() + m_text.size();
        state.x = origin.x;
        state.y = origin.y;
        state.boxWidth = widgetSize.x;
        state.lineWidth = m_width;
        state.truncate = true;
        state.baseColor = UIColor::white;
        m_style->RenderLine(state, nullptr);
    }
    else
    {
        const int wrapWidth = widgetSize.x;
        m_style->RenderText(alignment, m_text, canvas, origin, &wrapWidth, 2, true, false);
    }
    canvas.PopState();
    UIRenderState::SetDropShadowsEnabled(dropShadows);
}
