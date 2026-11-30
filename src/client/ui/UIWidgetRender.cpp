// UIWidgetRender.cpp -- the render traversal of the UI library: UIWidget::RenderDefault (the background), UIPage::Render and the child loop.
//
// The three render phases of a UIButton child are run by the page when it keeps a button list (mScratchVector)
// the loop draws every non-button child and the background of every button, then all button icons, then all button texts.
#include "UIWidgetRenderHelper.h"
#include "UIButton.h"
#include "UICanvas.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIRectangleStyle.h"
#include "UIRenderState.h"
#include "UIWidget.h"
#include "UIWidgetRectangleStyles.h"

void UIWidget::RenderDefault(UICanvas &canvas, const UIWidgetRectangleStyles *fallback) const
{
    if (mBackgroundColor.a == 0)
        return;

    const UIColor savedColor = canvas.GetColor();
    UIRectangleStyle *style = mRectangleStyles->GetStyle(*this, fallback);
    const float savedOpacity = canvas.GetOpacity();

    canvas.ModifyColor(mBackgroundTint);
    // opacity: canvas opacity times the background alpha (alpha * 1/255 first, as the x87 sequence evaluates it)
    canvas.SetOpacity(static_cast<float>(mBackgroundColor.a) * (1.0f / 255.0f) * canvas.GetOpacity());

    // no style, or one without a centre image: fill the rectangle with the background colour (a colour-only blit of the widget area)
    if (!style || !style->GetFragment(UIRectangleStyle::F_Center))
    {
        const UIColor outer = canvas.GetColor();
        canvas.ModifyColor(mBackgroundColor);
        canvas.BltFrom(nullptr, UIPoint::zero, mScrollLocation, mSize);
        // the original restores the three colour bytes it changed (the alpha byte belongs to the opacity restored below)
        UIColor restored = canvas.GetColor();
        restored.r = outer.r;
        restored.g = outer.g;
        restored.b = outer.b;
        canvas.SetColor(restored);
    }

    if (style)
    {
        if (HasAttribute(BF_BackgroundScrolls))
        {
            UISize extent(0, 0);
            GetScrollExtent(extent);
            style->Render(UIManager::gUIManager().GetAnimationState(), canvas, extent);
        }
        else
        {
            canvas.Translate(mScrollLocation.x, mScrollLocation.y);
            style->Render(UIManager::gUIManager().GetAnimationState(), canvas, mSize);
            canvas.Translate(-mScrollLocation.x, -mScrollLocation.y);
        }
    }

    UIColor restored = canvas.GetColor();
    restored.r = savedColor.r;
    restored.g = savedColor.g;
    restored.b = savedColor.b;
    canvas.SetColor(restored);
    canvas.SetOpacity(savedOpacity);
}

namespace
{
    // sets the canvas up for one child (state, deformer, opacity, clip, translation, rotation, colour) and draws it
    // phase: -1 whole widget (Render), 0 button background, 1 button icon, 2 button text (the last three only for a UIButton)
    void renderWidget(UICanvas &canvas, UIWidget &widget, int phase = -1)
    {
        canvas.RestoreState();
        UIDeformer *deformer = widget.GetDeformer();
        if (deformer)
            canvas.QueueDeformer(*deformer);

        canvas.SetOpacity(UIWidget::ComputeRelativeOpacity(widget.GetOpacity() * canvas.GetOpacity(), widget.GetOpacityRelativeMin()));

        const float savedTextOpacity = UIRenderState::GetTextOpacityRelativeMin();
        if (widget.HasAttribute(UIWidget::BF_TextOpacityRelativeApply))
            UIRenderState::SetTextOpacityRelativeMin(widget.GetTextOpacityRelativeMin());

        if (canvas.IsNotTransparent() || canvas.IsDeforming())
        {
            canvas.Flush();
            const UIPoint &location = widget.GetLocation();
            const UISize &size = widget.GetSize();
            const UIPoint &scroll = widget.GetScrollLocation();
            if (canvas.Clip(location.x, location.y, location.x + size.x, location.y + size.y))
            {
                canvas.Translate(location.x - scroll.x, location.y - scroll.y);
                if (widget.GetRotation() != 0.0f)
                {
                    const int halfW = size.x / 2, halfH = size.y / 2;
                    canvas.Translate(halfW, halfH);
                    canvas.Rotate(widget.GetRotation());
                    canvas.EnableFiltering(true);
                    canvas.Translate(-halfW, -halfH);
                }
                canvas.ModifyColor(widget.GetColor());
                if (!widget.IsA(TUIButton) || phase == -1)
                    widget.Render(canvas);
                else if (phase == 0)
                    static_cast<UIButton &>(widget).RenderBackground(canvas);
                else if (phase == 1)
                    static_cast<UIButton &>(widget).RenderIcon(canvas);
                else if (phase == 2)
                    static_cast<UIButton &>(widget).RenderText(canvas);
            }
            UIRenderState::SetTextOpacityRelativeMin(savedTextOpacity);
        }

        if (deformer)
            canvas.DequeueDeformer(*deformer);
    }
}

// The exported face of the file local renderWidget (UIWidgetRenderHelper.h; used by UIGBuffer's widget primitives)
void UIWidgetRenderHelper::renderWidget(UICanvas &canvas, UIWidget &widget, int phase) { ::renderWidget(canvas, widget, phase); }

// RenderObjects is a static helper: (canvas, widgets, button scratch vector). UIPage::Render passes the page's scratch vector (+0x10c), which turns on
// the three button phases (backgrounds with the other widgets, then all icons, then all texts); UITabSet / UIComposite pass null (no phases).
void UIPage::RenderChildren(UICanvas &canvas, const UIWidgetList &widgets) const { RenderObjects(canvas, widgets, mScratchVector); }

void UIPage::RenderObjects(UICanvas &canvas, const UIWidgetList &widgets, UIWidgetList *buttonScratch)
{
    canvas.PushState();
    UIWidgetList buttons;
    const bool phased = buttonScratch != nullptr;
    for (size_t i = widgets.size(); i > 0; --i)
    {
        UIWidget *child = widgets[i - 1];
        if (!child || !child->WillDraw())
            continue;
        if (child->IsA(TUIButton) && phased)
        {
            renderWidget(canvas, *child, 0);
            buttons.push_back(child);
        }
        else
        {
            renderWidget(canvas, *child, -1);
        }
    }
    for (size_t i = 0; i < buttons.size(); ++i)
        renderWidget(canvas, *buttons[i], 1);
    for (size_t i = 0; i < buttons.size(); ++i)
        renderWidget(canvas, *buttons[i], 2);
    canvas.PopState();
}

void UIPage::Render(UICanvas &canvas) const
{
    if (HasPageAttribute(PA_PackDirty))
        const_cast<UIPage *>(this)->Pack();

    const bool isRoot = GetParent() == nullptr;
    if (isRoot)
    {
        if (!WillDraw())
            return;
        canvas.PushState();
        const UIPoint &location = GetLocation();
        const UISize &size = GetSize();
        canvas.Translate(location.x, location.y);
        canvas.Clip(location.x, location.y, size.x + location.x, size.y + location.y);
        canvas.Translate(-GetScrollLocation().x, -GetScrollLocation().y);
        canvas.ModifyOpacity(GetOpacity());
    }

    RenderDefault(canvas);

    const UIWidgetList &widgets = GetWidgetVector();   // rebuilds the cached vector when it is dirty
    if (!widgets.empty())
        RenderChildren(canvas, widgets);

    if (isRoot)
        canvas.PopState();
}
