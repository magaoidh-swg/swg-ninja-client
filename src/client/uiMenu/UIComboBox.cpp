// UIComboBox.cpp -- see UIComboBox.h.
#include "UIComboBox.h"

#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIListStyle.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIScrollbar.h"
#include "UISliderbarStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UIUtils.h"

#include <algorithm>
#include <cstring>

#ifdef _MSC_VER
#define SWG_STRNICMP _strnicmp
#else
#include <strings.h>
#define SWG_STRNICMP strncasecmp
#endif

const char *const UIComboBox::TypeName = "ComboBox";   // string pointer

// the static initialisers
const UILowerString UIComboBox::PropertyName::SelectedItem("SelectedItem");
const UILowerString UIComboBox::PropertyName::ScrollbarWidth("ScrollbarWidth");
const UILowerString UIComboBox::PropertyName::SelectedText("SelectedText");
const UILowerString UIComboBox::PropertyName::SelectedIndex("SelectedIndex");
const UILowerString UIComboBox::PropertyName::DropDownHeight("DropDownHeight");
const UILowerString UIComboBox::PropertyName::DataSource("DataSource");
const UILowerString UIComboBox::PropertyName::TextboxStyle("TextboxStyle");
const UILowerString UIComboBox::PropertyName::TextboxMargin("TextboxMargin");
const UILowerString UIComboBox::PropertyName::ScrollbarStyle("ScrollbarStyle");
const UILowerString UIComboBox::PropertyName::ScrollbarMargin("ScrollbarMargin");
const UILowerString UIComboBox::PropertyName::ListStyle("ListStyle");
const UILowerString UIComboBox::PropertyName::ListMargin("ListMargin");
const UILowerString UIComboBox::PropertyName::Editable("Editable");
const UILowerString UIComboBox::PropertyName::ButtonWidth("ButtonWidth");
const UILowerString UIComboBox::PropertyName::ButtonStyle("ButtonStyle");
const UILowerString UIComboBox::PropertyName::ButtonMargin("ButtonMargin");

UIComboBox::UIComboBox()
    : UIPage(), UIEventCallback(), mScroll(nullptr), mButton(new UIButton), mTextbox(new UITextbox), mList(nullptr), mPopupPage(nullptr), mButtonStyle(nullptr),
      mTextboxStyle(nullptr), mListStyle(nullptr), mScrollbarStyle(nullptr), mDataSource(nullptr), mEditable(false), mMouseIsDown(false), mDropDownHeight(64),
      mSelectedIndex(-1), mTextboxMargin(0, 0, 0, 0), mButtonMargin(0, 0, 0, 0), mListMargin(0, 0, 0, 0), mScrollbarMargin(0, 0, 0, 0), mScrollbarWidth(16)
{
    mButton->Attach(this);
    mTextbox->Attach(this);

    mButton->SetName("ComboButton");
    mTextbox->SetName("ComboTextbox");

    mButton->SetTransient(true);
    mTextbox->SetTransient(true);

    UIWidget::SetSize(UISize(64, 16));
    mTextbox->SetHeight(16);
    mButton->SetHeight(16);

    AddChild(mButton);
    AddChild(mTextbox);

    SetButtonWidth(16);

    mButton->SetProperty(UIWidget::PropertyName::PackSize, UIUnicode::narrowToWide("f,a"));
    mButton->SetProperty(UIWidget::PropertyName::PackLocation, UIUnicode::narrowToWide("fff"));
    mTextbox->SetProperty(UIWidget::PropertyName::PackSize, UIUnicode::narrowToWide("a,a"));
    mTextbox->SetProperty(PropertyName::Editable, UIUnicode::narrowToWide("false"));

    mButton->AddCallback(this);
    AddCallback(this);
    mTextbox->AddCallback(this);

    SetSelectable(true);
}

UIComboBox::~UIComboBox()
{
    mButton->RemoveCallback(this);
    RemoveCallback(this);
    mTextbox->RemoveCallback(this);

    mButton->Detach(this);
    mTextbox->Detach(this);

    SetButtonStyle(nullptr);
    SetTextboxStyle(nullptr);
    SetListStyle(nullptr);
    SetScrollbarStyle(nullptr);
    SetDataSource(nullptr);

    if (mPopupPage)
    {
        mPopupPage->RemoveCallback(this);
        mPopupPage->Detach(this);
        mPopupPage = nullptr;
    }
    if (mList)
    {
        mList->RemoveCallback(this);
        mList->Detach(this);
        mList = nullptr;
    }
    if (mScroll)
    {
        mScroll->Detach(this);
        mScroll = nullptr;
    }
}

bool UIComboBox::IsA(const UITypeID type) const { return type == TUIComboBox || UIPage::IsA(type); }

const char *UIComboBox::GetTypeName() const { return TypeName; }

UIBaseObject *UIComboBox::Clone() const { return new UIComboBox; }

void UIComboBox::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::ButtonStyle);
    out.push_back(PropertyName::ListStyle);
    out.push_back(PropertyName::ScrollbarStyle);
    out.push_back(PropertyName::TextboxStyle);
    out.push_back(PropertyName::DataSource);
    out.push_back(PropertyName::SelectedText);
    UIPage::GetLinkPropertyNames(out);
}

// SelectedItem is a special property and is not listed
void UIComboBox::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::ButtonMargin);
    out.push_back(PropertyName::ButtonStyle);
    out.push_back(PropertyName::ButtonWidth);
    out.push_back(PropertyName::Editable);
    out.push_back(PropertyName::ListMargin);
    out.push_back(PropertyName::ListStyle);
    out.push_back(PropertyName::ScrollbarMargin);
    out.push_back(PropertyName::ScrollbarStyle);
    out.push_back(PropertyName::ScrollbarWidth);
    out.push_back(PropertyName::TextboxMargin);
    out.push_back(PropertyName::TextboxStyle);
    out.push_back(PropertyName::DataSource);
    out.push_back(PropertyName::DropDownHeight);
    out.push_back(PropertyName::SelectedIndex);
    out.push_back(PropertyName::SelectedText);
    UIPage::GetPropertyNames(out, forCopy);
}

bool UIComboBox::SetProperty(const UILowerString &name, const UIString &value)
{
    const std::string &full = name.get();
    const std::string::size_type separator = full.find('.');
    if (separator != std::string::npos)
    {
        if (SWG_STRNICMP(full.c_str(), PropertyName::SelectedItem.c_str(), separator) == 0)
        {
            if (UIData *const selected = GetDataAtIndex(GetSelectedIndex()))
                selected->SetProperty(UILowerString(full.substr(separator + 1)), value);
            return true;
        }
    }

    if (name == PropertyName::ButtonStyle)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIButtonStyle);
        if (object != nullptr || value.empty())
        {
            SetButtonStyle(static_cast<UIButtonStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ButtonWidth)
    {
        long width = -1;
        if (UIUtils::ParseLong(value, width))
        {
            SetButtonWidth(width);
            return true;
        }
        return false;
    }
    else if (name == PropertyName::SelectedIndex)
    {
        long index = -1;
        if (UIUtils::ParseLong(value, index))
        {
            SetSelectedIndex(index, true);
            return true;
        }
        return false;
    }
    else if (name == PropertyName::SelectedText)
    {
        if (mEditable)
        {
            SetSelectedIndex(-1, true);
            mTextbox->SetText(value);
            return true;
        }
        return false;
    }
    else if (name == PropertyName::DropDownHeight)
        return UIUtils::ParseLong(value, mDropDownHeight);
    else if (name == PropertyName::Editable)
    {
        if (UIUtils::ParseBoolean(value, mEditable))
            return mTextbox->SetProperty(UITextbox::PropertyName::Editable, value);
        return false;
    }
    else if (name == PropertyName::ListStyle)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIListStyle);
        if (object != nullptr || value.empty())
        {
            SetListStyle(static_cast<UIListStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ScrollbarStyle)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUISliderbarStyle);
        if (object != nullptr || value.empty())
        {
            SetScrollbarStyle(static_cast<UISliderbarStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::TextboxStyle)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUITextboxStyle);
        if (object != nullptr || value.empty())
        {
            SetTextboxStyle(static_cast<UITextboxStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::DataSource)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIDataSource);
        if (object != nullptr || value.empty())
        {
            SetDataSource(static_cast<UIDataSource *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ButtonMargin)
    {
        UIRect rect(0, 0, 0, 0);
        if (UIUtils::ParseRect(value, rect))
        {
            SetButtonMargin(rect);
            return true;
        }
        return false;
    }
    else if (name == PropertyName::ListMargin)
    {
        UIRect rect(0, 0, 0, 0);
        if (UIUtils::ParseRect(value, rect))
        {
            SetListMargin(rect);
            return true;
        }
        return false;
    }
    else if (name == PropertyName::ScrollbarMargin)
    {
        UIRect rect(0, 0, 0, 0);
        if (UIUtils::ParseRect(value, rect))
        {
            SetScrollbarMargin(rect);
            return true;
        }
        return false;
    }
    else if (name == PropertyName::TextboxMargin)
    {
        UIRect rect(0, 0, 0, 0);
        if (UIUtils::ParseRect(value, rect))
        {
            SetTextboxMargin(rect);
            return true;
        }
        return false;
    }
    else if (name == PropertyName::ScrollbarWidth)
    {
        // the width is stored but the result is not returned: the property then falls through to the page (as in the original)
        long width = 0;
        if (UIUtils::ParseLong(value, width))
            mScrollbarWidth = width;
    }
    return UIPage::SetProperty(name, value);
}

bool UIComboBox::GetProperty(const UILowerString &name, UIString &value) const
{
    const std::string &full = name.get();
    const std::string::size_type separator = full.find('.');
    if (separator != std::string::npos)
    {
        if (SWG_STRNICMP(full.c_str(), PropertyName::SelectedItem.c_str(), separator) == 0)
        {
            if (const UIData *const selected = GetDataAtIndex(GetSelectedIndex()))
                selected->GetProperty(UILowerString(full.substr(separator + 1)), value);
            return true;
        }
    }

    if (name == PropertyName::ButtonStyle)
    {
        if (mButtonStyle)
        {
            GetPathTo(value, mButtonStyle);
            return true;
        }
    }
    else if (name == PropertyName::ButtonWidth)
        return UIUtils::FormatLong(value, mButton->GetWidth());
    else if (name == PropertyName::DropDownHeight)
        return UIUtils::FormatLong(value, mDropDownHeight);
    else if (name == PropertyName::SelectedIndex)
        return UIUtils::FormatLong(value, mSelectedIndex);
    else if (name == PropertyName::SelectedText)
    {
        mTextbox->GetLocalText(value);
        return true;
    }
    else if (name == PropertyName::Editable)
        return UIUtils::FormatBoolean(value, mEditable);
    else if (name == PropertyName::ListStyle)
    {
        if (mListStyle)
        {
            GetPathTo(value, mListStyle);
            return true;
        }
    }
    else if (name == PropertyName::ScrollbarStyle)
    {
        if (mScrollbarStyle)
        {
            GetPathTo(value, mScrollbarStyle);
            return true;
        }
    }
    else if (name == PropertyName::TextboxStyle)
    {
        if (mTextboxStyle)
        {
            GetPathTo(value, mTextboxStyle);
            return true;
        }
    }
    else if (name == PropertyName::DataSource)
    {
        if (mDataSource)
        {
            GetPathTo(value, mDataSource);
            return true;
        }
    }
    else if (name == PropertyName::ButtonMargin)
        return UIUtils::FormatRect(value, mButtonMargin);
    else if (name == PropertyName::ListMargin)
        return UIUtils::FormatRect(value, mListMargin);
    else if (name == PropertyName::ScrollbarMargin)
        return UIUtils::FormatRect(value, mScrollbarMargin);
    else if (name == PropertyName::TextboxMargin)
        return UIUtils::FormatRect(value, mTextboxMargin);
    else if (name == PropertyName::ScrollbarWidth)
        UIUtils::FormatLong(value, mScrollbarWidth);

    return UIPage::GetProperty(name, value);
}

bool UIComboBox::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == this)
    {
        if (msg.Type == UIMessage::MouseWheel)
        {
            mMouseIsDown = false;
            PerformPopup();
            return false;
        }
    }
    else if (context == mPopupPage)
    {
        if (mList && mPopupPage->IsVisible())
        {
            if (((msg.Type == UIMessage::KeyDown || msg.Type == UIMessage::KeyRepeat) && msg.Keystroke == UIMessage::Enter) ||
                (msg.Type == UIMessage::Character && msg.Keystroke == 0x20))
            {
                const long oldIndex = mSelectedIndex;
                SetSelectedIndex(mList->GetLastSelectedRow(), true);
                return oldIndex == mSelectedIndex;
            }
            if (msg.MouseCoords.y < mList->GetLocation().y)
            {
                if (msg.Type == UIMessage::MouseWheel)
                    return !mList->ProcessMessage(msg);
                if (msg.Type == UIMessage::LeftMouseDown)
                    SetSelectedIndex(mList->GetLastSelectedRow(), true);
            }
        }
    }
    else if (context == mTextbox)
    {
        if (msg.Type == UIMessage::LeftMouseDown)
        {
            mMouseIsDown = true;
            return false;
        }
        if (mMouseIsDown && msg.Type == UIMessage::LeftMouseUp)
        {
            mMouseIsDown = false;
            if (!mEditable)
                PerformPopup();
            return false;
        }
        if (msg.Type == UIMessage::LeftMouseDoubleClick)
        {
            PerformPopup();
            return false;
        }
        if (msg.Type == UIMessage::KeyDown || msg.Type == UIMessage::KeyRepeat)
        {
            if (msg.Keystroke == UIMessage::Enter)
            {
                if (mEditable)
                {
                    const long oldIndex = mSelectedIndex;
                    SetSelectedIndex(-1, false);
                    return oldIndex == -1;
                }
            }
            else if (msg.Keystroke == UIMessage::DownArrow)
            {
                if (!mPopupPage || !mPopupPage->IsVisible())
                {
                    PerformPopup();
                    return false;
                }
            }
        }
    }
    return true;
}

void UIComboBox::OnHide(UIWidget *context)
{
    if (context == mPopupPage)
        SetFocus();
}

void UIComboBox::OnButtonPressed(UIWidget *context)
{
    if (context == mButton)
        PerformPopup();
}

void UIComboBox::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == mList && mList->GetSelectionFinalized())
        SetSelectedIndex(mList->GetLastSelectedRow(), true);
}

void UIComboBox::SetButtonStyle(UIButtonStyle *style)
{
    RemoveProperty(PropertyName::ButtonStyle);
    if (AttachMember(mButtonStyle, style))
        mButton->SetStyle(style);
}

void UIComboBox::SetTextboxStyle(UITextboxStyle *style)
{
    RemoveProperty(PropertyName::TextboxStyle);
    if (AttachMember(mTextboxStyle, style))
        mTextbox->SetStyle(style);
}

void UIComboBox::SetListStyle(UIListStyle *style)
{
    RemoveProperty(PropertyName::ListStyle);
    if (AttachMember(mListStyle, style) && mList)
        mList->SetStyle(mListStyle);
}

void UIComboBox::SetScrollbarStyle(UISliderbarStyle *style)
{
    RemoveProperty(PropertyName::ScrollbarStyle);
    if (AttachMember(mScrollbarStyle, style) && mScroll)
        mScroll->SetStyle(mScrollbarStyle);
}

// a new data source closes an open pop-up and re-clamps the selection
void UIComboBox::SetDataSource(UIDataSource *ds)
{
    RemoveProperty(PropertyName::DataSource);
    if (AttachMember(mDataSource, ds))
    {
        if (mPopupPage && mPopupPage->IsVisible())
            mPopupPage->SetVisible(false);
        SetSelectedIndex(mSelectedIndex, true);
    }
}

void UIComboBox::SetButtonWidth(long width)
{
    mButton->SetSize(UISize(width, GetSize().y));
    UpdateLayout();
}

void UIComboBox::Link()
{
    UIPage::Link();
    if (mButtonStyle)
        mButtonStyle->Link();
    if (mTextboxStyle)
        mTextboxStyle->Link();
    if (mListStyle)
        mListStyle->Link();
    if (mScrollbarStyle)
        mScrollbarStyle->Link();
    if (mList)
        mList->SetStyle(mListStyle);
    if (mScroll)
        mScroll->SetStyle(mScrollbarStyle);
}

// builds (once) and sizes the pop-up page, the row list and the scroll bar, and puts the pop-up on the context stack
void UIComboBox::PerformPopup()
{
    mTextbox->ClearSelection();

    if (!mPopupPage)
    {
        mPopupPage = new UIPage;
        mPopupPage->Attach(this);
        mPopupPage->SetName("TransientComboPopup");
        mPopupPage->AddCallback(this);
        mPopupPage->SetTransient(true);
    }

    if (!mList)
    {
        mList = new UIList;
        mList->Attach(this);
        mList->SetSelectionAllowedMultiRow(false);
        mList->SetScrollWheelSelection(true);
        mList->SetName("TransientComboList");
        mList->AddCallback(this);
        mList->SetTransient(true);
        mPopupPage->AddChild(mList);
    }

    const long dropDownWidth = GetSize().x - mListMargin.right - mButtonMargin.right - mButtonMargin.left - mButton->GetSize().x - mListMargin.left;

    mList->SetSelectionMovesWithMouse(true);
    mList->SetSelectionFinalized(false);
    mList->SetSize(UISize::zero);
    mList->SetDataSource(mDataSource);
    mList->SetBackgroundOpacity(GetBackgroundOpacity());
    mList->SetStyle(mListStyle);
    mList->UpdateFromStyle();

    UISize extent(0, 0);
    mList->GetScrollExtent(extent);
    const long maxHeight = mDropDownHeight - mListMargin.bottom - mListMargin.top;
    mList->SetSize(UISize(dropDownWidth, std::min<long>(extent.y, maxHeight)));
    mList->SetLocation(UIPoint(mListMargin.left, mListMargin.top + GetSize().y), false);
    mList->SelectRow(mSelectedIndex < 0 ? 0 : mSelectedIndex);

    mPopupPage->SetHeight(mList->GetSize().y + mListMargin.top + mListMargin.bottom + GetSize().y);
    mPopupPage->SetWidth(GetSize().x);

    if (mDropDownHeight < extent.y)
    {
        if (!mScroll)
        {
            mScroll = new UIScrollbar;
            mScroll->Attach(this);
            mScroll->SetName("TransientComboScroll");
            mScroll->SetTransient(true);
            mPopupPage->AddChild(mScroll);
        }
        mScroll->SetStyle(mScrollbarStyle);
        mScroll->SetSize(UISize(mScrollbarWidth, mDropDownHeight - mScrollbarMargin.bottom - mScrollbarMargin.top));
        mScroll->SetVisible(true);
        mScroll->SetOpacity(GetBackgroundOpacity());
        mScroll->SetLocation(GetSize().x - mScrollbarMargin.right - mScroll->GetSize().x, mScrollbarMargin.top + GetSize().y, false);
        mScroll->AttachToControl(mList);
    }
    else if (mScroll)
        mScroll->SetVisible(false);

    mPopupPage->SetBackgroundColor(UIColor::green);
    mPopupPage->SetBackgroundOpacity(0.0f);
    UIPoint worldLocation;
    GetWorldLocation(worldLocation);
    mPopupPage->SetLocation(worldLocation, false);

    UIMenuContext::PushContextWidget(mPopupPage, 0, true);
    mList->SetFocus();
}

// the index is clamped to the last row (-1 without a data source); the pop-up is closed on the next frame
void UIComboBox::SetSelectedIndex(long index, bool updateValue)
{
    const long oldIndex = mSelectedIndex;
    if (!mDataSource)
        mSelectedIndex = -1;
    else
        mSelectedIndex = std::min<long>(index, static_cast<long>(mDataSource->GetChildCount()) - 1);

    if (mSelectedIndex != oldIndex)
        SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
    if (updateValue)
        UpdateValue();
    if (mPopupPage)
        UIMenuContext::PopContextWidgetsNextFrame(mPopupPage);
}

// the text box shows the selected row's "LocalText" (or "Text"), else nothing
void UIComboBox::UpdateValue()
{
    if (mDataSource && mSelectedIndex >= 0)
    {
        if (const UIData *const data = mDataSource->GetChildByPosition(static_cast<unsigned long>(mSelectedIndex)))
        {
            UIString text;
            if (data->GetProperty(UITextbox::PropertyName::LocalText, text) || data->GetProperty(UITextbox::PropertyName::Text, text))
            {
                mTextbox->SetText(text);
                return;
            }
        }
    }
    mTextbox->SetText(UIString());
}

// widgets added to a combo box are transient
bool UIComboBox::AddChild(UIBaseObject *child)
{
    if (!UIPage::AddChild(child))
        return false;
    if (child->IsA(TUIWidget))
        static_cast<UIWidget *>(child)->SetTransient(true);
    return true;
}

bool UIComboBox::InsertChildBefore(UIBaseObject *child, const UIBaseObject *childToPrecede)
{
    if (!UIPage::InsertChildBefore(child, childToPrecede))
        return false;
    if (child->IsA(TUIWidget))
        static_cast<UIWidget *>(child)->SetTransient(true);
    return true;
}

bool UIComboBox::InsertChildAfter(UIBaseObject *child, const UIBaseObject *childToSucceed)
{
    if (!UIPage::InsertChildAfter(child, childToSucceed))
        return false;
    if (child->IsA(TUIWidget))
        static_cast<UIWidget *>(child)->SetTransient(true);
    return true;
}

UIData *UIComboBox::GetDataAtIndex(long index) const
{
    if (!mDataSource || index < 0 || index >= static_cast<long>(mDataSource->GetChildCount()))
        return nullptr;
    return mDataSource->GetChildByPosition(static_cast<unsigned long>(index));
}

void UIComboBox::Pack()
{
    UIPage::Pack();
    mTextbox->PackSelfSize();
    mTextbox->PackSelfLocation();
    mButton->PackSelfSize();
    mButton->PackSelfLocation();
}

void UIComboBox::SetTextboxMargin(const UIRect &rect)
{
    if (mTextboxMargin != rect)
    {
        mTextboxMargin = rect;
        UpdateLayout();
    }
}

void UIComboBox::SetButtonMargin(const UIRect &rect)
{
    if (mButtonMargin != rect)
    {
        mButtonMargin = rect;
        UpdateLayout();
    }
}

void UIComboBox::SetListMargin(const UIRect &rect)
{
    if (mListMargin != rect)
    {
        mListMargin = rect;
        UpdateLayout();
    }
}

void UIComboBox::SetScrollbarMargin(const UIRect &rect)
{
    if (mScrollbarMargin != rect)
    {
        mScrollbarMargin = rect;
        UpdateLayout();
    }
}

// the button on the right, the text box takes the rest
void UIComboBox::UpdateLayout()
{
    const long buttonWidth = mButton->GetSize().x;
    const long buttonX = GetSize().x - mButtonMargin.right - buttonWidth;
    mButton->SetSize(UISize(buttonWidth, GetSize().y - mButtonMargin.bottom - mButtonMargin.top));
    mButton->SetLocation(buttonX, mButtonMargin.top, false);

    mTextbox->SetSize(UISize(buttonX - mButtonMargin.left - mTextboxMargin.right - mTextboxMargin.left, GetSize().y - mTextboxMargin.bottom - mTextboxMargin.top));
    mTextbox->SetLocation(UIPoint(mTextboxMargin.left, mTextboxMargin.top), false);
}

void UIComboBox::Clear()
{
    if (mDataSource)
        mDataSource->Clear();
}

UIData *UIComboBox::AddItem(const UIString &localizedString, const UINarrowString &name)
{
    UIDataSource *const dataSource = GetDataSource();
    if (!dataSource)
        return nullptr;
    UIData *const data = new UIData;
    data->SetProperty(UIList::DataProperties::LOCALTEXT, localizedString);
    data->SetName(name);
    dataSource->AddChild(data);
    return data;
}

int UIComboBox::GetItemCount() const
{
    UIDataSource *const dataSource = GetDataSource();
    return dataSource ? static_cast<int>(dataSource->GetChildCount()) : 0;
}

bool UIComboBox::GetIndexLocalText(int index, UIString &localText) const
{
    const UIData *const data = GetDataAtIndex(index);
    if (!data)
        return false;
    data->GetProperty(UIList::DataProperties::LOCALTEXT, localText);
    return true;
}

bool UIComboBox::GetIndexName(int index, UINarrowString &name) const
{
    const UIData *const data = GetDataAtIndex(index);
    if (!data)
        return false;
    name = data->GetName();
    return true;
}

void UIComboBox::GetSelectedIndexLocalText(UIString &localText) const
{
    if (!GetIndexLocalText(static_cast<int>(GetSelectedIndex()), localText))
        localText = UIString();
}

void UIComboBox::GetSelectedIndexName(UINarrowString &name) const
{
    if (!GetIndexName(static_cast<int>(GetSelectedIndex()), name))
        name = UINarrowString();
}
