// UIPopupMenu.cpp -- see UIPopupMenu.h.
#include "UIPopupMenu.h"

#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIClock.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIImage.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPopupMenuStyle.h"
#include "UIRectangleStyle.h"
#include "UIUtils.h"
#include "UIWidgetRectangleStyles.h"

#include <algorithm>
#include <vector>

const char *const UIPopupMenu::TypeName = "PopupMenu";   // string

static_assert(TUIPopupMenu == 0x1a && TUIPopupMenuStyle == 0x32 && TUIDataSourceContainer == 0x5c && TUIDataSource == 7 && TUIImage == 0x16,
              "ids hard-coded in UIPopupMenu");

// the static UILowerString initialisers
const UILowerString UIPopupMenu::PropertyName::DataSource("DataSource");
const UILowerString UIPopupMenu::PropertyName::Style("Style");
const UILowerString UIPopupMenu::DataProperties::Text("Text");
const UILowerString UIPopupMenu::DataProperties::LocalText("LocalText");
const UILowerString UIPopupMenu::DataProperties::SubMenu("SubMenu");
const UILowerString UIPopupMenu::DataProperties::Opacity("Opacity");
const UILowerString UIPopupMenu::DataProperties::IsLabel("IsLabel");

namespace
{
    // An original defect is kept: the IsA test is applied to the widget itself on every step, so a widget that is not a page gets no owner and a
    // page gets its topmost ancestor.
    UIBaseObject *rootPageOf(const UIBaseObject *widget)
    {
        UIBaseObject *parent = widget ? const_cast<UIBaseObject *>(widget->GetParent()) : nullptr;
        UIBaseObject *result = nullptr;
        while (parent)
        {
            if (widget->IsA(TUIPage))
                result = parent;
            parent = parent->GetParent();
        }
        return result;
    }
}

UIBaseObject *UIPopupMenu::findRootPage(const UIBaseObject *widget) { return rootPageOf(widget); }

UIPopupMenu *UIPopupMenu::CreatePopupMenu(UIWidget &widget)
{
    // UIWidget::FindPopupStyle: the PopupStyle reference (+e4, only ever a UIPopupMenuStyle: UIWidget::SetProperty resolves it with that type)
    // of the widget, else of the nearest parent widget that has one
    UIBaseObject *popupStyle = nullptr;
    for (const UIWidget *w = &widget; w && !popupStyle; w = w->GetParentWidget())
        popupStyle = w->GetPopupStyle();
    if (!popupStyle)
        return nullptr;
    UIPopupMenu *const popup = new UIPopupMenu(static_cast<UIPage *>(rootPageOf(&widget)));
    popup->SetStyle(static_cast<UIPopupMenuStyle *>(popupStyle));
    return popup;
}

UIPopupMenu::UIPopupMenu()
    : UIPage(), UIEventCallback(), UINotification(), mOwningPage(nullptr), mStyle(nullptr), mDataSourceContainer(nullptr), mSelectedName(),
      mMinimumDesiredWidth(0), mSelectedIndex(0), mPopupLocation(0, 0), mSubMenu(nullptr), mSubMenuButton(nullptr), mHoverButton(nullptr),
      mHoverCountDown(0), mPopupButtonBehavior(true), mOffset(0, 0), mButtonWasPressed(false)
{
    UIClock::gUIClock().ListenPerFrame(static_cast<UINotification *>(this));
}

UIPopupMenu::UIPopupMenu(UIPage *owningPage)
    : UIPage(), UIEventCallback(), UINotification(), mOwningPage(owningPage), mStyle(nullptr), mDataSourceContainer(nullptr), mSelectedName(),
      mMinimumDesiredWidth(0), mSelectedIndex(0), mPopupLocation(0, 0), mSubMenu(nullptr), mSubMenuButton(nullptr), mHoverButton(nullptr),
      mHoverCountDown(0), mPopupButtonBehavior(true), mOffset(0, 0), mButtonWasPressed(false)
{
    UIClock::gUIClock().ListenPerFrame(static_cast<UINotification *>(this));
}

UIPopupMenu::~UIPopupMenu()
{
    UIClock::gUIClock().StopListening(static_cast<UINotification *>(this));
    SetStyle(nullptr);
    SetDataSourceContainer(nullptr);
    SetSubMenu(nullptr, nullptr);
    SetHoverButton(nullptr);
}

bool UIPopupMenu::IsA(const UITypeID type) const { return type == TUIPopupMenu || UIPage::IsA(type); }
const char *UIPopupMenu::GetTypeName() const { return TypeName; }
UIBaseObject *UIPopupMenu::Clone() const { return new UIPopupMenu(mOwningPage); }
UIStyle *UIPopupMenu::GetStyle() const { return mStyle; }

void UIPopupMenu::SetStyle(UIPopupMenuStyle *style)
{
    RemoveProperty(UIPopupMenu::PropertyName::Style);
    if (style != mStyle)
        AttachMember(mStyle, style);
    RecreateButtons();
}

void UIPopupMenu::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(UIPopupMenu::PropertyName::DataSource);
    out.push_back(UIPopupMenu::PropertyName::Style);
    UIWidget::GetLinkPropertyNames(out);
}

void UIPopupMenu::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(UIPopupMenu::PropertyName::DataSource);
    out.push_back(UIPopupMenu::PropertyName::Style);
    UIPage::GetPropertyNames(out, forCopy);
}

bool UIPopupMenu::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == UIPopupMenu::PropertyName::DataSource)
    {
        UIDataSourceContainer *const container = static_cast<UIDataSourceContainer *>(GetObjectFromPath(value, TUIDataSourceContainer));
        if (container || value.empty())
        {
            SetDataSourceContainer(container);
            return true;
        }
    }
    else if (name == UIPopupMenu::PropertyName::Style)
    {
        UIPopupMenuStyle *const style = static_cast<UIPopupMenuStyle *>(GetObjectFromPath(value, TUIPopupMenuStyle));
        if (style || value.empty())
        {
            SetStyle(style);
            return true;
        }
    }
    return UIPage::SetProperty(name, value);
}

bool UIPopupMenu::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == UIPopupMenu::PropertyName::DataSource)
    {
        if (mDataSourceContainer)
        {
            GetPathTo(value, static_cast<const UIBaseObject *>(mDataSourceContainer));
            return true;
        }
    }
    else if (name == UIPopupMenu::PropertyName::Style && mStyle)
    {
        GetPathTo(value, mStyle);
        return true;
    }
    return UIPage::GetProperty(name, value);
}

void UIPopupMenu::Link()
{
    UIPage::Link();
    if (mStyle)
        mStyle->Link();
    RecreateButtons();
}

bool UIPopupMenu::ProcessMessage(const UIMessage &msg)
{
    mButtonWasPressed = false;
    if (UIPage::ProcessMessage(msg))
        return true;
    if (mButtonWasPressed)
        return false;
    if (msg.Type == UIMessage::RightMouseDown || msg.Type == UIMessage::RightMouseUp)
        return GetWidgetFromPoint(msg.MouseCoords, true) == nullptr;   // a right click on a disabled button is swallowed
    return msg.Type == UIMessage::LeftMouseDoubleClick || msg.Type == UIMessage::MiddleMouseDoubleClick || msg.Type == UIMessage::RightMouseDoubleClick;
}

bool UIPopupMenu::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (!mDataSourceContainer || context->GetParent() != this || !context->IsA(TUIButton))
        return true;
    UIButton *const button = static_cast<UIButton *>(context);
    if (msg.Type == UIMessage::ContextRequest)
    {
        if (msg.Data != 0)
            return true;
        spawnSubMenu(*button);
        return false;
    }
    if (button->IsContextCapable(true) && (msg.Type == UIMessage::RightMouseDown || msg.Type == UIMessage::RightMouseUp))
        return false;
    if (msg.Type == UIMessage::LeftMouseDoubleClick || msg.Type == UIMessage::MiddleMouseDoubleClick || msg.Type == UIMessage::RightMouseDoubleClick)
        return false;
    return true;
}

void UIPopupMenu::OnHoverIn(UIWidget *context)
{
    if (!mDataSourceContainer || context->GetParent() != this || !context->IsA(TUIButton))
        return;
    UIButton *const button = static_cast<UIButton *>(context);
    if (GetButtonIndex(button) >= 0)
        SetHoverButton(button);
}

void UIPopupMenu::OnHoverOut(UIWidget *context)
{
    if (!mDataSourceContainer || context->GetParent() != this || !context->IsA(TUIButton))
        return;
    UIButton *const button = static_cast<UIButton *>(context);
    if (GetButtonIndex(button) >= 0 && button == mHoverButton)
        SetHoverButton(nullptr);
}

void UIPopupMenu::OnButtonPressed(UIWidget *context)
{
    mButtonWasPressed = true;
    UIButton *const button = static_cast<UIButton *>(context);
    if (button->IsContextCapable(true))
    {
        spawnSubMenu(*button);
        return;
    }
    mSelectedName = button->GetName();
    mSelectedIndex = GetButtonIndex(button);
    SendCallback(&UIEventCallback::OnPopupMenuSelection, UILowerString::null);
}

void UIPopupMenu::OnPopupMenuSelection(UIWidget *context)
{
    if (context == mSubMenu)
    {
        mSelectedName = mSubMenu->GetSelectedName();
        mSelectedIndex = GetButtonIndex(mSubMenuButton);
        SendCallback(&UIEventCallback::OnPopupMenuSelection, UILowerString::null);
    }
}

long UIPopupMenu::GetItemCount() const { return mDataSourceContainer ? static_cast<long>(mDataSourceContainer->GetChildCount()) : 0; }

// the menu does not listen to the container: the 2005 code never registers, so Notify's container branch is only reachable by a caller that does
void UIPopupMenu::SetDataSourceContainer(UIDataSourceContainer *container)
{
    RemoveProperty(UIPopupMenu::PropertyName::DataSource);
    if (container != mDataSourceContainer)
        AttachMember(mDataSourceContainer, container);
    RecreateButtons();
}

void UIPopupMenu::SetSubMenu(UIPopupMenu *popup, UIButton *button)
{
    if (mSubMenuButton && mSubMenuButton != button)
    {
        mSubMenuButton->SetIsToggleButton(false);
        mSubMenuButton->SetIsToggleDown(false);
    }
    if (mSubMenu)
        mSubMenu->RemoveCallback(static_cast<UIEventCallback *>(this));
    if (popup)
        popup->AddCallback(static_cast<UIEventCallback *>(this));
    if (popup != mSubMenu)
        AttachMember(mSubMenu, popup);
    if (button != mSubMenuButton)
        AttachMember(mSubMenuButton, button);
    if (button)
    {
        button->SetIsToggleButton(true);
        button->SetIsToggleDown(true);
    }
}

void UIPopupMenu::SetHoverButton(UIButton *button)
{
    if (button == mHoverButton)
        return;
    AttachMember(mHoverButton, button);
    if (mSubMenu && button)
    {
        UIMenuContext::PopContextWidgets(mSubMenu);
        SetSubMenu(nullptr, nullptr);
    }
    mHoverCountDown = 10;
}

void UIPopupMenu::RecreateButtons()
{
    // remember the chain of open sub menus (by the name of the button that opened each)
    std::vector<std::string> oldSubMenuButtonNames;
    if (mSubMenu && mSubMenuButton)
    {
        UIPopupMenu *current = this;
        while (current && current->mSubMenu && current->mSubMenuButton)
        {
            oldSubMenuButtonNames.push_back(current->mSubMenuButton->GetName());
            current = current->mSubMenu;
        }
        UIMenuContext::PopContextWidgets(mSubMenu);
    }
    SetSubMenu(nullptr, nullptr);
    SetPackDirty(true);

    {
        UIObjectList children;
        GetChildren(children);
        for (UIObjectList::iterator it = children.begin(); it != children.end(); ++it)
        {
            if ((*it)->IsA(TUIButton))
                static_cast<UIButton *>(*it)->RemoveCallback(static_cast<UIEventCallback *>(this));
            RemoveChild(*it);
        }
    }

    if (!mDataSourceContainer || !mStyle)
        return;

    // copy the style's background rectangle styles onto the menu (as path properties)
    {
        const UIWidgetRectangleStyles &rectangleStyles = *mStyle->GetRectangleStyles();
        for (int i = 0; i < UIWidgetRectangleStyles::S_Count; ++i)
        {
            UIString path;
            UIRectangleStyle *const rectangleStyle = rectangleStyles.GetStyleAt(i);
            if (rectangleStyle)
                GetPathTo(path, rectangleStyle);
            if (i < UIWidgetRectangleStyles::S_Text)
                SetProperty(UIWidgetRectangleStyles::GetPropertyName(i), path);
        }
    }
    SetBackgroundOpacity(mStyle->GetBackgroundOpacity());

    UIButtonStyle *const buttonStyle = mStyle->GetButtonStyle();
    if (!buttonStyle)
        return;
    UIButtonStyle *labelStyle = mStyle->GetButtonStyleLabel();
    if (!labelStyle)
        labelStyle = buttonStyle;

    const UIDataSourceContainer::DataSourceBaseList &sources = mDataSourceContainer->GetDataSourceBaseList();
    for (UIDataSourceContainer::DataSourceBaseList::const_iterator it = sources.begin(); it != sources.end(); ++it)
    {
        if (!(*it)->IsA(TUIDataSource))
            break;
        UIDataSource *const source = static_cast<UIDataSource *>(*it);
        UIButton *const button = new UIButton;
        button->SetIsPopupButton(mPopupButtonBehavior);
        UIString dummy;
        if (source->GetProperty(UIPopupMenu::DataProperties::SubMenu, dummy))
        {
            button->SetContextCapable(true, true);
            button->SetIsPopupEatPress(true);
        }
        else
            button->SetIsAllMouseButtons(true);
        button->AddCallback(static_cast<UIEventCallback *>(this));
        button->SetStyle(buttonStyle);
        button->SetName(source->GetName());

        UIString text;
        if (!source->GetProperty(UIPopupMenu::DataProperties::LocalText, text) && !source->GetProperty(UIPopupMenu::DataProperties::Text, text))
            text.clear();
        bool isLabel = false;
        if (source->GetPropertyBoolean(UIPopupMenu::DataProperties::IsLabel, isLabel))
        {
            button->SetGetsInput(false);
            button->SetStyle(labelStyle);
        }
        float opacity = 1.0f;
        if (source->GetPropertyFloat(UIPopupMenu::DataProperties::Opacity, opacity))
            button->SetOpacity(opacity);
        bool enabled = false;
        if (source->GetPropertyBoolean(UILowerString("Enabled"), enabled))
            button->SetEnabled(enabled);
        else
            button->SetEnabled(true);
        button->SetText(text);
        button->SetTransient(true);
        AddChild(button);

        if (button->IsContextCapable(true))
        {
            UIImage *const image = new UIImage;
            image->SetVisible(true);
            image->SetStyle(mStyle->GetIconSubmenu());
            AddChild(image);
        }
    }

    LayoutButtons();

    // restore the open sub menus
    if (!oldSubMenuButtonNames.empty())
    {
        UIPopupMenu *current = this;
        for (size_t i = 0; current && i < oldSubMenuButtonNames.size(); ++i)
        {
            UIButton *const button = static_cast<UIButton *>(current->GetObjectFromPath(oldSubMenuButtonNames[i].c_str(), TUIButton));
            if (!button)
                break;
            current->spawnSubMenu(*button);
            current = current->mSubMenu;
            if (current)
                current->RecreateButtons();
        }
    }
}

void UIPopupMenu::LayoutButtons()
{
    if (!mStyle)
        return;
    UIButtonStyle *const buttonStyle = mStyle->GetButtonStyle();
    if (!buttonStyle)
        return;
    long maxWidth = mMinimumDesiredWidth;
    const long itemHeight = mStyle->GetItemHeight();
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        UISize size(0, 0);
        if (static_cast<UIButton *>(*it)->GetDesiredSize(size))
            maxWidth = std::max(maxWidth, static_cast<long>(size.x + size.y * 2));
    }
    const UIRect &margin = buttonStyle->GetTextMargin(UIButtonStyle::S_Normal);
    long iconWidth = margin.right - 2;
    long iconHeight = (itemHeight - margin.bottom) - margin.top;
    iconWidth = std::min(iconWidth, iconHeight);
    iconHeight = iconWidth;
    const UISize iconSize(static_cast<int>(iconWidth), static_cast<int>(iconHeight));

    UIPoint position(0, 0);
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it, position.y += static_cast<int>(itemHeight))
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        UIButton *const button = static_cast<UIButton *>(*it);
        button->SetLocation(position);
        button->SetSize(UISize(static_cast<int>(maxWidth), static_cast<int>(itemHeight)));
        if (button->IsContextCapable(true))
        {
            ++it;   // the arrow image that follows the button
            if (it == children.end())
                break;
            if ((*it)->IsA(TUIImage))
            {
                UIImage *const image = static_cast<UIImage *>(*it);
                image->SetSize(iconSize);
                image->SetLocation(UIPoint(static_cast<int>(position.x + maxWidth - iconSize.x - 2), static_cast<int>(position.y + (itemHeight - iconSize.y) / 2)));
            }
        }
    }
    SetMaximumSize(UISize(16384, 16384));
    SetMinimumSize(UISize(0, 0));
    const UISize size(static_cast<int>(maxWidth), position.y);
    SetMaximumSize(size);
    SetMinimumSize(size);
    SetMaximumSize(size);
}

void UIPopupMenu::Notify(UINotificationServer *notifying, UIBaseObject *, UINotification::Code code)
{
    if (mDataSourceContainer && notifying == static_cast<UINotificationServer *>(mDataSourceContainer))
    {
        if (code == UINotification::ChildAdded || code == UINotification::ChildRemoved || code == UINotification::ChildChanged)
            RecreateButtons();
        return;
    }
    if (mHoverButton && mHoverCountDown > 0)
    {
        mHoverCountDown -= static_cast<long>(UIClock::gUIClock().GetLastFrameTime());
        if (mHoverCountDown <= 0)
            spawnSubMenu(*mHoverButton);
    }
}

const UIDataSource *UIPopupMenu::GetSelectedData() const
{
    if (!mDataSourceContainer)
        return nullptr;
    UIDataSourceBase *const base = mDataSourceContainer->GetChildByPositionLinear(static_cast<unsigned long>(mSelectedIndex));
    return base && base->IsA(TUIDataSource) ? static_cast<UIDataSource *>(base) : nullptr;
}

UIDataSource *UIPopupMenu::AddItem(const std::string &name, const UIString &localLabel)
{
    UIDataSource *const source = AddItem(name, name);
    if (source)
    {
        source->SetProperty(UIPopupMenu::DataProperties::Text, localLabel);
        source->SetProperty(UIPopupMenu::DataProperties::LocalText, localLabel);
    }
    return source;
}

UIDataSource *UIPopupMenu::AddItem(const std::string &name, const std::string &globalLabel)
{
    if (!mDataSourceContainer)
    {
        UIDataSourceContainer *const container = new UIDataSourceContainer;
        container->SetName("DefaultDataSource");
        SetDataSourceContainer(container);
    }
    UIDataSource *const source = new UIDataSource;
    source->SetName(name);
    source->SetProperty(UIPopupMenu::DataProperties::Text, UIUnicode::narrowToWide(globalLabel));
    mDataSourceContainer->AddChild(source);
    return source;
}

void UIPopupMenu::ClearItems()
{
    if (mDataSourceContainer)
        mDataSourceContainer->Clear();
}

void UIPopupMenu::SetMinimumDesiredWidth(long width)
{
    mMinimumDesiredWidth = width;
    LayoutButtons();
}

long UIPopupMenu::GetButtonIndex(const UIButton *button) const
{
    long count = 0;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        if (static_cast<const UIBaseObject *>(button) == *it)
            return count;
        ++count;
    }
    return -1;
}

void UIPopupMenu::SetPopupLocation(const UIPoint &location) { mPopupLocation = location; }

void UIPopupMenu::spawnSubMenu(UIButton &button)
{
    const long index = GetButtonIndex(&button);
    if (index < 0)
        return;
    UIDataSourceBase *const base = mDataSourceContainer->GetChildByPositionLinear(static_cast<unsigned long>(index));
    if (!base || !base->IsA(TUIDataSource))
        return;
    std::string subMenu;
    base->GetPropertyNarrow(UIPopupMenu::DataProperties::SubMenu, subMenu);
    if (subMenu.empty())
        return;
    if (mSubMenu)
    {
        UIMenuContext::PopContextWidgets(mSubMenu);
        SetSubMenu(nullptr, nullptr);
    }
    UIDataSourceContainer *const container = static_cast<UIDataSourceContainer *>(base->GetObjectFromPath(subMenu.c_str(), TUIDataSourceContainer));
    if (!container)
        return;
    UIPopupMenu *const popup = new UIPopupMenu(static_cast<UIPage *>(rootPageOf(&button)));
    popup->SetName(UIUnicode::wideToNarrow(button.GetLocalText()));
    popup->SetStyle(mStyle);
    popup->SetDataSourceContainer(container);
    UIPoint location = button.GetWorldLocation();
    const int height = button.GetSize().y;
    location.y += height / 4;
    location.x = (location.x + button.GetSize().x) - height / 2;
    popup->SetLocation(location);
    UIMenuContext::PushContextWidget(popup, 0, true);
    SetSubMenu(popup, &button);
}

void UIPopupMenu::SetOffsetIndex(int offsetIndex)
{
    mOffset.x = 0;
    if (mStyle)
    {
        const long itemHeight = mStyle->GetItemHeight();
        mOffset.y = static_cast<int>(-(itemHeight * offsetIndex) - itemHeight / 2);
    }
    else
        mOffset.y = 0;
}
