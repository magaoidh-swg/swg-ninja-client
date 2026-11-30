// UIDropdownbox.cpp -- see UIDropdownbox.h.
#include "UIDropdownbox.h"

#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIDropdownboxStyle.h"
#include "UIImageStyle.h"
#include "UICanvas.h"
#include "UIListbox.h"
#include "UIListboxStyle.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITemplate.h"
#include "UIUtils.h"

#include <cstring>
#include <string.h>

const char *const UIDropdownbox::TypeName = "Dropdownbox";   // string

static_assert(TUIDropdownbox == 0x12 && TUIDropdownboxStyle == 0x2d && TUIListbox == 0x18 && TUITemplate == 9 && TUIDataSource == 7,
              "ids hard-coded in UIDropdownbox");

// the static UILowerString initialisers
const UILowerString UIDropdownbox::PropertyName::DataSource("DataSource");
const UILowerString UIDropdownbox::PropertyName::OnSelect("OnSelect");
const UILowerString UIDropdownbox::PropertyName::SelectedItem("SelectedItem");
const UILowerString UIDropdownbox::PropertyName::SelectedItemIndex("SelectedItemIndex");
const UILowerString UIDropdownbox::PropertyName::Style("Style");
const UILowerString UIDropdownbox::PropertyName::Template("RowTemplate");
const UILowerString UIDropdownbox::PropertyName::OpenSound("OpenSound");
const UILowerString UIDropdownbox::PropertyName::CloseSound("CloseSound");

UIDropdownbox::UIDropdownbox()
    : UIWidget(), UINotification(), mStyle(nullptr), mScrollbar(nullptr), mListbox(nullptr), mDataSource(nullptr), mTemplate(nullptr), mTemplateCache(), mSelection(0)
{
}

// the original also releases the list box / scrollbar references still held
UIDropdownbox::~UIDropdownbox()
{
    SetDataSource(nullptr);
    SetTemplate(nullptr);
    SetStyle(nullptr);
    if (mListbox)
        mListbox->Detach(this);
    if (mScrollbar)
        mScrollbar->Detach(this);
}

bool UIDropdownbox::IsA(const UITypeID type) const { return type == TUIDropdownbox || UIWidget::IsA(type); }
const char *UIDropdownbox::GetTypeName() const { return TypeName; }
UIBaseObject *UIDropdownbox::Clone() const { return new UIDropdownbox; }
UIStyle *UIDropdownbox::GetStyle() const { return mStyle; }

void UIDropdownbox::Notify(UINotificationServer *notifying, UIBaseObject *, UINotification::Code)
{
    const UINotificationServer *const dataServer = mDataSource ? static_cast<UINotificationServer *>(mDataSource) : nullptr;
    const UINotificationServer *const templateServer = mTemplate ? static_cast<UITemplate *>(mTemplate) : nullptr;
    if (notifying == dataServer || notifying == templateServer)
        mTemplateCache.Clear();
}

void UIDropdownbox::MinimizeResources() { mTemplateCache.Clear(); }

// the cache is cleared before the old data source is released
void UIDropdownbox::SetDataSource(UIDataSource *source)
{
    if (source)
        source->Attach(this);
    mTemplateCache.Clear();
    if (mDataSource)
        mDataSource->Detach(this);
    mDataSource = source;
}

void UIDropdownbox::SetTemplate(UIBaseObject *tmpl)
{
    if (tmpl == mTemplate)
        return;
    mTemplateCache.Clear();
    if (mTemplate)
    {
        static_cast<UITemplate *>(mTemplate)->StopListening(static_cast<UINotification *>(this));
        mTemplate->Detach(this);
    }
    mTemplate = tmpl;
    if (mTemplate)
    {
        static_cast<UITemplate *>(mTemplate)->Listen(static_cast<UINotification *>(this));
        mTemplate->Attach(this);
    }
}

void UIDropdownbox::SetStyle(UIDropdownboxStyle *style)
{
    if (style)
        style->Attach(this);
    if (mStyle)
        mStyle->Detach(this);
    mStyle = style;
}

void UIDropdownbox::SetSelected(const bool selected)
{
    UIWidget::SetSelected(selected);
    if (!selected && mListbox)
    {
        const long old = mSelection;
        mSelection = mListbox->GetSelectionIndex();
        if (mSelection < 0)
            mSelection = 0;
        if (mSelection != old)
            SendCallback(&UIEventCallback::OnDropdownboxSelectionChanged, UIDropdownbox::PropertyName::OnSelect);
        DestroyPopup();
    }
}

// always "handled" unless the base class already handled it, which also returns true
bool UIDropdownbox::ProcessMessage(const UIMessage &msg)
{
    if (UIWidget::ProcessMessage(msg))
        return true;
    const long old = mSelection;
    switch (msg.Type)
    {
    case UIMessage::KeyDown:
    case UIMessage::KeyRepeat:
        if (msg.Keystroke == UIMessage::Space)
            CreatePopup();
        else if (mListbox)
            mListbox->ProcessMessage(msg);
        else if (msg.Keystroke == UIMessage::UpArrow)
        {
            if (mSelection > 0)
                --mSelection;
        }
        else if (msg.Keystroke == UIMessage::DownArrow)
        {
            if (mSelection < static_cast<long>(mDataSource->GetChildCount()) - 1)
                ++mSelection;
        }
        break;
    case UIMessage::KeyUp:
        if (mListbox && msg.Keystroke != UIMessage::Space)
            mListbox->ProcessMessage(msg);
        break;
    case UIMessage::LeftMouseDown:
    case UIMessage::MiddleMouseDown:
    case UIMessage::RightMouseDown:
        CreatePopup();
        break;
    default:
        break;
    }
    if (mSelection != old)
        SendCallback(&UIEventCallback::OnDropdownboxSelectionChanged, UIDropdownbox::PropertyName::OnSelect);
    return true;
}

void UIDropdownbox::Render(UICanvas &canvas) const
{
    if (!mStyle)
        return;
    UIImageStyle *startCap;
    UIImageStyle *background;
    UIImageStyle *arrow;
    if (!IsEnabled())
    {
        startCap = mStyle->GetImage(UIDropdownboxStyle::DisabledStartCap);
        background = mStyle->GetImage(UIDropdownboxStyle::DisabledBackground);
        arrow = mStyle->GetImage(UIDropdownboxStyle::DisabledDownArrow);
    }
    else if (mListbox)
    {
        startCap = mStyle->GetImage(UIDropdownboxStyle::PressedStartCap);
        background = mStyle->GetImage(UIDropdownboxStyle::PressedBackground);
        arrow = mStyle->GetImage(UIDropdownboxStyle::PressedDownArrow);
    }
    else if (IsSelected())
    {
        startCap = mStyle->GetImage(UIDropdownboxStyle::SelectedStartCap);
        background = mStyle->GetImage(UIDropdownboxStyle::SelectedBackground);
        arrow = mStyle->GetImage(UIDropdownboxStyle::SelectedDownArrow);
    }
    else
    {
        startCap = mStyle->GetImage(UIDropdownboxStyle::NormalStartCap);
        background = mStyle->GetImage(UIDropdownboxStyle::NormalBackground);
        arrow = mStyle->GetImage(UIDropdownboxStyle::NormalDownArrow);
    }
    const UITime time = UIManager::gUIManager().GetAnimationState();
    if (background)
    {
        const long width = background->GetWidth();
        if (width > 0)
            for (long x = 0; x < GetSize().x; x += width)
                background->Render(time, canvas, UIPoint(static_cast<int>(x), 0));
    }
    if (startCap)
        startCap->Render(time, canvas, UIPoint(0, 0));
    if (arrow)
        arrow->Render(time, canvas, UIPoint(static_cast<int>(GetSize().x - arrow->GetWidth()), 0));
    if (mDataSource && mTemplate)
        RenderSelectedRow(canvas);
}

// the tail: the selected row is drawn as an instance of the template (cached per row) inside the style's padding
void UIDropdownbox::RenderSelectedRow(UICanvas &canvas) const
{
    canvas.Flush();
    UIRect padding;
    mStyle->GetPadding(padding);

    const UIDataSource::UIDataList &rows = mDataSource->GetDataList();
    UIDataSource::UIDataList::const_iterator it = rows.begin();
    for (long index = 0; it != rows.end() && index != mSelection; ++index)
        ++it;
    if (it == rows.end())
        return;

    UIData *const row = *it;
    UITemplateCache::WidgetVector *widgets = mTemplateCache.Get(row);
    if (!widgets)
    {
        mTemplateCache.Add(row, static_cast<UITemplate *>(mTemplate), const_cast<UIDropdownbox *>(this));
        widgets = mTemplateCache.Get(row);
    }
    canvas.PushState();
    canvas.Translate(UIPoint(padding.left, padding.top));
    canvas.Clip(0, 0, GetSize().x - padding.right - padding.left, GetSize().y - padding.bottom - padding.top);
    UIPage::RenderObjects(canvas, *widgets, nullptr);
    canvas.PopState();
}

void UIDropdownbox::CreatePopup()
{
    if (mListbox)
        return;
    std::string sound;
    if (!GetPropertyNarrow(UIDropdownbox::PropertyName::OpenSound, sound) && mStyle)
        mStyle->GetPropertyNarrow(UIDropdownboxStyle::PropertyName::OpenSound, sound);
    if (!sound.empty())
        UIMenuContext::PlaySound(sound.c_str());

    UIRect worldRect(0, 0, 0, 0);
    GetWorldRect(worldRect);
    mListbox = new UIListbox;
    mListbox->Attach(this);
    mListbox->SetParent(this);
    mListbox->SetStyle(static_cast<UIListboxStyle *>(mStyle->GetListboxStyle()));
    mListbox->SetDataSource(mDataSource);
    mListbox->SetTemplate(static_cast<UITemplate *>(mTemplate));
    const long maxDropBy = mStyle->GetDropBy();
    long dropBy = maxDropBy;
    if (mTemplate && mDataSource)
    {
        const long dataSize = static_cast<UITemplate *>(mTemplate)->GetHeight() * static_cast<long>(mDataSource->GetChildCount());
        if (dataSize <= maxDropBy)
            dropBy = dataSize;
    }
    mListbox->SetSize(UISize(GetSize().x, static_cast<int>(dropBy)));
    mListbox->SetLocation(UIPoint(worldRect.left, worldRect.bottom), false);
    mListbox->SetVisible(true);
    mListbox->SetTransient(true);
    mListbox->SetSelectionIndex(mSelection);
    mListbox->ScrollTo(mSelection);
    UIBaseObject *const root = GetRoot();
    if (root)
        static_cast<UIPage *>(root)->AddOverlay(mListbox);
}

void UIDropdownbox::DestroyPopup()
{
    UIPage *const root = static_cast<UIPage *>(GetRoot());
    if (mListbox)
    {
        std::string sound;
        if (!GetPropertyNarrow(UIDropdownbox::PropertyName::CloseSound, sound) && mStyle)
            mStyle->GetPropertyNarrow(UIDropdownboxStyle::PropertyName::CloseSound, sound);
        if (!sound.empty())
            UIMenuContext::PlaySound(sound.c_str());
        if (root)
            root->RemoveOverlay(mListbox);
        mListbox->Detach(this);
        mListbox = nullptr;
    }
    if (mScrollbar)
    {
        if (root)
            root->RemoveOverlay(static_cast<UIWidget *>(mScrollbar));
        mScrollbar->Detach(this);
        mScrollbar = nullptr;
    }
}

// a mouse button release on the list box commits its selection
void UIDropdownbox::ProcessChildNotificationMessage(UIWidget *child, const UIMessage &msg)
{
    if (!child->IsA(TUIListbox))
        return;
    const long old = mSelection;
    if (msg.Type >= UIMessage::LeftMouseUp && msg.Type <= UIMessage::RightMouseUp)
    {
        mSelection = static_cast<UIListbox *>(child)->GetSelectionIndex();
        if (mSelection < 0)
            mSelection = 0;
        DestroyPopup();
    }
    if (mSelection != old)
        SendCallback(&UIEventCallback::OnDropdownboxSelectionChanged, UIDropdownbox::PropertyName::OnSelect);
}

void UIDropdownbox::GetLinkPropertyNames(UIPropertyNameVector &out) const { GetPropertyNames(out, false); }

void UIDropdownbox::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(UIDropdownbox::PropertyName::DataSource);
    out.push_back(UIDropdownbox::PropertyName::OnSelect);
    out.push_back(UIDropdownbox::PropertyName::SelectedItemIndex);
    out.push_back(UIDropdownbox::PropertyName::Style);
    out.push_back(UIDropdownbox::PropertyName::Template);
    out.push_back(UIDropdownbox::PropertyName::OpenSound);
    out.push_back(UIDropdownbox::PropertyName::CloseSound);
    UIWidget::GetPropertyNames(out, forCopy);
}

bool UIDropdownbox::SetProperty(const UILowerString &name, const UIString &value)
{
    // "SelectedItem.<property>" is forwarded to the selected row (the prefix test compares only as many characters as the prefix has)
    const char *const text = name.c_str();
    const char *const dot = std::strchr(text, '.');
    if (dot && _strnicmp(text, UIDropdownbox::PropertyName::SelectedItem.c_str(), static_cast<size_t>(dot - text)) == 0)
    {
        if (mDataSource)
        {
            UIData *const row = mDataSource->GetChildByPosition(static_cast<unsigned long>(mSelection));
            if (row)
                return row->SetProperty(UILowerString(dot + 1), value);
        }
        return false;
    }
    if (name == UIDropdownbox::PropertyName::DataSource)
    {
        UIDataSource *const source = static_cast<UIDataSource *>(GetObjectFromPath(value, TUIDataSource));
        if (source || value.empty())
        {
            SetDataSource(source);
            return true;
        }
    }
    else if (name == UIDropdownbox::PropertyName::Style)
    {
        UIDropdownboxStyle *const style = static_cast<UIDropdownboxStyle *>(GetObjectFromPath(value, TUIDropdownboxStyle));
        if (style || value.empty())
        {
            SetStyle(style);
            return true;
        }
    }
    else if (name == UIDropdownbox::PropertyName::SelectedItemIndex)
        return UIUtils::ParseLong(value, mSelection);
    else if (name == UIDropdownbox::PropertyName::Template)
    {
        UIBaseObject *const tmpl = GetObjectFromPath(value, TUITemplate);
        if (tmpl || value.empty())
        {
            SetTemplate(tmpl);
            return true;
        }
    }
    return UIWidget::SetProperty(name, value);
}

bool UIDropdownbox::GetProperty(const UILowerString &name, UIString &value) const
{
    const char *const text = name.c_str();
    const char *const dot = std::strchr(text, '.');
    if (dot && _strnicmp(text, UIDropdownbox::PropertyName::SelectedItem.c_str(), static_cast<size_t>(dot - text)) == 0)
    {
        if (mDataSource)
        {
            UIData *const row = mDataSource->GetChildByPosition(static_cast<unsigned long>(mSelection));
            if (row)
                return row->GetProperty(UILowerString(dot + 1), value);
        }
        return false;
    }
    if (name == UIDropdownbox::PropertyName::DataSource)
    {
        if (mDataSource)
        {
            GetPathTo(value, mDataSource);
            return true;
        }
    }
    else if (name == UIDropdownbox::PropertyName::SelectedItemIndex)
        return UIUtils::FormatLong(value, mSelection);
    else if (name == UIDropdownbox::PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
    }
    else if (name == UIDropdownbox::PropertyName::Template && mTemplate)
    {
        GetPathTo(value, mTemplate);
        return true;
    }
    return UIWidget::GetProperty(name, value);
}
