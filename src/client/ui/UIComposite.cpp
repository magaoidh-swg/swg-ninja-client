// UIComposite.cpp -- see UIComposite.h.  Floating point: the retail client runs x87 in 24-bit precision, i.e. single precision here.
#include "UIComposite.h"

#include "UIPacking.h"
#include "UIText.h"
#include "UIUtils.h"

#include <cwctype>

const char *const UIComposite::TypeName = "Composite";

#define UI_COMPOSITE_NAME(n) const UILowerString UIComposite::PropertyName::n(#n)
UI_COMPOSITE_NAME(Orientation);
UI_COMPOSITE_NAME(Spacing);
UI_COMPOSITE_NAME(SpacingType);
UI_COMPOSITE_NAME(Alignment);
UI_COMPOSITE_NAME(Padding);
UI_COMPOSITE_NAME(FillRemainder);
#undef UI_COMPOSITE_NAME

namespace
{
    // the names of the enumerations (std::string statics.. in the exe)
    const char *const kOrientationNames[2] = { "Horizontal", "Vertical" };
    const char *const kAlignmentNames[3] = { "Front", "Center", "Back" };
    const char *const kSpacingTypeNames[3] = { "Fill", "Spread", "Constant" };
    const char *const kPaddingNames[3] = { "Internal", "External", "Both" };

    // true for a non-empty value that is a case-insensitive prefix of `name` (the original also has open coded copies of this test in SetProperty)
    bool isPrefixOf(const UIString &value, const char *name)
    {
        size_t nameLength = 0;
        while (name[nameLength])
            ++nameLength;
        if (value.empty() || nameLength == 0 || value.size() > nameLength)
            return false;
        for (size_t i = 0; i < value.size(); ++i)
            if (std::towlower(static_cast<wint_t>(value[i])) != std::towlower(static_cast<wint_t>(static_cast<signed char>(name[i]))))
                return false;
        return true;
    }

    template <size_t N> bool parseEnum(const UIString &value, const char *const (&names)[N], int &out)
    {
        for (size_t i = 0; i < N; ++i)
            if (isPrefixOf(value, names[i]))
            {
                out = static_cast<int>(i);
                return true;
            }
        return false;
    }
}

UIComposite::UIComposite() : mInPacking(false), mOrientation(O_vertical), mSpacing(0), mAlignment(A_front), mSpacingType(ST_spread), mPadding(P_internal), mFillRemainder(true) {}

UIComposite::~UIComposite() {}

bool UIComposite::IsA(const UITypeID type) const { return type == TUIComposite || UIPage::IsA(type); }
const char *UIComposite::GetTypeName() const { return TypeName; }
UIBaseObject *UIComposite::Clone() const { return new UIComposite; }

// ------------------------------------------------------------------------------------------------------------------------------------ setters

void UIComposite::SetOrientation(int orientation)
{
    if (orientation != mOrientation)
    {
        mOrientation = orientation;
        SetPackDirty(true);
    }
}

void UIComposite::SetAlignment(int alignment)
{
    if (alignment != mAlignment)
    {
        mAlignment = alignment;
        SetPackDirty(true);
    }
}

void UIComposite::SetSpacing(long spacing)
{
    if (spacing != mSpacing)
    {
        mSpacing = spacing;
        SetPackDirty(true);
    }
}

void UIComposite::SetSpacingType(int type)
{
    if (type != mSpacingType)
    {
        mSpacingType = type;
        SetPackDirty(true);
    }
}

void UIComposite::SetPadding(int padding)
{
    if (padding != mPadding)
    {
        mPadding = padding;
        SetPackDirty(true);
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------ children

bool UIComposite::AddChild(UIBaseObject *child)
{
    if (!UIPage::AddChild(child))
        return false;
    SetPackDirty(true);
    return true;
}

bool UIComposite::InsertChildBefore(UIBaseObject *childToAdd, const UIBaseObject *childToPrecede)
{
    if (!UIPage::InsertChildBefore(childToAdd, childToPrecede))
        return false;
    SetPackDirty(true);
    return true;
}

bool UIComposite::InsertChildAfter(UIBaseObject *childToAdd, const UIBaseObject *childToSucceed)
{
    if (!UIPage::InsertChildAfter(childToAdd, childToSucceed))
        return false;
    SetPackDirty(true);
    return true;
}

bool UIComposite::RemoveChild(UIBaseObject *child)
{
    if (!UIPage::RemoveChild(child))
        return false;
    SetPackDirty(true);
    return true;
}

bool UIComposite::MoveChild(UIBaseObject *child, ChildMovementDirection direction)
{
    if (!UIPage::MoveChild(child, direction))
        return false;
    SetPackDirty(true);
    return true;
}

void UIComposite::Link()
{
    UIPage::Link();
    SetPackDirty(true);
}

// ------------------------------------------------------------------------------------------------------------------------------------ packing

// the children that are widgets with the Visible bit (ForceVisible alone does not count here)
void UIComposite::GetVisibleWidgets(WidgetVector &out) const
{
    const UIObjectList &children = GetChildrenRef();
    out.clear();
    out.reserve(children.size());
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIBaseObject *object = *i;
        if (object->IsA(TUIWidget) && static_cast<UIWidget *>(object)->IsVisible())
            out.push_back(static_cast<UIWidget *>(object));
    }
}

int UIComposite::CountVisibleWidgets() const
{
    WidgetVector widgets;
    GetVisibleWidgets(widgets);
    return static_cast<int>(widgets.size());
}

// every visible widget gets an equal share of the length (user defined pack sizes scale their share), the remainder is shared out between the
// widgets that could grow
UIPoint UIComposite::PackFill()
{
    WidgetVector widgets;
    GetVisibleWidgets(widgets);
    const int count = static_cast<int>(widgets.size());
    if (count == 0)
        return UIPoint::zero;

    const bool vertical = mOrientation == O_vertical;
    long total = vertical ? GetSize().y : GetSize().x;
    UIPoint start(0, 0);
    if (mPadding == P_external || mPadding == P_both)
    {
        if (vertical)
            start.y = mSpacing / 2;
        else
            start.x = mSpacing / 2;
        total -= mSpacing;
    }
    if (mPadding == P_internal || mPadding == P_both)
        total -= mSpacing * (count - 1);

    const long segment = total / count;
    long segmentLast = segment;
    if (mFillRemainder)
        segmentLast = segment + total % count;
    else
        total -= total % count;

    WidgetVector sizeable(widgets);
    long filled = 0;
    {
        int index = 0;
        for (size_t w = 0; w < sizeable.size();)
        {
            UIWidget *widget = sizeable[w];
            ++index;
            const long desired = index == count ? segmentLast : segment;
            long actualDesired = desired;
            const UIPacking::SizeInfo *packSize = widget->getPackSize(vertical ? 1 : 0);
            if (packSize && packSize->m_type == UIPacking::SizeInfo::UserDefined)
                actualDesired = UIFtol(static_cast<float>(desired) * packSize->m_userProportion);
            long actual;
            if (vertical)
            {
                widget->SetHeight(actualDesired);
                actual = widget->GetSize().y;
            }
            else
            {
                widget->SetWidth(actualDesired);
                actual = widget->GetSize().x;
            }
            if (actual < desired)
                sizeable.erase(sizeable.begin() + static_cast<std::ptrdiff_t>(w));
            else
                ++w;
            filled += actual;
        }
    }

    if (filled != total && !sizeable.empty())
    {
        const int n = static_cast<int>(sizeable.size());
        const long delta = total - filled;
        long segmentDelta = delta / n;
        long segmentDeltaLast = segmentDelta + delta % n;
        int index = 0;
        for (size_t w = 0; w < sizeable.size(); ++w)
        {
            UIWidget *widget = sizeable[w];
            ++index;
            const long desiredDelta = index == n ? segmentDeltaLast : segmentDelta;
            long actualDesiredDelta = desiredDelta;
            const UIPacking::SizeInfo *packSize = widget->getPackSize(vertical ? 1 : 0);
            if (packSize && packSize->m_type == UIPacking::SizeInfo::UserDefined)
                actualDesiredDelta = UIFtol(static_cast<float>(actualDesiredDelta) * packSize->m_userProportion);
            long actualDelta;
            if (vertical)
            {
                const long before = widget->GetSize().y;
                widget->SetHeight(before + actualDesiredDelta);
                actualDelta = widget->GetSize().y - before;
            }
            else
            {
                const long before = widget->GetSize().x;
                widget->SetWidth(before + actualDesiredDelta);
                actualDelta = widget->GetSize().x - before;
            }
            if (actualDelta != desiredDelta)
            {
                const int remaining = n - index;
                if (remaining != 0)
                {
                    const long diff = desiredDelta - actualDelta;
                    segmentDelta += diff / remaining;
                    segmentDeltaLast += diff / remaining + diff % remaining;
                }
            }
        }
    }

    UIPoint pt(start);
    {
        int index = 0;
        for (size_t w = 0; w < widgets.size(); ++w)
        {
            UIWidget *widget = widgets[w];
            ++index;
            if (vertical)
            {
                pt.x = widget->GetLocation().x;
                widget->SetLocation(pt.x, pt.y);
                pt.y += widget->GetSize().y;
                if ((mPadding == P_internal || mPadding == P_both) && index != count)
                    pt.y += mSpacing;
            }
            else
            {
                pt.y = widget->GetLocation().y;
                widget->SetLocation(pt.x, pt.y);
                pt.x += widget->GetSize().x;
                if ((mPadding == P_internal || mPadding == P_both) && index != count)
                    pt.x += mSpacing;
            }
        }
    }
    return pt;
}

// widgets keep their own length (text widgets are measured, composites packed first) and follow each other with `spacing` between them
UIPoint UIComposite::PackConstant(long spacing)
{
    const int count = CountVisibleWidgets();
    if (count == 0)
        return UIPoint::zero;

    const bool vertical = mOrientation == O_vertical;
    UIPoint pt(0, 0);
    if (mPadding == P_external || mPadding == P_both)
    {
        if (vertical)
            pt.y = spacing / 2;
        else
            pt.x = spacing / 2;
    }

    int index = 0;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIBaseObject *object = *i;
        if (!object->IsA(TUIWidget))
            continue;
        UIWidget *widget = static_cast<UIWidget *>(object);
        if (!widget->IsVisible())
            continue;
        ++index;

        if (widget->IsA(TUIText) || widget->IsA(TUIComposite))
        {
            if (widget->IsA(TUIComposite))
                static_cast<UIComposite *>(widget)->Pack();
            if (!vertical)
            {
                widget->SetWidth(0);
                if (widget->IsA(TUIText))
                {
                    UIText *text = static_cast<UIText *>(widget);
                    widget->SetWidth(16384);
                    const UISize &extent = text->GetTextSize();
                    widget->SetWidth(text->GetMargin().right + text->GetMargin().left + extent.x);
                }
            }
            else if (widget->IsA(TUIText))
            {
                widget->SetHeight(0);
            }
        }

        UISize extent(0, 0);
        widget->GetScrollExtent(extent);
        if (vertical)
        {
            widget->SetLocation(widget->GetLocation().x, pt.y);
            widget->SetHeight(extent.y);
            pt.y += widget->GetSize().y;
            if ((mPadding == P_internal || mPadding == P_both) && index != count)
                pt.y += spacing;
        }
        else
        {
            widget->SetLocation(pt.x, widget->GetLocation().y);
            widget->SetWidth(extent.x);
            pt.x += widget->GetSize().x;
            if ((mPadding == P_internal || mPadding == P_both) && index != count)
                pt.x += spacing;
        }
    }

    if (mPadding == P_external || mPadding == P_both)
    {
        if (vertical)
            pt.y += spacing / 2;
        else
            pt.x += spacing / 2;
    }
    return pt;
}

// shifts every visible widget by the free length (back) or half of it (center)
void UIComposite::PackAlignment(long diff, int widgetCount)
{
    if (widgetCount == 0 || mAlignment == A_front)
        return;
    if (mAlignment == A_center)
        diff /= 2;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIBaseObject *object = *i;
        if (!object->IsA(TUIWidget))
            continue;
        UIWidget *widget = static_cast<UIWidget *>(object);
        if (!widget->IsVisible())
            continue;
        UIPoint location = widget->GetLocation();
        if (mOrientation == O_vertical)
            location.y += diff;
        else
            location.x += diff;
        widget->SetLocation(location);
    }
}

// spreads the free length between (and around) the visible widgets according to the padding
void UIComposite::PackSpread(long diff, int widgetCount)
{
    if (widgetCount < 1)
        return;
    if (mPadding == P_internal && widgetCount < 2)
        return;

    long externalSpace = 0;
    long internalSpace = 0;
    long internalSpaceLast = 0;
    if (mPadding != P_external)
    {
        if (mPadding == P_internal)
        {
            internalSpace = diff / (widgetCount - 1);
            internalSpaceLast = diff % (widgetCount - 1) + internalSpace;
        }
        else if (mPadding == P_both)
        {
            diff = diff / widgetCount;
            internalSpace = diff;
            externalSpace = diff / 2;
            internalSpaceLast = internalSpace;
        }
    }
    else
    {
        externalSpace = diff / 2;
        internalSpaceLast = internalSpace;
    }

    long x = 0;
    long y = 0;
    if (mOrientation == O_vertical)
        y = externalSpace;
    else
        x = externalSpace;

    int index = 0;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIBaseObject *object = *i;
        if (!object->IsA(TUIWidget))
            continue;
        UIWidget *widget = static_cast<UIWidget *>(object);
        if (!widget->IsVisible())
            continue;
        const bool lastOne = index == widgetCount - 1;
        if (mOrientation == O_vertical)
        {
            if (1 < widgetCount && (lastOne || 0 < index))
                y += lastOne ? internalSpaceLast : internalSpace;
            widget->SetLocation(widget->GetLocation().x, y);
            y += widget->GetSize().y;
        }
        else
        {
            if (1 < widgetCount && (lastOne || 0 < index))
                x += lastOne ? internalSpaceLast : internalSpace;
            widget->SetLocation(x, widget->GetLocation().y);
            x += widget->GetSize().x;
        }
        ++index;
    }
}

void UIComposite::Pack()
{
    if (mInPacking)
        return;
    mInPacking = true;
    UIPage::Pack();
    const int count = CountVisibleWidgets();

    UIPoint pt;
    if (mSpacingType == ST_fill)
        pt = PackFill();
    else if (mSpacingType == ST_constant)
        pt = PackConstant(mSpacing);
    else
        pt = PackConstant(0);

    UISize extent(0, 0);
    GetScrollExtent(extent);
    if (mOrientation == O_vertical)
        extent.y = pt.y;
    else
        extent.x = pt.x;
    SetScrollExtent(extent);

    UISize actual(0, 0);
    GetScrollExtent(actual);
    const long diff = mOrientation == O_vertical ? actual.y - extent.y : actual.x - extent.x;
    if (0 < diff)
    {
        if (mSpacingType == ST_constant || mSpacingType == ST_fill)
            PackAlignment(diff, count);
        else
            PackSpread(diff, count);
    }
    mInPacking = false;
}

// ------------------------------------------------------------------------------------------------------------------------------------ properties

void UIComposite::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const   // the copy list leaves the composite names out: CopyPropertiesFrom copies them
{
    if (!forCopy)
    {
        in.push_back(PropertyName::Orientation);
        in.push_back(PropertyName::Spacing);
        in.push_back(PropertyName::SpacingType);
        in.push_back(PropertyName::Padding);
        in.push_back(PropertyName::FillRemainder);
        in.push_back(PropertyName::Alignment);
    }
    UIPage::GetPropertyNames(in, forCopy);
}

bool UIComposite::SetProperty(const UILowerString &name, const UIString &value)
{
    int e = 0;
    if (name == PropertyName::Orientation)
    {
        if (!parseEnum(value, kOrientationNames, e))
            return false;
        SetOrientation(e);
        return true;
    }
    if (name == PropertyName::Alignment)
    {
        if (!parseEnum(value, kAlignmentNames, e))
            return false;
        SetAlignment(e);
        return true;
    }
    if (name == PropertyName::SpacingType)
    {
        if (!parseEnum(value, kSpacingTypeNames, e))
            return false;
        SetSpacingType(e);
        return true;
    }
    if (name == PropertyName::Padding)
    {
        if (!parseEnum(value, kPaddingNames, e))
            return false;
        SetPadding(e);
        return true;
    }
    if (name == PropertyName::FillRemainder)
    {
        if (!UIUtils::ParseBoolean(value, mFillRemainder))
            return false;
        SetPackDirty(true);
        return true;
    }
    if (name == PropertyName::Spacing)
    {
        long spacing = 0;
        if (!UIUtils::ParseLong(value, spacing))
            return false;
        SetSpacing(spacing);
        return true;
    }
    return UIPage::SetProperty(name, value);
}

bool UIComposite::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Orientation)
    {
        value = UIUnicode::narrowToWide(kOrientationNames[mOrientation == 0 ? 0 : 1]);
        return true;
    }
    if (name == PropertyName::Alignment)
    {
        value = UIUnicode::narrowToWide(kAlignmentNames[mAlignment == A_center ? 1 : (mAlignment == A_front ? 0 : 2)]);
        return true;
    }
    if (name == PropertyName::SpacingType)
    {
        value = UIUnicode::narrowToWide(kSpacingTypeNames[mSpacingType == ST_fill ? 0 : (mSpacingType == ST_spread ? 1 : 2)]);
        return true;
    }
    if (name == PropertyName::Padding)
    {
        value = UIUnicode::narrowToWide(kPaddingNames[mPadding == P_internal ? 0 : (mPadding == P_external ? 1 : 2)]);
        return true;
    }
    if (name == PropertyName::FillRemainder)
        return UIUtils::FormatBoolean(value, mFillRemainder);
    if (name == PropertyName::Spacing)
        return UIUtils::FormatLong(value, mSpacing);
    return UIPage::GetProperty(name, value);
}

// UIWidget::CopyPropertiesFrom, then the composite members when the source is a composite
void UIComposite::CopyPropertiesFrom(const UIBaseObject &rhs)
{
    UIWidget::CopyPropertiesFrom(rhs);
    if (rhs.IsA(TUIComposite))
    {
        const UIComposite &other = static_cast<const UIComposite &>(rhs);
        SetOrientation(other.mOrientation);
        SetAlignment(other.mAlignment);
        SetSpacingType(other.mSpacingType);
        SetPadding(other.mPadding);
        mFillRemainder = other.mFillRemainder;
        SetSpacing(other.mSpacing);
    }
}
