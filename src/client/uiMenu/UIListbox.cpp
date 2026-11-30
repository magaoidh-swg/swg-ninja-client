// UIListbox.cpp -- see UIListbox.h.
#include "UIListbox.h"
#include "UIGridStyle.h"

#include "UICanvas.h"
#include "UIClock.h"
#include "UIClockNotifier.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIEventCallback.h"
#include "UIListboxStyle.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITemplate.h"
#include "UITooltipStyle.h"
#include "UIUtils.h"

#include <cmath>
#include <cstring>
#include <list>

#ifdef _MSC_VER
#define SWG_STRNICMP _strnicmp
#else
#include <strings.h>
#define SWG_STRNICMP strncasecmp
#endif

const char *const UIListbox::TypeName = "Listbox";

// the static initialisers
const UILowerString UIListbox::PropertyName::AutoScrollSpeed("AutoScrollSpeed");
const UILowerString UIListbox::PropertyName::Template("RowTemplate");
const UILowerString UIListbox::PropertyName::Style("Style");
const UILowerString UIListbox::PropertyName::SelectedItemIndex("SelectedItemIndex");
const UILowerString UIListbox::PropertyName::SelectedItem("SelectedItem");
const UILowerString UIListbox::PropertyName::OnDoubleClick("OnDoubleClick");
const UILowerString UIListbox::PropertyName::OnSelect("OnSelect");
const UILowerString UIListbox::PropertyName::DataSource("DataSource");

namespace
{
    // fild offset; fidiv cell; fstp qword; call floor; __ftol -- the quotient is rounded to the retail 24 bit precision before floor
    long cellFloor(long offset, long cell)
    {
        const float quotient = static_cast<float>(static_cast<double>(offset) / static_cast<double>(cell));
        return UIFtol(std::floor(static_cast<double>(quotient)));
    }
}

UIListbox::UIListbox()
    : UIWidget(), UINotification(), mStyle(nullptr), mDataSource(nullptr), mTemplate(nullptr), mSelection(-1), mSelectedDataObject(nullptr), mAutoScroll(0),
      mAutoScrollSpeed(10.0f), mLastMousePosition(0, 0), mTemplateCache(), mSelectedItemsAllocatedSize(0), mMouseDown(false), mSelectedItems(nullptr)
{
}

UIListbox::~UIListbox()
{
    SetTemplate(nullptr);
    SetDataSource(nullptr);
    SetStyle(nullptr);
    delete[] mSelectedItems;
}

bool UIListbox::IsA(const UITypeID type) const { return type == TUIListbox || UIWidget::IsA(type); }

const char *UIListbox::GetTypeName() const { return TypeName; }

UIBaseObject *UIListbox::Clone() const { return new UIListbox; }

void UIListbox::GetScrollSizes(UISize &pageSize, UISize &lineSize) const
{
    UIWidget::GetScrollSizes(pageSize, lineSize);
    if (mTemplate)
        lineSize.y = mTemplate->GetHeight();
}

// data source changes keep the selection consistent, a template change drops the row widgets, the clock drives the drag auto-scroll
void UIListbox::Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code)
{
    if (notifyingObject == (mDataSource ? static_cast<UINotificationServer *>(mDataSource) : nullptr))
    {
        SendCallback(&UIEventCallback::OnListboxDataSourceChanged, UILowerString::null);
        switch (code)
        {
        case UINotification::ChildAdded:
            UpdateSelectionDataItemFromIndex();
            break;
        case UINotification::ChildRemoved:
            if (contextObject == mSelectedDataObject)
            {
                mTemplateCache.Remove(mSelectedDataObject);
                UpdateSelectionDataItemFromIndex();
            }
            else
                UpdateSelectionIndexFromDataItem();
            SendCallback(&UIEventCallback::OnListboxSelectionChanged, PropertyName::OnSelect);
            break;
        default:
            break;
        }
    }
    else if (notifyingObject == (mTemplate ? static_cast<UINotificationServer *>(mTemplate) : nullptr))
        mTemplateCache.Clear();
    else if (notifyingObject == &UIClockNotifier::server())
    {
        if (mTemplate && mStyle && mAutoScroll != 0)
        {
            const long oldSelection = mSelection;
            UISize templateSize(0, 0);
            mTemplate->GetSize(templateSize);
            UISize extent(0, 0);
            GetScrollExtent(extent);
            UIPoint scrollLocation(GetScrollLocation());

            if (mStyle->GetLayout() == UIUtils::L_vertical)
            {
                scrollLocation.y += mAutoScroll;
                if (scrollLocation.y > extent.y - GetSize().y)
                    scrollLocation.y = extent.y - GetSize().y;
                if (scrollLocation.y < 0)
                    scrollLocation.y = 0;
                mSelection = cellFloor(mLastMousePosition.y + scrollLocation.y, templateSize.y);
            }
            else
            {
                scrollLocation.x += mAutoScroll;
                if (scrollLocation.x > extent.x - GetSize().x)
                    scrollLocation.x = extent.x - GetSize().x;
                if (scrollLocation.x < 0)
                    scrollLocation.x = 0;
                mSelection = cellFloor(mLastMousePosition.x + scrollLocation.x, templateSize.x);
            }
            SetScrollLocation(scrollLocation);
            if (mSelection != oldSelection)
            {
                UpdateSelectionDataItemFromIndex();
                SendCallback(&UIEventCallback::OnListboxSelectionChanged, PropertyName::OnSelect);
            }
        }
    }
    mTemplateCache.Notify(notifyingObject, contextObject, code);
}

bool UIListbox::ProcessMessage(const UIMessage &msg)
{
    if (UIWidget::ProcessMessage(msg))
        return true;

    const long oldSelection = mSelection;
    bool handled = false;

    switch (msg.Type)
    {
    case UIMessage::KeyDown:
    case UIMessage::KeyRepeat:
    {
        const bool vertical = mStyle && mStyle->GetLayout() == UIUtils::L_vertical;
        if (vertical)
        {
            if (msg.Keystroke == UIMessage::UpArrow)
            {
                if (mSelection > 0)
                    --mSelection;
            }
            else if (msg.Keystroke == UIMessage::DownArrow)
            {
                if (mSelection < static_cast<long>(mDataSource->GetChildCount()) - 1)
                    ++mSelection;
            }
        }
        else
        {
            if (msg.Keystroke == UIMessage::LeftArrow)
            {
                if (mSelection > 0)
                    --mSelection;
            }
            else if (msg.Keystroke == UIMessage::RightArrow)
            {
                if (mSelection < static_cast<long>(mDataSource->GetChildCount()) - 1)
                    ++mSelection;
            }
        }

        if (mStyle && oldSelection != mSelection)
        {
            const UIPoint oldScrollLocation(GetScrollLocation());
            UIPoint scrollLocation(oldScrollLocation);
            const long templateWidth = mTemplate->GetWidth();
            const long templateHeight = mTemplate->GetHeight();

            if (mStyle->GetLayout() == UIUtils::L_vertical)
            {
                if (scrollLocation.y + GetSize().y - templateHeight < mSelection * templateHeight)
                    scrollLocation.y = (mSelection + 1) * templateHeight - GetSize().y;
                else if (scrollLocation.y > mSelection * templateHeight)
                    scrollLocation.y = mSelection * templateHeight;
            }
            else
            {
                if (scrollLocation.x + GetSize().x - templateWidth < mSelection * templateWidth)
                    scrollLocation.x = (mSelection + 1) * templateWidth - GetSize().x;
                else if (scrollLocation.x > mSelection * templateWidth)
                    scrollLocation.x = mSelection * templateWidth;
            }
            if (scrollLocation != oldScrollLocation)
                SetScrollLocation(scrollLocation);
        }
        break;
    }

    case UIMessage::LeftMouseDown:
        mMouseDown = true;
        if (mTemplate && mStyle)
        {
            const UIPoint scrollLocation(GetScrollLocation());
            mLastMousePosition = msg.MouseCoords;
            const UISize templateSize = mTemplate->GetSize();
            if (mStyle->GetLayout() == UIUtils::L_vertical)
                mSelection = cellFloor(scrollLocation.y + msg.MouseCoords.y, templateSize.y);
            else
                mSelection = cellFloor(scrollLocation.x + msg.MouseCoords.x, templateSize.x);
            UIClockNotifier::server().Listen(static_cast<UINotification *>(this));
        }
        break;

    case UIMessage::LeftMouseDoubleClick:
        SendCallback(&UIEventCallback::OnListboxDoubleClicked, PropertyName::OnDoubleClick);
        handled = true;
        break;

    case UIMessage::MouseMove:
        if (mTemplate && mStyle)
        {
            const UIPoint scrollLocation(GetScrollLocation());
            mAutoScroll = 0;
            mLastMousePosition = msg.MouseCoords;
            const UISize templateSize = mTemplate->GetSize();
            const bool vertical = mStyle->GetLayout() == UIUtils::L_vertical;

            if (GetTooltipStyle())
            {
                const long mousedOverItem = vertical ? cellFloor(scrollLocation.y + msg.MouseCoords.y, templateSize.y)
                                                     : cellFloor(scrollLocation.x + msg.MouseCoords.x, templateSize.x);
                static_cast<UITooltipStyle *>(GetTooltipStyle())->SetItemInDataSource(mousedOverItem);
            }

            if (mAutoScrollSpeed > 0.0f && mMouseDown && msg.Modifiers.LeftMouseDown)
            {
                if (vertical)
                {
                    mSelection = cellFloor(scrollLocation.y + msg.MouseCoords.y, templateSize.y);
                    const long y = msg.MouseCoords.y;
                    if (y < 0)
                        mAutoScroll = UIFtol(std::floor(static_cast<double>(static_cast<float>(static_cast<double>(y) / static_cast<double>(mAutoScrollSpeed)))));
                    else if (y > GetSize().y)
                        mAutoScroll = UIFtol(std::ceil(
                            static_cast<double>(static_cast<float>(static_cast<double>(y - GetSize().y) / static_cast<double>(mAutoScrollSpeed)))));
                }
                else
                {
                    mSelection = cellFloor(scrollLocation.x + msg.MouseCoords.x, templateSize.x);
                    const long x = msg.MouseCoords.x;
                    if (x < 0)
                        mAutoScroll = UIFtol(std::floor(static_cast<double>(static_cast<float>(static_cast<double>(x) / static_cast<double>(mAutoScrollSpeed)))));
                    else if (x > GetSize().x)
                        mAutoScroll = UIFtol(std::ceil(
                            static_cast<double>(static_cast<float>(static_cast<double>(x - GetSize().x) / static_cast<double>(mAutoScrollSpeed)))));
                }
                handled = true;
            }
        }
        break;

    case UIMessage::LeftMouseUp:
    {
        UIBaseObject *const parent = GetParent();
        mMouseDown = false;
        mLastMousePosition = msg.MouseCoords;
        mAutoScroll = 0;
        if (parent && parent->IsA(TUIWidget))
            static_cast<UIWidget *>(parent)->ProcessChildNotificationMessage(this, msg);
        UIClockNotifier::server().StopListening(static_cast<UINotification *>(this));
        break;
    }

    case UIMessage::MouseExit:
        mMouseDown = false;
        break;

    default:
        break;
    }

    if (mSelection != oldSelection)
    {
        UpdateSelectionDataItemFromIndex();
        SendCallback(&UIEventCallback::OnListboxSelectionChanged, PropertyName::OnSelect);
        handled = true;
    }

    const UIData *const data = GetSelectedItem();
    if (data && msg.IsMouseMessage())
    {
        UIListbox::UIWidgetVector *const topLevelObjects = mTemplateCache.Get(data);
        if (topLevelObjects)
        {
            UIBaseObject::UIObjectList objects(topLevelObjects->begin(), topLevelObjects->end());
            UIMessage translated(msg);
            const UISize templateSize = mTemplate->GetSize();
            const UIPoint scrollLocation(GetScrollLocation());
            if (mStyle->GetLayout() == UIUtils::L_vertical)
                translated.MouseCoords.y += scrollLocation.y - mSelection * templateSize.y;
            else
                translated.MouseCoords.x += scrollLocation.x - mSelection * templateSize.x;
            bool dummyChildWasHit = false;
            return static_cast<UIPage *>(GetParent())->ProcessMouseMessageUsingControlSet(translated, objects, dummyChildWasHit);
        }
    }
    return handled;
}

void UIListbox::GetScrollExtent(UISize &out) const
{
    if (!mTemplate || !mDataSource || !mStyle)
    {
        out.x = 0;
        out.y = 0;
        return;
    }
    const long templateWidth = mTemplate->GetWidth();
    const long templateHeight = mTemplate->GetHeight();
    const long count = static_cast<long>(mDataSource->GetChildCount());
    if (mStyle->GetLayout() == UIUtils::L_vertical)
    {
        out.x = GetSize().x > templateWidth ? GetSize().x : templateWidth;
        out.y = count * templateHeight;
        if (GetSize().y > out.y)
            out.y = GetSize().y;
    }
    else
    {
        out.x = count * templateWidth;
        if (GetSize().x > out.x)
            out.x = GetSize().x;
        out.y = GetSize().y > templateHeight ? GetSize().y : templateHeight;
    }
}

void UIListbox::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);

    if (!mTemplate || !mDataSource || !mStyle)
        return;

    const UIDataSource::UIDataList &currentData = mDataSource->GetDataList();
    const UISize templateSize = mTemplate->GetSize();
    const bool vertical = mStyle->GetLayout() == UIUtils::L_vertical;

    if (mStyle->GetGridStyle())
    {
        const long dataSize = static_cast<long>(currentData.size());
        if (dataSize > mSelectedItemsAllocatedSize)
        {
            delete[] mSelectedItems;
            mSelectedItemsAllocatedSize = dataSize;
            mSelectedItems = new bool[static_cast<size_t>(dataSize)];
        }
        for (long i = 0; i < dataSize; ++i)
            mSelectedItems[i] = (i == mSelection);
        // one cell per row, the row template's size; a vertical list is one column of rows, a horizontal one one row
        UIBaseObject *const gridObject = mStyle->GetGridStyle();
        if (gridObject->IsA(TUIGridStyle))
        {
            const UISize cellCount = vertical ? UISize(1, dataSize) : UISize(dataSize, 1);
            static_cast<UIGridStyle *>(gridObject)->Render(UIClock::gUIClock().GetTime(), canvas, templateSize, cellCount, mSelectedItems);
        }
    }

    UIRect clip;
    canvas.GetClip(clip);
    long step, lowerBound, upperBound;
    UIPoint translationStep(0, 0);
    if (vertical)
    {
        step = templateSize.y;
        translationStep.y = step;
        lowerBound = clip.top;
        upperBound = clip.bottom;
    }
    else
    {
        step = templateSize.x;
        translationStep.x = step;
        lowerBound = clip.left;
        upperBound = clip.right;
    }

    canvas.PushState();
    canvas.Flush();

    UIPoint cellTranslation(0, 0);
    long d = 0;
    for (UIDataSource::UIDataList::const_iterator i = currentData.begin(); i != currentData.end() && d < upperBound; ++i)
    {
        if (d + step > lowerBound)
        {
            UIData *const data = *i;
            UIListbox::UIWidgetVector *topLevelObjects = mTemplateCache.Get(data);
            if (!topLevelObjects)
            {
                mTemplateCache.Add(data, mTemplate, const_cast<UIListbox *>(this));
                topLevelObjects = mTemplateCache.Get(data);
            }
            canvas.Translate(cellTranslation);
            UIPage::RenderObjects(canvas, *topLevelObjects, nullptr);
            canvas.RestoreTransform();
        }
        cellTranslation += translationStep;
        d += step;
    }
    canvas.PopState();
}

void UIListbox::MinimizeResources() { mTemplateCache.Clear(); }

// the template cache depends on the contents of the data source, so it is cleared first
void UIListbox::SetDataSource(UIDataSource *dataSource)
{
    if (dataSource != mDataSource)
    {
        if (dataSource)
        {
            dataSource->Listen(this);
            dataSource->Attach(this);
        }
        mTemplateCache.Clear();
        if (mDataSource)
        {
            mDataSource->StopListening(this);
            mDataSource->Detach(this);
        }
        mDataSource = dataSource;
    }
}

void UIListbox::SetTemplate(UITemplate *tmpl)
{
    if (tmpl != mTemplate)
    {
        mTemplateCache.Clear();
        if (mTemplate)
        {
            mTemplate->StopListening(this);
            mTemplate->Detach(this);
        }
        mTemplate = tmpl;
        if (mTemplate)
        {
            mTemplate->Listen(this);
            mTemplate->Attach(this);
        }
    }
}

void UIListbox::SetStyle(UIListboxStyle *style)
{
    if (style)
        style->Attach(this);
    if (mStyle)
        mStyle->Detach(this);
    mStyle = style;
}

UIStyle *UIListbox::GetStyle() const { return mStyle ? static_cast<UIStyle *>(mStyle) : nullptr; }

void UIListbox::SetSelectionIndex(long index)
{
    const long old = mSelection;
    mSelection = index;
    UpdateSelectionDataItemFromIndex();
    if (old != mSelection)
        SendCallback(&UIEventCallback::OnListboxSelectionChanged, PropertyName::OnSelect);
}

// scrolls so that row `row` is the first visible one (as far as the list allows)
void UIListbox::ScrollTo(long row)
{
    if (!mTemplate)
        return;

    const UIPoint scrollLocation(GetScrollLocation());
    const long templateWidth = mTemplate->GetWidth();
    const long templateHeight = mTemplate->GetHeight();
    const long itemCount = mDataSource ? static_cast<long>(mDataSource->GetChildCount()) : 0;
    const bool vertical = mStyle->GetLayout() == UIUtils::L_vertical;
    const long itemsPerPage = vertical ? GetSize().y / templateHeight : GetSize().x / templateWidth;

    if (itemCount - row < itemsPerPage)
        row = itemCount - itemsPerPage;
    if (row < 0)
        row = 0;

    if (vertical)
    {
        if (scrollLocation.y != row * templateHeight)
            SetScrollLocation(UIPoint(scrollLocation.x, row * templateHeight));
    }
    else
    {
        if (scrollLocation.x != row * templateWidth)
            SetScrollLocation(UIPoint(row * templateWidth, scrollLocation.y));
    }
}

UIData *UIListbox::GetSelectedItem() const
{
    if (mSelection < 0 || !mDataSource)
        return nullptr;
    return mDataSource->GetChildByPosition(static_cast<unsigned long>(mSelection));
}

// the original forwards to GetPropertyNames
void UIListbox::GetLinkPropertyNames(UIPropertyNameVector &out) const { GetPropertyNames(out, false); }

// SelectedItem is a special property and is not listed
void UIListbox::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::AutoScrollSpeed);
    out.push_back(PropertyName::DataSource);
    out.push_back(PropertyName::OnSelect);
    out.push_back(PropertyName::OnDoubleClick);
    out.push_back(PropertyName::SelectedItemIndex);
    out.push_back(PropertyName::Style);
    out.push_back(PropertyName::Template);
    UIWidget::GetPropertyNames(out, forCopy);
}

bool UIListbox::SetProperty(const UILowerString &name, const UIString &value)
{
    const std::string &full = name.get();
    const std::string::size_type separator = full.find('.');
    if (separator != std::string::npos)
    {
        if (SWG_STRNICMP(full.c_str(), PropertyName::SelectedItem.c_str(), separator) == 0)
        {
            if (mSelectedDataObject)
                mSelectedDataObject->SetProperty(UILowerString(full.substr(separator + 1)), value);
            return true;
        }
    }

    if (name == PropertyName::AutoScrollSpeed)
        return UIUtils::ParseFloat(value, mAutoScrollSpeed);
    if (name == PropertyName::DataSource)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIDataSource);
        if (object != nullptr || value.empty())
        {
            SetDataSource(static_cast<UIDataSource *>(object));
            return true;
        }
    }
    else if (name == PropertyName::SelectedItemIndex)
    {
        if (UIUtils::ParseLong(value, mSelection))
        {
            UpdateSelectionDataItemFromIndex();
            return true;
        }
        return false;
    }
    else if (name == PropertyName::Style)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIListboxStyle);
        if (object != nullptr || value.empty())
        {
            SetStyle(static_cast<UIListboxStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::Template)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUITemplate);
        if (object != nullptr || value.empty())
        {
            SetTemplate(static_cast<UITemplate *>(object));
            return true;
        }
    }
    return UIWidget::SetProperty(name, value);
}

bool UIListbox::GetProperty(const UILowerString &name, UIString &value) const
{
    const std::string &full = name.get();
    const std::string::size_type separator = full.find('.');
    if (separator != std::string::npos)
    {
        if (SWG_STRNICMP(full.c_str(), PropertyName::SelectedItem.c_str(), separator) == 0)
        {
            if (mSelectedDataObject)
                mSelectedDataObject->GetProperty(UILowerString(full.substr(separator + 1)), value);
            return true;
        }
    }

    if (name == PropertyName::AutoScrollSpeed)
        return UIUtils::FormatFloat(value, mAutoScrollSpeed);
    if (name == PropertyName::DataSource)
    {
        if (mDataSource)
        {
            GetPathTo(value, mDataSource);
            return true;
        }
    }
    else if (name == PropertyName::SelectedItemIndex)
        return UIUtils::FormatLong(value, mSelection);
    else if (name == PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
    }
    else if (name == PropertyName::Template)
    {
        if (mTemplate)
        {
            GetPathTo(value, mTemplate);
            return true;
        }
    }
    return UIWidget::GetProperty(name, value);
}

// the selected index is clamped to the last row; the selected row object follows it (no row: index -1)
void UIListbox::UpdateSelectionDataItemFromIndex()
{
    if (mDataSource)
    {
        const UIDataSource::UIDataList &data = mDataSource->GetDataList();
        if (static_cast<long>(data.size()) <= mSelection)
            mSelection = static_cast<long>(data.size()) - 1;
        long index = 0;
        for (UIDataSource::UIDataList::const_iterator i = data.begin(); i != data.end(); ++i, ++index)
        {
            if (index == mSelection)
            {
                mSelectedDataObject = *i;
                return;
            }
        }
    }
    mSelection = -1;
    mSelectedDataObject = nullptr;
}

void UIListbox::UpdateSelectionIndexFromDataItem()
{
    if (mDataSource)
    {
        const UIDataSource::UIDataList &data = mDataSource->GetDataList();
        long index = 0;
        for (UIDataSource::UIDataList::const_iterator i = data.begin(); i != data.end(); ++i, ++index)
        {
            if (mSelectedDataObject == *i)
            {
                mSelection = index;
                return;
            }
        }
    }
    mSelection = -1;
    mSelectedDataObject = nullptr;
}
