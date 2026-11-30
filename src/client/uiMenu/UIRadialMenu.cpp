// UIRadialMenu.cpp -- see UIRadialMenu.h.
#include "UIRadialMenu.h"

#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIClock.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UINamespace.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIRadialMenuStyle.h"
#include "UIUtils.h"

#include <algorithm>
#include <cmath>

const char *const UIRadialMenu::TypeName = "RadialMenu";   // string

static_assert(TUIRadialMenu == 0x1c && TUIRadialMenuStyle == 0x34 && TUIDataSource == 7 && TUINamespace == 1 && TUIWidget == 0x0b && TUIDataSourceContainer == 0x5c,
              "ids hard-coded in UIRadialMenu");

// the static UILowerString initialisers
const UILowerString UIRadialMenu::PropertyName::DataSource("DataSource");
const UILowerString UIRadialMenu::PropertyName::Style("Style");
const UILowerString UIRadialMenu::PropertyName::PopupDataNamespace("PopupDataNamespace");
const UILowerString UIRadialMenu::PropertyName::RadialCenterPrototype("RadialCenterPrototype");
const UILowerString UIRadialMenu::PropertyName::RadialCenterMargin("RadialCenterMargin");
const UILowerString UIRadialMenu::DataPropertyName::Text("Text");
const UILowerString UIRadialMenu::DataPropertyName::Icon("Icon");

namespace
{
    // the table: the style slot (BST) of the n-th button: N NE E SE S SW W NW, clockwise from the top
    const int kButtonStyleTypes[UIRadialMenuStyle::BST_NumButtonStyles] = { 1, 2, 3, 4, 5, 6, 7, 0 };
    const float kRecip = 0.125f;   // written by the static initialiser

    UILowerString nameOpacity() { return UILowerString("Opacity"); }
    UILowerString nameEnabled() { return UILowerString("Enabled"); }
}

UIRadialMenu::UIRadialMenu()
    : UIPage(), UIEventCallback(), UINotification(), mStyle(nullptr), mDataSource(nullptr), mSelectedName(), mHoverButtonIndex(-1), mHoverButtonTime(0),
      mLastNotifyTime(0), mPopupMenuVanishTime(0), mPopupButtonIndex(-1), mPopupMenu(nullptr), mPopupDataNamespace(nullptr), mRecursionGuard(false),
      mRadialCenterWidget(nullptr), mRadialCenterMargin(0, 0, 0, 0)
{
    AddCallback(static_cast<UIEventCallback *>(this));
    if (IsVisible())
        UIClock::gUIClock().ListenPerFrame(static_cast<UINotification *>(this));
    SetSelectable(true);
    SetPropertyBoolean(UILowerString("TextOpacityRelativeApply"), true);
    SetPropertyFloat(UILowerString("TextOpacityRelativeMin"), 1.0f);
}

UIRadialMenu::~UIRadialMenu()
{
    RemoveCallback(static_cast<UIEventCallback *>(this));
    UIClock::gUIClock().StopListening(static_cast<UINotification *>(this));
    SetStyle(nullptr);
    SetDataSource(nullptr);
    SetPopupMenu(nullptr);
    SetPopupDataNamespace(nullptr);
    SetRadialCenterPrototype(nullptr);
}

bool UIRadialMenu::IsA(const UITypeID type) const { return type == TUIRadialMenu || UIPage::IsA(type); }
const char *UIRadialMenu::GetTypeName() const { return TypeName; }
UIBaseObject *UIRadialMenu::Clone() const { return new UIRadialMenu; }
UIStyle *UIRadialMenu::GetStyle() const { return mStyle; }
void UIRadialMenu::Render(UICanvas &canvas) const { UIPage::Render(canvas); }

// digit keys press the matching button (and the 2005 code reports "not handled" even then)
bool UIRadialMenu::ProcessMessage(const UIMessage &msg)
{
    if (UIPage::ProcessMessage(msg))
        return true;
    UIMenuContext::SetKeystrokePopsContext(false);
    if (msg.Type == UIMessage::Character && msg.Keystroke >= '1' && msg.Keystroke <= '9')
    {
        const int index = msg.Keystroke - '1';
        int i = 0;
        const UIObjectList &children = GetChildrenRef();
        for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            if ((*it)->IsA(TUIButton))
            {
                if (i++ == index)
                {
                    static_cast<UIButton *>(*it)->Press();
                    break;
                }
            }
        }
    }
    return false;
}

void UIRadialMenu::SetStyle(UIRadialMenuStyle *style)
{
    if (mStyle)
        static_cast<UINotificationServer *>(mStyle)->StopListening(static_cast<UINotification *>(this));
    if (style != mStyle)
        AttachMember(mStyle, style);
    if (mStyle)
        static_cast<UINotificationServer *>(mStyle)->Listen(static_cast<UINotification *>(this));
    RecreateButtons();
}

void UIRadialMenu::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(UIRadialMenu::PropertyName::DataSource);
    out.push_back(UIRadialMenu::PropertyName::PopupDataNamespace);
    out.push_back(UIRadialMenu::PropertyName::RadialCenterPrototype);
    out.push_back(UIRadialMenu::PropertyName::Style);
    UIWidget::GetLinkPropertyNames(out);   // UIPage has no override of its own
}

void UIRadialMenu::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(UIRadialMenu::PropertyName::DataSource);
    out.push_back(UIRadialMenu::PropertyName::PopupDataNamespace);
    out.push_back(UIRadialMenu::PropertyName::RadialCenterMargin);
    out.push_back(UIRadialMenu::PropertyName::RadialCenterPrototype);
    out.push_back(UIRadialMenu::PropertyName::Style);
    UIPage::GetPropertyNames(out, forCopy);
}

bool UIRadialMenu::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == UIRadialMenu::PropertyName::DataSource)
    {
        UIDataSource *const source = static_cast<UIDataSource *>(GetObjectFromPath(value, TUIDataSource));
        if (source || value.empty())
        {
            SetDataSource(source);
            return true;
        }
    }
    else if (name == UIRadialMenu::PropertyName::Style)
    {
        UIRadialMenuStyle *const style = static_cast<UIRadialMenuStyle *>(GetObjectFromPath(value, TUIRadialMenuStyle));
        if (style || value.empty())
        {
            SetStyle(style);
            return true;
        }
    }
    else if (name == UIRadialMenu::PropertyName::PopupDataNamespace)
    {
        UINamespace *const ns = static_cast<UINamespace *>(GetObjectFromPath(value, TUINamespace));
        if (ns || value.empty())
        {
            SetPopupDataNamespace(ns);
            return true;
        }
    }
    else if (name == UIRadialMenu::PropertyName::RadialCenterMargin)
    {
        if (UIUtils::ParseRect(value, mRadialCenterMargin))
        {
            LayoutButtons();
            return true;
        }
        return false;
    }
    else if (name == UIRadialMenu::PropertyName::RadialCenterPrototype)
    {
        UIWidget *const widget = static_cast<UIWidget *>(GetObjectFromPath(value, TUIWidget));
        if (widget)
            SetRadialCenterPrototype(widget);
    }
    return UIPage::SetProperty(name, value);
}

bool UIRadialMenu::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == UIRadialMenu::PropertyName::DataSource)
    {
        if (mDataSource)
        {
            GetPathTo(value, reinterpret_cast<const UIBaseObject *>(mDataSource));
            return true;
        }
    }
    else if (name == UIRadialMenu::PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
    }
    else if (name == UIRadialMenu::PropertyName::PopupDataNamespace)
    {
        if (mPopupDataNamespace)
        {
            GetPathTo(value, mPopupDataNamespace);
            return true;
        }
    }
    else if (name == UIRadialMenu::PropertyName::RadialCenterMargin)
        return UIUtils::FormatRect(value, mRadialCenterMargin);
    return UIPage::GetProperty(name, value);
}

void UIRadialMenu::Link()
{
    UIPage::Link();
    if (mStyle)
        mStyle->Link();
    RecreateButtons();
}

// the pointer entering a button of the menu selects it as the hover button; leaving it clears the hover state
bool UIRadialMenu::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context->GetParent() != this)
        return true;
    if (msg.Type == UIMessage::MouseEnter)
    {
        mHoverButtonTime = 0;
        mHoverButtonIndex = 0;
        const UIObjectList &children = GetChildrenRef();
        for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            if (*it == context)
                return true;
            if ((*it)->IsA(TUIButton))
                ++mHoverButtonIndex;
        }
        mHoverButtonIndex = -1;
    }
    else if (msg.Type == UIMessage::MouseExit)
    {
        mHoverButtonTime = 0;
        mPopupMenuVanishTime = 0;
        mHoverButtonIndex = -1;
    }
    return true;
}

void UIRadialMenu::OnButtonPressed(UIWidget *context)
{
    mSelectedName = context->GetName();
    SendCallback(&UIEventCallback::OnPopupMenuSelection, UILowerString::null);
}

// selections of the pop-up are forwarded (once: the guard stops the recursion)
void UIRadialMenu::OnPopupMenuSelection(UIWidget *context)
{
    if (context == mPopupMenu && !mRecursionGuard)
    {
        mRecursionGuard = true;
        SendCallback(&UIEventCallback::OnPopupMenuSelection, context, UILowerString::null);
        mRecursionGuard = false;
    }
}

void UIRadialMenu::OnShow(UIWidget *context)
{
    if (context == this)
        UIClock::gUIClock().ListenPerFrame(static_cast<UINotification *>(this));
}

void UIRadialMenu::OnHide(UIWidget *context)
{
    if (context == this)
        UIClock::gUIClock().StopListening(static_cast<UINotification *>(this));
}

long UIRadialMenu::GetItemCount() const { return mDataSource ? static_cast<long>(mDataSource->GetChildCount()) : 0; }

// no equality test: the listener / reference are taken before the old ones are dropped
void UIRadialMenu::SetDataSource(UIDataSource *source)
{
    if (source)
    {
        static_cast<UINotificationServer *>(source)->Listen(static_cast<UINotification *>(this));
        source->Attach(this);
    }
    if (mDataSource)
    {
        static_cast<UINotificationServer *>(mDataSource)->StopListening(static_cast<UINotification *>(this));
        mDataSource->Detach(this);
    }
    mDataSource = source;
    RecreateButtons();
}

void UIRadialMenu::RecreateButtons()
{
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

    UIObjectList dataList;
    mDataSource->GetChildren(dataList);
    int index = 0;
    for (UIObjectList::iterator it = dataList.begin(); it != dataList.end() && index < UIRadialMenuStyle::BST_NumButtonStyles; ++it, ++index)
    {
        UIBaseObject *const data = *it;
        const UIRadialMenuStyle::ButtonStyleType type = static_cast<UIRadialMenuStyle::ButtonStyleType>(kButtonStyleTypes[index]);

        UIButton *const button = new UIButton;
        button->SetStyle(mStyle->GetButtonStyle(type));
        button->SetIsPopupButton(true);
        button->SetIsAllMouseButtons(true);
        button->AddCallback(static_cast<UIEventCallback *>(this));
        button->SetName(data->GetName());

        UIString text;
        if (!data->GetProperty(DataPropertyName::Text, text))
            text = UIUnicode::narrowToWide("UNNAMED");
        float opacity = 1.0f;
        if (data->GetPropertyFloat(nameOpacity(), opacity))
            button->SetOpacity(opacity);
        bool enabled = false;
        if (data->GetPropertyBoolean(nameEnabled(), enabled))
            button->SetEnabled(enabled);
        else
            button->SetEnabled(true);
        UIString iconPath;
        if (data->GetProperty(DataPropertyName::Icon, iconPath))
            button->SetProperty(UIButton::PropertyName::Icon, iconPath);
        button->SetText(text);
        button->SetTransient(true);
        AddChild(button);
        button->Link();
    }
    LayoutButtons();
}

void UIRadialMenu::LayoutButtons()
{
    if (!mStyle)
        return;
    const UIObjectList &children = GetChildrenRef();
    const long radius = mStyle->GetItemRadius();
    UIRect rect(static_cast<int>(-radius), static_cast<int>(-radius), static_cast<int>(radius + 1), static_cast<int>(radius + 1));

    if (mRadialCenterWidget)
    {
        mRadialCenterWidget->Center(true, true);
        mRadialCenterWidget->SetVisible(true);
        const UISize centerSize(static_cast<int>(radius * 2), static_cast<int>(radius * 2));
        mRadialCenterWidget->SetMaximumSize(centerSize);
        mRadialCenterWidget->SetMinimumSize(centerSize);
        mRadialCenterWidget->SetMaximumSize(centerSize);
        mRadialCenterWidget->SetSize(centerSize);
    }

    const float fRadius = static_cast<float>(radius);
    int buttonIndex = 0;
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        UIButton *const button = static_cast<UIButton *>(*it);
        if (!button->IsVisible() || buttonIndex > 7)
            break;
        const int type = kButtonStyleTypes[buttonIndex];
        // pi/2 - 2 pi i / 8 evaluated in single precision (the retail x87 runs with a 24-bit mantissa)
        const float a = static_cast<float>(buttonIndex) * 3.1415927f;
        const float angle = 1.5707964f - (a + a) * kRecip;

        UISize desired(0, 0);
        button->GetDesiredSize(desired);
        button->SetSize(desired);
        const UISize size = button->GetSize();
        UIPoint location(0, 0);
        if (type == UIRadialMenuStyle::BST_N)
        {
            location.x = -(size.x / 2);
            location.y = static_cast<int>(-(size.y + radius));
        }
        else if (type == UIRadialMenuStyle::BST_S)
        {
            location.x = -(size.x / 2);
            location.y = static_cast<int>(radius);
        }
        else if (type == UIRadialMenuStyle::BST_E)
        {
            location.x = static_cast<int>(radius);
            location.y = -(size.y / 2);
        }
        else if (type == UIRadialMenuStyle::BST_W)
        {
            location.x = static_cast<int>(-(size.x + radius));
            location.y = -(size.y / 2);
        }
        else
        {
            location.x = static_cast<int>(static_cast<float>(std::cos(static_cast<double>(angle)) * static_cast<double>(fRadius)));
            location.y = -static_cast<int>(static_cast<float>(std::sin(static_cast<double>(angle)) * static_cast<double>(fRadius)));
            if (location.x < 0)
                location.x -= size.x;
            if (location.y < 0)
                location.y -= size.y;
        }
        button->SetLocation(location);

        const UIRect buttonRect = button->GetRect();
        rect.left = std::min(buttonRect.left, rect.left);
        rect.top = std::min(buttonRect.top, rect.top);
        rect.right = std::max(buttonRect.right, rect.right);
        rect.bottom = std::max(buttonRect.bottom, rect.bottom);
        ++buttonIndex;
    }

    // make the box symmetric about the centre
    rect.left = std::min(rect.left, -rect.right);
    rect.right = std::max(rect.right, -rect.left);
    rect.top = std::min(rect.top, -rect.bottom);
    rect.bottom = std::max(rect.bottom, -rect.top);

    const UISize boxSize(rect.right - rect.left, rect.bottom - rect.top);
    SetMaximumSize(boxSize);
    SetMinimumSize(boxSize);
    SetMaximumSize(boxSize);
    SetSize(boxSize);

    if (mRadialCenterWidget)
        mRadialCenterWidget->Center(true, true);

    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        UIButton *const button = static_cast<UIButton *>(*it);
        if (!button->IsVisible())
            return;
        button->SetLocation(UIPoint(button->GetLocation().x - rect.left, button->GetLocation().y - rect.top));
    }
}

// the style changed -> rebuild; the data source changed -> rebuild; otherwise this is the per-frame clock tick
void UIRadialMenu::Notify(UINotificationServer *notifying, UIBaseObject *, UINotification::Code code)
{
    if (mStyle && notifying == static_cast<UINotificationServer *>(mStyle))
    {
        RecreateButtons();
        return;
    }
    if (mDataSource && notifying == static_cast<UINotificationServer *>(mDataSource))
    {
        if (code == UINotification::ChildAdded || code == UINotification::ChildRemoved || code == UINotification::ChildChanged)
            RecreateButtons();
        return;
    }
    if (!mStyle)
        return;

    const unsigned long now = static_cast<unsigned long>(UIClock::gUIClock().GetTime());
    if (mPopupMenu && !mPopupMenu->GetParent())
        SetPopupMenu(nullptr);
    if (mPopupMenu && mPopupMenu->IsVisible() && !mPopupMenu->IsUnderMouse() && mHoverButtonIndex < 0)
    {
        mPopupMenuVanishTime += now - mLastNotifyTime;
        if (mPopupMenuVanishTime >= mStyle->GetItemPopupTimeout() * 2)
        {
            mPopupMenu->SetVisible(false);
            mPopupButtonIndex = -1;
            SetPopupMenu(nullptr);
        }
    }
    if (mHoverButtonIndex >= 0 && (!mPopupMenu || !mPopupMenu->IsVisible() || !mPopupMenu->GetParent() || mHoverButtonIndex != mPopupButtonIndex))
    {
        mHoverButtonTime += now - mLastNotifyTime;
        if ((mPopupMenu && mPopupMenu->IsVisible()) || mHoverButtonTime >= mStyle->GetItemPopupTimeout())
            SpawnPopupMenu(mHoverButtonIndex);
    }
    mLastNotifyTime = now;
}

bool UIRadialMenu::AddItem(const std::string &name, const std::string &globalText, bool enabled, float opacity)
{
    if (!mDataSource)
    {
        UIDataSource *const source = new UIDataSource;
        source->SetName("DefaultDataSource");
        SetDataSource(source);
    }
    UIData *const data = new UIData;
    data->SetName(name);
    data->SetProperty(DataPropertyName::Text, UIUnicode::narrowToWide(globalText));
    data->SetPropertyFloat(nameOpacity(), opacity);
    if (!enabled)
    {
        UIString enabledString;
        if (UIUtils::FormatBoolean(enabledString, enabled))
            data->SetProperty(nameEnabled(), enabledString);
    }
    mDataSource->AddChild(data);
    return true;
}

void UIRadialMenu::ClearItems()
{
    if (mDataSource)
        mDataSource->Clear();
    SetPopupDataNamespace(nullptr);
}

void UIRadialMenu::SetPopupMenu(UIPopupMenu *menu)
{
    if (menu)
        menu->Attach(nullptr);
    if (mPopupMenu)
    {
        UIMenuContext::PopContextWidgets(mPopupMenu);
        mPopupMenu->RemoveCallback(static_cast<UIEventCallback *>(this));
        mPopupMenu->Detach(nullptr);
        mPopupMenu = nullptr;
    }
    mPopupMenu = menu;
    if (mPopupMenu)
    {
        mPopupMenu->AddCallback(static_cast<UIEventCallback *>(this));
        UIMenuContext::PushContextWidget(mPopupMenu, 0, true);
    }
}

void UIRadialMenu::SpawnPopupMenu(int index)
{
    UIDataSourceContainer *const container = GetPopupDataSourceContainer(index, false);
    if (!container)
    {
        if (mPopupMenu)
            SetPopupMenu(nullptr);
        return;
    }
    if (!mPopupMenu)
        SetPopupMenu(new UIPopupMenu(this));
    if (!GetChildrenRef().empty() && mPopupMenu)
    {
        UIPopupMenuStyle *popupStyle = nullptr;
        if (mStyle)
        {
            popupStyle = mStyle->GetPopupStyle(static_cast<UIRadialMenuStyle::ButtonStyleType>(kButtonStyleTypes[index]));
            if (!popupStyle)
                popupStyle = mStyle->GetPopupStyle(UIRadialMenuStyle::BST_N);
        }
        mPopupMenu->SetStyle(popupStyle);
    }
    mPopupMenu->SetDataSourceContainer(container);
    mPopupMenu->Link();
    mPopupMenu->SetTransient(true);
    mPopupMenu->SetVisible(true);
    mPopupMenu->SetEnabled(true);
    if (!mPopupMenu->GetParent())
        UIMenuContext::PushContextWidget(mPopupMenu, 0, true);
    PlacePopup(index, mPopupMenu);
}

const UIButton *UIRadialMenu::GetRadialButton(int index) const
{
    if (index < 0)
        return nullptr;
    int count = 0;
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!(*it)->IsA(TUIButton))
            continue;
        if (count == index)
            return static_cast<const UIButton *>(*it);
        ++count;
    }
    return nullptr;
}

void UIRadialMenu::PlacePopup(int index, UIPopupMenu *popup)
{
    const UIButton *const button = GetRadialButton(index);
    if (!button)
        return;
    UIPoint location = button->GetWorldLocation();
    location.y += index < 3 ? -popup->GetSize().y : button->GetSize().y;
    location.x += 4;
    const int desiredWidth = button->GetSize().x - 8;
    const int left = location.x;
    const int right = location.x + desiredWidth;
    popup->SetMinimumDesiredWidth(desiredWidth);
    if (desiredWidth != popup->GetSize().x)
        location.x = (right + left - popup->GetSize().x) / 2;

    const UIPage *page = nullptr;
    if (popup->GetParent() && popup->GetParent()->IsA(TUIPage))
    {
        page = static_cast<const UIPage *>(popup->GetParent());
        if (location.y + popup->GetSize().y >= page->GetSize().y)
            location.y = page->GetSize().y - popup->GetSize().y;
    }
    if (location.y < 0)
        location.y = 0;
    if (page && location.x + popup->GetSize().x >= page->GetSize().x)
        location.x = page->GetSize().x - popup->GetSize().x;
    if (location.x < 0)
        location.x = 0;
    popup->SetLocation(location);
}

UIDataSourceContainer *UIRadialMenu::GetPopupDataSourceContainer(int index, bool create)
{
    if (!mDataSource)
        return nullptr;
    UIData *const data = mDataSource->GetChildByPosition(static_cast<unsigned long>(index));
    if (!data)
        return nullptr;
    return GetPopupDataSourceContainer(data->GetName(), create);
}

UIDataSourceContainer *UIRadialMenu::GetPopupDataSourceContainer(const std::string &name, bool create)
{
    if (!mPopupDataNamespace)
    {
        if (!create)
            return nullptr;
        UINamespace *const ns = new UINamespace;
        ns->SetName("MyPopupDataNamespace");
        SetPopupDataNamespace(ns);
    }
    UIBaseObject *const child = mPopupDataNamespace->GetChild(name.c_str());
    if (child)
        return child->IsA(TUIDataSourceContainer) ? static_cast<UIDataSourceContainer *>(child) : nullptr;
    if (!create)
        return nullptr;
    UIDataSourceContainer *const container = new UIDataSourceContainer;
    container->SetName(name);
    mPopupDataNamespace->AddChild(container);
    return container;
}

void UIRadialMenu::SetPopupDataNamespace(UINamespace *ns)
{
    RemoveProperty(UIRadialMenu::PropertyName::PopupDataNamespace);
    if (ns)
        ns->Attach(this);
    if (mPopupDataNamespace)
        mPopupDataNamespace->Detach(this);
    mPopupDataNamespace = ns;
}

UIDataSource *UIRadialMenu::AddPopupDataSourceItem(UIDataSourceContainer *container, const std::string &name, const std::string &globalLabel, bool enabled, float opacity)
{
    return AddPopupDataSourceItem(container, name, UIUnicode::narrowToWide(globalLabel), enabled, opacity);
}

UIDataSource *UIRadialMenu::AddPopupDataSourceItem(UIDataSourceContainer *container, const std::string &name, const UIString &localLabel, bool enabled, float opacity)
{
    UIDataSource *source = static_cast<UIDataSource *>(container->GetChild(name.c_str()));
    if (!source)
    {
        source = new UIDataSource;
        source->SetName(name);
        source->SetProperty(DataPropertyName::Text, localLabel);
        if (!enabled)
            source->SetPropertyBoolean(nameEnabled(), false);
        source->SetPropertyFloat(nameOpacity(), opacity);
        container->AddChild(source);
    }
    return source;
}

void UIRadialMenu::SetRadialCenterPrototype(UIWidget *prototype)
{
    if (mRadialCenterWidget)
        RemoveChild(mRadialCenterWidget);
    UIWidget *const duplicate = prototype ? static_cast<UIWidget *>(prototype->DuplicateObject()) : nullptr;
    if (duplicate != mRadialCenterWidget)
        AttachMember(mRadialCenterWidget, duplicate);
    if (mRadialCenterWidget)
    {
        mRadialCenterWidget->RemoveProperty(UILowerString("PackSize"));
        mRadialCenterWidget->RemoveProperty(UILowerString("PackLocation"));
        AddChild(mRadialCenterWidget);
        MoveChild(mRadialCenterWidget, UIBaseObject::Bottom);
    }
    LayoutButtons();
}
