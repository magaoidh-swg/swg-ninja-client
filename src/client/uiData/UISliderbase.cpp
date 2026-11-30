// UISliderbase.cpp -- see UISliderbase.h.
#include "UISliderbase.h"

#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UICanvas.h"
#include "UIClock.h"
#include "UIClockNotifier.h"
#include "UIEventCallback.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIRectangleStyle.h"
#include "UISliderbarStyle.h"
#include "UIUtils.h"
#include "UIWidgetRectangleStyles.h"

#include <cstddef>

const char *const UISliderbase::TypeName = "Sliderbase";   // string

const UILowerString UISliderbase::PropertyName::OnSliderChange("OnSliderChange");
const UILowerString UISliderbase::PropertyName::Style("Style");
const UILowerString UISliderbase::PropertyName::ValueUpdateContinuous("ValueUpdateContinuous");

// The helper the slider registers with its own buttons (as their UIEventCallback) and with the style and the clock (as a UINotification): it only forwards
// to the slider's private hooks. Layout 0x10: +0 UINotification  +4 UIEventCallback  +8 UISliderbase *  +c bool listening.
class UISliderbase::PrivateCallback : public UINotification, public UIEventCallback
{
public:
    explicit PrivateCallback(UISliderbase &sliderbase) : UINotification(), UIEventCallback(), mSliderbase(sliderbase), mListening(false)
    {
        mSliderbase.AddCallback(this);
        setListening(true);
    }

    ~PrivateCallback()
    {
        setListening(false);
        mSliderbase.RemoveCallback(this);
    }

    virtual void OnActivate(UIWidget *context) { mSliderbase.PrivateOnActivate(context); }
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg) { return mSliderbase.PrivateOnMessage(context, msg); }

    // clock notifications reach the slider only while it and every widget above it is shown; any other notifier (the style) is forwarded as is
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code)
    {
        if (notifyingObject == &UIClockNotifier::server())
        {
            const UIBaseObject *current = &mSliderbase;
            while (const UIBaseObject *const parent = current->GetParent())
            {
                if (!static_cast<const UIWidget *>(current)->WillDraw() || !parent->IsA(TUIWidget))
                    return;
                current = parent;
            }
        }
        mSliderbase.PrivateNotify(notifyingObject, contextObject, code);
    }

    void setListening(bool b)
    {
        if (b != mListening)
        {
            mListening = b;
            if (mListening)
                UIClockNotifier::server().ListenPerFrame(this);
            else
                UIClockNotifier::server().StopListening(this);
        }
    }

private:
    PrivateCallback(const PrivateCallback &);
    PrivateCallback &operator=(const PrivateCallback &);

    UISliderbase &mSliderbase;
    bool mListening;
};

UISliderbase::UISliderbase() : mStyle(nullptr), mValueUpdateContinuous(true), mLastIncrementTime(0), mThumbMouseOffset(0), mPrivateCallback(nullptr)
{
    mAutoPress[0] = mAutoPress[1] = false;
    for (int i = 0; i < BT_numButtonTypes; ++i)
        mButtons[i] = nullptr;

    mPrivateCallback = new PrivateCallback(*this);

    for (int i = 0; i < BT_numButtonTypes; ++i)
    {
        mButtons[i] = new UIButton;
        mButtons[i]->SetTransient(true);
        mButtons[i]->Attach(this);
        mButtons[i]->SetVisible(false);
        UIPage::AddChild(mButtons[i]);
        mButtons[i]->AddCallback(mPrivateCallback);
    }

    UIPage::MoveChild(mButtons[BT_overlay], UIBaseObject::Bottom);
    UIPage::MoveChild(mButtons[BT_trackDisabled], UIBaseObject::Bottom);
    UIPage::MoveChild(mButtons[BT_track], UIBaseObject::Bottom);

    mButtons[BT_start]->SetPressedStateSticky(true);
    mButtons[BT_start]->SetName("start");
    mButtons[BT_end]->SetPressedStateSticky(true);
    mButtons[BT_end]->SetName("end");
    mButtons[BT_thumb]->SetPressedStateSticky(true);
    mButtons[BT_thumb]->SetName("thumb");
}

UISliderbase::~UISliderbase()
{
    for (int i = 0; i < BT_numButtonTypes; ++i)
    {
        mButtons[i]->RemoveCallback(mPrivateCallback);
        UIPage::RemoveChild(mButtons[i]);
        mButtons[i]->Detach(this);
        mButtons[i] = nullptr;
    }
    SetStyle(nullptr);
    delete mPrivateCallback;
    mPrivateCallback = nullptr;
}

bool UISliderbase::IsA(const UITypeID type) const { return type == TUISliderbase || UIPage::IsA(type); }

const char *UISliderbase::GetTypeName() const { return TypeName; }

UIBaseObject *UISliderbase::Clone() const { return nullptr; }

bool UISliderbase::ProcessMessage(const UIMessage &msg)
{
    if (UIPage::ProcessMessage(msg))
        return true;
    if (!mStyle)
        return false;
    if (msg.Type != UIMessage::MouseWheel)
        return false;

    if (msg.Data > 0)
    {
        for (int i = 0; i < msg.Data; ++i)
            IncrementValueInternal(false, true, true);
    }
    else
    {
        for (int i = 0; i < -msg.Data; ++i)
            IncrementValueInternal(false, false, true);
    }
    return true;
}

void UISliderbase::Render(UICanvas &canvas) const
{
    if (mStyle)
    {
        const UIRectangleStyle *const bgstyle = mStyle->GetRectangleStyles()->GetStyle(*this, nullptr);
        if (bgstyle)
            bgstyle->Render(UIManager::gUIManager().GetAnimationState(), canvas, GetSize());
        UpdateThumbAndOverlay();
    }
    UIPage::Render(canvas);
}

// places the thumb (and the overlay / disabled track that follow it) from the value
void UISliderbase::UpdateThumbAndOverlay() const
{
    UIButton *const thumb = mButtons[BT_thumb];
    if (!thumb->IsVisible())
        return;

    const UIRect &thumbMargin = mStyle->GetButtonMargin(UISliderbarStyle::BT_thumb);

    if (mStyle->GetLayout() == UIUtils::L_horizontal)
    {
        const long range = GetWidth() - thumbMargin.left - thumbMargin.right;
        thumb->SetWidth(GetDesiredThumbSize(range));
        const long position = thumbMargin.left + GetDesiredThumbPosition(range - thumb->GetWidth());
        thumb->SetLocation(position, thumb->GetLocation().y, false);

        if (mButtons[BT_overlay]->IsVisible())
        {
            const UIRect &overlayMargin = mStyle->GetButtonMargin(UISliderbarStyle::BT_overlay);
            const long length = position - mButtons[BT_overlay]->GetLocation().x - overlayMargin.right;
            mButtons[BT_overlay]->SetWidth(length);
        }

        if (mButtons[BT_trackDisabled]->IsVisible())
        {
            const UIRect &margin = mStyle->GetButtonMargin(UISliderbarStyle::BT_track);
            long disabledTrackPosition = 0;
            if (GetDesiredDisabledTrackPosition(range - thumb->GetWidth(), disabledTrackPosition))
            {
                const long y = mButtons[BT_trackDisabled]->GetLocation().y;
                disabledTrackPosition += thumb->GetWidth() + margin.left;
                const long length = GetWidth() - margin.right - disabledTrackPosition;
                mButtons[BT_trackDisabled]->SetLocation(UIPoint(disabledTrackPosition, y), false);
                mButtons[BT_trackDisabled]->SetWidth(length);
            }
        }
    }
    else
    {
        const long range = GetHeight() - thumbMargin.top - thumbMargin.bottom;
        thumb->SetHeight(GetDesiredThumbSize(range));
        const long position = GetDesiredThumbPosition(range - thumb->GetHeight());
        const long thumbPosition = GetHeight() - thumbMargin.bottom - position;
        thumb->SetLocation(thumb->GetLocation().x, thumbPosition - thumb->GetHeight(), false);

        if (mButtons[BT_overlay]->IsVisible())
        {
            const UIRect &overlayMargin = mStyle->GetButtonMargin(UISliderbarStyle::BT_overlay);
            const long length = GetHeight() - overlayMargin.bottom - overlayMargin.top - thumbPosition;
            mButtons[BT_overlay]->SetHeight(length);
            mButtons[BT_overlay]->SetLocation(mButtons[BT_overlay]->GetLocation().x, overlayMargin.top + thumbPosition, false);
        }
    }
}

void UISliderbase::SetStyle(UISliderbarStyle *style)
{
    if (mStyle)
        mStyle->StopListening(mPrivateCallback);
    if (style != mStyle)
    {
        if (style)
            style->Attach(this);
        if (mStyle)
            mStyle->Detach(this);
        mStyle = style;
    }
    UpdateFromStyle();
    if (mStyle)
        mStyle->Listen(mPrivateCallback);
}

void UISliderbase::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::Style);
    UIPage::GetLinkPropertyNames(out);
}

void UISliderbase::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::OnSliderChange);
    out.push_back(PropertyName::Style);
    out.push_back(PropertyName::ValueUpdateContinuous);
    UIPage::GetPropertyNames(out, forCopy);
}

bool UISliderbase::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Style)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUISliderbarStyle);
        if (object != nullptr || value.empty())
        {
            SetStyle(static_cast<UISliderbarStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ValueUpdateContinuous)
        return UIUtils::ParseBoolean(value, mValueUpdateContinuous);
    return UIPage::SetProperty(name, value);
}

bool UISliderbase::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
    }
    else if (name == PropertyName::ValueUpdateContinuous)
        return UIUtils::FormatBoolean(value, mValueUpdateContinuous);
    return UIPage::GetProperty(name, value);
}

UIStyle *UISliderbase::GetStyle() const { return mStyle; }

// a style change relays the buttons out; the clock drives the auto-repeat of a held start / end button and the per-frame hook
void UISliderbase::PrivateNotify(UINotificationServer *notifyingObject, UIBaseObject *, UINotification::Code)
{
    if (notifyingObject == (mStyle ? static_cast<UINotificationServer *>(mStyle) : nullptr))
    {
        UpdateFromStyle();
        return;
    }

    if (static_cast<UITime>(mLastIncrementTime + 1) < UIClock::gUIClock().GetTime())
    {
        if (mButtons[BT_start]->IsVisible() && mButtons[BT_start]->IsPressed())
        {
            mAutoPress[0] = true;
            IncrementValueInternal(false, false, true);
        }
        else if (mButtons[BT_end]->IsVisible() && mButtons[BT_end]->IsPressed())
        {
            mAutoPress[1] = true;
            IncrementValueInternal(false, true, true);
        }
    }
    UpdatePerFrame();
}

void UISliderbase::UpdatePerFrame() {}

// restyles the six buttons and sets the geometry / packing the layout needs
void UISliderbase::UpdateFromStyle()
{
    if (!mStyle)
    {
        for (int i = 0; i < BT_numButtonTypes; ++i)
        {
            if (mButtons[i])
                mButtons[i]->SetVisible(false);
        }
        return;
    }

    for (int i = 0; i < BT_numButtonTypes; ++i)
    {
        UIButtonStyle *const bstyle = mStyle->GetButtonStyle(static_cast<UISliderbarStyle::ButtonType>(i));
        mButtons[i]->SetStyle(bstyle);
        mButtons[i]->SetVisible(bstyle != nullptr);
    }

    const bool horizontal = mStyle->GetLayout() == UIUtils::L_horizontal;

    if (mButtons[BT_start]->IsVisible())
    {
        const UIRect &margin = mStyle->GetButtonMargin(UISliderbarStyle::BT_start);
        const long length = mStyle->GetButtonLength(UISliderbarStyle::BT_start);
        UIButton *const b = mButtons[BT_start];
        if (horizontal)
        {
            b->SetLocation(margin.Location(), false);
            b->SetSize(UISize(length, GetHeight() - margin.top - margin.bottom));
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "f,a");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "nfn,nfn");
        }
        else
        {
            b->SetLocation(UIPoint(margin.left, GetHeight() - margin.bottom - length), false);
            b->SetSize(UISize(GetWidth() - margin.left - margin.right, length));
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "a,f");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "nfn,fff");
        }
    }

    if (mButtons[BT_end]->IsVisible())
    {
        const UIRect &margin = mStyle->GetButtonMargin(UISliderbarStyle::BT_end);
        const long length = mStyle->GetButtonLength(UISliderbarStyle::BT_end);
        UIButton *const b = mButtons[BT_end];
        if (horizontal)
        {
            b->SetLocation(UIPoint(GetWidth() - margin.right - length, margin.top), false);
            b->SetSize(UISize(length, GetHeight() - margin.top - margin.bottom));
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "f,a");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "fff,nfn");
        }
        else
        {
            b->SetLocation(margin.Location(), false);
            b->SetSize(UISize(GetWidth() - margin.left - margin.right, length));
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "a,f");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "nfn,nfn");
        }
    }

    if (mButtons[BT_track]->IsVisible())
    {
        const UIRect &margin = mStyle->GetButtonMargin(UISliderbarStyle::BT_track);
        UIButton *const b = mButtons[BT_track];
        b->SetLocation(margin.Location(), false);
        b->SetSize(UISize(GetWidth() - margin.left - margin.right, GetHeight() - margin.top - margin.bottom));
        b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "a,a");
    }

    if (mButtons[BT_trackDisabled]->IsVisible())
    {
        UIButton *const b = mButtons[BT_trackDisabled];
        b->SetEnabled(false);
        const UIRect &margin = mStyle->GetButtonMargin(UISliderbarStyle::BT_trackDisabled);
        if (horizontal)
        {
            b->SetSize(UISize(0, GetHeight() - margin.top - margin.bottom));
            b->SetLocation(UIPoint(0, margin.top), false);
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "p,a");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "fff,nfn");
        }
        else
        {
            b->SetSize(UISize(GetWidth() - margin.left - margin.right, 0));
            b->SetLocation(UIPoint(margin.left, 0), false);
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "a,p");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "nfn,nfn");
        }
    }

    if (mButtons[BT_overlay]->IsVisible())
    {
        const UIRect &margin = mStyle->GetButtonMargin(UISliderbarStyle::BT_overlay);
        UIButton *const b = mButtons[BT_overlay];
        if (horizontal)
        {
            b->SetLocation(margin.Location(), false);
            b->SetHeight(GetHeight() - margin.top - margin.bottom);
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "p,a");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "nfn,nfn");
        }
        else
        {
            b->SetLocation(UIPoint(margin.left, GetHeight() - margin.bottom), false);
            b->SetHeight(0);
            b->SetWidth(GetWidth() - margin.left - margin.right);
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "a,p");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "nfn,fff");
        }
    }

    if (mButtons[BT_thumb]->IsVisible())
    {
        const UIRect &margin = mStyle->GetButtonMargin(UISliderbarStyle::BT_thumb);
        const long length = mStyle->GetButtonLength(UISliderbarStyle::BT_thumb);
        UIButton *const b = mButtons[BT_thumb];
        if (horizontal)
        {
            b->SetLocation(margin.Location(), false);
            b->SetHeight(GetHeight() - margin.top - margin.bottom);
            b->SetMinimumSize(UISize(length, 0));
            b->SetWidth(length);
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "p,a");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "nfn,nfn");
        }
        else
        {
            b->SetLocation(UIPoint(margin.left, GetHeight() - length - margin.bottom), false);
            b->SetMinimumSize(UISize(0, length));
            b->SetWidth(GetWidth() - margin.left - margin.right);
            b->SetHeight(length);
            b->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "a,p");
            b->SetPropertyNarrow(UIWidget::PropertyName::PackLocation, "nfn,fff");
        }
    }
}

long UISliderbase::GetDesiredThumbSize(long) const { return 0; }

// releasing the start / end button ends its auto-repeat and steps once more
void UISliderbase::PrivateOnActivate(UIWidget *context)
{
    if (context == mButtons[BT_start])
    {
        mAutoPress[0] = false;
        IncrementValueInternal(false, false, true);
    }
    else if (context == mButtons[BT_end])
    {
        mAutoPress[1] = false;
        IncrementValueInternal(false, true, true);
    }
    // the original also advances mLastIncrementTime by 0x14 after clearing the bit
    if (context == mButtons[BT_start] || context == mButtons[BT_end])
        mLastIncrementTime += 0x14;
}

bool UISliderbase::PrivateOnMessage(UIWidget *context, const UIMessage &msg)
{
    if (!mStyle)
        return true;

    UIButton *const thumb = mButtons[BT_thumb];

    if (context == this && thumb->IsVisible())
    {
        if (msg.Type == UIMessage::LeftMouseDown)
        {
            const UIRect &thumbMargin = mStyle->GetButtonMargin(UISliderbarStyle::BT_thumb);
            if (msg.MouseCoords.x < thumbMargin.left || msg.MouseCoords.x > GetWidth() - thumbMargin.right)
                return true;
            const UIWidget *const underMouse = GetWidgetFromPoint(msg.MouseCoords, true);
            if (underMouse == thumb || underMouse == mButtons[BT_start] || underMouse == mButtons[BT_end])
                return true;

            long range, position;
            if (mStyle->GetLayout() == UIUtils::L_horizontal)
            {
                range = GetWidth() - thumbMargin.right - thumb->GetWidth() - thumbMargin.left;
                position = msg.MouseCoords.x - thumb->GetWidth() / 2 - thumbMargin.left;
            }
            else
            {
                range = GetHeight() - thumbMargin.top - thumbMargin.bottom - thumb->GetHeight();
                position = GetHeight() - thumb->GetHeight() / 2 - msg.MouseCoords.y - thumbMargin.bottom;
            }
            UpdateValueFromThumbPosition(position, range, true);
            UpdateThumbAndOverlay();

            // force the thumb into the pressed state and let it keep the mouse
            UIMessage buttonMessage = msg;
            buttonMessage.MouseCoords = UIPoint::zero;
            thumb->ProcessMessage(buttonMessage);
            SetWidgetWithMouseLock(thumb);
            return false;
        }
        return true;
    }

    if (context == thumb && thumb->IsVisible())
    {
        if (msg.Type == UIMessage::LeftMouseDown)
        {
            mThumbMouseOffset = mStyle->GetLayout() == UIUtils::L_horizontal ? msg.MouseCoords.x : msg.MouseCoords.y;
            return true;
        }
        if (msg.Type == UIMessage::MouseMove && thumb->IsPressedByMouse())
        {
            const UIRect &thumbMargin = mStyle->GetButtonMargin(UISliderbarStyle::BT_thumb);
            long range, position;
            if (mStyle->GetLayout() == UIUtils::L_horizontal)
            {
                range = GetWidth() - thumb->GetWidth() - thumbMargin.right - thumbMargin.left;
                position = thumb->GetLocation().x - mThumbMouseOffset + msg.MouseCoords.x - thumbMargin.left;
            }
            else
            {
                range = GetHeight() - thumbMargin.top - thumbMargin.bottom - thumb->GetHeight();
                position = GetHeight() - thumbMargin.bottom - thumb->GetLocation().y - thumb->GetHeight() + mThumbMouseOffset - msg.MouseCoords.y;
            }
            UpdateValueFromThumbPosition(position, range, true);
        }
    }
    return true;
}

// remembers the time of the step, then steps
void UISliderbase::IncrementValueInternal(bool page, bool upDown, bool notify)
{
    mLastIncrementTime = UIClock::gUIClock().GetTime();
    IncrementValue(page, upDown, notify);
}

bool UISliderbase::GetDesiredDisabledTrackPosition(long, long &) const { return false; }
