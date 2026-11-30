// UIWidget.cpp -- see UIWidget.h for the recovered layout.
#include "UIWidget.h"
#include "UIBoundary.h"
#include "UIEffector.h"
#include "UICursor.h"
#include "UICursorSet.h"

#include "UIManager.h"
#include "UIMessage.h"
#include "UIOutputStream.h"
#include "UIPalette.h"
#include "UIStyle.h"
#include "UIRectangleStyle.h"
#include "UIWidgetBoundaries.h"
#include "UIWidgetRectangleStyles.h"
#include "UIUtils.h"

#include <algorithm>
#include <cstdio>

// ------------------------------------------------------------------------------------------------------------------ names
// The static UILowerString property name constants.
#define UI_WIDGET_NAME(n) const UILowerString UIWidget::PropertyName::n(#n)
UI_WIDGET_NAME(AbsorbsInput);
UI_WIDGET_NAME(AbsorbsTab);
UI_WIDGET_NAME(Activated);
UI_WIDGET_NAME(BackgroundColor);
UI_WIDGET_NAME(BackgroundColorA);
UI_WIDGET_NAME(BackgroundColorB);
UI_WIDGET_NAME(BackgroundColorG);
UI_WIDGET_NAME(BackgroundColorR);
UI_WIDGET_NAME(BackgroundOpacity);
UI_WIDGET_NAME(BackgroundScrolls);
UI_WIDGET_NAME(BackgroundTint);
UI_WIDGET_NAME(BackgroundTintA);
UI_WIDGET_NAME(BackgroundTintB);
UI_WIDGET_NAME(BackgroundTintG);
UI_WIDGET_NAME(BackgroundTintR);
UI_WIDGET_NAME(Color);
UI_WIDGET_NAME(ColorB);
UI_WIDGET_NAME(ColorG);
UI_WIDGET_NAME(ColorR);
UI_WIDGET_NAME(ContextCapable);
UI_WIDGET_NAME(ContextCapableAlternate);
UI_WIDGET_NAME(ContextToParent);
UI_WIDGET_NAME(Cursor);
UI_WIDGET_NAME(CursorSet);
UI_WIDGET_NAME(CustomDragWidget);
UI_WIDGET_NAME(DragAccepts);
UI_WIDGET_NAME(DragBadCursor);
UI_WIDGET_NAME(DragGoodCursor);
UI_WIDGET_NAME(DragType);
UI_WIDGET_NAME(Dragable);
UI_WIDGET_NAME(DropToParent);
UI_WIDGET_NAME(Enabled);
UI_WIDGET_NAME(Focus);
UI_WIDGET_NAME(GetsInput);
UI_WIDGET_NAME(LocalTooltip);
UI_WIDGET_NAME(Location);
UI_WIDGET_NAME(LocationX);
UI_WIDGET_NAME(LocationY);
UI_WIDGET_NAME(MaximumSize);
UI_WIDGET_NAME(MaximumSizeX);
UI_WIDGET_NAME(MaximumSizeY);
UI_WIDGET_NAME(MinimumScrollExtent);
UI_WIDGET_NAME(MinimumSize);
UI_WIDGET_NAME(MinimumSizeX);
UI_WIDGET_NAME(MinimumSizeY);
UI_WIDGET_NAME(OnActivate);
UI_WIDGET_NAME(OnActivateEffector);
UI_WIDGET_NAME(OnDeactivate);
UI_WIDGET_NAME(OnDeactivateEffector);
UI_WIDGET_NAME(OnDisable);
UI_WIDGET_NAME(OnDisableEffector);
UI_WIDGET_NAME(OnEnable);
UI_WIDGET_NAME(OnEnableEffector);
UI_WIDGET_NAME(OnHide);
UI_WIDGET_NAME(OnHideEffector);
UI_WIDGET_NAME(OnHoverIn);
UI_WIDGET_NAME(OnHoverInEffector);
UI_WIDGET_NAME(OnHoverOut);
UI_WIDGET_NAME(OnHoverOutEffector);
UI_WIDGET_NAME(OnRunScript);
UI_WIDGET_NAME(OnShow);
UI_WIDGET_NAME(OnShowEffector);
UI_WIDGET_NAME(OnSizeChanged);
UI_WIDGET_NAME(Opacity);
UI_WIDGET_NAME(OpacityRelativeMin);
UI_WIDGET_NAME(PackLocation);
UI_WIDGET_NAME(PackSize);
UI_WIDGET_NAME(PopupStyle);
UI_WIDGET_NAME(Rotation);
UI_WIDGET_NAME(ScrollExtent);
UI_WIDGET_NAME(ScrollLocation);
UI_WIDGET_NAME(ScrollSizeLine);
UI_WIDGET_NAME(ScrollSizePage);
UI_WIDGET_NAME(Selectable);
UI_WIDGET_NAME(Shear);
UI_WIDGET_NAME(Size);
UI_WIDGET_NAME(SizeIncrement);
UI_WIDGET_NAME(SizeX);
UI_WIDGET_NAME(SizeY);
UI_WIDGET_NAME(TabRoot);
UI_WIDGET_NAME(TextOpacityRelativeApply);
UI_WIDGET_NAME(TextOpacityRelativeMin);
UI_WIDGET_NAME(Tooltip);
UI_WIDGET_NAME(TooltipDelay);
UI_WIDGET_NAME(TooltipStyle);
UI_WIDGET_NAME(UserDragScrollable);
UI_WIDGET_NAME(UserMovable);
UI_WIDGET_NAME(UserResizable);
UI_WIDGET_NAME(Visible);
#undef UI_WIDGET_NAME

const UILowerString UIWidget::MethodName::EffectorExecute("EffectorExecute");
const UILowerString UIWidget::MethodName::EffectorCancel("EffectorCancel");
const UILowerString UIWidget::MethodName::RunScript("RunScript");

namespace
{
    unsigned char lowByte(int v) { return static_cast<unsigned char>(v & 0xff); }

    int clampMinMax(int v, int lo, int hi)
    {
        // ties pick the bound, which is value-identical
        const int a = (v <= lo) ? lo : v;
        return (hi <= a) ? hi : a;
    }
}

// ---------------------------------------------------------------------------------------------------------- ctor / dtor

UIWidget::UIWidget()
    : mOpacity(1.0f), mOpacityRelativeMin(0.0f), mTextOpacityRelativeMin(0.0f), mColor(255, 255, 255, 255), mLocation(0, 0), mSize(0, 0),
      mScrollLocation(0, 0), mScrollExtent(0, 0), mRotation(0.0f), mCursor(nullptr), mDragBadCursor(nullptr), mDragGoodCursor(nullptr),
      mTooltip(), mLocalTooltip(), mTooltipStyle(nullptr), mCallbacks(nullptr), mAttributeBits(0x421105u), mBackgroundColor(0, 0, 0, 0),
      mBackgroundTint(255, 255, 255, 0), mMinimumSize(0, 0), mMaximumSize(16384, 16384), mMinimumScrollExtent(0, 0), mSizeIncrement(1, 1),
      mCurrentUserModificationType(UMT_NONE), mUserModificationStartPoint(0, 0), mUserModificationStartWidgetRect(0, 0, 0, 0), mCursorSet(nullptr),
      mBoundaries(nullptr), mCustomDragWidget(nullptr), mPopupStyle(nullptr), mScrollSizePage(0, 0), mScrollSizeLine(1, 1), mTooltipDelay(true), mDeformer(nullptr),
      mTooltipCallback(nullptr)
{
    mRectangleStyles = new UIWidgetRectangleStyles;
    mPackSizes[0] = mPackSizes[1] = nullptr;
    mPackLocations[0] = mPackLocations[1] = nullptr;
}

UIWidget::~UIWidget()
{
    setReference(mCursor, nullptr);
    setReference(mDragBadCursor, nullptr);
    setReference(mDragGoodCursor, nullptr);
    setReference(mTooltipStyle, nullptr);
    setReference(mCustomDragWidget, nullptr);
    setReference(mCursorSet, nullptr);
    setReference(mPopupStyle, nullptr);
    for (int i = 0; i < 2; ++i)
    {
        delete mPackSizes[i];
        mPackSizes[i] = nullptr;
        delete mPackLocations[i];
        mPackLocations[i] = nullptr;
    }
    delete mBoundaries;        // the boundaries it holds go with it
    mBoundaries = nullptr;
    delete mRectangleStyles;
    mRectangleStyles = nullptr;
    delete mCallbacks;
    mCallbacks = nullptr;
}

// the repeated `if (new != old) { new->Attach(this); old->Detach(this); old = new; }` blocks
void UIWidget::setReference(UIBaseObject *&member, UIBaseObject *value)
{
    AttachMember(member, value);
}

bool UIWidget::IsA(const UITypeID type) const { return type == TUIWidget || type == TUIObject; }

// ------------------------------------------------------------------------------------------------------------- attributes

bool UIWidget::SetAttribute(AttributeBitFlags attribute, bool value)
{
    if (!value)
    {
        if ((mAttributeBits & static_cast<unsigned>(attribute)) != 0)
        {
            mAttributeBits &= ~static_cast<unsigned>(attribute);
            return true;
        }
        return false;
    }
    if ((mAttributeBits & static_cast<unsigned>(attribute)) == 0)
    {
        mAttributeBits |= static_cast<unsigned>(attribute);
        return true;
    }
    return false;
}

UIWidget::VisualState UIWidget::GetVisualState() const
{
    if ((mAttributeBits & BF_Enabled) == 0)
        return Disabled;
    return (mAttributeBits & BF_Selected) ? Selected : Normal;
}

bool UIWidget::CanSelect() const
{
    return (mAttributeBits & 3u) != 0 && (mAttributeBits & BF_Enabled) != 0 && (mAttributeBits & BF_GetsInput) != 0;
}

void UIWidget::SetSelected(const bool b) { SetAttribute(BF_Selected, b); }
void UIWidget::SetSelectable(const bool b) { SetAttribute(BF_Selectable, b); }
void UIWidget::SetTabRoot(const bool b) { SetAttribute(BF_TabRoot, b); }
void UIWidget::SetDragable(bool b) { SetAttribute(BF_Dragable, b); }
void UIWidget::SetTransient(bool b) { SetAttribute(BF_Transient, b); }
void UIWidget::SetDropToParent(bool b) { SetAttribute(BF_DropToParent, b); }
void UIWidget::SetContextToParent(bool b) { SetAttribute(BF_ContextToParent, b); }
void UIWidget::SetDropFlagOk(bool b) { SetAttribute(BF_DropFlagOk, b); }
void UIWidget::SetUserMovable(bool b) { SetAttribute(BF_UserMovable, b); }
void UIWidget::SetUserDragScrollable(bool b) { SetAttribute(BF_UserDragScrollable, b); }
void UIWidget::SetAbsorbsInput(bool b) { SetAttribute(BF_AbsorbsInput, b); }
void UIWidget::SetUserResizable(bool b) { SetAttribute(BF_UserResizable, b); }

void UIWidget::SetContextCapable(bool b, bool primary)
{
    SetAttribute(primary ? BF_ContextCapable : BF_ContextCapableAlternate, b);
}

void UIWidget::SetGetsInput(bool b)
{
    if (SetAttribute(BF_GetsInput, b))
        SetAttribute(BF_UnderMouseUpdated, false);
}

void UIWidget::ForceVisible(bool b)
{
    if (SetAttribute(BF_ForceVisible, b))
        SetAttribute(BF_UnderMouseUpdated, false);
}

void UIWidget::SetVisible(bool b)
{
    if (SetAttribute(BF_Visible, b))
    {
        SetAttribute(BF_UnderMouseUpdated, false);
        if (b)
        {
            CancelEffector(PropertyName::OnHide);
            SendCallback(&UIEventCallback::OnShow, PropertyName::OnShow);
        }
        else
        {
            CancelEffector(PropertyName::OnShow);
            SendCallback(&UIEventCallback::OnHide, PropertyName::OnHide);
            SetUnderMouse(false);
        }
    }
}

void UIWidget::SetEnabled(bool b)
{
    if (SetAttribute(BF_Enabled, b))
    {
        SetAttribute(BF_UnderMouseUpdated, false);
        if (b)
        {
            CancelEffector(PropertyName::OnDisable);
            SendCallback(&UIEventCallback::OnEnable, PropertyName::OnEnable);
        }
        else
        {
            CancelEffector(PropertyName::OnEnable);
            SendCallback(&UIEventCallback::OnDisable, PropertyName::OnDisable);
            SetUnderMouse(false);
            if (IsA(TUIButton))
                SetActivated(false);
        }
    }
}

void UIWidget::SetActivated(bool b)
{
    if (SetAttribute(BF_Activated, b))
    {
        if (b)
        {
            CancelEffector(PropertyName::OnDeactivate);
            SendCallback(&UIEventCallback::OnActivate, PropertyName::OnActivate);
        }
        else
        {
            CancelEffector(PropertyName::OnActivate);
            SendCallback(&UIEventCallback::OnDeactivate, PropertyName::OnDeactivate);
        }
    }
}

void UIWidget::SetUnderMouse(bool b)
{
    if (SetAttribute(BF_UnderMouse, b))
    {
        if (b)
        {
            CancelEffector(PropertyName::OnHoverIn);   // sic: the original cancels the OnHoverIn effector on hover-in
            SendCallback(&UIEventCallback::OnHoverIn, PropertyName::OnHoverIn);
        }
        else
        {
            CancelEffector(PropertyName::OnHoverOut);
            SendCallback(&UIEventCallback::OnHoverOut, PropertyName::OnHoverOut);
        }
    }
}

UIWidget *UIWidget::GetFocusedLeafWidget() { return (mAttributeBits & BF_Selected) ? this : nullptr; }

void UIWidget::SetFocus()
{
    if (CanSelect() && GetParent() != nullptr)
    {
        if (GetParent()->IsA(TUIWidget))
            static_cast<UIWidget *>(GetParent())->SetFocus();
        GetParent()->SelectChild(this);
    }
}

// ------------------------------------------------------------------------------------------------------------- callbacks

void UIWidget::AddCallback(UIEventCallback *cb)
{
    if (!mCallbacks)
        mCallbacks = new std::vector<UIEventCallback *>;
    mCallbacks->push_back(cb);
}

void UIWidget::RemoveCallback(UIEventCallback *cb)
{
    if (!mCallbacks)
        return;
    for (std::vector<UIEventCallback *>::iterator i = mCallbacks->begin(); i != mCallbacks->end(); ++i)
    {
        if (*i == cb)
        {
            mCallbacks->erase(i);
            break;
        }
    }
    if (mCallbacks->empty())
    {
        delete mCallbacks;
        mCallbacks = nullptr;
    }
}

bool UIWidget::HasCallback(UIEventCallback *cb) const
{
    if (!mCallbacks)
        return false;
    return std::find(mCallbacks->begin(), mCallbacks->end(), cb) != mCallbacks->end();
}

// tell every listener (of a snapshot) that the property `propertyName` now has `value`
void UIWidget::SendDataChangedCallback(const UILowerString &propertyName, const UIString &value)
{
    if (!mCallbacks)
        return;
    const std::vector<UIEventCallback *> copy(*mCallbacks);
    for (size_t i = 0; i < copy.size(); ++i)
        copy[i]->OnWidgetDataChanged(this, propertyName.get(), value);
}

// notify the registered listeners; then run the object's script / effector for `scriptPropertyName`.
void UIWidget::SendCallback(void (UIEventCallback::*f)(UIWidget *), const UILowerString &scriptPropertyName)
{
    SendCallback(f, this, scriptPropertyName);
}

// every registered listener (a copy of the list) is told that the tree row `row` was expanded / collapsed (UIEventCallback slot 30)
void UIWidget::SendTreeRowExpansionToggledCallback(int row)
{
    if (!mCallbacks)
        return;
    const std::vector<UIEventCallback *> copy(*mCallbacks);
    for (size_t i = 0; i < copy.size(); ++i)
        copy[i]->OnTreeRowExpansionToggled(this, row);
}

// SendCallback with an explicit context: the listeners are told about `context`; the script / effector tail is RunScriptAndEffector
void UIWidget::SendCallback(void (UIEventCallback::*f)(UIWidget *), UIWidget *context, const UILowerString &scriptPropertyName)
{
    if (mCallbacks)
    {
        const std::vector<UIEventCallback *> copy(*mCallbacks);
        for (size_t i = 0; i < copy.size(); ++i)
            (copy[i]->*f)(context);
    }
    if (scriptPropertyName.empty())
        return;
    RunScriptAndEffector(context, scriptPropertyName);
}

// tail: `<Name>` (this widget's property, else the context's style's) is a script; `<Name>Effector` (same lookup) is the path of an effector
// object that is started on the context. Scripts are executed by the UIScriptEngine when installed.
void UIWidget::RunScriptAndEffector(UIWidget *context, const UILowerString &scriptPropertyName)
{
    UIStyle *const style = context->GetStyle();
    UIString script;
    if (GetProperty(scriptPropertyName, script) || (style && style->GetProperty(scriptPropertyName, script)))
        UIManager::gUIManager().ExecuteScript(script, context);

    const UILowerString effectorProperty(scriptPropertyName.get() + "Effector");
    UIString effectorPath;
    if (!GetProperty(effectorProperty, effectorPath) && !(style && style->GetProperty(effectorProperty, effectorPath)))
        return;
    UIBaseObject *const effector = context->GetObjectFromPath(effectorPath, TUIEffector);
    if (effector)
        context->ExecuteEffector(*static_cast<UIEffector *>(effector));
}

bool UIWidget::SendUIMessageCallback(const UIMessage &msg, UIWidget *context)
{
    if (!mCallbacks)
        return true;
    const std::vector<UIEventCallback *> copy(*mCallbacks);
    for (size_t i = 0; i < copy.size(); ++i)
        if (!copy[i]->OnMessage(context ? context : this, msg))
            return false;
    return true;
}

// the effector named by this widget's `<Name>Effector` property and the one named by its style's are both cancelled on this widget
void UIWidget::CancelEffector(const UILowerString &scriptPropertyName)
{
    if (scriptPropertyName.empty())
        return;
    const UILowerString effectorProperty(scriptPropertyName.get() + "Effector");
    UIString effectorPath;
    if (GetProperty(effectorProperty, effectorPath))
    {
        if (UIBaseObject *const effector = GetObjectFromPath(effectorPath, TUIEffector))
            CancelEffector(*static_cast<UIEffector *>(effector));
    }
    if (UIStyle *const style = GetStyle())
    {
        if (style->GetProperty(effectorProperty, effectorPath))
            if (UIBaseObject *const effector = GetObjectFromPath(effectorPath, TUIEffector))
                CancelEffector(*static_cast<UIEffector *>(effector));
    }
}

// UIManager::ExecuteEffector(effector, this, allowDuplicates true)
void UIWidget::ExecuteEffector(UIEffector &effector) { UIManager::gUIManager().ExecuteEffector(&effector, this, true); }

// UIManager::CancelEffector(effector, this)
void UIWidget::CancelEffector(UIEffector &effector) { UIManager::gUIManager().CancelEffector(&effector, this); }

// ------------------------------------------------------------------------------------------------------------------- geometry

void UIWidget::SetLocation(UIScalar x, UIScalar y, bool center)
{
    if (center)
    {
        x = x - mSize.x / 2;
        y = y - mSize.y / 2;
    }
    const UIPoint newLocation(x, y);
    if (newLocation != mLocation)
    {
        const UIPoint old = mLocation;
        mLocation = newLocation;
        OnLocationChanged(newLocation, old);
    }
    ResetPackLocationInfo();
}

void UIWidget::SetLocation(const UIPoint &location, bool center) { SetLocation(location.x, location.y, center); }

void UIWidget::SetRect(const UIRect &r)
{
    SetLocation(r.left, r.top, false);
    SetSize(UISize(r.right - r.left, r.bottom - r.top));
}

void UIWidget::GetWorldRect(UIRect &out) const
{
    out.left = mLocation.x;
    out.top = mLocation.y;
    out.right = mSize.x + mLocation.x;
    out.bottom = mSize.y + mLocation.y;
    for (const UIBaseObject *p = GetParent(); p != nullptr; p = p->GetParent())
    {
        if (p->IsA(TUIWidget))
        {
            const UIWidget *w = static_cast<const UIWidget *>(p);
            out.left += w->mLocation.x;
            out.right += w->mLocation.x;
            out.top += w->mLocation.y;
            out.bottom += w->mLocation.y;
            out.left -= w->mScrollLocation.x;
            out.right -= w->mScrollLocation.x;
            out.top -= w->mScrollLocation.y;
            out.bottom -= w->mScrollLocation.y;
        }
    }
}

UIRect UIWidget::GetWorldRect() const
{
    UIRect r(0, 0, 0, 0);
    GetWorldRect(r);
    return r;
}

void UIWidget::GetWorldLocation(UIPoint &out) const
{
    out = mLocation;
    for (const UIBaseObject *p = GetParent(); p != nullptr; p = p->GetParent())
    {
        if (p->IsA(TUIWidget))
        {
            const UIWidget *w = static_cast<const UIWidget *>(p);
            out.x += w->mLocation.x;
            out.y += w->mLocation.y;
            out.x -= w->mScrollLocation.x;
            out.y -= w->mScrollLocation.y;
        }
    }
}

UIPoint UIWidget::GetWorldLocation() const
{
    UIPoint p(0, 0);
    GetWorldLocation(p);
    return p;
}

UIPoint UIWidget::GetLocationRelativeTo(const UIWidget &other) const
{
    const UIPoint a = GetWorldLocation();
    const UIPoint b = other.GetWorldLocation();
    return UIPoint(a.x - b.x, a.y - b.y);
}

void UIWidget::SetSize(const UISize &s)
{
    UISize n(clampMinMax(s.x, mMinimumSize.x, mMaximumSize.x), clampMinMax(s.y, mMinimumSize.y, mMaximumSize.y));
    if (mSizeIncrement.x > 1)
        n.x -= (n.x - mSize.x) % mSizeIncrement.x;
    if (mSizeIncrement.y > 1)
        n.y -= (n.y - mSize.y) % mSizeIncrement.y;
    if (n != mSize)
    {
        const UISize old = mSize;
        mSize = n;
        SetScrollExtent(mSize);
        ResetPackSizeInfo();
        ResetPackLocationInfo();
        if (mBoundaries)
            mBoundaries->onSizeChange(old, mSize);
        // NON-virtual call: overrides such as UIPage::OnSizeChanged (sets PackDirty) are NOT reached
        // from here in the original, unlike OnLocationChanged in SetLocation, which goes through the vtable (slot 56).
        UIWidget::OnSizeChanged(n, old);
        SendCallback(&UIEventCallback::OnSizeChanged, PropertyName::OnSizeChanged);
    }
}

void UIWidget::SetWidth(const UIScalar w) { SetSize(UISize(w, mSize.y)); }
void UIWidget::SetHeight(const UIScalar h) { SetSize(UISize(mSize.x, h)); }

void UIWidget::SetScrollLocation(const UIPoint &p) { mScrollLocation = p; }

void UIWidget::SetScrollExtent(const UISize &s)
{
    const int x = (mMinimumScrollExtent.x < s.x) ? s.x : mMinimumScrollExtent.x;
    mScrollExtent.x = (x <= mSize.x) ? mSize.x : x;
    const int y = (s.y <= mMinimumScrollExtent.y) ? mMinimumScrollExtent.y : s.y;
    mScrollExtent.y = (y <= mSize.y) ? mSize.y : y;
    UIPoint loc = mScrollLocation;
    if (mScrollExtent.x < loc.x + mSize.x)
        loc.x = std::max(mScrollExtent.x - mSize.x, 0);
    if (mScrollExtent.y < loc.y + mSize.y)
        loc.y = std::max(mScrollExtent.y - mSize.y, 0);
    SetScrollLocation(loc);
}

void UIWidget::GetScrollSizes(UISize &pageSize, UISize &lineSize) const
{
    pageSize = mSize;
    if (mScrollSizePage.x > 0)
        pageSize.x = mScrollSizePage.x;
    if (mScrollSizePage.y > 0)
        pageSize.y = mScrollSizePage.y;
    lineSize = mScrollSizeLine;
}

void UIWidget::SetScrollSizes(const UISize &page, const UISize &line)
{
    mScrollSizePage = page;
    mScrollSizeLine = line;
}

void UIWidget::SetMinimumSize(const UISize &s)
{
    mMinimumSize.x = std::min(std::max(s.x, 0), mMaximumSize.x);
    mMinimumSize.y = std::min(std::max(s.y, 0), mMaximumSize.y);
    SetSize(mSize);
}

void UIWidget::SetMaximumSize(const UISize &s)
{
    mMaximumSize.x = std::max(mMinimumSize.x, s.x);
    mMaximumSize.y = std::max(mMinimumSize.y, s.y);
    SetSize(mSize);
}

void UIWidget::SetMinimumScrollExtent(const UISize &s)
{
    mMinimumScrollExtent.x = std::max(s.x, 0);
    mMinimumScrollExtent.y = std::max(s.y, 0);
    SetScrollExtent(mScrollExtent);
}

void UIWidget::SetSizeIncrement(const UISize &s) { mSizeIncrement = s; }

void UIWidget::ScrollToPoint(const UIPoint &pt)
{
    UISize extent(0, 0);
    GetScrollExtent(extent);
    UISize page(0, 0), line(0, 0);
    GetScrollSizes(page, line);
    UIPoint p = pt;
    SetScrollLocation(p);
    const int x = std::max(std::min(p.x, extent.x - mSize.x), 0);
    const int y = std::max(std::min(p.y, extent.y - mSize.y), 0);
    SetScrollLocation(UIPoint(x, y));
}

void UIWidget::EnsureRectVisible(const UIRect &rect)
{
    int x = mScrollLocation.x;
    int y = mScrollLocation.y;
    const int visibleRight = mSize.x + x;
    const int visibleBottom = mSize.y + y;
    bool changed = false;
    if (visibleRight < rect.right)
    {
        x += rect.right - visibleRight;
        changed = true;
    }
    else if (rect.bottom > visibleBottom)
    {
        y += rect.bottom - visibleBottom;
        changed = true;
    }
    if (rect.left < x)
        ScrollToPoint(UIPoint(rect.left, y));
    else if (rect.top < y)
        ScrollToPoint(UIPoint(x, rect.top));
    else if (changed)
        ScrollToPoint(UIPoint(x, y));
}

bool UIWidget::HitTest(const UIPoint &pt) const
{
    if (pt.x < 0 || pt.y < 0)
        return false;
    if (mSize.x < pt.x || mSize.y < pt.y)
        return false;
    if (mBoundaries)
        return mBoundaries->hitTest(pt);
    return true;
}

// the set is created by the first boundary
void UIWidget::addBoundary(UIBoundary &boundary)
{
    if (!mBoundaries)
        mBoundaries = new UIWidgetBoundaries(*this);
    mBoundaries->addBoundary(boundary);
}

// the set goes away with its last boundary (the removed boundary itself is the caller's to delete)
void UIWidget::removeBoundary(UIBoundary &boundary)
{
    if (!mBoundaries)
        return;
    mBoundaries->removeBoundary(boundary);
    if (mBoundaries->empty())
    {
        delete mBoundaries;
        mBoundaries = nullptr;
    }
}

UIBoundary *UIWidget::findBoundary(const std::string &name) { return mBoundaries ? mBoundaries->findBoundary(name) : nullptr; }
const UIBoundary *UIWidget::findBoundary(const std::string &name) const { return mBoundaries ? mBoundaries->findBoundary(name) : nullptr; }

UIWidget *UIWidget::GetWidgetFromPoint(const UIPoint &pt, bool mustGetInput) const
{
    if (!mustGetInput || ((mAttributeBits & BF_GetsInput) != 0 && (mAttributeBits & BF_Enabled) != 0))
    {
        if (HitTest(pt))
            return const_cast<UIWidget *>(this);
    }
    return nullptr;
}

UIWidget *UIWidget::GetParentWidget()
{
    UIBaseObject *p = GetParent();
    while (p && !p->IsA(TUIWidget))
        p = p->GetParent();
    return static_cast<UIWidget *>(p);
}

const UIWidget *UIWidget::GetParentWidget() const
{
    const UIBaseObject *p = GetParent();
    while (p && !p->IsA(TUIWidget))
        p = p->GetParent();
    return static_cast<const UIWidget *>(p);
}

void UIWidget::Center(bool, bool)   // the original has a single both-axes form
{
    UIWidget *parent = GetParentWidget();
    if (parent)
        SetLocation(UIPoint((parent->mSize.x - mSize.x) / 2, (parent->mSize.y - mSize.y) / 2), false);
}

UIWidget *UIWidget::FindFirstDragableWidget()
{
    UIWidget *w = this;
    for (;;)
    {
        if (w->mAttributeBits & BF_Dragable)
            return w;
        UIBaseObject *p = w->GetParent();
        if (!p || !p->IsA(TUIWidget))
            return nullptr;
        w = static_cast<UIWidget *>(p);
    }
}

UIWidget *UIWidget::FindFirstContextCapableWidget(bool primary)
{
    UIWidget *w = this;
    for (;;)
    {
        if (w->mAttributeBits & (primary ? BF_ContextCapable : BF_ContextCapableAlternate))
            return w;
        UIBaseObject *p = w->GetParent();
        if (!(w->mAttributeBits & BF_ContextToParent) || !p || !p->IsA(TUIWidget))
            return nullptr;
        w = static_cast<UIWidget *>(p);
    }
}

// ------------------------------------------------------------------------------------------------------------------- drag and drop

// [53]: the DropFlagOk attribute (bit 12 of +0x7c)
bool UIWidget::IsDropOk(const UIWidget &, const UIString &, const UIPoint &)
{
    return (mAttributeBits & BF_DropFlagOk) != 0;
}

UIWidget *UIWidget::GetCustomDragWidget(const UIPoint &point, UIPoint &offset)
{
    offset.x = -point.x;
    offset.y = -point.y;
    // mCustomDragWidget is linked with the widget type filter (SetProperty: TUIWidget); the IsA test only guards against a non-widget set through SetCustomDragWidget
    if (!mCustomDragWidget || !mCustomDragWidget->IsA(TUIWidget))
        return this;                                                              // the widget drags itself
    UIWidget *const drag = static_cast<UIWidget *>(mCustomDragWidget);
    const long width = drag->mSize.x;
    const long height = drag->mSize.y;
    if (!drag->GetParent())
    {
        offset.x = -(width / 2);                                                  // the division rounds toward zero
        offset.y = -(height / 2);
    }
    else
    {
        const UIPoint dragWorld = drag->GetWorldLocation();
        const UIPoint thisWorld = GetWorldLocation();
        offset.x -= (dragWorld.x + width / 2) - thisWorld.x;
        offset.y -= (dragWorld.y + height / 2) - thisWorld.y;
    }
    if (offset.x >= 0)                                                            // min(offset, 0)
        offset.x = 0;
    if (offset.y >= 0)
        offset.y = 0;
    offset.x = -((-offset.x < drag->mSize.x) ? -offset.x : drag->mSize.x);       // -min(-offset, size), the size read again from the drag widget
    offset.y = -((-offset.y < drag->mSize.y) ? -offset.y : drag->mSize.y);
    return drag;
}

namespace
{
    // the CRT isspace ("C" locale: _pctype[c] & _SPACE) for the characters of a wide string; the original indexes the table with the UTF-16 code unit
    // which only answers meaningfully below 0x100 (0x09..0x0d and the space are white space there)
    bool isCrtSpace(UIChar c) { return c == 0x20 || (c >= 0x09 && c <= 0x0d); }

    UIChar crtToLower(UIChar c) { return (c >= 'A' && c <= 'Z') ? static_cast<UIChar>(c + 0x20) : c; }
}

void UIWidget::ParseDragList(const UIString &in, std::vector<UIString> &out)
{
    UIString current;
    UIChar quote = 0;
    for (UIString::const_iterator it = in.begin(); it != in.end(); ++it)
    {
        const UIChar c = *it;
        if (quote)
        {
            if (c == quote)
                quote = 0;
            else
                current.push_back(c);
        }
        else if (c == '\'' || c == '"')
            quote = c;
        else if (isCrtSpace(c) || c == ',')
        {
            if (!current.empty())
            {
                out.push_back(current);
                current.clear();
            }
        }
        else
            current.push_back(c);
    }
    if (!current.empty())
        out.push_back(current);
}

bool UIWidget::AcceptsDragType(const UIString &dragType) const
{
    UIString accepts;
    if (!GetProperty(PropertyName::DragAccepts, accepts))
        return false;
    std::vector<UIString> types;
    ParseDragList(accepts, types);                                                // always answers true
    for (size_t i = 0; i < types.size(); ++i)
    {
        // the lengths must match and be non zero, then every character compares equal after tolower
        const UIString &item = types[i];
        if (item.size() != dragType.size() || dragType.empty())
            continue;
        bool equal = true;
        for (size_t k = 0; k < item.size() && equal; ++k)
            equal = crtToLower(dragType[k]) == crtToLower(item[k]);
        if (equal)
            return true;
    }
    return false;
}

UIBaseObject *UIWidget::DuplicateObject() const
{
    if (mAttributeBits & BF_Transient)
        return nullptr;
    return UIBaseObject::DuplicateObject();
}

// ------------------------------------------------------------------------------------------------------------------- colours

void UIWidget::SetColor(const UIColor &c, bool setChildren)
{
    mColor = c;
    if (setChildren)
    {
        UIObjectList children;
        GetChildren(children);
        for (UIObjectList::iterator i = children.begin(); i != children.end(); ++i)
        {
            if ((*i) != nullptr && (*i)->IsA(TUIWidget))
                static_cast<UIWidget *>(*i)->SetColor(c, true);
        }
    }
}

void UIWidget::SetBackgroundOpacity(float f)   // x87 (24-bit): clamp to [0,1], fmul 255.0f, _ftol
{
    const float clamped = (f < 0.0f) ? 0.0f : f;
    const float limited = (1.0f < clamped) ? 1.0f : clamped;
    mBackgroundColor.a = static_cast<unsigned char>(UIFtol(limited * 255.0f));
}

float UIWidget::GetBackgroundOpacity() const
{
    return static_cast<float>(mBackgroundColor.a) * 0.003921568859368563f;   // 1/255 as the float constant
}

// ------------------------------------------------------------------------------------------------------------------- tooltips

void UIWidget::SetTooltip(const UIString &s, bool)
{
    mTooltip = s;
    UIManager::UpdateTooltip(mTooltip, mLocalTooltip);   // UIManager::gUIManager is created lazily by the original
}

void UIWidget::SetLocalTooltip(const UIString &s, bool)   // sets BOTH strings
{
    mLocalTooltip = s;
    mTooltip = s;
}

// the callback at +0xfc answers (its slot 0 with the point); the answer replaces the local tooltip unless it is that very string; the local tooltip is returned
const UIString &UIWidget::GetLocalTooltipAt(const UIPoint &point)
{
    if (mTooltipCallback)
    {
        const UIString &answer = mTooltipCallback->getTooltip(point);
        if (&answer != &mLocalTooltip)
            mLocalTooltip = answer;
    }
    return mLocalTooltip;
}

// -------------------------------------------------------------------------------------------------------------------- packing

const UIPacking::SizeInfo *UIWidget::getPackSize(int index) const { return (index >= 0 && index < 2) ? mPackSizes[index] : nullptr; }

bool UIWidget::PackSelfSize()
{
    UIWidget *parent = nullptr;
    if (GetParent() && GetParent()->IsA(TUIWidget))
        parent = static_cast<UIWidget *>(GetParent());
    if (!parent)
        return false;

    UISize extent(0, 0);
    parent->GetScrollExtent(extent);
    UISize newSize = mSize;
    int sizeSaved[4] = { 1, 1, 1, 1 };       // numerator/denominator of mPackSizes[0], [1]
    bool changed = false;
    if (mPackSizes[0])
    {
        newSize.x = static_cast<UIScalar>(mPackSizes[0]->performPacking(mLocation.x, mLocation.x + mSize.x, extent.x));
        sizeSaved[0] = mPackSizes[0]->m_proportion.numerator;
        sizeSaved[1] = mPackSizes[0]->m_proportion.denominator;
        changed = true;
    }
    if (mPackSizes[1])
    {
        newSize.y = static_cast<UIScalar>(mPackSizes[1]->performPacking(mLocation.y, mLocation.y + mSize.y, extent.y));
        sizeSaved[2] = mPackSizes[1]->m_proportion.numerator;
        sizeSaved[3] = mPackSizes[1]->m_proportion.denominator;
        changed = true;
    }
    int locSaved[4] = { 1, 1, 1, 1 };
    if (mPackLocations[0])
    {
        locSaved[0] = mPackLocations[0]->m_proportion.numerator;
        locSaved[1] = mPackLocations[0]->m_proportion.denominator;
    }
    if (mPackLocations[1])
    {
        locSaved[2] = mPackLocations[1]->m_proportion.numerator;
        locSaved[3] = mPackLocations[1]->m_proportion.denominator;
    }
    if (changed)
    {
        SetSize(newSize);   // resets the pack info (ResetPackSizeInfo/ResetPackLocationInfo): put the saved proportions back afterwards
        if (mPackSizes[0])
            mPackSizes[0]->m_proportion.set(sizeSaved[0], sizeSaved[1]);
        if (mPackSizes[1])
            mPackSizes[1]->m_proportion.set(sizeSaved[2], sizeSaved[3]);
        if (mPackLocations[0])
            mPackLocations[0]->m_proportion.set(locSaved[0], locSaved[1]);
        if (mPackLocations[1])
            mPackLocations[1]->m_proportion.set(locSaved[2], locSaved[3]);
    }
    return changed;
}

bool UIWidget::PackSelfLocation()
{
    UIWidget *parent = nullptr;
    if (GetParent() && GetParent()->IsA(TUIWidget))
        parent = static_cast<UIWidget *>(GetParent());
    if (!parent)
        return false;

    UISize extent(0, 0);
    parent->GetScrollExtent(extent);
    UIPoint newLocation = mLocation;
    int saved[4] = { 1, 1, 1, 1 };
    bool changed = mPackLocations[0] != nullptr;
    if (mPackLocations[0])
    {
        newLocation.x = static_cast<UIScalar>(mPackLocations[0]->performPacking(mLocation.x, mSize.x + mLocation.x, extent.x));
        saved[0] = mPackLocations[0]->m_proportion.numerator;
        saved[1] = mPackLocations[0]->m_proportion.denominator;
    }
    if (mPackLocations[1])
    {
        newLocation.y = static_cast<UIScalar>(mPackLocations[1]->performPacking(mLocation.y, mSize.y + mLocation.y, extent.y));
        saved[2] = mPackLocations[1]->m_proportion.numerator;
        saved[3] = mPackLocations[1]->m_proportion.denominator;
        changed = true;
    }
    else if (!changed)
        return false;
    SetLocation(newLocation, false);
    if (mPackLocations[0])
        mPackLocations[0]->m_proportion.set(saved[0], saved[1]);
    if (mPackLocations[1])
        mPackLocations[1]->m_proportion.set(saved[2], saved[3]);
    return changed;
}

void UIWidget::ResetPackSizeInfo()
{
    const UIWidget *parent = (GetParent() && GetParent()->IsA(TUIWidget)) ? static_cast<const UIWidget *>(GetParent()) : nullptr;
    if (!parent)
        return;
    UISize extent(0, 0);
    parent->GetScrollExtent(extent);
    if (mPackSizes[0])
        mPackSizes[0]->resetInfo(mSize.x, extent.x);
    if (mPackSizes[1])
        mPackSizes[1]->resetInfo(mSize.y, extent.y);
}

void UIWidget::ResetPackLocationInfo()
{
    const UIWidget *parent = (GetParent() && GetParent()->IsA(TUIWidget)) ? static_cast<const UIWidget *>(GetParent()) : nullptr;
    if (!parent)
        return;
    UISize extent(0, 0);
    parent->GetScrollExtent(extent);
    if (mPackLocations[0])
        mPackLocations[0]->resetInfo(mLocation.x, mLocation.x + mSize.x, extent.x);
    if (mPackLocations[1])
        mPackLocations[1]->resetInfo(mLocation.y, mLocation.y + mSize.y, extent.y);
}

// the PackSize / PackLocation property: "<x>,<y>" where each token is a preset name or (for user defined) a number ("0.25")
bool UIWidget::setPackProperty(bool isLocation, const UIString &value)
{
    const size_t comma = value.empty() ? UIString::npos : value.find(UIChar(','));
    UIString token[2];
    token[0] = value.substr(0, comma);          // npos -> whole string
    if (comma != UIString::npos)
        token[1] = value.substr(comma + 1);
    bool changed = false;
    for (int i = 0; i < 2; ++i)
    {
        const UINarrowString narrow = UIUnicode::wideToNarrow(token[i]);
        if (isLocation)
        {
            const UIPacking::LocationInfo *preset = narrow.empty() ? nullptr : UIManager::gUIManager().GetPackingManager().getLocationInfo(narrow);
            UIPacking::LocationInfo *&info = mPackLocations[i];
            if (!preset)
            {
                if (narrow.empty() || !UICType::isDigit(static_cast<unsigned char>(narrow[0])))
                {
                    delete info;
                    info = nullptr;
                }
                else
                {
                    if (!info)
                        info = new UIPacking::LocationInfo;
                    info->m_type = UIPacking::LocationInfo::UserDefined;
                    info->m_userProportion = static_cast<float>(UIUtils::CrtAtof(narrow.c_str()));
                }
            }
            else if (!info)
            {
                info = new UIPacking::LocationInfo(*preset);
                changed = true;
            }
            else if (!preset->rulesMatch(*info))
            {
                *info = *preset;
                changed = true;
            }
        }
        else
        {
            const UIPacking::SizeInfo *preset = narrow.empty() ? nullptr : UIManager::gUIManager().GetPackingManager().getSizeInfo(narrow);
            UIPacking::SizeInfo *&info = mPackSizes[i];
            if (!preset)
            {
                if (narrow.empty() || !UICType::isDigit(static_cast<unsigned char>(narrow[0])))
                {
                    delete info;
                    info = nullptr;
                }
                else
                {
                    if (!info)
                        info = new UIPacking::SizeInfo;
                    info->m_type = UIPacking::SizeInfo::UserDefined;
                    info->m_userProportion = static_cast<float>(UIUtils::CrtAtof(narrow.c_str()));
                }
            }
            else if (!info)
            {
                info = new UIPacking::SizeInfo(*preset);
                changed = true;
            }
            else if (info->m_type != preset->m_type)
            {
                *info = *preset;
                changed = true;
            }
        }
    }
    if (changed)
    {
        if (isLocation)
            ResetPackLocationInfo();
        else
            ResetPackSizeInfo();
    }
    return true;
}

// ----------------------------------------------------------------------------------------------------------------- properties

void UIWidget::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::Cursor);
    in.push_back(PropertyName::CursorSet);
    in.push_back(PropertyName::CustomDragWidget);
    in.push_back(PropertyName::DragBadCursor);
    in.push_back(PropertyName::DragGoodCursor);
    in.push_back(PropertyName::PopupStyle);
    in.push_back(PropertyName::Size);
    in.push_back(PropertyName::Tooltip);
    in.push_back(PropertyName::TooltipStyle);
    in.push_back(PropertyName::TooltipDelay);
    UIWidgetRectangleStyles::GetLinkPropertyNames(in);
    UIBaseObject::GetLinkPropertyNames(in);
}

void UIWidget::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    if (!forCopy)
    {
        UIPalette::AppendPropertyNames(TUIWidget, in);   // the palette property names registered for type Widget
        static const UILowerString *const direct[] = {
            &PropertyName::AbsorbsInput, &PropertyName::Activated, &PropertyName::BackgroundColor, &PropertyName::BackgroundOpacity,
            &PropertyName::BackgroundScrolls, &PropertyName::BackgroundTint, &PropertyName::Color, &PropertyName::ContextCapable,
            &PropertyName::ContextCapableAlternate, &PropertyName::ContextToParent, &PropertyName::DragAccepts, &PropertyName::DragType,
            &PropertyName::Dragable, &PropertyName::DropToParent, &PropertyName::Enabled, &PropertyName::GetsInput, &PropertyName::LocalTooltip,
            &PropertyName::Location, &PropertyName::MaximumSize, &PropertyName::MinimumScrollExtent, &PropertyName::MinimumSize,
            &PropertyName::OnActivate, &PropertyName::OnActivateEffector, &PropertyName::OnDeactivate, &PropertyName::OnDeactivateEffector,
            &PropertyName::OnDisable, &PropertyName::OnDisableEffector, &PropertyName::OnEnable, &PropertyName::OnEnableEffector,
            &PropertyName::OnHide, &PropertyName::OnHideEffector, &PropertyName::OnHoverIn, &PropertyName::OnHoverInEffector,
            &PropertyName::OnHoverOut, &PropertyName::OnHoverOutEffector, &PropertyName::OnShow, &PropertyName::OnShowEffector,
            &PropertyName::Opacity, &PropertyName::OpacityRelativeMin, &PropertyName::TextOpacityRelativeApply,
            &PropertyName::TextOpacityRelativeMin, &PropertyName::PackLocation, &PropertyName::PackSize, &PropertyName::Rotation,
            &PropertyName::ScrollExtent, &PropertyName::ScrollLocation, &PropertyName::ScrollSizeLine, &PropertyName::ScrollSizePage,
            &PropertyName::Selectable, &PropertyName::TabRoot, &PropertyName::Shear, &PropertyName::Size, &PropertyName::SizeIncrement,
            &PropertyName::Tooltip, &PropertyName::UserDragScrollable, &PropertyName::UserMovable, &PropertyName::UserResizable,
            &PropertyName::Visible, &PropertyName::AbsorbsTab
        };
        for (size_t i = 0; i < sizeof(direct) / sizeof(direct[0]); ++i)
            in.push_back(*direct[i]);
    }
    in.push_back(PropertyName::CustomDragWidget);
    in.push_back(PropertyName::DragBadCursor);
    in.push_back(PropertyName::DragGoodCursor);
    in.push_back(PropertyName::Cursor);
    in.push_back(PropertyName::CursorSet);
    in.push_back(PropertyName::PopupStyle);
    in.push_back(PropertyName::TooltipStyle);
    in.push_back(PropertyName::TooltipDelay);
    UIWidgetRectangleStyles::GetLinkPropertyNames(in);   // the same eight names again
    UIBaseObject::GetPropertyNames(in, forCopy);
}

namespace
{
    // The six reference properties: value is a path; success when it resolves to an object of the given type or is empty.
    struct RefProperty { const UILowerString *name; UITypeID type; };
}

bool UIWidget::SetProperty(const UILowerString &name, const UIString &value)
{
    const UILowerString &n = name;

    // -- colours
    if (n == PropertyName::Color)
    {
        UIColor c;
        if (!UIUtils::ParseColor(value, c))
            return false;
        SetColor(c, false);
        return true;
    }
    if (n == PropertyName::ColorR || n == PropertyName::ColorG || n == PropertyName::ColorB)
    {
        UIColor c = mColor;
        const unsigned char v = lowByte(UIUtils::CrtAtoi(UIUnicode::wideToNarrow(value).c_str()));
        if (n == PropertyName::ColorR) c.r = v;
        else if (n == PropertyName::ColorG) c.g = v;
        else c.b = v;
        SetColor(c, false);
        return true;
    }

    // -- references to other objects: resolved by path; unresolved paths stay as plain strings until Link()
    {
        UIBaseObject **target = nullptr;
        UITypeID type = TUIObject;
        if (n == PropertyName::Cursor)
        {
            target = &mCursor;
            type = TUICursor;
        }
        else if (n == PropertyName::DragBadCursor)
        {
            target = &mDragBadCursor;
            type = TUICursor;
        }
        else if (n == PropertyName::DragGoodCursor)
        {
            target = &mDragGoodCursor;
            type = TUICursor;
        }
        else if (n == PropertyName::CursorSet)
        {
            target = &mCursorSet;
            type = TUICursorSet;
        }
        else if (n == PropertyName::TooltipStyle)
        {
            target = &mTooltipStyle;
            type = TUITooltipStyle;
        }
        else if (n == PropertyName::PopupStyle)
        {
            target = &mPopupStyle;
            type = TUIPopupMenuStyle;
        }
        else if (n == PropertyName::CustomDragWidget)
        {
            target = &mCustomDragWidget;
            type = TUIWidget;
        }
        if (target)
        {
            UIBaseObject *obj = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), type);
            if (obj != nullptr || value.empty())
            {
                setReference(*target, obj);
                RemoveProperty(name);
                return true;
            }
            return UIBaseObject::SetProperty(name, value);
        }
    }

    // -- booleans stored in the attribute word
    {
        struct BoolProp { const UILowerString *name; unsigned bit; };
        static const BoolProp attrs[] = {
            { &PropertyName::DropToParent, BF_DropToParent }, { &PropertyName::ContextToParent, BF_ContextToParent },
            { &PropertyName::TextOpacityRelativeApply, BF_TextOpacityRelativeApply }, { &PropertyName::AbsorbsTab, BF_AbsorbsTab },
            { &PropertyName::BackgroundScrolls, BF_BackgroundScrolls }
        };
        for (size_t i = 0; i < sizeof(attrs) / sizeof(attrs[0]); ++i)
        {
            if (n == *attrs[i].name)
            {
                bool b = false;
                if (!UIUtils::ParseBoolean(value, b))
                    return false;
                SetAttribute(static_cast<AttributeBitFlags>(attrs[i].bit), b);
                return true;
            }
        }
        bool b = false;
        #define UI_BOOL_SETTER(propName, call) \
            if (n == PropertyName::propName) { if (!UIUtils::ParseBoolean(value, b)) return false; call; return true; }
        UI_BOOL_SETTER(Dragable, SetDragable(b))
        UI_BOOL_SETTER(ContextCapable, SetContextCapable(b, true))
        UI_BOOL_SETTER(ContextCapableAlternate, SetContextCapable(b, false))
        UI_BOOL_SETTER(Activated, SetActivated(b))
        UI_BOOL_SETTER(Enabled, SetEnabled(b))
        UI_BOOL_SETTER(GetsInput, SetGetsInput(b))
        UI_BOOL_SETTER(UserMovable, SetUserMovable(b))
        UI_BOOL_SETTER(UserDragScrollable, SetUserDragScrollable(b))
        UI_BOOL_SETTER(AbsorbsInput, SetAbsorbsInput(b))
        UI_BOOL_SETTER(UserResizable, SetUserResizable(b))
        UI_BOOL_SETTER(Visible, SetVisible(b))
        UI_BOOL_SETTER(Selectable, SetSelectable(b))
        UI_BOOL_SETTER(TabRoot, SetTabRoot(b))
        UI_BOOL_SETTER(Focus, SetFocus())
        #undef UI_BOOL_SETTER
        if (n == PropertyName::TooltipDelay)
        {
            bool delay = true;
            if (!UIUtils::ParseBoolean(value, delay))
                return false;
            mTooltipDelay = delay;
            return true;
        }
    }

    // -- points / sizes
    if (n == PropertyName::Location)
        return UIUtils::ParsePoint(value, mLocation);   // stored directly (no SetLocation)
    if (n == PropertyName::LocationX || n == PropertyName::LocationY)
    {
        UIPoint p = mLocation;
        const int v = UIUtils::CrtAtoi(UIUnicode::wideToNarrow(value).c_str());
        if (n == PropertyName::LocationX)
            p.x = v;
        else
            p.y = v;
        SetLocation(p, false);
        return true;
    }
    if (n == PropertyName::Size)
    {
        UISize s(0, 0);
        if (!UIUtils::ParsePoint(value, s))
            return false;
        SetSize(s);
        return true;
    }
    if (n == PropertyName::SizeX || n == PropertyName::SizeY)
    {
        UISize s = mSize;
        const int v = UIUtils::CrtAtoi(UIUnicode::wideToNarrow(value).c_str());
        if (n == PropertyName::SizeX)
            s.x = v;
        else
            s.y = v;
        SetSize(s);
        return true;
    }
    if (n == PropertyName::SizeIncrement || n == PropertyName::MinimumScrollExtent || n == PropertyName::MinimumSize ||
        n == PropertyName::MaximumSize || n == PropertyName::ScrollExtent)
    {
        UISize s(0, 0);
        if (!UIUtils::ParsePoint(value, s))
            return false;
        if (n == PropertyName::SizeIncrement) SetSizeIncrement(s);
        else if (n == PropertyName::MinimumScrollExtent) SetMinimumScrollExtent(s);
        else if (n == PropertyName::MinimumSize) SetMinimumSize(s);
        else if (n == PropertyName::MaximumSize) SetMaximumSize(s);
        else SetScrollExtent(s);
        return true;
    }
    if (n == PropertyName::MinimumSizeX || n == PropertyName::MinimumSizeY || n == PropertyName::MaximumSizeX || n == PropertyName::MaximumSizeY)
    {
        const bool minimum = (n == PropertyName::MinimumSizeX || n == PropertyName::MinimumSizeY);
        const bool isX = (n == PropertyName::MinimumSizeX || n == PropertyName::MaximumSizeX);
        UISize s = minimum ? mMinimumSize : mMaximumSize;
        const int v = UIUtils::CrtAtoi(UIUnicode::wideToNarrow(value).c_str());
        if (isX)
            s.x = v;
        else
            s.y = v;
        if (minimum)
            SetMinimumSize(s);
        else
            SetMaximumSize(s);
        return true;
    }
    if (n == PropertyName::ScrollLocation)
        return UIUtils::ParsePoint(value, mScrollLocation);
    if (n == PropertyName::ScrollSizePage)
        return UIUtils::ParsePoint(value, mScrollSizePage);
    if (n == PropertyName::ScrollSizeLine)
        return UIUtils::ParsePoint(value, mScrollSizeLine);

    // -- floats
    if (n == PropertyName::Opacity) return UIUtils::ParseFloat(value, mOpacity);
    if (n == PropertyName::OpacityRelativeMin) return UIUtils::ParseFloat(value, mOpacityRelativeMin);
    if (n == PropertyName::TextOpacityRelativeMin) return UIUtils::ParseFloat(value, mTextOpacityRelativeMin);
    if (n == PropertyName::Rotation) return UIUtils::ParseFloat(value, mRotation);

    // -- tooltips
    if (n == PropertyName::Tooltip)
    {
        SetTooltip(value);
        return true;
    }
    if (n == PropertyName::LocalTooltip)
    {
        SetLocalTooltip(value);
        return true;
    }

    // -- packing
    if (n == PropertyName::PackSize || n == PropertyName::PackLocation)
    {
        // the original updates the pack info and then ALSO stores the text in the base property map (falls through to UIBaseObject::SetProperty)
        setPackProperty(n == PropertyName::PackLocation, value);
        return UIBaseObject::SetProperty(name, value);
    }

    // -- background
    if (n == PropertyName::BackgroundColor)
    {
        UIColor c;
        if (!UIUtils::ParseColor(value, c))
            return false;
        c.a = mBackgroundColor.a;
        SetBackgroundColor(c);
        return true;
    }
    if (n == PropertyName::BackgroundColorA || n == PropertyName::BackgroundColorR || n == PropertyName::BackgroundColorG ||
        n == PropertyName::BackgroundColorB)
    {
        UIColor c = mBackgroundColor;
        const unsigned char v = lowByte(UIUtils::CrtAtoi(UIUnicode::wideToNarrow(value).c_str()));
        if (n == PropertyName::BackgroundColorA) c.a = v;   // SetBackgroundColor keeps the old alpha, so this has no effect (as in the original)
        else if (n == PropertyName::BackgroundColorR) c.r = v;
        else if (n == PropertyName::BackgroundColorG) c.g = v;
        else c.b = v;
        SetBackgroundColor(c);
        return true;
    }
    if (n == PropertyName::BackgroundTint)
    {
        UIColor c;
        if (!UIUtils::ParseColor(value, c))
            return false;
        SetBackgroundTint(c);
        return true;
    }
    if (n == PropertyName::BackgroundTintA || n == PropertyName::BackgroundTintR || n == PropertyName::BackgroundTintG ||
        n == PropertyName::BackgroundTintB)
    {
        UIColor c = mBackgroundTint;
        const unsigned char v = lowByte(UIUtils::CrtAtoi(UIUnicode::wideToNarrow(value).c_str()));
        if (n == PropertyName::BackgroundTintA) c.a = v;
        else if (n == PropertyName::BackgroundTintR) c.r = v;
        else if (n == PropertyName::BackgroundTintG) c.g = v;
        else c.b = v;
        SetBackgroundTint(c);
        return true;
    }
    if (n == PropertyName::BackgroundOpacity)
    {
        float f = 0.0f;
        if (!UIUtils::ParseFloat(value, f))
            return false;
        SetBackgroundOpacity(f);
        return true;
    }

    // -- methods
    if (n == MethodName::EffectorExecute || n == MethodName::EffectorCancel)
    {
        // the method properties of the .ui files: the value is the path of an effector object (typed lookup)
        UIBaseObject *const effector = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIEffector);
        if (!effector)
            return false;
        if (n == MethodName::EffectorExecute)
            ExecuteEffector(*static_cast<UIEffector *>(effector));
        else
            CancelEffector(*static_cast<UIEffector *>(effector));
        return true;
    }
    if (n == MethodName::RunScript)
    {
        SendCallback(&UIEventCallback::OnRunScript, PropertyName::OnRunScript);
        return true;
    }

    // UIWidgetRectangleStyles properties: the RStyle* names resolve to UIRectangleStyle objects; an empty value clears the style
    if (mRectangleStyles && mRectangleStyles->SetProperty(*this, name, value))
        return true;
    // a palette property (Pal*) sets its target colour from the active palette; the result is IGNORED and the property is stored like any
    // other (UIBaseObject::SetProperty), so UIPalette::ApplyToUI finds it again when the palette changes.  A widget whose palette
    // properties are set while a palette is active (every page duplicated at run time: workspace windows, server windows, the HUD) would otherwise keep that palette.
    UIPalette::TrySetProperty(*this, name, value);
    return UIBaseObject::SetProperty(name, value);
}

namespace
{
    bool formatBool(UIString &out, bool b) { return UIUtils::FormatBoolean(out, b); }
}

bool UIWidget::GetProperty(const UILowerString &name, UIString &value) const
{
    const UILowerString &n = name;
    const unsigned bits = mAttributeBits;

    if (n == PropertyName::Color) return UIUtils::FormatColor(value, mColor);
    if (n == PropertyName::ColorR) return UIUtils::FormatLong(value, mColor.r);
    if (n == PropertyName::ColorG) return UIUtils::FormatLong(value, mColor.g);
    if (n == PropertyName::ColorB) return UIUtils::FormatLong(value, mColor.b);

    // resolved references: the value is the path of the referenced object
    {
        const UIBaseObject *ref = nullptr;
        bool isRef = true;
        if (n == PropertyName::Cursor) ref = mCursor;
        else if (n == PropertyName::CursorSet) ref = mCursorSet;
        else if (n == PropertyName::DragBadCursor) ref = mDragBadCursor;
        else if (n == PropertyName::DragGoodCursor) ref = mDragGoodCursor;
        else if (n == PropertyName::TooltipStyle) ref = mTooltipStyle;
        else if (n == PropertyName::PopupStyle) ref = mPopupStyle;
        else if (n == PropertyName::CustomDragWidget) ref = mCustomDragWidget;
        else isRef = false;
        if (isRef)
        {
            if (ref)
            {
                GetPathTo(value, ref);
                return true;
            }
            return UIBaseObject::GetProperty(name, value);
        }
    }

    if (n == PropertyName::Dragable) return formatBool(value, (bits & BF_Dragable) != 0);
    if (n == PropertyName::DropToParent) return formatBool(value, (bits & BF_DropToParent) != 0);
    if (n == PropertyName::ContextToParent) return formatBool(value, (bits & BF_ContextToParent) != 0);
    if (n == PropertyName::ContextCapable) return formatBool(value, (bits & BF_ContextCapable) != 0);
    if (n == PropertyName::ContextCapableAlternate) return formatBool(value, (bits & BF_ContextCapableAlternate) != 0);
    if (n == PropertyName::Activated) return formatBool(value, (bits & BF_Activated) != 0);
    if (n == PropertyName::Enabled) return formatBool(value, (bits & BF_Enabled) != 0);
    if (n == PropertyName::GetsInput) return formatBool(value, (bits & BF_GetsInput) != 0);
    if (n == PropertyName::UserMovable) return formatBool(value, (bits & BF_UserMovable) != 0);
    if (n == PropertyName::UserDragScrollable) return formatBool(value, (bits & BF_UserDragScrollable) != 0);
    if (n == PropertyName::AbsorbsInput) return formatBool(value, (bits & BF_AbsorbsInput) != 0);
    if (n == PropertyName::UserResizable) return formatBool(value, (bits & BF_UserResizable) != 0);
    if (n == PropertyName::TextOpacityRelativeApply) return formatBool(value, (bits & BF_TextOpacityRelativeApply) != 0);
    if (n == PropertyName::Visible) return formatBool(value, (bits & BF_Visible) != 0);
    if (n == PropertyName::AbsorbsTab) return formatBool(value, (bits & BF_AbsorbsTab) != 0);
    if (n == PropertyName::Selectable) return formatBool(value, (bits & BF_Selectable) != 0);
    if (n == PropertyName::TabRoot) return formatBool(value, (bits & BF_TabRoot) != 0);
    if (n == PropertyName::BackgroundScrolls) return formatBool(value, (bits & BF_BackgroundScrolls) != 0);
    if (n == PropertyName::TooltipDelay) return formatBool(value, mTooltipDelay);

    if (n == PropertyName::Location) return UIUtils::FormatPoint(value, mLocation);
    if (n == PropertyName::LocationX) return UIUtils::FormatLong(value, mLocation.x);
    if (n == PropertyName::LocationY) return UIUtils::FormatLong(value, mLocation.y);
    if (n == PropertyName::Opacity) return UIUtils::FormatFloat(value, mOpacity);
    if (n == PropertyName::OpacityRelativeMin) return UIUtils::FormatFloat(value, mOpacityRelativeMin);
    if (n == PropertyName::TextOpacityRelativeMin) return UIUtils::FormatFloat(value, mTextOpacityRelativeMin);
    if (n == PropertyName::Rotation)
    {
        if (mRotation != 0.0f)
            return UIUtils::FormatFloat(value, mRotation);
        value.clear();   // a zero rotation reads back as an empty string (erases the output)
        return true;
    }
    if (n == PropertyName::Size) return UIUtils::FormatPoint(value, mSize);
    if (n == PropertyName::SizeX) return UIUtils::FormatLong(value, mSize.x);
    if (n == PropertyName::SizeY) return UIUtils::FormatLong(value, mSize.y);
    if (n == PropertyName::SizeIncrement) return UIUtils::FormatPoint(value, mSizeIncrement);
    if (n == PropertyName::MinimumScrollExtent) return UIUtils::FormatPoint(value, mMinimumScrollExtent);
    if (n == PropertyName::MinimumSize) return UIUtils::FormatPoint(value, mMinimumSize);
    if (n == PropertyName::MinimumSizeX) return UIUtils::FormatLong(value, mMinimumSize.x);
    if (n == PropertyName::MinimumSizeY) return UIUtils::FormatLong(value, mMinimumSize.y);
    if (n == PropertyName::MaximumSize) return UIUtils::FormatPoint(value, mMaximumSize);
    if (n == PropertyName::MaximumSizeX) return UIUtils::FormatLong(value, mMaximumSize.x);
    if (n == PropertyName::MaximumSizeY) return UIUtils::FormatLong(value, mMaximumSize.y);
    if (n == PropertyName::ScrollExtent)
    {
        UISize e(0, 0);
        GetScrollExtent(e);
        return UIUtils::FormatPoint(value, e);
    }
    if (n == PropertyName::ScrollLocation) return UIUtils::FormatPoint(value, mScrollLocation);
    if (n == PropertyName::Tooltip)
    {
        value = mTooltip;
        return true;
    }
    if (n == PropertyName::LocalTooltip)
    {
        value = mLocalTooltip;
        return true;
    }
    if (n == PropertyName::BackgroundColor) return UIUtils::FormatColor(value, mBackgroundColor);
    if (n == PropertyName::BackgroundColorA) return UIUtils::FormatLong(value, mBackgroundColor.a);
    if (n == PropertyName::BackgroundColorR) return UIUtils::FormatLong(value, mBackgroundColor.r);
    if (n == PropertyName::BackgroundColorG) return UIUtils::FormatLong(value, mBackgroundColor.g);
    if (n == PropertyName::BackgroundColorB) return UIUtils::FormatLong(value, mBackgroundColor.b);
    if (n == PropertyName::BackgroundTint) return UIUtils::FormatColor(value, mBackgroundTint);
    if (n == PropertyName::BackgroundTintA) return UIUtils::FormatLong(value, mBackgroundTint.a);
    if (n == PropertyName::BackgroundTintR) return UIUtils::FormatLong(value, mBackgroundTint.r);
    if (n == PropertyName::BackgroundTintG) return UIUtils::FormatLong(value, mBackgroundTint.g);
    if (n == PropertyName::BackgroundTintB) return UIUtils::FormatLong(value, mBackgroundTint.b);
    if (n == PropertyName::BackgroundOpacity)
        return UIUtils::FormatFloat(value, static_cast<float>(mBackgroundColor.a) * 0.003921568859368563f);
    if (n == PropertyName::ScrollSizePage) return UIUtils::FormatPoint(value, mScrollSizePage);
    if (n == PropertyName::ScrollSizeLine) return UIUtils::FormatPoint(value, mScrollSizeLine);

    if (mRectangleStyles && mRectangleStyles->GetProperty(*this, name, value))
        return true;
    return UIBaseObject::GetProperty(name, value);
}

void UIWidget::CopyPropertiesFrom(const UIBaseObject &rhs)
{
    UIBaseObject::CopyPropertiesFrom(rhs);   // name + every property name (forCopy) via GetProperty/SetProperty
    if (!rhs.IsA(TUIWidget))
        return;
    const UIWidget &w = static_cast<const UIWidget &>(rhs);
    SetColor(w.mColor, false);
    SetDragable((w.mAttributeBits & BF_Dragable) != 0);
    SetUserDragScrollable((w.mAttributeBits & BF_UserDragScrollable) != 0);
    SetDropToParent((w.mAttributeBits & BF_DropToParent) != 0);
    SetAttribute(BF_ContextToParent, (w.mAttributeBits & BF_ContextToParent) != 0);
    SetContextCapable((w.mAttributeBits & BF_ContextCapable) != 0, true);
    SetContextCapable((w.mAttributeBits & BF_ContextCapableAlternate) != 0, false);
    SetActivated((w.mAttributeBits & BF_Activated) != 0);
    SetEnabled((w.mAttributeBits & BF_Enabled) != 0);
    SetGetsInput((w.mAttributeBits & BF_GetsInput) != 0);
    SetUserMovable((w.mAttributeBits & BF_UserMovable) != 0);
    SetAbsorbsInput((w.mAttributeBits & BF_AbsorbsInput) != 0);
    SetUserResizable((w.mAttributeBits & BF_UserResizable) != 0);
    SetLocation(w.mLocation, false);
    mOpacity = w.mOpacity;
    mOpacityRelativeMin = w.mOpacityRelativeMin;
    SetAttribute(BF_TextOpacityRelativeApply, (w.mAttributeBits & BF_TextOpacityRelativeApply) != 0);
    mTextOpacityRelativeMin = w.mTextOpacityRelativeMin;
    mRotation = w.mRotation;
    SetSize(w.mSize);
    SetSizeIncrement(w.mSizeIncrement);
    SetMinimumScrollExtent(w.mMinimumScrollExtent);
    SetMinimumSize(w.mMinimumSize);
    SetMaximumSize(w.mMaximumSize);
    UISize extent(0, 0);
    w.GetScrollExtent(extent);
    SetScrollExtent(extent);
    SetScrollLocation(w.mScrollLocation);
    SetTooltip(w.mTooltip);
    SetVisible((w.mAttributeBits & BF_Visible) != 0);
    SetAttribute(BF_AbsorbsTab, (w.mAttributeBits & BF_AbsorbsTab) != 0);
    SetSelectable((w.mAttributeBits & BF_Selectable) != 0);
    SetTabRoot((w.mAttributeBits & BF_TabRoot) != 0);
    SetBackgroundColor(w.mBackgroundColor);
    SetBackgroundTint(w.mBackgroundTint);
    SetAttribute(BF_BackgroundScrolls, (w.mAttributeBits & BF_BackgroundScrolls) != 0);
    SetBackgroundOpacity(static_cast<float>(w.mBackgroundColor.a) * 0.003921568859368563f);
    mScrollSizePage = w.mScrollSizePage;
    mScrollSizeLine = w.mScrollSizeLine;
    UIPalette::CopyPropertiesFrom(TUIWidget, *this, w);   // every palette property registered for Widget (an unset one reads as empty)
    if (mPackSizes[0] && w.mPackSizes[0]) *mPackSizes[0] = *w.mPackSizes[0];
    if (mPackSizes[1] && w.mPackSizes[1]) *mPackSizes[1] = *w.mPackSizes[1];
    if (mPackLocations[0] && w.mPackLocations[0]) *mPackLocations[0] = *w.mPackLocations[0];
    if (mPackLocations[1] && w.mPackLocations[1]) *mPackLocations[1] = *w.mPackLocations[1];
}

// ----------------------------------------------------------------------------------------------------------- message hooks

bool UIWidget::WantsMessage(const UIMessage &) const
{
    return (mAttributeBits & 3u) != 0 && (mAttributeBits & BF_GetsInput) != 0;
}

bool UIWidget::ProcessMessage(const UIMessage &msg)
{
    if (!HasAttribute(BF_UserModifying))
        mCurrentUserModificationType = UMT_NONE;
    if (!SendUIMessageCallback(msg))                                  // a listener that returns false consumes the message
        return true;

    switch (msg.Type)
    {
    case UIMessage::LeftMouseUp:
    case UIMessage::MiddleMouseUp:
    case UIMessage::RightMouseUp:
        if (HitTest(msg.MouseCoords))
            break;
        SetUnderMouse(false);                                         // falls into the MouseExit case in the original
        break;
    case UIMessage::MouseExit:
        SetUnderMouse(false);
        break;
    case UIMessage::MouseEnter:
        SetUnderMouse(true);
        break;
    case UIMessage::MouseWheel:
    {
        UISize extent(0, 0), pageSize(0, 0), lineSize(0, 0);
        GetScrollExtent(extent);
        const UIPoint location = mScrollLocation;
        GetScrollSizes(pageSize, lineSize);
        const long delta = -static_cast<long>(msg.Data);
        if (mSize.y != extent.y)
        {
            long y = location.y + delta * lineSize.y;
            if (extent.y - pageSize.y <= y)
                y = extent.y - pageSize.y;
            if (y < 1)
                y = 0;
            if (location.y != y)
                ScrollToPoint(UIPoint(location.x, y));
            return true;
        }
        if (mSize.x != extent.x)
        {
            long x = location.x + delta * lineSize.x;
            if (extent.x - pageSize.x <= x)
                x = extent.x - pageSize.x;
            if (x < 1)
                x = 0;
            if (location.x != x)
                ScrollToPoint(UIPoint(x, location.y));
            return true;
        }
        break;
    }
    case UIMessage::DragEnd:
        SendCallback(&UIEventCallback::OnDrop, msg.DragObject, UILowerString::null);
        break;
    default:
        break;
    }
    if (HasAttribute(BF_UserModifying))
        return ProcessUserMessage(msg);
    return false;
}

bool UIWidget::ProcessUserMessage(const UIMessage &msg)
{
    if (msg.Type == UIMessage::MouseMove)
        return ProcessUserMouseMove(msg);
    if (msg.Type == UIMessage::LeftMouseUp || msg.Type == UIMessage::MouseExit)
    {
        SetAttribute(BF_UserModifying, false);
        mCurrentUserModificationType = UMT_NONE;
    }
    if (msg.Type == UIMessage::LeftMouseDown && (mAttributeBits & (BF_UserMovable | BF_UserResizable | BF_UserDragScrollable)) != 0)
    {
        mCurrentUserModificationType = GetUserModificationType(msg.MouseCoords);
        if (mCurrentUserModificationType != UMT_NONE)
        {
            SetAttribute(BF_UserModifying, true);
            mUserModificationStartPoint = msg.MouseCoords;
            mUserModificationStartWidgetRect = UIRect(mLocation.x, mLocation.y, mSize.x + mLocation.x, mSize.y + mLocation.y);
            if (mCurrentUserModificationType == UMT_DRAGSCROLL)
            {
                mUserModificationStartWidgetRect.left = mScrollLocation.x;
                mUserModificationStartWidgetRect.top = mScrollLocation.y;
            }
            return true;
        }
    }
    return false;
}

// Returns which edge / corner the point grabs (resize), the whole widget (move), the scroll content (drag scroll), or nothing.
int UIWidget::GetUserModificationType(const UIPoint &pt) const
{
    UIWidget *const hit = GetWidgetFromPoint(pt, true);
    if (hit)
    {
        for (const UIWidget *w = hit; w && w != this; w = w->GetParentWidget())
            if (w->IsSelectable())                                    // 0x80000
                return UMT_NONE;
        if (hit != this)
        {
            if ((hit->mAttributeBits & (BF_UserMovable | BF_UserResizable | BF_UserDragScrollable)) != 0)
                return UMT_NONE;
            if (!hit->IsA(TUIPage))
                return UMT_NONE;
            if (hit->FindFirstDragableWidget())
                return UMT_NONE;
        }
        if (hit->FindFirstContextCapableWidget(false))
            return UMT_NONE;
    }

    int type = UMT_MOVE;
    UISize extent(0, 0);
    GetScrollExtent(extent);
    if (IsUserResizable())
    {
        const long margin = 8;                                        // RESIZE_MARGIN
        const bool canResizeX = mMinimumSize.x != mSize.x || mMaximumSize.x != mSize.x;
        const bool canResizeY = mMinimumSize.y != mSize.y || mMaximumSize.y != mSize.y;
        if (pt.x < margin && canResizeX)
        {
            if (pt.y < margin)
                type = UMT_NW;
            else
                type = pt.y <= mSize.y - margin ? UMT_W : UMT_SW;
        }
        else if (pt.x < mSize.x - margin || !canResizeX)
        {
            if (pt.y < margin && canResizeY)
                type = UMT_N;
            else if (mSize.y - margin <= pt.y && canResizeY)
                type = UMT_S;
        }
        else if (pt.y < margin)
            type = UMT_NE;
        else
            type = mSize.y - margin < pt.y ? UMT_SE : UMT_E;
    }
    if ((extent.x != mSize.x || extent.y != mSize.y) && IsUserDragScrollable())
        return UMT_DRAGSCROLL;
    if (IsUserMovable() || type != UMT_MOVE)
        return type;
    return UMT_NONE;
}

namespace
{
    // the clamp of a dragged edge to the parent: min(limit, value) then max(0, ...)
    long clampEdge(long value, long limit)
    {
        if (limit <= value)
            value = limit;
        return value < 1 ? 0 : value;
    }
}

bool UIWidget::ProcessUserMouseMove(const UIMessage &msg)
{
    if (!HasAttribute(BF_UserModifying))
    {
        if ((mAttributeBits & (BF_UserMovable | BF_UserResizable | BF_UserDragScrollable)) == 0)
            mCurrentUserModificationType = UMT_NONE;
        else
            mCurrentUserModificationType = GetUserModificationType(msg.MouseCoords);
        return mCurrentUserModificationType != UMT_NONE;
    }
    if (mCurrentUserModificationType == UMT_NONE)
    {
        SetAttribute(BF_UserModifying, false);
        return false;
    }
    if (mCurrentUserModificationType == UMT_DRAGSCROLL)
    {
        ScrollToPoint(UIPoint(mUserModificationStartWidgetRect.left + (mUserModificationStartPoint.x - msg.MouseCoords.x),
                              mUserModificationStartWidgetRect.top + (mUserModificationStartPoint.y - msg.MouseCoords.y)));
        return true;
    }

    long parentWidth = 0, parentHeight = 0;
    if (const UIWidget *const parent = dynamic_cast<const UIWidget *>(GetParent()))
    {
        parentWidth = parent->mSize.x;
        parentHeight = parent->mSize.y;
    }
    const long dy = (msg.MouseCoords.y - mUserModificationStartPoint.y) + (mLocation.y - mUserModificationStartWidgetRect.top);
    const long dx = (msg.MouseCoords.x - mUserModificationStartPoint.x) + (mLocation.x - mUserModificationStartWidgetRect.left);
    long dxq = dx;
    if (mSizeIncrement.x != 0)
        dxq = dx - dx % mSizeIncrement.x;
    long dyq = dy;
    if (mSizeIncrement.y != 0)
        dyq = dy - dy % mSizeIncrement.y;

    long left = mUserModificationStartWidgetRect.left, top = mUserModificationStartWidgetRect.top;
    long right = mUserModificationStartWidgetRect.right, bottom = mUserModificationStartWidgetRect.bottom;
    switch (mCurrentUserModificationType)
    {
    case UMT_N:
        top = clampEdge(dyq + top, parentHeight);
        break;
    case UMT_NE:
        right = clampEdge(dxq + right, parentWidth);
        top = clampEdge(dyq + top, parentHeight);
        break;
    case UMT_E:
        right = clampEdge(dxq + right, parentWidth);
        break;
    case UMT_SE:
        right = clampEdge(dxq + right, parentWidth);
        bottom = clampEdge(dyq + bottom, parentHeight);
        break;
    case UMT_S:
        bottom = clampEdge(dyq + bottom, parentHeight);
        break;
    case UMT_SW:
        left = clampEdge(dxq + left, parentWidth);
        bottom = clampEdge(dyq + bottom, parentHeight);
        break;
    case UMT_W:
        left = clampEdge(dxq + left, parentWidth);
        break;
    case UMT_NW:
        left = clampEdge(dxq + left, parentWidth);
        top = clampEdge(dyq + top, parentHeight);
        break;
    case UMT_MOVE:
        left += dx;
        right += dx;
        top += dy;
        bottom += dy;
        if (top < 0)
        {
            bottom -= top;
            top = 0;
        }
        else if (parentHeight < bottom)
        {
            top += parentHeight - bottom;
            bottom = parentHeight;
        }
        if (left < 0)
        {
            right -= left;
            left = 0;
        }
        else if (parentWidth < right)
        {
            left += parentWidth - right;
            right = parentWidth;
        }
        break;
    default:
        break;
    }

    if (left != mLocation.x || top != mLocation.y || right != mSize.x + mLocation.x || bottom != mSize.y + mLocation.y)
    {
        const int t = mCurrentUserModificationType;
        if (right - left < mMinimumSize.x && (t == UMT_W || t == UMT_NW || t == UMT_SW))
            left = right - mMinimumSize.x;
        if (bottom - top < mMinimumSize.y && (t == UMT_N || t == UMT_NW || t == UMT_NE))
            top = bottom - mMinimumSize.y;
        if (mMaximumSize.x < right - left && (t == UMT_E || t == UMT_NE || t == UMT_SE))
            right = mMaximumSize.x + left;
        if (mMaximumSize.y < bottom - top && (t == UMT_S || t == UMT_SW || t == UMT_SE))
            bottom = mMaximumSize.y + top;
        UIRect rect(left, top, right, bottom);
        if (mCallbacks)
        {
            const std::vector<UIEventCallback *> copy(*mCallbacks);
            for (size_t i = 0; i < copy.size(); ++i)
                copy[i]->OnWidgetRectChanging(this, rect);
        }
        SetRect(rect);
        SendCallback(&UIEventCallback::OnWidgetRectChanged, UILowerString::null);
    }
    return true;
}

void UIWidget::OnSizeChanged(const UISize &, const UISize &) {}
void UIWidget::OnLocationChanged(const UIPoint &, const UIPoint &) {}

UICursor *UIWidget::GetMouseCursor() const
{
    if (mCurrentUserModificationType == 10)
        return (mCursor && mCursor->IsA(TUICursor)) ? static_cast<UICursor *>(mCursor) : nullptr;
    return GetCursorFromSet(mCurrentUserModificationType);
}

UICursor *UIWidget::GetCursorFromSet(int index) const
{
    if (index < 0 || 9 < index)
        return nullptr;
    if (mCursorSet && mCursorSet->IsA(TUICursorSet))
        if (UICursor *const cursor = static_cast<UICursorSet *>(mCursorSet)->GetCursor(index))
            return cursor;
    const UIBaseObject *const parent = GetParent();
    if (parent && parent->IsA(TUIWidget))
        return static_cast<const UIWidget *>(parent)->GetCursorFromSet(index);
    return nullptr;
}
