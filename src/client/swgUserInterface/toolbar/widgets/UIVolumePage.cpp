// UIVolumePage.cpp -- see UIVolumePage.h.
#include "UIVolumePage.h"
#include "UICanvas.h"
#include "UIClock.h"

#include "UIManager.h"
#include "UIMessage.h"
#include "UIRectangleStyle.h"
#include "UIUtils.h"
#include "UILoaderSetup.h"

#include <algorithm>
#include <cmath>
#include <cstring>

const char *const UIVolumePage::TypeName = "VolumePage";

const UILowerString UIVolumePage::PropertyName::CellSize("CellSize");
const UILowerString UIVolumePage::PropertyName::CellPadding("CellPadding");
const UILowerString UIVolumePage::PropertyName::CellMax("CellMax");
const UILowerString UIVolumePage::PropertyName::CellCount("CellCount");
const UILowerString UIVolumePage::PropertyName::CellCountFixed("CellCountFixed");
const UILowerString UIVolumePage::PropertyName::CellForceDragable("CellForceDragable");
const UILowerString UIVolumePage::PropertyName::CellDragAccepts("CellDragAccepts");
const UILowerString UIVolumePage::PropertyName::CellSelectable("CellSelectable");
const UILowerString UIVolumePage::PropertyName::MultiSelection("MultiSelection");
const UILowerString UIVolumePage::PropertyName::CellAlignmentV("CellAlignmentV");
const UILowerString UIVolumePage::PropertyName::CellAlignmentH("CellAlignmentH");
const UILowerString UIVolumePage::PropertyName::CellSelectionOverlay("CellSelectionOverlay");
const UILowerString UIVolumePage::PropertyName::CellSelectionOverlayOpacity("CellSelectionOverlayOpacity");
const UILowerString UIVolumePage::PropertyName::DoNotOverrideMaximumSize("DoNotOverrideMaximumSize");

namespace
{
    int compareNoCase(const char *a, const char *b)
    {
        for (;; ++a, ++b)
        {
            const int ca = std::tolower(static_cast<unsigned char>(*a));
            const int cb = std::tolower(static_cast<unsigned char>(*b));
            if (ca != cb)
                return ca < cb ? -1 : 1;
            if (!ca)
                return 0;
        }
    }

    UIStandardLoader<UIVolumePage> s_loader;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
UIVolumePage::UIVolumePage()
: UIPage(),
  UIEventCallback(),
  mCellSize(32, 32),
  mCellPadding(2, 2),
  mCellCount(),
  mCellCountFixed(),
  mCellMax(16384),
  mWidgetCount(0),
  mPackingRecursionGuard(false),
  mCallbackForwardingRecursionGuard(false),
  mLastSelectedChild(nullptr),
  mMultiSelection(true),
  mDoMultiSelection(false),
  mCellForceDragable(false),
  mCellSelectable(true),
  mCellAlignmentVertical(VA_Top),
  mCellAlignmentHorizontal(HA_Center),
  mCellSelectionOverlay(nullptr),
  mCellSelectionOverlayOpacity(0.5f),
  mDoNotOverrideMaximumSize(false),
  mMouseDown(false)
{
    AddCallback(this);
}

UIVolumePage::~UIVolumePage()
{
    RemoveCallback(this);
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        if ((*i)->IsA(TUIWidget))
            static_cast<UIWidget *>(*i)->RemoveCallback(this);
}

void UIVolumePage::registerLoader()
{
    static bool registered = false;
    if (registered)
        return;
    registered = true;
    UILoaderSetup::registerExtension(TypeName, &s_loader);
}

bool UIVolumePage::IsA(const UITypeID type) const
{
    return type == TUIVolumePage || UIPage::IsA(type);
}

const char *UIVolumePage::GetTypeName() const
{
    return TypeName;
}

UIBaseObject *UIVolumePage::Clone() const
{
    return new UIVolumePage;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void UIVolumePage::GetLinkPropertyNames(UIPropertyNameVector &names) const
{
    names.push_back(PropertyName::CellSelectionOverlay);
    UIPage::GetLinkPropertyNames(names);
}

void UIVolumePage::GetPropertyNames(UIPropertyNameVector &names, bool forCopy) const
{
    if (!forCopy)
    {
        names.push_back(PropertyName::CellPadding);
        names.push_back(PropertyName::CellSize);
        names.push_back(PropertyName::CellMax);
        names.push_back(PropertyName::CellCount);
        names.push_back(PropertyName::CellCountFixed);
        names.push_back(PropertyName::CellForceDragable);
        names.push_back(PropertyName::CellSelectable);
        names.push_back(PropertyName::CellDragAccepts);
        names.push_back(PropertyName::MultiSelection);
        names.push_back(PropertyName::CellAlignmentV);
        names.push_back(PropertyName::CellAlignmentH);
        names.push_back(PropertyName::CellSelectionOverlay);
        names.push_back(PropertyName::CellSelectionOverlayOpacity);
        names.push_back(PropertyName::DoNotOverrideMaximumSize);
    }
    UIPage::GetPropertyNames(names, forCopy);
}

bool UIVolumePage::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::CellPadding)
    {
        UIPoint p;
        if (!UIUtils::ParsePoint(value, p))
            return false;
        SetCellPadding(p);
        return true;
    }
    if (name == PropertyName::CellSize)
    {
        UIPoint p;
        if (!UIUtils::ParsePoint(value, p))
            return false;
        SetCellSize(p);
        return true;
    }
    if (name == PropertyName::CellCountFixed)
    {
        UIPoint p;
        if (!UIUtils::ParsePoint(value, p))
            return false;
        SetCellCountFixed(p);
        return true;
    }
    if (name == PropertyName::CellMax)
    {
        long v = 0;
        if (!UIUtils::ParseLong(value, v))
            return false;
        mCellMax = v;
        return true;
    }
    if (name == PropertyName::CellForceDragable)
        return UIUtils::ParseBoolean(value, mCellForceDragable);
    if (name == PropertyName::CellSelectable)
        return UIUtils::ParseBoolean(value, mCellSelectable);
    if (name == PropertyName::MultiSelection)
    {
        bool b = false;
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetMultiSelection(b);
        return true;
    }
    if (name == PropertyName::CellAlignmentV)
    {
        VerticalAlignment va = VA_Top;
        UINarrowString narrow;
        for (size_t i = 0; i < value.size(); ++i)
            narrow.push_back(static_cast<char>(value[i]));
        if (!FindVerticalAlignment(narrow.c_str(), va))
            return false;
        if (va != mCellAlignmentVertical)
        {
            mCellAlignmentVertical = va;
            SetPackDirty(true);
        }
        return true;
    }
    if (name == PropertyName::CellAlignmentH)
    {
        HorizontalAlignment ha = HA_Left;
        UINarrowString narrow;
        for (size_t i = 0; i < value.size(); ++i)
            narrow.push_back(static_cast<char>(value[i]));
        if (!FindHorizontalAlignment(narrow.c_str(), ha))
            return false;
        if (ha != mCellAlignmentHorizontal)
        {
            mCellAlignmentHorizontal = ha;
            SetPackDirty(true);
        }
        return true;
    }
    if (name == PropertyName::CellCount)
    {
        long dummy = 0;
        (void)dummy;
        return UIUtils::ParsePoint(value, mCellCount);
    }
    if (name == PropertyName::CellSelectionOverlay)
    {
        UIRectangleStyle *const rs = static_cast<UIRectangleStyle *>(GetObjectFromPath(value, TUIRectangleStyle));
        if (rs || value.empty())
        {
            mCellSelectionOverlay = rs;
            return true;
        }
        return UIPage::SetProperty(name, value);
    }
    if (name == PropertyName::CellSelectionOverlayOpacity)
        return UIUtils::ParseFloat(value, mCellSelectionOverlayOpacity);
    if (name == PropertyName::DoNotOverrideMaximumSize)
        return UIUtils::ParseBoolean(value, mDoNotOverrideMaximumSize);
    return UIPage::SetProperty(name, value);
}

bool UIVolumePage::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::CellPadding)
        return UIUtils::FormatPoint(value, mCellPadding);
    if (name == PropertyName::CellSize)
        return UIUtils::FormatPoint(value, mCellSize);
    if (name == PropertyName::CellCountFixed)
        return UIUtils::FormatPoint(value, mCellCountFixed);
    if (name == PropertyName::CellMax)
        return UIUtils::FormatLong(value, mCellMax);
    if (name == PropertyName::MultiSelection)
        return UIUtils::FormatBoolean(value, mMultiSelection);
    if (name == PropertyName::CellCount)
        return UIUtils::FormatPoint(value, mCellCount);
    if (name == PropertyName::CellForceDragable)
        return UIUtils::FormatBoolean(value, mCellForceDragable);
    if (name == PropertyName::CellSelectable)
        return UIUtils::FormatBoolean(value, mCellSelectable);
    if (name == PropertyName::CellAlignmentV)
        return FormatVerticalAlignment(mCellAlignmentVertical, value);
    if (name == PropertyName::CellAlignmentH)
        return FormatHorizontalAlignment(mCellAlignmentHorizontal, value);
    if (name == PropertyName::CellSelectionOverlay)
    {
        if (mCellSelectionOverlay)
        {
            GetPathTo(value, mCellSelectionOverlay);
            return true;
        }
    }
    else if (name == PropertyName::CellSelectionOverlayOpacity)
        return UIUtils::FormatFloat(value, mCellSelectionOverlayOpacity);
    else if (name == PropertyName::DoNotOverrideMaximumSize)
        return UIUtils::FormatBoolean(value, mDoNotOverrideMaximumSize);
    return UIPage::GetProperty(name, value);
}

void UIVolumePage::CopyPropertiesFrom(const UIBaseObject &rhs)
{
    UIPage::CopyPropertiesFrom(rhs);
    if (rhs.IsA(TUIVolumePage))
    {
        const UIVolumePage &other = static_cast<const UIVolumePage &>(rhs);
        SetCellPadding(other.mCellPadding);
        SetCellSize(other.mCellSize);
        SetCellCountFixed(other.mCellCountFixed);
        mCellMax = other.mCellMax;
        mCellForceDragable = other.mCellForceDragable;
        mCellSelectable = other.mCellSelectable;
        SetMultiSelection(other.mMultiSelection);
        mCellAlignmentVertical = other.mCellAlignmentVertical;
        mCellAlignmentHorizontal = other.mCellAlignmentHorizontal;
        mCellCount = other.mCellCount;
        mCellSelectionOverlay = other.mCellSelectionOverlay;
        mCellSelectionOverlayOpacity = other.mCellSelectionOverlayOpacity;
        mDoNotOverrideMaximumSize = other.mDoNotOverrideMaximumSize;
    }
    SetPackDirty(true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// `count` of the visible widgets, fixed cell counts
// would pass the page width.  The cell count is maxWidth / paddedCellSize.x (no padding subtracted) and the scroll extent is the whole cell grid.
void UIVolumePage::Pack()
{
    if (mPackingRecursionGuard)                                                    // +0x154: the only early-out of the 2005 Pack
        return;

    mWidgetCount = 0;
    {
        const UIObjectList &children = GetChildrenRef();
        for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        {
            if (!(*i)->IsA(TUIWidget))
                continue;
            if (!static_cast<UIWidget *>(*i)->IsVisible())
                continue;
            ++mWidgetCount;
        }
    }

    if (mCellCountFixed.x)
        mCellSize.x = (GetSize().x - mCellPadding.x * (mCellCountFixed.x + 1)) / mCellCountFixed.x;
    if (mCellCountFixed.y)
        mCellSize.y = (GetSize().y - mCellPadding.y * (mCellCountFixed.y + 1)) / mCellCountFixed.y;

    UIPoint pt(mCellPadding);
    const UISize paddedCellSize(mCellSize + mCellPadding);
    if (paddedCellSize.x == 0 || paddedCellSize.y == 0)
        return;

    const UISize size(GetSize());
    UIScalar maxWidth = 0;
    if (mCellCountFixed.y)
        maxWidth = mCellPadding.x + ((mWidgetCount / mCellCountFixed.y) * paddedCellSize.x);
    else
        maxWidth = size.x;

    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        UIWidget *const widget = static_cast<UIWidget *>(*i);
        if (!widget->IsVisible())
            continue;

        widget->SetLocation(pt);
        if (mCellForceDragable)
            widget->SetDragable(true);

        UIString cellDragAccepts;
        if (GetProperty(PropertyName::CellDragAccepts, cellDragAccepts) && !cellDragAccepts.empty())
        {
            UIString oldDragAccepts;
            widget->GetProperty(UIWidget::PropertyName::DragAccepts, oldDragAccepts);
            if (oldDragAccepts.find(cellDragAccepts) == UIString::npos)
            {
                if (!oldDragAccepts.empty())
                    oldDragAccepts.append(1, static_cast<UIString::value_type>(','));
                widget->SetProperty(UIWidget::PropertyName::DragAccepts, oldDragAccepts + cellDragAccepts);
            }
        }

        // pt.x += paddedCellSize.x; wrap when pt.x + paddedCellSize.x > maxWidth (signed compare)
        pt.x += paddedCellSize.x;
        if (pt.x + paddedCellSize.x > maxWidth)
        {
            pt.x = mCellPadding.x;
            pt.y += mCellPadding.y + mCellSize.y;
        }
    }

    if (mWidgetCount)
    {
        mCellCount.x = std::max<UIScalar>(1, maxWidth / paddedCellSize.x);       // idiv by paddedCellSize.x, then max(.., 1)
        mCellCount.y = mWidgetCount / mCellCount.x;
        if (mWidgetCount % mCellCount.x)
            ++mCellCount.y;
    }
    else
        mCellCount.y = mCellCount.x = 0;

    // cellCount.x * paddedCellSize.x + padding.x, cellCount.y * paddedCellSize.y + padding.y
    const UISize scrollSize(mCellCount.x * paddedCellSize.x + mCellPadding.x, mCellCount.y * paddedCellSize.y + mCellPadding.y);

    mPackingRecursionGuard = true;
    SetMinimumScrollExtent(scrollSize);
    SetScrollExtent(scrollSize);
    mPackingRecursionGuard = false;

    if (mCellAlignmentVertical == VA_Bottom)
    {
        if (scrollSize.y < GetSize().y)
        {
            const UIScalar diffy = GetSize().y - scrollSize.y;
            for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
            {
                if (!(*i)->IsA(TUIWidget))
                    continue;
                UIWidget *const widget = static_cast<UIWidget *>(*i);
                const UIPoint loc(widget->GetLocation());
                widget->SetLocation(loc.x, loc.y + diffy);
            }
        }
    }
    SetPackDirty(false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool UIVolumePage::AddChild(UIBaseObject *child)
{
    if (mWidgetCount >= mCellMax)
        return false;
    const bool result = UIPage::AddChild(child);
    if (result && child->IsA(TUIWidget))
    {
        static_cast<UIWidget *>(child)->AddCallback(this);
        child->SetProperty(UIWidget::PropertyName::PackSize, UIString());
        child->SetProperty(UIWidget::PropertyName::PackLocation, UIString());
        SetPackDirty(true);
    }
    return result;
}

bool UIVolumePage::InsertChildBefore(UIBaseObject *child, const UIBaseObject *childToPrecede)
{
    if (mWidgetCount >= mCellMax)
        return false;
    const bool result = UIPage::InsertChildBefore(child, childToPrecede);
    if (result && child->IsA(TUIWidget))
    {
        static_cast<UIWidget *>(child)->AddCallback(this);
        child->SetProperty(UIWidget::PropertyName::PackSize, UIString());
        child->SetProperty(UIWidget::PropertyName::PackLocation, UIString());
        SetPackDirty(true);
    }
    return result;
}

bool UIVolumePage::InsertChildAfter(UIBaseObject *child, const UIBaseObject *childToSucceed)
{
    if (mWidgetCount >= mCellMax)
        return false;
    const bool result = UIPage::InsertChildAfter(child, childToSucceed);
    if (result && child->IsA(TUIWidget))
    {
        static_cast<UIWidget *>(child)->AddCallback(this);
        child->SetProperty(UIWidget::PropertyName::PackSize, UIString());
        child->SetProperty(UIWidget::PropertyName::PackLocation, UIString());
        SetPackDirty(true);
    }
    return result;
}

bool UIVolumePage::RemoveChild(UIBaseObject *child)
{
    bool selectionChanged = false;
    if (child->IsA(TUIWidget))
    {
        UIWidget *const widget = static_cast<UIWidget *>(child);
        widget->RemoveCallback(this);
        if (widget == mLastSelectedChild)
            mLastSelectedChild = nullptr;
        if (widget->IsActivated())
        {
            selectionChanged = true;
            widget->SetActivated(false);
        }
    }
    if (UIPage::RemoveChild(child))
    {
        SetPackDirty(true);
        if (selectionChanged)
            SendCallback(&UIEventCallback::OnVolumePageSelectionChanged, UILowerString::null);
        return true;
    }
    return false;
}

bool UIVolumePage::MoveChild(UIBaseObject *object, ChildMovementDirection direction)
{
    if (UIPage::MoveChild(object, direction))
    {
        SetPackDirty(true);
        return true;
    }
    return false;
}

void UIVolumePage::SetSize(const UISize &size)
{
    const UISize oldSize = GetSize();
    UIPage::SetSize(size);
    if (oldSize != GetSize())
        SetPackDirty(true);
}

void UIVolumePage::GetScrollSizes(UISize &pageSize, UISize &lineSize) const
{
    pageSize = GetSize();
    lineSize = mCellSize + mCellPadding;
}

void UIVolumePage::Clear()
{
    const bool wasEmpty = GetChildrenRef().empty();
    UIPage::Clear();
    if (!wasEmpty)
        SendCallback(&UIEventCallback::OnVolumePageSelectionChanged, UILowerString::null);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the children's messages and show / hide notifications are forwarded while the guard is down
bool UIVolumePage::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (!mCallbackForwardingRecursionGuard && context != this && context->GetParent() == this)
    {
        mCallbackForwardingRecursionGuard = true;
        const bool result = SendUIMessageCallback(msg, context);
        mCallbackForwardingRecursionGuard = false;
        if (!result && msg.Type != UIMessage::LeftMouseDown)
            return false;
        return true;
    }
    return true;
}

namespace
{
    // shows / hides every widget child and re-packs when one changed
    void changeVisibility(UIPage &parent, bool visible)
    {
        bool changed = false;
        UIBaseObject::UIObjectList list;
        parent.GetChildren(list);
        for (UIBaseObject::UIObjectList::iterator i = list.begin(); i != list.end(); ++i)
        {
            if (!(*i)->IsA(TUIWidget))
                continue;
            UIWidget *const w = static_cast<UIWidget *>(*i);
            if (w->IsVisible() != visible)
            {
                w->SetVisible(visible);
                changed = true;
            }
        }
        if (changed)
            parent.SetPackDirty(true);
    }
}

void UIVolumePage::OnShow(UIWidget *context)
{
    if (context == this)
        changeVisibility(*this, true);
}

void UIVolumePage::OnHide(UIWidget *context)
{
    if (context != this)
        return;
    changeVisibility(*this, false);
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        if ((*i)->IsA(TUIWidget))
            static_cast<UIWidget *>(*i)->SetActivated(false);
    mLastSelectedChild = nullptr;
    SendCallback(&UIEventCallback::OnVolumePageSelectionChanged, UILowerString::null);
}

void UIVolumePage::OnHoverIn(UIWidget *context)
{
    if (context != this && context->GetParent() == this && !mCallbackForwardingRecursionGuard)
    {
        mCallbackForwardingRecursionGuard = true;
        SendCallback(&UIEventCallback::OnHoverIn, context, UIWidget::PropertyName::OnHoverIn);
        mCallbackForwardingRecursionGuard = false;
    }
}

void UIVolumePage::OnHoverOut(UIWidget *context)
{
    if (context != this && context->GetParent() == this && !mCallbackForwardingRecursionGuard)
    {
        mCallbackForwardingRecursionGuard = true;
        SendCallback(&UIEventCallback::OnHoverOut, context, UIWidget::PropertyName::OnHoverOut);
        mCallbackForwardingRecursionGuard = false;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void UIVolumePage::SetCellCountFixed(const UISize &count)
{
    if (count != mCellCountFixed)
    {
        mCellCountFixed = count;
        SetPackDirty(true);
    }
}

void UIVolumePage::SetCellSize(const UISize &size)
{
    if (mCellSize != size)
    {
        mCellSize = size;
        SetPackDirty(true);
    }
}

void UIVolumePage::SetCellPadding(const UISize &padding)
{
    if (mCellPadding != padding)
    {
        mCellPadding = padding;
        SetPackDirty(true);
    }
}

void UIVolumePage::GetSelection(UIWidgetVector &selection) const
{
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        UIWidget *const widget = static_cast<UIWidget *>(*i);
        if (widget->IsActivated())
            selection.push_back(widget);
    }
}

void UIVolumePage::SetMultiSelection(bool b)
{
    mMultiSelection = b;
    if (!mMultiSelection)
    {
        const UIObjectList &children = GetChildrenRef();
        for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        {
            if (!(*i)->IsA(TUIWidget))
                continue;
            UIWidget *const widget = static_cast<UIWidget *>(*i);
            if (widget->IsActivated() && widget != mLastSelectedChild)
                widget->SetActivated(false);
        }
        SendCallback(&UIEventCallback::OnVolumePageSelectionChanged, UILowerString::null);
    }
}

int UIVolumePage::GetLastSelectedIndex() const
{
    return mLastSelectedChild ? FindCellIndex(*mLastSelectedChild) : -1;
}

void UIVolumePage::SetSelectionIndex(int index)
{
    SetSelection(FindCell(index));
}

void UIVolumePage::SetSelection(UIWidget *child, bool clearPreviousSelections)
{
    bool changed = false;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        UIWidget *const widget = static_cast<UIWidget *>(*i);
        const bool activate = widget == child;
        if (activate != widget->IsActivated())
        {
            if (activate)
                widget->SetActivated(true);
            else if (clearPreviousSelections)
                widget->SetActivated(false);
            changed = true;
        }
        if (widget == child)
            mLastSelectedChild = widget;
    }
    if (changed)
        SendCallback(&UIEventCallback::OnVolumePageSelectionChanged, UILowerString::null);
}

UIWidget *UIVolumePage::FindCell(int index) const
{
    int count = -1;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        ++count;
        if (count == index)
            return static_cast<UIWidget *>(*i);
    }
    return nullptr;
}

int UIVolumePage::FindCellIndex(const UIWidget &child) const
{
    int count = -1;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        ++count;
        if (&child == static_cast<UIWidget *>(*i))
            return count;
    }
    return -1;
}

// the remainder of the division is the column, the quotient the row
UIPoint UIVolumePage::FindChildCell(int index) const
{
    UIPoint cell;
    if (mCellCount.x)
    {
        cell.x = index % mCellCount.x;
        cell.y = index / mCellCount.x;
    }
    return cell;
}

bool UIVolumePage::OptimizeChildSpacing(int count)
{
    bool optimized = false;
    if (count > 0)
    {
        const UISize &volumeSize = GetSize();
        if (volumeSize.x > 0 && volumeSize.y > 0)
        {
            const float countSqrt = std::sqrt(static_cast<float>(count));
            const UIScalar widgetWidth = static_cast<UIScalar>(volumeSize.x / std::floor(countSqrt));
            const UIScalar widgetHeight = static_cast<UIScalar>(volumeSize.y / countSqrt);
            SetCellSize(UISize(widgetWidth, widgetHeight));
            SetCellPadding(UISize::zero);
            optimized = true;
        }
    }
    if (optimized)
        SetPackDirty(true);
    return optimized;
}

bool UIVolumePage::FindVerticalAlignment(const char *name, VerticalAlignment &va)
{
    if (!compareNoCase(name, "top"))
        va = VA_Top;
    else if (!compareNoCase(name, "center"))
        va = VA_Center;
    else if (!compareNoCase(name, "bottom"))
        va = VA_Bottom;
    else
        return false;
    return true;
}

bool UIVolumePage::FindHorizontalAlignment(const char *name, HorizontalAlignment &ha)
{
    if (!compareNoCase(name, "left"))
        ha = HA_Left;
    else if (!compareNoCase(name, "center"))
        ha = HA_Center;
    else if (!compareNoCase(name, "right"))
        ha = HA_Right;
    else
        return false;
    return true;
}

static bool assignNarrow(UIString &value, const char *narrow)
{
    value.clear();
    for (; *narrow; ++narrow)
        value.push_back(static_cast<UIString::value_type>(static_cast<unsigned char>(*narrow)));
    return true;
}

bool UIVolumePage::FormatVerticalAlignment(VerticalAlignment va, UIString &value)
{
    switch (va)
    {
    case VA_Top: return assignNarrow(value, "top");
    case VA_Center: return assignNarrow(value, "center");
    case VA_Bottom: return assignNarrow(value, "bottom");
    }
    return false;
}

bool UIVolumePage::FormatHorizontalAlignment(HorizontalAlignment ha, UIString &value)
{
    switch (ha)
    {
    case HA_Left: return assignNarrow(value, "left");
    case HA_Center: return assignNarrow(value, "center");
    case HA_Right: return assignNarrow(value, "right");
    }
    return false;
}

// every visible child cell that lies in the scrolled view gets the cell size (maximum, minimum, maximum again), then the page renders, then the
// selected (activated) cells in view get the selection overlay: the rectangle style at the overlay opacity, or a yellow outline without one.
void UIVolumePage::Render(UICanvas &canvas) const
{
    const UIPoint &scroll = GetScrollLocation();
    const UISize &size = GetSize();
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        UIWidget *const widget = static_cast<UIWidget *>(*i);
        const UIPoint &location = widget->GetLocation();
        if (scroll.y <= mCellSize.y + location.y && scroll.x <= mCellSize.x + location.x && location.y < size.y + scroll.y && location.x < size.x + scroll.x &&
            (widget->GetSize().x != mCellSize.x || widget->GetSize().y != mCellSize.y))
        {
            widget->SetMaximumSize(mCellSize);
            widget->SetMinimumSize(mCellSize);
            widget->SetMaximumSize(mCellSize);
        }
    }
    UIPage::Render(canvas);

    if (!mCellSelectable)                                                        // +0x15f
        return;
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        const UIWidget *const widget = static_cast<const UIWidget *>(*i);
        const UIPoint &location = widget->GetLocation();
        const UISize &cell = widget->GetSize();
        // the child's rectangle must meet the scrolled view, and the child must be activated (+0x7c & 0x200)
        if (!(scroll.y <= location.y + cell.y && scroll.x <= location.x + cell.x && location.y < size.y + scroll.y && location.x < size.x + scroll.x))
            continue;
        if (!widget->HasAttribute(UIWidget::BF_Activated))
            continue;
        if (!mCellSelectionOverlay)
        {
            // a closed yellow outline (canvas colour r, g = 0xff, b = 0 for the call), RenderLineStrip with five points (vtable +0xa4)
            const float x = static_cast<float>(location.x), y = static_cast<float>(location.y);
            const float w = static_cast<float>(cell.x), h = static_cast<float>(cell.y);
            const UIFloatPoint outline[5] = { UIFloatPoint(x, y), UIFloatPoint(x, y + h), UIFloatPoint(x + w, y + h), UIFloatPoint(x + w, y), UIFloatPoint(x, y) };
            canvas.PushState();
            UIColor yellow = canvas.GetColor();
            yellow.r = 0xff;
            yellow.g = 0xff;
            yellow.b = 0;
            canvas.SetColor(yellow);
            canvas.RenderLineStrip(nullptr, 5, outline);
            canvas.PopState();
        }
        else
        {
            UISize extent(0, 0);
            widget->GetScrollExtent(extent);                                     // vtable +0x8c
            canvas.PushState();
            canvas.ModifyOpacity(mCellSelectionOverlayOpacity);                  // +0x16c times the canvas opacity, alpha byte from it
            canvas.Translate(location);
            mCellSelectionOverlay->Render(UIClock::gUIClock().GetTime(), canvas, extent);
            canvas.PopState();                                                   // back
        }
    }
}

// the cells are counted in child order, wrapping after mCellCount.x columns; the point is moved into the cell's own coordinates (the scroll
// location plus the point relative to the cell).  With `clip` the point is pinned into the cell for the cells on the page edge (so a drag that leaves the page
// still selects the edge cell); the first visible cell that answers a hit test wins.
UIWidget *UIVolumePage::FindCell(const UIPoint &point, bool clip) const
{
    UIScalar column = 0;
    UIScalar row = 0;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        UIWidget *const cell = static_cast<UIWidget *>(*i);
        UIPoint local(GetScrollLocation().x + (point.x - cell->GetLocation().x), GetScrollLocation().y + (point.y - cell->GetLocation().y));
        if (clip)
        {
            if (column == 0)
                local.x = std::max<UIScalar>(local.x, 0);
            else if (column == mCellCount.x - 1)
                local.x = std::min<UIScalar>(local.x, cell->GetSize().x);
            if (row == 0)
                local.y = std::max<UIScalar>(local.y, 0);
            else if (row == mCellCount.y - 1)
                local.y = std::min<UIScalar>(local.y, cell->GetSize().y);
        }
        if (cell->WillDraw() && cell->HitTest(local))
            return cell;
        ++column;
        if (mCellCount.x <= column)
        {
            ++row;
            column = 0;
        }
    }
    return nullptr;
}

// only for a child of this page
void UIVolumePage::EnsureChildVisible(const UIWidget &child)
{
    if (child.GetParent() == this)
    {
        const UIRect rect(child.GetLocation().x - mCellPadding.x, child.GetLocation().y - mCellPadding.y,
                          child.GetSize().x + child.GetLocation().x + mCellPadding.x, child.GetSize().y + child.GetLocation().y + mCellPadding.y);
        EnsureRectVisible(rect);
    }
}

// On a selectable page a mouse press (left / right) selects the cell under the pointer, and a key press / repeat moves the selection with the
// arrow keys (other keys are refused while a cell is selected; with no selection any key selects the first cell, as the original does): up / down move by a
// row (by one cell on a single row page), left / right by one cell, the index limited to 0 .. widget count.  Control toggles the cell (a multi selection
// keeps the others; removing the selection moves the last selected child to the last activated cell), shift adds it on a multi selection page, anything else
// selects it alone (SetSelection); the selection callback runs and the cell is scrolled into view.  After the page's own
// message handling a left press on a selectable page starts a drag (+0x170), mouse moves then select the cell under the pointer (clipped to the edge cells)
// until the button is released or a drag starts.
bool UIVolumePage::ProcessMessage(const UIMessage &msg)
{
    bool processed = false;

    if (mCellSelectable)
    {
        UIWidget *context = nullptr;

        if (msg.Type == UIMessage::LeftMouseDown || msg.Type == UIMessage::RightMouseDown)
            context = FindCell(msg.MouseCoords, false);
        else if (msg.Type == UIMessage::KeyDown || msg.Type == UIMessage::KeyRepeat)
        {
            int index = 0;
            const int lastSelectedIndex = GetLastSelectedIndex();
            if (lastSelectedIndex >= 0)
            {
                index = lastSelectedIndex;
                const UIPoint cell = FindChildCell(index);
                if (msg.Keystroke == UIMessage::UpArrow)
                {
                    if (mCellCount.y != 1)
                    {
                        if (cell.y > 0)
                            index -= static_cast<int>(mCellCount.x);
                    }
                    else
                        --index;
                }
                else if (msg.Keystroke == UIMessage::DownArrow)
                {
                    if (mCellCount.y != 1)
                    {
                        if (cell.y < mCellCount.y - 1)
                            index += static_cast<int>(mCellCount.x);
                    }
                    else
                        ++index;
                }
                else if (msg.Keystroke == UIMessage::LeftArrow)
                    --index;
                else if (msg.Keystroke == UIMessage::RightArrow)
                    ++index;
                else
                    return false;
                index = std::max(std::min(index, static_cast<int>(mWidgetCount)), 0);
            }
            context = FindCell(index);
        }

        if (context)
        {
            bool selectionChanged = true;
            const bool control = msg.Modifiers.LeftControl || msg.Modifiers.RightControl;
            const bool shift = msg.Modifiers.LeftShift || msg.Modifiers.RightShift;

            if ((mMultiSelection || !mLastSelectedChild || mLastSelectedChild == context) && control)
            {
                const bool wasActivated = context->IsActivated();
                context->SetActivated(!wasActivated);
                if (wasActivated)
                {
                    // the selection was removed: the last selected child becomes the last activated cell (searched from the end), or none
                    context = nullptr;
                    const UIObjectList &children = GetChildrenRef();
                    for (UIObjectList::const_reverse_iterator r = children.rbegin(); r != children.rend(); ++r)
                        if ((*r)->IsA(TUIWidget) && static_cast<UIWidget *>(*r)->IsActivated())
                        {
                            context = static_cast<UIWidget *>(*r);
                            break;
                        }
                }
            }
            else if (mMultiSelection && shift)
            {
                context->SetActivated(true);
                mDoMultiSelection = true;
            }
            else
            {
                selectionChanged = false;
                SetSelection(context, true);                                       // sends the callback itself
            }

            if (selectionChanged)
            {
                mLastSelectedChild = context;
                SendCallback(&UIEventCallback::OnVolumePageSelectionChanged, UILowerString::null);
                mDoMultiSelection = false;
            }

            processed = true;
            if (context)
                EnsureChildVisible(*context);
        }
    }

    if (UIPage::ProcessMessage(msg))
        return true;

    if (msg.Type == UIMessage::LeftMouseDown)
    {
        if (mCellSelectable)
        {
            mMouseDown = true;
            return true;
        }
    }
    else if (msg.Type == UIMessage::LeftMouseUp || msg.Type == UIMessage::DragStart)
        mMouseDown = false;
    else if (msg.Type == UIMessage::MouseMove && mMouseDown)
    {
        if (mCellSelectable)
        {
            if (UIWidget *const cell = FindCell(msg.MouseCoords, true))
                SetSelection(cell, true);
        }
        return true;
    }
    return processed;
}
