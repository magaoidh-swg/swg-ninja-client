// UITabbedPane.cpp -- see UITabbedPane.h.
#include "UITabbedPane.h"

#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIImageStyle.h"
#include "UIMessage.h"
#include "UITabbedPaneStyle.h"
#include "UIUtils.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

const char *const UITabbedPane::TypeName = "TabbedPane";   // string

static_assert(TUITabbedPane == 0x22 && TUITabbedPaneStyle == 0x3a && TUIDataSource == 7 && TUIPage == 0x19 && TUIWidget == 0x0b && TUIButton == 0x0e,
              "ids hard-coded in UITabbedPane");

// the static UILowerString initialisers
const UILowerString UITabbedPane::PropertyName::TargetPage("TargetPage");
const UILowerString UITabbedPane::PropertyName::DataSource("DataSource");
const UILowerString UITabbedPane::PropertyName::ActiveTab("ActiveTab");
const UILowerString UITabbedPane::PropertyName::Style("Style");

const UILowerString UITabbedPane::DataProperties::DATA_CONTEXT_CAPABLE("ContextCapable");       // a copy of UIWidget::PropertyName::ContextCapable
const UILowerString UITabbedPane::DataProperties::DATA_CONTEXT_TO_PARENT("ContextToParent");
const UILowerString UITabbedPane::DataProperties::DATA_DRAGTYPE("DragType");
const UILowerString UITabbedPane::DataProperties::DATA_DROP_TO_PARENT("DropToParent");
const UILowerString UITabbedPane::DataProperties::DATA_EXTRA_PROPS("DATA_EXTRA_PROPS");
const UILowerString UITabbedPane::DataProperties::DATA_ICON_COLOR("IconColor");
const UILowerString UITabbedPane::DataProperties::DATA_ICON_PATH("IconPath");
const UILowerString UITabbedPane::DataProperties::DATA_NAME("Name");
const UILowerString UITabbedPane::DataProperties::DATA_TARGET("Target");
const UILowerString UITabbedPane::DataProperties::Text("Text");
const UILowerString UITabbedPane::DataProperties::LocalText("LocalText");

namespace
{
    // the index of `widget` among the Button children (-1 when it is not one of them)
    long getChildIndex(const UIBaseObject::UIObjectList &children, const UIBaseObject *widget)
    {
        long index = 0;
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            if ((*it)->IsA(TUIButton))
            {
                if (*it == widget)
                    return index;
                ++index;
            }
        }
        return -1;
    }

    // the n-th Button child
    UIButton *getChildByIndex(const UIBaseObject::UIObjectList &children, long index)
    {
        long n = 0;
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            if ((*it)->IsA(TUIButton))
            {
                if (n == index)
                    return static_cast<UIButton *>(*it);
                ++n;
            }
        }
        return nullptr;
    }
}

UITabbedPane::UITabbedPane()
    : UIPage(), UIEventCallback(), UINotification(), mStyle(nullptr), mActiveTab(-1), mDataSource(nullptr), mTargetPage(nullptr),
      mCallbackForwardingRecursionGuard(false), mIgnoreDataChange(false), mDirtySemaphore(true)
{
}

UITabbedPane::~UITabbedPane()
{
    SetStyle(nullptr);
    SetDataSource(nullptr);
    SetTargetPage(nullptr);
}

bool UITabbedPane::IsA(const UITypeID type) const { return type == TUITabbedPane || UIPage::IsA(type); }
const char *UITabbedPane::GetTypeName() const { return TypeName; }
UIBaseObject *UITabbedPane::Clone() const { return new UITabbedPane; }
UIStyle *UITabbedPane::GetStyle() const { return mStyle; }

void UITabbedPane::SetStyle(UITabbedPaneStyle *style)
{
    AttachMember(mStyle, style);   // the original has no equality test: Attach / Detach cancel when the style is unchanged
    RecreateButtons();
}

void UITabbedPane::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(UITabbedPane::PropertyName::DataSource);
    out.push_back(UITabbedPane::PropertyName::Style);
    out.push_back(UITabbedPane::PropertyName::TargetPage);
    UIWidget::GetLinkPropertyNames(out);   // UIPage has no override of its own
}

void UITabbedPane::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(UITabbedPane::PropertyName::DataSource);
    out.push_back(UITabbedPane::PropertyName::ActiveTab);
    out.push_back(UITabbedPane::PropertyName::Style);
    out.push_back(UITabbedPane::PropertyName::TargetPage);
    UIPage::GetPropertyNames(out, forCopy);
}

bool UITabbedPane::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == UITabbedPane::PropertyName::DataSource)
    {
        UIDataSource *const source = static_cast<UIDataSource *>(GetObjectFromPath(value, TUIDataSource));
        if (source || value.empty())
        {
            SetDataSource(source);
            return true;
        }
    }
    else if (name == UITabbedPane::PropertyName::TargetPage)
    {
        UIPage *const page = static_cast<UIPage *>(GetObjectFromPath(value, TUIPage));
        if (page || value.empty())
        {
            SetTargetPage(page);
            return true;
        }
    }
    else if (name == UITabbedPane::PropertyName::ActiveTab)
    {
        long index = 0;
        if (UIUtils::ParseLong(value, index))
            SetActiveTab(index);
        else
            SetActiveTab(UIUnicode::wideToNarrow(value));
        return true;
    }
    else if (name == UITabbedPane::PropertyName::Style)
    {
        UITabbedPaneStyle *const style = static_cast<UITabbedPaneStyle *>(GetObjectFromPath(value, TUITabbedPaneStyle));
        if (style || value.empty())
        {
            SetStyle(style);
            return true;
        }
    }
    return UIPage::SetProperty(name, value);
}

// reading the active tab marks the pane dirty again, exactly as in the original
bool UITabbedPane::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == UITabbedPane::PropertyName::DataSource)
    {
        if (mDataSource)
        {
            GetPathTo(value, reinterpret_cast<const UIBaseObject *>(mDataSource));
            return true;
        }
    }
    else if (name == UITabbedPane::PropertyName::TargetPage)
    {
        if (mTargetPage)
        {
            GetPathTo(value, mTargetPage);
            return true;
        }
    }
    else if (name == UITabbedPane::PropertyName::ActiveTab)
    {
        if (UIUtils::FormatLong(value, mActiveTab))
        {
            mDirtySemaphore = true;
            return true;
        }
    }
    else if (name == UITabbedPane::PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
    }
    return UIPage::GetProperty(name, value);
}

void UITabbedPane::Link()
{
    UIPage::Link();
    if (mStyle)
        mStyle->Link();
    RecreateButtons();
}

// messages of the tab buttons are forwarded to this pane's own listeners (once: a guard stops the recursion)
bool UITabbedPane::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (!mCallbackForwardingRecursionGuard && context != this && context->GetParent() == this)
    {
        mCallbackForwardingRecursionGuard = true;
        const bool result = SendUIMessageCallback(msg, context);
        mCallbackForwardingRecursionGuard = false;
        return result;
    }
    return true;
}

void UITabbedPane::OnButtonPressed(UIWidget *context) { SetActiveTab(getChildIndex(GetChildrenRef(), context)); }

long UITabbedPane::GetTabCount() const { return mDataSource ? static_cast<long>(mDataSource->GetChildCount()) : 0; }

void UITabbedPane::SetTargetPage(UIPage *page)
{
    if (page != mTargetPage)
        AttachMember(mTargetPage, page);
}

void UITabbedPane::SetDataSource(UIDataSource *source)
{
    if (source == mDataSource)
        return;
    if (source)
    {
        source->Listen(static_cast<UINotification *>(this));
        source->Attach(this);
    }
    if (mDataSource)
    {
        mDataSource->StopListening(static_cast<UINotification *>(this));
        mDataSource->Detach(this);
    }
    mDataSource = source;
    RecreateButtons();
    SetActiveTab(0);
}

void UITabbedPane::RecreateButtons()
{
    mDirtySemaphore = true;

    // drop the tab buttons that exist
    {
        UIObjectList children;
        GetChildren(children);
        for (UIObjectList::iterator it = children.begin(); it != children.end(); ++it)
        {
            if ((*it)->IsA(TUIButton))
            {
                static_cast<UIButton *>(*it)->RemoveCallback(static_cast<UIEventCallback *>(this));
                RemoveChild(*it);
            }
        }
    }

    if (!mDataSource || !mStyle)
        return;
    UIButtonStyle *const middle = mStyle->GetButtonStyle(UITabbedPaneStyle::BST_middle);
    if (!middle)
        return;
    UIButtonStyle *left = mStyle->GetButtonStyle(UITabbedPaneStyle::BST_left);
    if (!left)
        left = middle;
    UIButtonStyle *right = mStyle->GetButtonStyle(UITabbedPaneStyle::BST_right);
    if (!right)
        right = middle;

    const UIDataSource::UIDataList &dataList = mDataSource->GetDataList();
    const int count = static_cast<int>(dataList.size());
    int index = 0;
    for (UIDataSource::UIDataList::const_iterator it = dataList.begin(); it != dataList.end(); ++it, ++index)
    {
        UIData *const data = *it;
        UIButton *const button = new UIButton;
        button->AddCallback(static_cast<UIEventCallback *>(this));
        if (index == 0 && count > 1)
            button->SetStyle(left);
        else if (index == count - 1 && count > 1)
            button->SetStyle(right);
        else
            button->SetStyle(middle);
        button->SetParent(this);
        button->SetTransient(true);

        UIString text;
        if (!data->GetProperty(UITabbedPane::DataProperties::LocalText, text) && !data->GetProperty(UITabbedPane::DataProperties::Text, text) && !data->GetProperty(UITabbedPane::DataProperties::DATA_NAME, text))
            text = UIUnicode::narrowToWide("UNNAMED");
        button->SetName(data->GetName());
        button->SetText(text);

        UIString value;
        if (data->GetProperty(UITabbedPane::DataProperties::DATA_DRAGTYPE, value))
        {
            button->SetDragable(true);
            button->SetProperty(UILowerString("DragType"), value);
        }

        if (data->GetProperty(UITabbedPane::DataProperties::DATA_EXTRA_PROPS, value))
        {
            // "name=value;name=value;..."
            size_t pos = 0;
            while (pos <= value.size())
            {
                size_t end = value.find(u';', pos);
                if (end == UIString::npos)
                    end = value.size();
                const UIString expression = value.substr(pos, end - pos);
                const size_t breakPos = expression.find(u'=');
                if (!expression.empty() && breakPos != UIString::npos)
                    button->SetProperty(UILowerString(UIUnicode::wideToNarrow(expression.substr(0, breakPos))), expression.substr(breakPos + 1));
                if (end >= value.size())
                    break;
                pos = end + 1;
            }
        }

        bool flag = false;
        if (data->GetPropertyBoolean(UITabbedPane::DataProperties::DATA_CONTEXT_CAPABLE, flag))
            button->SetContextCapable(flag, true);
        flag = false;
        if (data->GetPropertyBoolean(UITabbedPane::DataProperties::DATA_CONTEXT_TO_PARENT, flag))
            button->SetContextCapable(flag, true);   // sic: the original passes the ContextToParent value to SetContextCapable
        flag = false;
        if (data->GetPropertyBoolean(UITabbedPane::DataProperties::DATA_DROP_TO_PARENT, flag))
        {
            button->SetDropToParent(flag);
            UIString dragAccepts;
            GetProperty(UILowerString("DragAccepts"), dragAccepts);
            button->SetProperty(UILowerString("DragAccepts"), dragAccepts);
        }

        UIString iconPath;
        if (data->GetProperty(UITabbedPane::DataProperties::DATA_ICON_PATH, iconPath))
            button->SetProperty(UITabbedPane::DataProperties::DATA_ICON_PATH, iconPath);
        UIColor iconColor(255, 255, 255, 255);
        if (data->GetPropertyColor(UITabbedPane::DataProperties::DATA_ICON_COLOR, iconColor))
            button->SetPropertyColor(UILowerString("IconColor"), iconColor);

        button->SetEnabled(index != mActiveTab);
        button->SetActivated(index == mActiveTab);
        AddChild(button);
        button->Link();
    }

    if (!dataList.empty())
    {
        if (mActiveTab < 0)
            SetActiveTab(0);
        else if (mActiveTab >= count)
            SetActiveTab(count - 1);
    }
    LayoutButtons();
}

void UITabbedPane::LayoutButtons()
{
    const long height = GetHeight();
    UIPoint position(0, 0);
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        UIButton *const button = static_cast<UIButton *>(*it);
        if (!button->IsVisible())
            continue;
        button->SetLocation(position);
        button->SetHeight(height);
        UIString iconPath;
        button->GetProperty(UITabbedPane::DataProperties::DATA_ICON_PATH, iconPath);
        button->SetProperty(UIButton::PropertyName::Icon, iconPath);
        UISize size(0, 0);
        if (button->GetDesiredSize(size))
            button->SetWidth(size.x);
        else
            button->SetWidth(height);
        position.x += button->GetWidth();
    }
    SetMinimumScrollExtent(UISize(position.x, 0));
    SetScrollLocation(UIPoint(0, 0));
}

void UITabbedPane::SetScrollLocation(const UIPoint &pt)
{
    UIPoint result(0, 0);
    const UIObjectList &children = GetChildrenRef();
    bool handled = false;
    if (!children.empty() && children.back())
    {
        UISize extent(0, 0);
        GetScrollExtent(extent);
        const int limit = extent.x - GetSize().x;
        if (limit <= pt.x)
        {
            result = pt;
            result.x = std::min(pt.x, limit);
            handled = true;
        }
    }
    if (!handled)
    {
        for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            if (!(*it)->IsA(TUIButton))
                continue;
            const int x = static_cast<UIButton *>(*it)->GetLocation().x;
            if (x > pt.x)
                break;
            result.x = x;
        }
    }
    UIWidget::SetScrollLocation(result);
}

void UITabbedPane::GetScrollSizes(UISize &pageSize, UISize &lineSize, bool rightLeft, bool) const
{
    const UIPoint &scroll = GetScrollLocation();
    UISize extent(0, 0);
    GetScrollExtent(extent);
    pageSize.y = lineSize.y = 1;
    int lastLocationX = 0;
    const UIObjectList &children = GetChildrenRef();
    bool lastOverhangs = false;
    if (!children.empty() && children.back())
        lastOverhangs = static_cast<const UIWidget *>(children.back())->GetLocation().x < GetSize().x + scroll.x;
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        const int x = static_cast<UIButton *>(*it)->GetLocation().x;
        if (!rightLeft)
        {
            if (scroll.x < x)
                break;
        }
        else if (scroll.x < x)
        {
            int size = x - scroll.x;
            pageSize.x = lineSize.x = size;
            if (scroll.x - size < 0 && lastOverhangs)
            {
                size = (extent.x - GetSize().x) - scroll.x;
                pageSize.x = lineSize.x = size;
            }
            return;
        }
        lastLocationX = x;
    }
    if (!rightLeft)
    {
        const int d = scroll.x - lastLocationX;
        pageSize.x = lineSize.x = d < 0 ? -d : d;
    }
}

void UITabbedPane::Notify(UINotificationServer *notifying, UIBaseObject *context, UINotification::Code code)
{
    if (!mDataSource || notifying != static_cast<UINotificationServer *>(mDataSource) || mIgnoreDataChange)
        return;
    if (code == UINotification::ChildAdded)
    {
        // a fresh tab gets default name and target properties first
        if (!context->HasProperty(UITabbedPane::DataProperties::DATA_NAME))
            context->SetProperty(UITabbedPane::DataProperties::DATA_NAME, UIUnicode::narrowToWide("Tab"));
        if (!context->HasProperty(UITabbedPane::DataProperties::DATA_TARGET))
            context->SetProperty(UITabbedPane::DataProperties::DATA_TARGET, UIUnicode::narrowToWide("SomeWidget"));
    }
    else if (code != UINotification::ChildRemoved && code != UINotification::ChildChanged)
        return;
    RecreateButtons();
    SetActiveTab(mActiveTab);
}

void UITabbedPane::SetActiveTab(const std::string &name)
{
    std::string tabName;
    const long count = GetTabCount();
    for (long i = 0; i < count; ++i)
    {
        GetTabName(i, tabName);
        if (_stricmp(tabName.c_str(), name.c_str()) == 0)
        {
            SetActiveTab(i);
            return;
        }
    }
}

void UITabbedPane::SetActiveTab(long index)
{
    if (!mDataSource)
        return;
    index = std::min(index, static_cast<long>(mDataSource->GetChildCount()) - 1);
    if (!mDirtySemaphore && index == mActiveTab)
        return;
    mDirtySemaphore = false;
    mActiveTab = index;

    const UIObjectList &children = GetChildrenRef();
    long n = 0;
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        UIButton *const button = static_cast<UIButton *>(*it);
        button->SetEnabled(n != mActiveTab);
        button->SetActivated(n == mActiveTab);
        if (n == mActiveTab)
        {
            const UIPoint buttonLocation = button->GetLocation();
            if (buttonLocation.x < GetScrollLocation().x)
                SetScrollLocation(buttonLocation);
            else if (GetScrollLocation().x + GetSize().x < buttonLocation.x + button->GetSize().x)
            {
                const UIPoint target(buttonLocation.x + (button->GetSize().x - GetSize().x), buttonLocation.y);
                UIPoint pt(target.x, buttonLocation.y);
                for (UIObjectList::const_iterator pit = children.begin(); pit != children.end(); ++pit)
                {
                    if (!(*pit)->IsA(TUIButton))
                        continue;
                    pt.x = static_cast<UIButton *>(*pit)->GetLocation().x;
                    if (target.x <= pt.x || *pit == button)
                        break;
                }
                SetScrollLocation(pt);
            }
        }
        ++n;
    }

    // show only the widget the active tab names
    if (mTargetPage)
    {
        UIData *const data = mDataSource->GetChildByPosition(static_cast<unsigned long>(mActiveTab));
        UIWidget *newWidget = nullptr;
        if (data)
        {
            UIString target;
            if (data->GetProperty(UITabbedPane::DataProperties::DATA_TARGET, target))
                newWidget = static_cast<UIWidget *>(mTargetPage->GetObjectFromPath(target, TUIWidget));
        }
        UIObjectList targetChildren;
        mTargetPage->GetChildren(targetChildren);
        for (UIObjectList::iterator it = targetChildren.begin(); it != targetChildren.end(); ++it)
        {
            if (!(*it)->IsA(TUIWidget))
                continue;
            UIWidget *const w = static_cast<UIWidget *>(*it);
            w->SetVisible(w == newWidget);
            w->SetEnabled(w == newWidget);
        }
    }
    SendCallback(&UIEventCallback::OnTabbedPaneChanged, UILowerString::null);
}

void UITabbedPane::SetSize(const UISize &size)
{
    UIWidget::SetSize(size);
    LayoutButtons();
}

long UITabbedPane::GetTabFromPoint(const UIPoint &point) const
{
    UIWidget *const widget = GetWidgetFromPoint(point, false);
    if (widget && widget->IsA(TUIButton))
        return getChildIndex(GetChildrenRef(), widget);
    return 0;
}

UIData *UITabbedPane::GetTabData(long index) const
{
    return mDataSource ? mDataSource->GetChildByPosition(static_cast<unsigned long>(index)) : nullptr;
}

bool UITabbedPane::GetTabName(long index, std::string &name) const
{
    const UIData *const data = GetTabData(index);
    if (!data)
        return false;
    name = data->GetName();
    return true;
}

// disabled children (the active tab) still count as hits
UIWidget *UITabbedPane::GetWidgetFromPoint(const UIPoint &pt, bool) const { return UIPage::GetWidgetFromPoint(pt, false); }

UIButton *UITabbedPane::GetTabButton(long index) { return getChildByIndex(GetChildrenRef(), index); }
long UITabbedPane::FindTabIndex(const UIButton &button) { return getChildIndex(GetChildrenRef(), &button); }

void UITabbedPane::SetButtonIcon(int index, UIBaseObject *icon)
{
    UIData *const data = GetTabData(index);
    if (data)
    {
        mIgnoreDataChange = true;
        data->SetPropertyNarrow(UITabbedPane::DataProperties::DATA_ICON_PATH, icon ? icon->GetFullPath() : std::string());
        mIgnoreDataChange = false;
    }
    UIButton *const button = GetTabButton(index);
    if (button)
        button->SetPropertyNarrow(UITabbedPane::DataProperties::DATA_ICON_PATH, icon ? icon->GetFullPath() : std::string());
    LayoutButtons();
}

void UITabbedPane::SetButtonIconColor(int index, const UIColor &color)
{
    UIData *const data = GetTabData(index);
    if (data)
    {
        mIgnoreDataChange = true;
        data->SetPropertyColor(UITabbedPane::DataProperties::DATA_ICON_COLOR, color);
        mIgnoreDataChange = false;
    }
    UIButton *const button = GetTabButton(index);
    if (button)
        button->SetIconColor(color);
}

void UITabbedPane::SetButtonText(int index, const UIString &text)
{
    UIData *const data = GetTabData(index);
    if (data)
    {
        mIgnoreDataChange = true;
        data->SetProperty(UITabbedPane::DataProperties::LocalText, text);
        mIgnoreDataChange = false;
    }
    UIButton *const button = GetTabButton(index);
    if (button)
        button->SetText(text);
    LayoutButtons();
}

UIData *UITabbedPane::AppendTab(const UIString &localLabel, UIWidget *tabTarget)
{
    if (!mDataSource)
        return nullptr;
    mDirtySemaphore = true;
    UIData *const data = new UIData;
    data->SetProperty(UITabbedPane::DataProperties::DATA_NAME, localLabel);
    data->SetProperty(UITabbedPane::DataProperties::LocalText, localLabel);
    if (tabTarget)
        data->SetPropertyNarrow(UITabbedPane::DataProperties::DATA_TARGET, tabTarget->GetFullPath());
    mDataSource->AddChild(data);
    return data;
}

void UITabbedPane::Clear()
{
    if (mDataSource)
        mDataSource->Clear();
    mDirtySemaphore = true;
}

UIWidget *UITabbedPane::GetActiveWidget() const
{
    if (mTargetPage && mDataSource)
    {
        UIData *const data = mDataSource->GetChildByPosition(static_cast<unsigned long>(mActiveTab));
        if (data)
        {
            UIString target;
            if (data->GetProperty(UITabbedPane::DataProperties::DATA_TARGET, target))
                return static_cast<UIWidget *>(mTargetPage->GetObjectFromPath(target, TUIWidget));
        }
    }
    return nullptr;
}
