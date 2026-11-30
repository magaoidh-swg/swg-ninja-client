// UIButton.cpp -- see UIButton.h.  Floating point: the retail client runs x87 in 24-bit precision, i.e. single precision here.
#include "UIButton.h"

#include "UIBoundaryPolygon.h"
#include "UIButtonStyle.h"
#include "UICanvas.h"
#include "UIEventCallback.h"
#include "UIImage.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UIUtils.h"
#include "UIWidgetRectangleStyles.h"

#include <cwctype>

const char *const UIButton::TypeName = "Button";

#define UI_BUTTON_NAME(n) const UILowerString UIButton::PropertyName::n(#n)
UI_BUTTON_NAME(Icon);
UI_BUTTON_NAME(IconAlignment);
UI_BUTTON_NAME(IconColor);
UI_BUTTON_NAME(IconMargin);
UI_BUTTON_NAME(IconMaxSize);
UI_BUTTON_NAME(IconMinSize);
UI_BUTTON_NAME(IconShrink);
UI_BUTTON_NAME(IconStretch);
UI_BUTTON_NAME(IsCancelButton);
UI_BUTTON_NAME(IsDefaultButton);
UI_BUTTON_NAME(LocalText);
UI_BUTTON_NAME(MaxTextLines);
UI_BUTTON_NAME(MouseOverSound);
UI_BUTTON_NAME(OnPress);
UI_BUTTON_NAME(PressSound);
UI_BUTTON_NAME(ReleaseSound);
UI_BUTTON_NAME(Style);
UI_BUTTON_NAME(Text);
UI_BUTTON_NAME(TextCapital);
UI_BUTTON_NAME(Toggle);
UI_BUTTON_NAME(ToggleDown);
#undef UI_BUTTON_NAME
const UILowerString UIButton::MethodName::Press("Press");

namespace
{
    UIImage *s_buttonIconImage = nullptr;
}

UIButton::UIButton()
    : mStyle(nullptr), mButtonAttributeBits(BABF_AutoPressByDrag), mIcon(nullptr), mIconOffsetLastRender(0), mIconMargin(2, 2, 2, 2), mIconColor(UIColor::white),
      mIconAlignment(IA_left), mIconMaxSize(0x4000, 0x4000), mIconMinSize(0, 0), mMaxTextLines(1)
{
    SetSelectable(false);
    SetBackgroundOpacity(1.0f);   // a button's default background opacity is 1.0
    if (!s_buttonIconImage)
        s_buttonIconImage = new UIImage;
    s_buttonIconImage->Attach(this);
}

UIButton::~UIButton()
{
    SetStyle(nullptr);
    SetIcon(nullptr);
    if (s_buttonIconImage && s_buttonIconImage->Detach(this))
        s_buttonIconImage = nullptr;
}

bool UIButton::IsA(const UITypeID type) const { return type == TUIButton || UIWidget::IsA(type); }
const char *UIButton::GetTypeName() const { return TypeName; }
UIBaseObject *UIButton::Clone() const { return new UIButton; }
UIStyle *UIButton::GetStyle() const { return mStyle; }
bool UIButton::CanSelect() const { return IsSelectable(); }
void UIButton::ResetLocalizedStrings() { SetText(mText); }

void UIButton::Render(UICanvas &canvas) const
{
    RenderBackground(canvas);
    RenderIcon(canvas);
    RenderText(canvas);
}

int UIButton::GetButtonState() const
{
    if (HasAttribute(BF_Activated))
        return UIButtonStyle::S_Pressed;
    if (!HasAttribute(BF_Enabled))
        return UIButtonStyle::S_Disabled;
    if (HasAttribute(BF_UnderMouse))
        return UIButtonStyle::S_MouseOver;
    return HasAttribute(BF_Selected) ? UIButtonStyle::S_Selected : UIButtonStyle::S_Normal;
}

// ------------------------------------------------------------------------------------------------------------------------------------ text

// the original's string copy loop is a plain assignment
void UIButton::SetText(const UIString &text)
{
    if (&mText != &text)
        mText = text;
    UIManager::UpdateTooltip(mText, mLocalText);   // UIManager::CreateLocalizedString: "@table:key" references become their text
    SetLocalText(mLocalText);
}

void UIButton::SetLocalText(const UIString &text)
{
    if (&mLocalText != &text)
        mLocalText = text;
    if ((mButtonAttributeBits & BABF_TextCapital) != 0)
        mLocalText = UIText::ToUpper(mLocalText);
}

void UIButton::SetTextCapital(bool b)
{
    const bool was = GetTextCapital();
    if (!b)
    {
        if (was)
        {
            mButtonAttributeBits = static_cast<unsigned short>(mButtonAttributeBits & ~BABF_TextCapital);
            ResetLocalizedStrings();
        }
    }
    else if (!was)
    {
        mButtonAttributeBits = static_cast<unsigned short>(mButtonAttributeBits | BABF_TextCapital);
        ResetLocalizedStrings();
    }
}

void UIButton::SetIsToggleDown(bool b)
{
    if (b)
    {
        mButtonAttributeBits = static_cast<unsigned short>(mButtonAttributeBits | BABF_ToggleDown);
        SetActivated(true);
        return;
    }
    mButtonAttributeBits = static_cast<unsigned short>(mButtonAttributeBits & ~BABF_ToggleDown);
    SetActivated((mButtonAttributeBits & BABF_PressedByMouse) != 0);
}

void UIButton::SetIcon(UIImageStyle *icon)
{
    if (icon != mIcon)
    {
        if (icon)
            icon->Attach(this);
        if (mIcon)
            mIcon->Detach(this);
        mIcon = icon;
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------ style

// The widget keeps a "UIButton::Boundary" polygon (UIBoundaryPolygon) for the margin hot spot of its style: the rectangle inset by the margin; a
// style without a margin (or no style at all) removes the polygon again.
void UIButton::ApplyStyle(const UIButtonStyle *style)
{
    static const std::string boundaryName("UIButton::Boundary");   // string
    UIBoundaryPolygon *boundary = static_cast<UIBoundaryPolygon *>(findBoundary(boundaryName));
    if (!style)
    {
        if (boundary)
        {
            removeBoundary(*boundary);
            delete boundary;
        }
        return;
    }
    SetTextCapital(style->GetTextCapital());
    const UIRect &margin = style->GetMarginHotSpot();
    if (margin.left != 0 || margin.right != 0 || margin.top != 0 || margin.bottom != 0)
    {
        if (!boundary)
        {
            boundary = new UIBoundaryPolygon(boundaryName);
            addBoundary(*boundary);
        }
        boundary->makeMarginBoundary(GetSize(), margin);
    }
    else if (boundary)
    {
        removeBoundary(*boundary);
        delete boundary;
    }
}

void UIButton::SetStyle(UIButtonStyle *style)
{
    RemoveProperty(PropertyName::Style);
    if (style != mStyle)
    {
        if (style)
            style->Attach(this);
        if (mStyle)
            mStyle->Detach(this);
        mStyle = style;
        ApplyStyle(style);
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------ press logic

void UIButton::PlayButtonSound(const UILowerString &property) const
{
    UINarrowString sound;
    if (!GetPropertyNarrow(property, sound) && mStyle)
        mStyle->GetPropertyNarrow(property, sound);
    if (!sound.empty())
        UIManager::gUIManager().PlaySound(sound.c_str());
}

void UIButton::PlayPressSound() const { PlayButtonSound(PropertyName::PressSound); }
void UIButton::PlayReleaseSound() const { PlayButtonSound(PropertyName::ReleaseSound); }
void UIButton::PlayMouseOverSound() const { PlayButtonSound(PropertyName::MouseOverSound); }

void UIButton::Press()
{
    if (!IsEnabled())
        return;
    if (IsToggleButton())
        SetIsToggleDown(!((mButtonAttributeBits & BABF_ToggleDown) != 0));
    PlayReleaseSound();
    SendCallback(&UIEventCallback::OnButtonPressed, PropertyName::OnPress);
    UIManager::gUIManager().NotifyActionListener(*this);   // UIBaseObject::NotifyActionListener
}

bool UIButton::HandleButtonPress()
{
    if (!IsPopupButton())
    {
        SetActivated(true);
        PlayPressSound();
        SetIsPressedByMouse(true);
    }
    return true;
}

bool UIButton::HandleButtonRelease()
{
    if (IsPopupButton() || IsPressedByMouse())
    {
        SetIsPressedByMouse(false);
        if (IsPopupButton() || IsActivated())
        {
            SetActivated(false);
            Press();
            if (!IsPopupButton() || IsPopupEatPress())
                return true;
        }
    }
    return false;
}

bool UIButton::ProcessMessage(const UIMessage &msg)
{
    const bool wasUnderMouse = IsUnderMouse();
    if (UIWidget::ProcessMessage(msg))
        return true;
    if (!IsEnabled())
        return false;

    switch (msg.Type)
    {
    case UIMessage::KeyDown:
    case UIMessage::KeyRepeat:
        if (!IsPopupButton())
        {
            if (msg.Keystroke == UIMessage::Space)
            {
                SetActivated(true);
                PlayPressSound();
                return true;
            }
            if (msg.Keystroke == UIMessage::Escape && IsPressedByMouse())
            {
                SetActivated(false);
                SetIsPressedByMouse(false);
                return true;
            }
        }
        break;

    case UIMessage::KeyUp:
        if (msg.Keystroke == UIMessage::Space)
        {
            if (IsPopupButton() || (IsActivated() && !IsPressedByMouse()))
            {
                SetActivated(false);
                Press();
                return true;
            }
        }
        break;

    case UIMessage::Character:
        if (!IsPopupButton() && msg.Keystroke == ' ')
        {
            Press();
            return true;
        }
        break;

    case UIMessage::LeftMouseDown:
        return HandleButtonPress();

    case UIMessage::MiddleMouseDown:
    case UIMessage::RightMouseDown:
        if (IsAllMouseButtons())
            return HandleButtonPress();
        break;

    case UIMessage::LeftMouseDoubleClick:
    case UIMessage::MiddleMouseDoubleClick:
    case UIMessage::RightMouseDoubleClick:
        return true;

    case UIMessage::LeftMouseUp:
        return HandleButtonRelease();

    case UIMessage::MiddleMouseUp:
    case UIMessage::RightMouseUp:
        if (IsAllMouseButtons())
            return HandleButtonRelease();
        break;

    case UIMessage::MouseMove:
        if (!IsPopupButton() && IsPressedByMouse())
        {
            const UIPoint &at = msg.MouseCoords;
            if (at.x >= 0 && at.y >= 0 && at.x <= GetSize().x && at.y <= GetSize().y)
            {
                SetActivated(true);
                return true;
            }
            if ((mButtonAttributeBits & BABF_PressedStateSticky) == 0)
                SetActivated(false);
            return true;
        }
        break;

    case UIMessage::MouseEnter:
        if (!wasUnderMouse && IsUnderMouse())
        {
            PlayMouseOverSound();
            return true;
        }
        break;

    case UIMessage::MouseExit:
        SetIsPressedByMouse(false);
        SetActivated(IsToggleDown());
        break;

    default:
        break;
    }
    return false;
}

// ------------------------------------------------------------------------------------------------------------------------------------ geometry / drawing

// where the icon goes and how large it is drawn (the shared image is set up for the draw); false when there is nothing to draw
bool UIButton::CalculateRenderPoint(UIPoint &renderPoint) const
{
    mIconOffsetLastRender = 0;
    if (!mStyle || !mIcon)
        return false;

    s_buttonIconImage->SetStyle(mIcon);

    const long availableHeight = GetSize().y - mIconMargin.bottom - mIconMargin.top;
    const long availableWidth = GetSize().x - mIconMargin.right - mIconMargin.left;

    long renderWidth = mIcon->GetWidth();
    if (renderWidth < 0)
        renderWidth = -renderWidth;
    long renderHeight = mIcon->GetHeight();
    if (renderHeight < 0)
        renderHeight = -renderHeight;
    if (renderWidth == 0 || renderHeight == 0)
        return false;

    const bool shrink = (mButtonAttributeBits & BABF_IconShrink) != 0;
    const bool stretch = (mButtonAttributeBits & BABF_IconStretch) != 0;

    float factor = 1.0f;
    if ((availableWidth < renderWidth && shrink) || (renderWidth < availableWidth && stretch))
        factor = static_cast<float>(availableWidth) / static_cast<float>(renderWidth);

    float factorY = 0.0f;
    bool compare = false;
    if (availableHeight < renderHeight)
    {
        factorY = shrink ? static_cast<float>(availableHeight) / static_cast<float>(renderHeight) : 1.0f;
        compare = true;
    }
    else if (renderHeight < availableHeight && stretch)
    {
        factorY = static_cast<float>(availableHeight) / static_cast<float>(renderHeight);
        compare = true;
    }
    if (compare && factorY < factor)
        factor = factorY;

    long width = UIFtol(static_cast<float>(renderWidth) * factor);
    long height = UIFtol(static_cast<float>(renderHeight) * factor);

    // clamp to the minimum then to the maximum size
    if (width <= mIconMinSize.x)
        width = mIconMinSize.x;
    if (height <= mIconMinSize.y)
        height = mIconMinSize.y;
    if (mIconMaxSize.x <= width)
        width = mIconMaxSize.x;
    if (mIconMaxSize.y <= height)
        height = mIconMaxSize.y;
    if (width == 0 || height == 0)
        return false;

    const UISize iconSize(width, height);
    s_buttonIconImage->SetSize(iconSize);

    renderPoint.y = (availableHeight - height) / 2 + mIconMargin.top;
    if (mIconAlignment == IA_left)
    {
        renderPoint.x = mIconMargin.left;
        mIconOffsetLastRender = mIconMargin.right + renderPoint.x + width + mIconMargin.left;
    }
    else if (mIconAlignment == IA_center)
    {
        renderPoint.x = (availableWidth - width) / 2 + mIconMargin.left;
        mIconOffsetLastRender = mIconMargin.right + renderPoint.x + width + mIconMargin.left;
    }
    else if (mIconAlignment == IA_right)
    {
        renderPoint.x = GetSize().x - mIconMargin.right - width;
        mIconOffsetLastRender = renderPoint.x - mIconMargin.left;
    }
    return true;
}

void UIButton::RenderBackground(UICanvas &canvas) const
{
    RenderDefault(canvas, mStyle ? mStyle->GetRectangleStyles() : nullptr);
}

void UIButton::RenderIcon(UICanvas &canvas) const
{
    if (!mStyle)
        return;
    UIPoint renderPoint(0, 0);
    if (!CalculateRenderPoint(renderPoint))
        return;
    const UIColor &styleIconColor = mStyle->GetIconColor(GetButtonState());
    canvas.PushState();
    canvas.ModifyColor(mIconColor);
    canvas.ModifyColor(styleIconColor);
    canvas.Translate(renderPoint);
    s_buttonIconImage->Render(canvas);
    canvas.PopState();
}

void UIButton::RenderText(UICanvas &canvas) const
{
    if (!mStyle || mText.empty())
        return;
    const int state = GetButtonState();
    UITextStyle *font = mStyle->GetFont(state);
    if (!font)
        return;

    const UIRect &margin = mStyle->GetTextMargin(state);
    int originX = margin.left;
    int originY = margin.top;
    int wrapWidth = GetSize().x;
    if (mIconAlignment == IA_left)
    {
        originX = mIconOffsetLastRender < margin.left ? margin.left : mIconOffsetLastRender;
        wrapWidth -= margin.right + originX;
    }
    else if (mIconAlignment == IA_center)
    {
        originX = mIconOffsetLastRender < margin.left ? margin.left : mIconOffsetLastRender;
    }
    else if (mIconAlignment == IA_right)
    {
        const int limit = wrapWidth - margin.right;
        const int stop = limit < mIconOffsetLastRender ? limit : mIconOffsetLastRender;
        wrapWidth = stop - margin.left;
    }

    const int usable = (GetSize().y - margin.bottom) - margin.top;
    const int vertical = mStyle->GetTextAlignmentVertical();
    if (vertical == 1 || vertical == 2)
    {
        int measuredHeight = 0;
        if (mMaxTextLines == 1)
        {
            measuredHeight = static_cast<int>(font->GetLeading()) * static_cast<int>(mMaxTextLines);
        }
        else
        {
            int measuredWidth = 0;
            if (vertical == 1)
                font->LayoutText(mLocalText, -1, wrapWidth, measuredWidth, measuredHeight, nullptr, nullptr, true, true, true);
            else
                font->GetTextSize(mLocalText, wrapWidth, measuredWidth, measuredHeight, true, true);
            if (0 < mMaxTextLines)
            {
                const int cap = static_cast<int>(font->GetLeading()) * static_cast<int>(mMaxTextLines);
                if (cap < measuredHeight)
                    measuredHeight = cap;
            }
        }
        const int candidate = vertical == 1 ? (usable - measuredHeight) / 2 + margin.top : (margin.top - measuredHeight) + usable;
        if (originY < candidate)
            originY = candidate;
    }

    canvas.PushState();
    canvas.Clip(originX, margin.top, originX + wrapWidth, margin.top + usable);
    canvas.SetColor(mStyle->GetTextColor(state));
    font->RenderText(mStyle->GetTextAlignment(), mLocalText, canvas, UIPoint(originX, originY), &wrapWidth, static_cast<int>(mMaxTextLines), true, true);
    canvas.PopState();
}

// the extent of the localized text in the current state's font (width, leading)
bool UIButton::GetTextSize(UISize &size) const
{
    if (!mStyle)
        return false;
    UITextStyle *font = mStyle->GetFont(GetButtonState());
    if (!font)
        return false;
    int width = 0;
    int leading = 0;
    font->GetTextExtent(mLocalText, width, leading, true, true);
    size.x = width;
    size.y = leading;
    return true;
}

bool UIButton::GetDesiredSize(UISize &size) const
{
    const bool result = GetTextSize(size);
    long left = 0;
    long right = 0;
    if (mStyle)
    {
        const UIRect &margin = mStyle->GetTextMargin(GetButtonState());
        left = margin.left;
        right = margin.right;
        size.x += right + left;
        size.y += margin.bottom + margin.top;
    }
    if (!mIcon)
        return result;
    UIPoint renderPoint(0, 0);
    if (!CalculateRenderPoint(renderPoint))
        return result;
    long extra = 0;
    if (mIconAlignment == IA_left || mIconAlignment == IA_center)
        extra = mIconOffsetLastRender - left;
    else if (mIconAlignment == IA_right)
        extra = mIconOffsetLastRender - right;
    else
        return true;
    size.x += extra > 0 ? extra : 0;
    return true;
}

// ------------------------------------------------------------------------------------------------------------------------------------ icon alignment names

void UIButton::GetStringFromIconAlignment(int alignment, UIString &out)
{
    const char *name = "None";
    if (alignment == IA_left)
        name = "Left";
    else if (alignment == IA_center)
        name = "Center";
    else if (alignment == IA_right)
        name = "Right";
    out = UIUnicode::narrowToWide(name);
}

int UIButton::GetIconAlignmentFromString(const UIString &name)
{
    const size_t length = name.size();
    for (int i = 0; i < 4; ++i)
    {
        UIString candidate;
        GetStringFromIconAlignment(i, candidate);
        if (length != 0 && !candidate.empty() && length <= candidate.size())
        {
            size_t k = 0;
            for (; k < length; ++k)
                if (std::towlower(static_cast<wint_t>(name[k])) != std::towlower(static_cast<wint_t>(candidate[k])))
                    break;
            if (k == length)
                return i;
        }
    }
    return 0;
}

// ------------------------------------------------------------------------------------------------------------------------------------ properties

void UIButton::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::Icon);
    in.push_back(PropertyName::Style);
    in.push_back(PropertyName::Text);
    UIWidget::GetLinkPropertyNames(in);
}

void UIButton::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Icon);
    in.push_back(PropertyName::IconAlignment);
    in.push_back(PropertyName::IconColor);
    in.push_back(PropertyName::IconMargin);
    in.push_back(PropertyName::IconMaxSize);
    in.push_back(PropertyName::IconMinSize);
    in.push_back(PropertyName::IconShrink);
    in.push_back(PropertyName::IconStretch);
    in.push_back(PropertyName::IsCancelButton);
    in.push_back(PropertyName::IsDefaultButton);
    in.push_back(PropertyName::LocalText);
    in.push_back(PropertyName::MaxTextLines);
    in.push_back(PropertyName::MouseOverSound);
    in.push_back(PropertyName::OnPress);
    in.push_back(PropertyName::PressSound);
    in.push_back(PropertyName::ReleaseSound);
    in.push_back(PropertyName::Style);
    in.push_back(PropertyName::Text);
    in.push_back(PropertyName::TextCapital);
    in.push_back(PropertyName::Toggle);
    in.push_back(PropertyName::ToggleDown);
    UIWidget::GetPropertyNames(in, forCopy);
}

bool UIButton::SetProperty(const UILowerString &name, const UIString &value)
{
    bool flag = false;
    if (name == PropertyName::IsCancelButton)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetIsCancelButton(flag);
        return true;
    }
    if (name == PropertyName::IsDefaultButton)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetIsDefaultButton(flag);
        return true;
    }
    if (name == PropertyName::Style)
    {
        UIBaseObject *style = GetObjectFromPath(value, TUIButtonStyle);
        if (style || value.empty())
            SetStyle(static_cast<UIButtonStyle *>(style));
    }
    else if (name == PropertyName::Text)
    {
        SetText(value);
        return true;
    }
    else if (name == PropertyName::LocalText)
    {
        SetLocalText(value);
        return true;
    }
    else if (name == PropertyName::TextCapital)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetTextCapital(flag);
        return true;
    }
    else if (name == PropertyName::Icon)
    {
        UIBaseObject *icon = GetObjectFromPath(value, TUIImageStyle);
        if (icon || value.empty())
            SetIcon(static_cast<UIImageStyle *>(icon));
    }
    else if (name == PropertyName::IconStretch)
    {
        if (UIUtils::ParseBoolean(value, flag))
        {
            SetButtonBit(BABF_IconStretch, flag);
            return UIWidget::SetProperty(name, value);
        }
    }
    else if (name == PropertyName::IconShrink)
    {
        if (UIUtils::ParseBoolean(value, flag))
        {
            SetButtonBit(BABF_IconShrink, flag);
            return UIWidget::SetProperty(name, value);
        }
    }
    else if (name == PropertyName::IconColor)
    {
        return UIUtils::ParseColor(value, mIconColor);
    }
    else if (name == PropertyName::IconMargin)
    {
        return UIUtils::ParseRect(value, mIconMargin);
    }
    else if (name == PropertyName::Toggle)
    {
        if (UIUtils::ParseBoolean(value, flag))
        {
            SetIsToggleButton(flag);
            return UIWidget::SetProperty(name, value);
        }
    }
    else if (name == PropertyName::ToggleDown)
    {
        if (UIUtils::ParseBoolean(value, flag))
        {
            SetIsToggleDown(flag);
            return UIWidget::SetProperty(name, value);
        }
    }
    else if (name == MethodName::Press)
    {
        Press();
        return true;
    }
    else if (name == PropertyName::IconAlignment)
    {
        const int alignment = GetIconAlignmentFromString(value);
        if (alignment == 0)
            return false;
        SetIconAlignment(alignment);
        return true;
    }
    else if (name == PropertyName::IconMaxSize)
    {
        return UIUtils::ParsePoint(value, mIconMaxSize);
    }
    else if (name == PropertyName::IconMinSize)
    {
        return UIUtils::ParsePoint(value, mIconMinSize);
    }
    else if (name == PropertyName::MaxTextLines)
    {
        long lines = 0;
        if (!UIUtils::ParseLong(value, lines))
            return false;
        mMaxTextLines = lines < -1 ? -1 : lines;   // stored through the failed parse's target, as the original (the value is clamped to >= -1)
        return true;
    }
    return UIWidget::SetProperty(name, value);
}

bool UIButton::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::IsCancelButton)
        return UIUtils::FormatBoolean(value, IsCancelButton());
    if (name == PropertyName::IsDefaultButton)
        return UIUtils::FormatBoolean(value, IsDefaultButton());
    if (name == PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
        return UIWidget::GetProperty(name, value);
    }
    if (name == PropertyName::Text)
    {
        GetText(value);
        return true;
    }
    if (name == PropertyName::LocalText)
    {
        GetLocalText(value);
        return true;
    }
    if (name == PropertyName::TextCapital)
        return UIUtils::FormatBoolean(value, GetTextCapital());
    if (name == PropertyName::Icon)
    {
        if (mIcon)
        {
            GetPathTo(value, mIcon);
            return true;
        }
        return UIWidget::GetProperty(name, value);
    }
    if (name == PropertyName::IconStretch)
        return UIUtils::FormatBoolean(value, (mButtonAttributeBits & BABF_IconStretch) != 0);
    if (name == PropertyName::IconShrink)
        return UIUtils::FormatBoolean(value, (mButtonAttributeBits & BABF_IconShrink) != 0);
    if (name == PropertyName::IconColor)
        return UIUtils::FormatColor(value, mIconColor);
    if (name == PropertyName::IconMargin)
        return UIUtils::FormatRect(value, mIconMargin);
    if (name == PropertyName::Toggle)
        return UIUtils::FormatBoolean(value, IsToggleButton());
    if (name == PropertyName::ToggleDown)
        return UIUtils::FormatBoolean(value, IsToggleDown());
    if (name == PropertyName::IconAlignment)
    {
        GetStringFromIconAlignment(mIconAlignment, value);
        return true;
    }
    if (name == PropertyName::IconMaxSize)
        return UIUtils::FormatPoint(value, mIconMaxSize);
    if (name == PropertyName::IconMinSize)
        return UIUtils::FormatPoint(value, mIconMinSize);
    if (name == PropertyName::MaxTextLines)
        return UIUtils::FormatLong(value, mMaxTextLines);
    return UIWidget::GetProperty(name, value);
}
