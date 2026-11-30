// UIGrid.cpp -- see UIGrid.h.
#include "UIGrid.h"

#include "UICanvas.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIGridStyle.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UITemplate.h"
#include "UIUtils.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <list>

const char *const UIGrid::TypeName = "Grid";                                  // pointer
const UILowerString UIGrid::PropertyName::CellCount("CellCount");
const UILowerString UIGrid::PropertyName::CellSize("CellSize");
const UILowerString UIGrid::PropertyName::DataSource("DataSource");
const UILowerString UIGrid::PropertyName::SelectedItem("SelectedItem");
const UILowerString UIGrid::PropertyName::Style("Style");

namespace
{
    // the data item properties (function-local statics of Render / GetWidgetFromPoint)
    const UILowerString kLocation("L");
    const UILowerString kExtent("E");
    const UILowerString kTemplate("T");

    // the inlined rectangle intersection of Render (inclusive at the edges): not (a.top > b.bottom || a.left > b.right || a.bottom < b.top || a.right < b.left)
    bool rectanglesIntersect(const UIRect &a, const UIRect &b)
    {
        return !(a.top > b.bottom || a.left > b.right || a.bottom < b.top || a.right < b.left);
    }

    void unionRect(UIRect &dst, const UIRect &r)
    {
        if (r.top < dst.top)
            dst.top = r.top;
        if (r.left < dst.left)
            dst.left = r.left;
        if (r.bottom > dst.bottom)
            dst.bottom = r.bottom;
        if (r.right > dst.right)
            dst.right = r.right;
    }

    // "<SelectedItem>.<property>": the name before the first '.' is compared with memcmp against the registered text of SelectedItem for `length` bytes
    // (the original does not compare the lengths: any prefix of "SelectedItem" selects the data object)
    bool isSelectedItemPath(const UILowerString &name, size_t &separator)
    {
        const std::string &full = name.get();
        if (full.empty())
            return false;
        separator = full.find('.');
        if (separator == std::string::npos)
            return false;
        const std::string &selected = UIGrid::PropertyName::SelectedItem.get();
        const size_t compared = std::min(separator, selected.size() + 1);   // the terminating NUL of the registered text ends every longer comparison
        return std::memcmp(full.c_str(), selected.c_str(), compared) == 0;
    }

    // the item rectangle of a data record in grid space; false (after the diagnostic when `report`) when the record lacks its location or extent
    bool itemGeometry(const UIGrid &grid, const UIData *data, const UISize &cellSize, UIPoint &location, UISize &extent, UIRect &item, bool report)
    {
        UIString property;
        if (!data->GetProperty(kLocation, property) || !UIUtils::ParsePoint(property, location))
        {
            if (report)
                UIUtils::RunTimeDiagnosticDump(&grid, "Encountered a data item without a location tag (L)", data);
            return false;
        }
        if (!data->GetProperty(kExtent, property) || !UIUtils::ParsePoint(property, extent))
        {
            if (report)
                UIUtils::RunTimeDiagnosticDump(&grid, "Encountered a data item without an extent tag (E)", data);
            return false;
        }
        item.left = cellSize.x * location.x;
        item.top = cellSize.y * location.y;
        item.right = item.left + cellSize.x * extent.x;
        item.bottom = item.top + cellSize.y * extent.y;
        return true;
    }
}

UIGrid::UIGrid()
    : UIWidget(), UINotification(), mStyle(nullptr), mSelectedDataObject(nullptr), mDataSource(nullptr), mCellCount(0, 0), mCellSize(0, 0),
      mCellSelectedState(nullptr), mAttachedTemplates(), mTemplateCache()
{
}

// the style and the data source go first, then every template the grid listened to
UIGrid::~UIGrid()
{
    SetStyle(nullptr);
    SetDataSource(nullptr);
    delete[] mCellSelectedState;
    mCellSelectedState = nullptr;
    for (UITemplateSet::iterator i = mAttachedTemplates.begin(); i != mAttachedTemplates.end(); ++i)
    {
        UITemplate *const attached = *i;
        attached->StopListening(this);
        attached->Detach(this);
    }
}

bool UIGrid::IsA(const UITypeID type) const { return type == TUIGrid || UIWidget::IsA(type); }
const char *UIGrid::GetTypeName() const { return TypeName; }
UIBaseObject *UIGrid::Clone() const { return new UIGrid; }
UIStyle *UIGrid::GetStyle() const { return mStyle; }

// losing the selected record empties its cached instance; any other notifier invalidates the whole cache; then the cache is told as well
void UIGrid::Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code)
{
    if (notifyingObject == (mDataSource ? static_cast<UINotificationServer *>(mDataSource) : nullptr))
    {
        if (code == UINotification::ChildRemoved && contextObject == mSelectedDataObject)
        {
            mTemplateCache.Remove(mSelectedDataObject);
            mSelectedDataObject = nullptr;
        }
    }
    else
        mTemplateCache.Clear();
    mTemplateCache.Notify(notifyingObject, contextObject, code);
}

void UIGrid::GetLinkPropertyNames(UIPropertyNameVector &in) const { GetPropertyNames(in, false); }

void UIGrid::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::CellCount);
    in.push_back(PropertyName::CellSize);
    in.push_back(PropertyName::DataSource);
    in.push_back(PropertyName::Style);
    UIWidget::GetPropertyNames(in, forCopy);
}

bool UIGrid::SetProperty(const UILowerString &name, const UIString &value)
{
    size_t separator = 0;
    if (isSelectedItemPath(name, separator))
    {
        if (mSelectedDataObject)
            mSelectedDataObject->SetProperty(UILowerString(name.get().substr(separator + 1)), value);
        return true;
    }

    if (name == PropertyName::CellCount)
    {
        // a new count replaces the selected-cell flags (all clear); the property also reaches the widget (no return here, as in the original)
        if (UIUtils::ParsePoint(value, mCellCount))
        {
            delete[] mCellSelectedState;
            mCellSelectedState = nullptr;
            const long length = mCellCount.y * mCellCount.x;
            if (length > 0)
            {
                mCellSelectedState = new bool[static_cast<size_t>(length)];
                std::memset(mCellSelectedState, 0, static_cast<size_t>(length));
            }
        }
    }
    else if (name == PropertyName::CellSize)
        return UIUtils::ParsePoint(value, mCellSize);
    else if (name == PropertyName::DataSource)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIDataSource);
        if (object != nullptr || value.empty())
        {
            SetDataSource(static_cast<UIDataSource *>(object));
            return true;
        }
    }
    else if (name == PropertyName::Style)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIGridStyle);
        if (object != nullptr)
        {
            SetStyle(static_cast<UIGridStyle *>(object));
            return true;
        }
    }
    return UIWidget::SetProperty(name, value);
}

bool UIGrid::GetProperty(const UILowerString &name, UIString &value) const
{
    size_t separator = 0;
    if (isSelectedItemPath(name, separator))
    {
        if (mSelectedDataObject)
            mSelectedDataObject->GetProperty(UILowerString(name.get().substr(separator + 1)), value);
        return true;
    }

    if (name == PropertyName::CellCount)
        return UIUtils::FormatPoint(value, mCellCount);
    if (name == PropertyName::CellSize)
        return UIUtils::FormatPoint(value, mCellSize);
    if (name == PropertyName::DataSource && mDataSource)
    {
        GetPathTo(value, mDataSource);
        return true;
    }
    if (name == PropertyName::Style && mStyle)
    {
        GetPathTo(value, mStyle);
        return true;
    }
    return UIWidget::GetProperty(name, value);
}

void UIGrid::SetStyle(UIGridStyle *style)
{
    if (style)
        style->Attach(this);
    if (mStyle)
        mStyle->Detach(this);
    mStyle = style;
}

// the cached instances belong to the old data source's records
void UIGrid::SetDataSource(UIDataSource *dataSource)
{
    if (mDataSource != dataSource)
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

void UIGrid::TranslateTemplateInstanceToCell(UITemplateCache::WidgetVector *instance, const UIPoint &cellLocation) const
{
    for (UITemplateCache::WidgetVector::iterator i = instance->begin(); i != instance->end(); ++i)
    {
        UIWidget *const widget = *i;
        const UIPoint moved(widget->GetLocation().x + mCellSize.x * cellLocation.x, widget->GetLocation().y + mCellSize.y * cellLocation.y);
        widget->SetLocation(moved, false);
    }
}

// the style (cells and lines), then every record whose cell rectangle is visible, as its template instance; the canvas is flushed between
// instances whose rectangles overlap (the batch must keep the drawing order)
void UIGrid::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);

    if (mStyle)
    {
        mStyle->Render(UIManager::gUIManager().GetAnimationState(), canvas, mCellSize, mCellCount, mCellSelectedState);
        canvas.Flush();
    }

    if (!mDataSource)
        return;

    UIRect renderRect(GetScrollLocation().x, GetScrollLocation().y, GetWidth() + GetScrollLocation().x, GetHeight() + GetScrollLocation().y);
    UIRect updateRect(INT_MAX, INT_MAX, -INT_MAX, -INT_MAX);
    UIGrid *const self = const_cast<UIGrid *>(this);

    const UIDataSource::UIDataList &dataSet = mDataSource->GetDataList();
    for (UIDataSource::UIDataList::const_iterator it = dataSet.begin(); it != dataSet.end(); ++it)
    {
        UIData *const data = *it;
        UIPoint location;
        UISize extent;
        UIRect item;
        if (!itemGeometry(*this, data, mCellSize, location, extent, item, true))
            continue;

        UIString templateProperty;
        if (!data->GetProperty(kTemplate, templateProperty))
        {
            UIUtils::RunTimeDiagnosticDump(this, "Encountered a data item without a template tag (T)", data);
            continue;
        }

        if (!rectanglesIntersect(item, renderRect))
            continue;

        if (rectanglesIntersect(item, updateRect))
        {
            updateRect = UIRect(INT_MAX, INT_MAX, -INT_MAX, -INT_MAX);
            canvas.Flush();
        }
        else
            unionRect(updateRect, item);

        UITemplateCache::WidgetVector *instance = mTemplateCache.Get(data);
        if (!instance)
        {
            UITemplate *const tmpl = static_cast<UITemplate *>(GetObjectFromPath(templateProperty, TUITemplate));
            if (!tmpl)
            {
                UIUtils::RunTimeDiagnosticDump(this, "Encountered a data item which specified an undefined template", data);
                continue;
            }
            if (mAttachedTemplates.find(tmpl) == mAttachedTemplates.end())
            {
                tmpl->Attach(this);
                tmpl->Listen(self);
                self->mAttachedTemplates.insert(tmpl);
            }
            self->mTemplateCache.Add(data, tmpl, self);
            instance = mTemplateCache.Get(data);
            TranslateTemplateInstanceToCell(instance, location);
        }
        UIPage::RenderObjects(canvas, *instance, nullptr);
    }
}

// the first record whose rectangle contains the point and whose instance has a visible widget under it answers
UIWidget *UIGrid::GetWidgetFromPoint(const UIPoint &point, bool mustGetInput) const
{
    if (mDataSource)
    {
        const UIDataSource::UIDataList &dataSet = mDataSource->GetDataList();
        for (UIDataSource::UIDataList::const_iterator it = dataSet.begin(); it != dataSet.end(); ++it)
        {
            const UIData *const data = *it;
            UIPoint location;
            UISize extent;
            UIRect item;
            if (!itemGeometry(*this, data, mCellSize, location, extent, item, false))
                continue;
            if (!item.ContainsPoint(point))
                continue;
            UITemplateCache::WidgetVector *const instance = mTemplateCache.Get(data);
            if (!instance)
                continue;
            for (UITemplateCache::WidgetVector::const_iterator w = instance->begin(); w != instance->end(); ++w)
            {
                UIWidget *const widget = *w;
                const UIPoint local(point.x - widget->GetLocation().x + GetScrollLocation().x, point.y - widget->GetLocation().y + GetScrollLocation().y);
                if (widget->WillDraw() && widget->HitTest(local))
                    return widget->GetWidgetFromPoint(local, mustGetInput);
            }
        }
    }
    return UIWidget::GetWidgetFromPoint(point, mustGetInput);
}
