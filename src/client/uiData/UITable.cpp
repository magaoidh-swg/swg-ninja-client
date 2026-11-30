// UITable.cpp -- see UITable.h.
#include "UITable.h"

#include "UICanvas.h"
#include "UIClock.h"
#include "UIClockNotifier.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIEventCallback.h"
#include "UIImage.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPalette.h"
#include "UITableModel.h"
#include "UITableTypes.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UIUtils.h"

#include <algorithm>
#include <cmath>

const char *const UITable::TypeName = "Table";   // string

// the static initialisers
const UILowerString UITable::PropertyName::TableModel("TableModel");
const UILowerString UITable::PropertyName::SelectionTextColor("SelectionTextColor");
const UILowerString UITable::PropertyName::SelectionMultipleOnDrag("SelectionMultipleOnDrag");
const UILowerString UITable::PropertyName::SelectionColorRect("SelectionColorRect");
const UILowerString UITable::PropertyName::SelectionColorBackground("SelectionColorBackground");
const UILowerString UITable::PropertyName::SelectionAllowedRow("SelectionAllowedRow");
const UILowerString UITable::PropertyName::SelectionAllowedMultiRow("SelectionAllowedMultiRow");
const UILowerString UITable::PropertyName::SelectedRowCount("SelectedRowCount");
const UILowerString UITable::PropertyName::SelectedRow("SelectedRow");
const UILowerString UITable::PropertyName::ScrollWheelSelection("ScrollWheelSelection");
const UILowerString UITable::PropertyName::GridEdgeVertical("GridEdgeVertical");
const UILowerString UITable::PropertyName::GridColorVertical("GridColorVertical");
const UILowerString UITable::PropertyName::GridColorHorizontal("GridColorHorizontal");
const UILowerString UITable::PropertyName::DefaultTextStyle("DefaultTextStyle");
const UILowerString UITable::PropertyName::DefaultTextColor("DefaultTextColor");
const UILowerString UITable::PropertyName::ColumnSizeDataSource("ColumnSizeDataSource");
const UILowerString UITable::PropertyName::ColumnResizePolicy("ColumnResizePolicy");
const UILowerString UITable::PropertyName::CellPadding("CellPadding");
const UILowerString UITable::PropertyName::CellHeight("CellHeight");

const UILowerString UITable::ColumnSizeInfo::PropertyName::Proportion("Proportion");
const UILowerString UITable::ColumnSizeInfo::PropertyName::Constant("Constant");
const UILowerString UITable::ColumnSizeInfo::PropertyName::Width("Width");

namespace
{
    const long kMinColumnSize = 24;

    // the early-out of the early vector::erase(remove(...)): all elements equal to `value` are removed
    void eraseValue(UITable::LongVector &v, long value) { v.erase(std::remove(v.begin(), v.end(), value), v.end()); }
}

void UITable::ColumnSizeInfo::updateFromData(const UIData &data)
{
    data.GetPropertyBoolean(PropertyName::Constant, constant);
    data.GetPropertyFloat(PropertyName::Proportion, proportion);
    data.GetPropertyLong(PropertyName::Width, width);
}

void UITable::ColumnSizeInfo::updateData(UIData &data) const
{
    data.SetPropertyBoolean(PropertyName::Constant, constant);
    data.SetPropertyFloat(PropertyName::Proportion, proportion);
    data.SetPropertyLong(PropertyName::Width, width);
}

UITable::UITable()
    : UIWidget(), UINotification(), UINotificationServer(), UIEventCallback(), mTableModel(nullptr), mGridColorHorizontal(UIColor::black),
      mGridColorVertical(UIColor::black), mCellHeight(16), mCellPadding(1, 1), mColumnSizes(new ColumnSizeInfoVector), mCachedColumnCount(0),
      mCachedRowCount(0), mDefaultRendererText(new UIText), mDefaultRendererImage(new UIImage), mSelectedRows(new LongVector), mSelectedRowsInternal(new LongVector),
      mSelectionAllowedRow(true), mSelectionAllowedRowMultiple(true), mSelectionColorBackground(UIColor::cyan), mSelectionColorRect(UIColor::red),
      mSelectionTextColor(0x88, 0x00, 0x00), mDefaultTextColor(UIColor::white), mMouseDown(false), mMouseDownCell(0, 0), mMouseDragLastCell(0, 0),
      mMouseMoveLastPoint(0, 0), mSelectionChangeInProgress(true), mTableExtent(0, 0), mSelectionMultipleOnDrag(false), mColumnSizeDataSource(nullptr),
      mUpdatingColumnWidths(false), mScrollWheelSelection(false), mIgnoreDataChanges(false), mGridEdgeVertical(false), mIgnoreSortingChanges(false)
{
    SetBackgroundColor(UIColor(0xc8, 0xc8, 0xc8, 0xff));
    SetBackgroundOpacity(1.0f);

    mDefaultRendererText->Attach(this);
    mDefaultRendererImage->Attach(this);

    mDefaultRendererText->SetMargin(UIRect(2, 1, 2, 1));
    mDefaultRendererText->SetMaxLines(1);
    mDefaultRendererText->SetPreLocalized(true);

    AddCallback(this);
}

UITable::~UITable()
{
    RemoveCallback(this);
    SetColumnSizeDataSource(nullptr);
    mDefaultRendererText->Detach(this);
    mDefaultRendererImage->Detach(this);
    SetTableModel(nullptr);
    delete mColumnSizes;
    mColumnSizes = nullptr;
    delete mSelectedRows;
    mSelectedRows = nullptr;
    delete mSelectedRowsInternal;
    mSelectedRowsInternal = nullptr;
}

bool UITable::IsA(const UITypeID type) const { return type == TUITable || UIWidget::IsA(type); }

const char *UITable::GetTypeName() const { return TypeName; }

UIBaseObject *UITable::Clone() const { return new UITable; }

UIStyle *UITable::GetStyle() const { return nullptr; }

void UITable::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::ColumnSizeDataSource);
    out.push_back(PropertyName::DefaultTextStyle);
    out.push_back(PropertyName::TableModel);
    UIWidget::GetLinkPropertyNames(out);
}

void UITable::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUITable, out);
    out.push_back(PropertyName::CellHeight);
    out.push_back(PropertyName::CellPadding);
    out.push_back(PropertyName::ColumnResizePolicy);
    out.push_back(PropertyName::ColumnSizeDataSource);
    out.push_back(PropertyName::DefaultTextColor);
    out.push_back(PropertyName::DefaultTextStyle);
    out.push_back(PropertyName::GridColorHorizontal);
    out.push_back(PropertyName::GridColorVertical);
    out.push_back(PropertyName::SelectedRow);
    out.push_back(PropertyName::SelectedRowCount);
    out.push_back(PropertyName::SelectionAllowedMultiRow);
    out.push_back(PropertyName::SelectionAllowedRow);
    out.push_back(PropertyName::SelectionColorBackground);
    out.push_back(PropertyName::SelectionColorRect);
    out.push_back(PropertyName::SelectionMultipleOnDrag);
    out.push_back(PropertyName::SelectionTextColor);
    out.push_back(PropertyName::TableModel);
    out.push_back(PropertyName::ScrollWheelSelection);
    out.push_back(PropertyName::GridEdgeVertical);
    UIWidget::GetPropertyNames(out, forCopy);
}

bool UITable::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::TableModel)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUITableModel);
        if (object != nullptr || value.empty())
        {
            SetTableModel(static_cast<UITableModel *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ColumnSizeDataSource)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIDataSource);
        if (object != nullptr || value.empty())
        {
            SetColumnSizeDataSource(static_cast<UIDataSource *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ColumnResizePolicy)
    {
    }
    else if (name == PropertyName::SelectedRow)
    {
        long index = -1;
        if (!UIUtils::ParseLong(value, index))
            return false;
        SelectRow(index);
        return true;
    }
    else if (name == PropertyName::SelectedRowCount)
        return false;
    else if (name == PropertyName::SelectionAllowedRow)
        return UIUtils::ParseBoolean(value, mSelectionAllowedRow);
    else if (name == PropertyName::SelectionAllowedMultiRow)
        return UIUtils::ParseBoolean(value, mSelectionAllowedRowMultiple);
    else if (name == PropertyName::CellPadding)
    {
        UIPoint pt(0, 0);
        if (!UIUtils::ParsePoint(value, pt))
            return false;
        SetCellPadding(pt);
        return true;
    }
    else if (name == PropertyName::CellHeight)
    {
        long height = -1;
        if (!UIUtils::ParseLong(value, height))
            return false;
        SetCellHeight(height);
        return true;
    }
    else if (name == PropertyName::GridColorHorizontal)
        return UIUtils::ParseColor(value, mGridColorHorizontal);
    else if (name == PropertyName::GridColorVertical)
        return UIUtils::ParseColor(value, mGridColorVertical);
    else if (name == PropertyName::GridEdgeVertical)
        return UIUtils::ParseBoolean(value, mGridEdgeVertical);
    else if (name == PropertyName::DefaultTextStyle)
    {
        mDefaultRendererText->SetParent(this);
        mDefaultRendererText->SetProperty(UIText::PropertyName::Font, value);
        mDefaultRendererText->SetParent(nullptr);
    }
    else if (name == PropertyName::DefaultTextColor)
        return UIUtils::ParseColor(value, mDefaultTextColor);
    else if (name == PropertyName::SelectionTextColor)
        return UIUtils::ParseColor(value, mSelectionTextColor);
    else if (name == PropertyName::SelectionColorBackground)
        return UIUtils::ParseColor(value, mSelectionColorBackground);
    else if (name == PropertyName::SelectionColorRect)
        return UIUtils::ParseColor(value, mSelectionColorRect);
    else if (name == PropertyName::SelectionMultipleOnDrag)
        return UIUtils::ParseBoolean(value, mSelectionMultipleOnDrag);
    else if (name == PropertyName::ScrollWheelSelection)
        return UIUtils::ParseBoolean(value, mScrollWheelSelection);
    else
        UIPalette::TrySetProperty(*this, name, value);

    return UIWidget::SetProperty(name, value);
}

bool UITable::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::TableModel)
    {
        if (mTableModel)
        {
            GetPathTo(value, mTableModel);
            return true;
        }
    }
    else if (name == PropertyName::ColumnSizeDataSource)
    {
        if (mColumnSizeDataSource)
        {
            GetPathTo(value, mColumnSizeDataSource);
            return true;
        }
    }
    else if (name == PropertyName::ColumnResizePolicy)
    {
    }
    else if (name == PropertyName::SelectedRow)
        return UIUtils::FormatLong(value, GetLastSelectedRow());
    else if (name == PropertyName::SelectedRowCount)
        return UIUtils::FormatLong(value, static_cast<long>(mSelectedRows->size()));
    else if (name == PropertyName::SelectionAllowedRow)
        return UIUtils::FormatBoolean(value, mSelectionAllowedRow);
    else if (name == PropertyName::SelectionAllowedMultiRow)
        return UIUtils::FormatBoolean(value, mSelectionAllowedRowMultiple);
    else if (name == PropertyName::CellPadding)
        return UIUtils::FormatPoint(value, mCellPadding);
    else if (name == PropertyName::CellHeight)
        return UIUtils::FormatLong(value, mCellHeight);
    else if (name == PropertyName::GridColorHorizontal)
        return UIUtils::FormatColor(value, mGridColorHorizontal);
    else if (name == PropertyName::GridColorVertical)
        return UIUtils::FormatColor(value, mGridColorVertical);
    else if (name == PropertyName::GridEdgeVertical)
        return UIUtils::FormatBoolean(value, mGridEdgeVertical);
    else if (name == PropertyName::DefaultTextStyle)
    {
        mDefaultRendererText->SetParent(const_cast<UITable *>(this));
        const bool result = mDefaultRendererText->GetProperty(UIText::PropertyName::Font, value);
        mDefaultRendererText->SetParent(nullptr);
        return result;
    }
    else if (name == PropertyName::DefaultTextColor)
        return UIUtils::FormatColor(value, mDefaultTextColor);
    else if (name == PropertyName::SelectionTextColor)
        return UIUtils::FormatColor(value, mSelectionTextColor);
    else if (name == PropertyName::SelectionColorBackground)
        return UIUtils::FormatColor(value, mSelectionColorBackground);
    else if (name == PropertyName::SelectionColorRect)
        return UIUtils::FormatColor(value, mSelectionColorRect);
    else if (name == PropertyName::SelectionMultipleOnDrag)
        return UIUtils::FormatBoolean(value, mSelectionMultipleOnDrag);
    else if (name == PropertyName::ScrollWheelSelection)
        return UIUtils::FormatBoolean(value, mScrollWheelSelection);

    return UIWidget::GetProperty(name, value);
}

// the column's justification / alignment flags override the cell type's alignment, in this order
void UITable::handleTextFlags(int flags, UIText *text) const
{
    if (flags & UITableFlags::RightHorizontalJustified)
        text->SetAlignment(2);
    if (flags & UITableFlags::CenterHorizontalJustified)
        text->SetAlignment(1);
    if (flags & UITableFlags::LeftHorizontalJustified)
        text->SetAlignment(0);
    if (flags & UITableFlags::TopVerticalAligned)
        text->SetAlignmentVertical(0);
    if (flags & UITableFlags::CenterVerticalAligned)
        text->SetAlignmentVertical(1);
    if (flags & UITableFlags::BottomVerticalAligned)
        text->SetAlignmentVertical(2);
}

// the visible rows are found from the scroll position (x87 at the retail 24 bit precision); grid lines, then column by column the cells
void UITable::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);
    if (!mTableModel)
        return;

    const UIPoint scrollLocation(GetScrollLocation());
    const UIPoint size(GetSize());
    const UIColor oldColor = canvas.GetColor();
    const UISize halfCellPadding(mCellPadding.x / 2, mCellPadding.y / 2);
    const long totalCellHeight = mCellHeight + mCellPadding.y;

    long rowStart = 0;
    const long rowsTimesHeight = mCachedRowCount * totalCellHeight;
    if (static_cast<double>(rowsTimesHeight) > 0.0)
    {
        const float percent = static_cast<float>(static_cast<double>(scrollLocation.y) / static_cast<double>(rowsTimesHeight));
        const float scaled = static_cast<float>(static_cast<double>(percent) * static_cast<double>(mCachedRowCount));
        rowStart = UIFtol(std::floor(static_cast<double>(scaled)));
    }
    long rowEnd = rowStart;
    if (totalCellHeight > 0)
    {
        const float q = static_cast<float>(static_cast<double>(size.y) / static_cast<double>(totalCellHeight));
        rowEnd = std::min(mCachedRowCount, rowStart + static_cast<long>(UIFtol(std::ceil(static_cast<double>(q)))));
    }

    long x = 0;
    UILine line;
    if (mCellPadding.y > 0)
    {
        line.p1.x = static_cast<float>(scrollLocation.x);
        line.p2.x = static_cast<float>(static_cast<double>(static_cast<float>(size.x)) + static_cast<double>(line.p1.x));

        bool lastRowSelected = false;
        long y = totalCellHeight * rowStart;
        for (long row = rowStart; row <= rowEnd; ++row, y += totalCellHeight)
        {
            canvas.SetColor(oldColor);
            if (IsRowSelected(row))
            {
                if (mCellHeight + mCellPadding.y + y >= scrollLocation.y && y < scrollLocation.y + size.y)
                {
                    canvas.ModifyColor(mSelectionColorBackground);
                    canvas.BltFrom(nullptr, UIPoint::zero, UIPoint(scrollLocation.x, halfCellPadding.y + y), UISize(size.x, mCellHeight));
                    canvas.SetColor(oldColor);
                }
            }
            if (y < scrollLocation.y)
                continue;
            if (y >= scrollLocation.y + size.y)
                break;

            line.p1.y = line.p2.y = static_cast<float>(y);
            const bool isRowSelected = IsRowSelected(row);
            canvas.ModifyColor(isRowSelected || lastRowSelected ? mSelectionColorRect : mGridColorHorizontal);
            lastRowSelected = isRowSelected;
            canvas.RenderLine(line);
        }
    }

    canvas.SetColor(oldColor);

    if (mCellPadding.x > 0)
    {
        line.p1.y = static_cast<float>(scrollLocation.y);
        const float bottom = static_cast<float>(static_cast<double>(static_cast<float>(size.y)) + static_cast<double>(line.p1.y));
        const float extent = static_cast<float>(mTableExtent.y);
        line.p2.y = bottom < extent ? bottom : extent;

        canvas.ModifyColor(mGridColorVertical);

        long lastColumnWidth = 0;
        for (long col = 0; col <= mCachedColumnCount; ++col, x += mCellPadding.x + lastColumnWidth)
        {
            lastColumnWidth = col < mCachedColumnCount ? (*mColumnSizes)[static_cast<size_t>(col)].width : 0;
            if (!(mGridEdgeVertical || (col != 0 && col != mCachedColumnCount)))
                continue;
            if (x < scrollLocation.x || x >= scrollLocation.x + size.x)
                continue;
            line.p1.x = line.p2.x = static_cast<float>(x);
            canvas.RenderLine(line);
        }
    }

    // the cells, column by column
    UIPoint pt(halfCellPadding.x, 0);
    long lastColumnWidth = 0;
    UIString tmpStr;
    for (long col = 0; col < mCachedColumnCount; ++col, pt.x += lastColumnWidth + mCellPadding.x)
    {
        lastColumnWidth = (*mColumnSizes)[static_cast<size_t>(col)].width;
        if (pt.x >= scrollLocation.x + mTableExtent.x || pt.x + lastColumnWidth < scrollLocation.x)
            continue;

        pt.y = halfCellPadding.y + totalCellHeight * rowStart;
        const UITableTypes::CellType columnType = mTableModel->GetColumnCellType(static_cast<int>(col));
        const int flags = mTableModel->GetColumnCellFlags(static_cast<int>(col));
        if (columnType == UITableTypes::CT_none)
            continue;

        for (long row = rowStart; row < rowEnd; ++row, pt.y += totalCellHeight)
        {
            canvas.SetColor(oldColor);
            const bool isRowSelected = IsRowSelected(row);
            UIWidget *widgetToRender = nullptr;

            switch (columnType)
            {
            case UITableTypes::CT_image:
            {
                UIImageStyle *imageStyle = nullptr;
                if (mTableModel->GetValueAtImage(static_cast<int>(row), static_cast<int>(col), imageStyle) && imageStyle && imageStyle->GetHeight() != 0)
                {
                    UIImage *const image = mDefaultRendererImage;
                    image->SetHeight(mCellHeight);
                    image->SetWidth(std::min(lastColumnWidth, static_cast<long>(imageStyle->GetWidth() * mCellHeight / imageStyle->GetHeight())));
                    image->SetStyle(imageStyle);
                    widgetToRender = image;
                }
                break;
            }
            case UITableTypes::CT_bool:
            {
                bool b = false;
                if (mTableModel->GetValueAtBool(static_cast<int>(row), static_cast<int>(col), b))
                    UIUtils::FormatBoolean(tmpStr, b);
                else
                    tmpStr.clear();
                UIText *const text = mDefaultRendererText;
                text->SetTextColor(isRowSelected ? mSelectionTextColor : mDefaultTextColor);
                text->SetAlignment(1);
                text->SetLocalText(tmpStr);
                text->SetSize(UISize(lastColumnWidth, mCellHeight));
                widgetToRender = text;
                handleTextFlags(flags, text);
                break;
            }
            case UITableTypes::CT_integer:
            case UITableTypes::CT_percent:
            {
                int i = 0;
                if (mTableModel->GetValueAtInteger(static_cast<int>(row), static_cast<int>(col), i))
                    UIUtils::FormatLong(tmpStr, i);
                else
                    tmpStr.clear();
                if (columnType == UITableTypes::CT_percent)
                    tmpStr.append(1, u'%');
                UIText *const text = mDefaultRendererText;
                text->SetTextColor(isRowSelected ? mSelectionTextColor : mDefaultTextColor);
                text->SetAlignment(2);
                text->SetLocalText(tmpStr);
                text->SetSize(UISize(lastColumnWidth, mCellHeight));
                widgetToRender = text;
                handleTextFlags(flags, text);
                break;
            }
            case UITableTypes::CT_float:
            {
                float f = 0.0f;
                if (mTableModel->GetValueAtFloat(static_cast<int>(row), static_cast<int>(col), f))
                    UIUtils::FormatFloat(tmpStr, f);
                else
                    tmpStr.clear();
                UIText *const text = mDefaultRendererText;
                text->SetTextColor(isRowSelected ? mSelectionTextColor : mDefaultTextColor);
                text->SetAlignment(2);
                text->SetLocalText(tmpStr);
                text->SetSize(UISize(lastColumnWidth, mCellHeight));
                widgetToRender = text;
                handleTextFlags(flags, text);
                break;
            }
            case UITableTypes::CT_widget:
            {
                mTableModel->GetValueAtWidget(static_cast<int>(row), static_cast<int>(col), widgetToRender);
                if (widgetToRender)
                    widgetToRender->SetSize(UISize(lastColumnWidth, mCellHeight));
                break;
            }
            case UITableTypes::CT_text:
            default:
            {
                if (!mTableModel->GetValueAtText(static_cast<int>(row), static_cast<int>(col), tmpStr))
                    tmpStr.clear();
                UIText *const text = mDefaultRendererText;
                text->SetTextColor(isRowSelected ? mSelectionTextColor : mDefaultTextColor);
                text->SetAlignment(0);
                text->SetLocalText(tmpStr);
                text->SetSize(UISize(lastColumnWidth, mCellHeight));
                widgetToRender = text;
                handleTextFlags(flags, text);
                break;
            }
            }

            if (widgetToRender)
            {
                if (widgetToRender == mDefaultRendererText)
                {
                    mDefaultRendererText->SetTruncateElipsis(true);
                    const UITextStyle *const textStyle = mDefaultRendererText->GetTextStyle();
                    if (textStyle)
                    {
                        const long leading = textStyle->GetLeading();
                        const long lines = leading != 0 ? mDefaultRendererText->GetHeight() / leading : 0;
                        mDefaultRendererText->SetMaxLines(std::max(1L, lines));
                    }
                    else
                        mDefaultRendererText->SetMaxLines(1);
                }
                canvas.PushState();
                canvas.Translate(pt);
                canvas.Clip(widgetToRender->GetRect());
                widgetToRender->Render(canvas);
                canvas.PopState();
            }
        }
    }
}

// the model's notification server is listened to; the old column widths and the selection are dropped
void UITable::SetTableModel(UITableModel *model)
{
    RemoveProperty(PropertyName::TableModel);
    if (mTableModel)
        mTableModel->StopListening(static_cast<UINotification *>(this));

    bool changed = false;
    if (model != mTableModel)
    {
        if (model)
            model->Attach(this);
        if (mTableModel)
            mTableModel->Detach(this);
        mTableModel = model;
        changed = true;
    }

    if (mTableModel)
        mTableModel->Listen(static_cast<UINotification *>(this));

    if (changed)
    {
        mColumnSizes->clear();
        mCachedColumnCount = 0;
        mSelectedRows->clear();
        mSelectedRowsInternal->clear();
        updateCellCounts();
        refreshCellData();
        SendNotification(UINotification::TableDataChanged, mTableModel);
        SendNotification(UINotification::TableColumnsChanged, this);
    }
}

// model changes refresh the cell data / counts and are relayed to the table's own listeners; the clock scrolls while a drag is outside the table
// the column size data source re-reads the widths
void UITable::Notify(UINotificationServer *notifyingObject, UIBaseObject *, UINotification::Code code)
{
    if (notifyingObject == (mTableModel ? static_cast<UINotificationServer *>(mTableModel) : nullptr))
    {
        if (code == UINotification::TableSortingChanged)
        {
            refreshCellData();
            mSelectedRows->clear();
            if (mTableModel)
            {
                for (LongVector::const_iterator it = mSelectedRowsInternal->begin(); it != mSelectedRowsInternal->end(); ++it)
                    mSelectedRows->push_back(mTableModel->GetVisualDataRowIndex(*it));
            }
            if (!mSelectedRows->empty() && !mIgnoreSortingChanges)
                ScrollToRow(static_cast<int>(mSelectedRows->back()));
        }
        else if (code == UINotification::TableColumnsChanged)
        {
            if (!mIgnoreDataChanges)
            {
                refreshCellData();
                updateCellCounts();
                refreshCellData();
            }
        }
        else if (code == UINotification::TableDataChanged)
        {
            if (!mIgnoreDataChanges)
                refreshCellData();
        }
        SendNotification(code, mTableModel);
    }
    else if (notifyingObject == &UIClockNotifier::server())
    {
        if (mMouseDown)
        {
            UIPoint scrollLocation(GetScrollLocation());
            const long y = mMouseMoveLastPoint.y;
            if (y < 0)
                scrollLocation.y += y;
            else if (y > GetSize().y)
                scrollLocation.y += y - GetSize().y;
            const long x = mMouseMoveLastPoint.x;
            if (x < 0)
                scrollLocation.x += x;
            else if (x > GetSize().x)
                scrollLocation.x += x - GetSize().x;
            ScrollToPoint(scrollLocation);
        }
    }
    else if (notifyingObject == (mColumnSizeDataSource ? static_cast<UINotificationServer *>(mColumnSizeDataSource) : nullptr))
    {
        if (mTableModel && !mUpdatingColumnWidths)
        {
            updateColumnSizeInfo();
            updateColumnWidths();
        }
    }
}

void UITable::refreshCellData() {}

void UITable::updateCellCounts()
{
    const long oldColumnCount = mCachedColumnCount;
    mCachedColumnCount = mTableModel ? mTableModel->GetColumnCount() : 0;
    const long oldRowCount = mCachedRowCount;
    mCachedRowCount = mTableModel ? mTableModel->GetRowCount() : 0;
    if (oldRowCount != mCachedRowCount)
        updateExtent();
    if (oldColumnCount != mCachedColumnCount)
        updateColumnWidths();
}

void UITable::updateExtent()
{
    SetMinimumScrollExtent(UIPoint::zero);
    UISize scrollExtent(0, 0);
    GetScrollExtent(scrollExtent);
    scrollExtent.x = GetSize().x;
    scrollExtent.y = (mCellPadding.y + mCellHeight) * mCachedRowCount;
    mTableExtent = scrollExtent;
    SetScrollExtent(scrollExtent);
    SetMinimumScrollExtent(scrollExtent);
}

void UITable::ScrollToRow(int targetRow)
{
    long top = 0, bottom = 0;
    if (!GetTotalRowExtents(targetRow, top, bottom))
        return;
    const UIPoint &scrollLocation = GetScrollLocation();
    if (scrollLocation.y + GetSize().y <= bottom)
        ScrollToPoint(UIPoint(0, bottom - GetSize().y));
    else if (top < scrollLocation.y)
        ScrollToPoint(UIPoint(0, top));
}

void UITable::GetScrollSizes(UISize &pageSize, UISize &lineSize) const
{
    pageSize.x = GetSize().x / 2;
    pageSize.y = GetSize().y / 2;
    lineSize.y = mCellPadding.y + mCellHeight;
}

long UITable::GetTotalColumnAvailableWidth() const
{
    const long minimumWidthToDivide = mCachedColumnCount * 4;
    const long available = -(mCellPadding.x * mCachedColumnCount) - mCellPadding.x / 2 + GetSize().x;
    return std::max(available, minimumWidthToDivide);
}

void UITable::updateColumnWidths()
{
    if (mUpdatingColumnWidths)
        return;
    mUpdatingColumnWidths = true;

    long widthToDivide = GetTotalColumnAvailableWidth();

    if (mCachedColumnCount == static_cast<long>(mColumnSizes->size()))
    {
        for (ColumnSizeInfoVector::const_iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
        {
            if (it->constant)
                widthToDivide -= it->width;
        }

        long total = 0;
        for (ColumnSizeInfoVector::iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
        {
            if (!it->constant)
            {
                const long scaled = UIFtol(static_cast<double>(static_cast<float>(static_cast<double>(widthToDivide) * static_cast<double>(it->proportion))));
                const long width = scaled < 5 ? 4 : scaled;
                total += width;
                it->width = width;
            }
        }

        if (total < widthToDivide)
        {
            long widthRemainder = widthToDivide - total;
            for (ColumnSizeInfoVector::reverse_iterator rit = mColumnSizes->rbegin(); rit != mColumnSizes->rend() && widthRemainder != 0; ++rit)
            {
                if (!rit->constant)
                {
                    ++rit->width;
                    --widthRemainder;
                }
            }
        }
        updateColumnSizeDataSource();
    }
    else
    {
        if (mColumnSizeDataSource)
            mColumnSizes->clear();

        if (mCachedColumnCount != 0)
        {
            const int numColumnsUpdated = updateColumnSizeInfo();
            long newWidthToDivide = widthToDivide;
            const int numDividers = static_cast<int>(mCachedColumnCount) - numColumnsUpdated;
            int i = 0;
            for (; i < numColumnsUpdated; ++i)
            {
                const ColumnSizeInfo &csi = (*mColumnSizes)[static_cast<size_t>(i)];
                if (csi.constant)
                    newWidthToDivide -= csi.width;
            }
            if (numDividers != 0)
            {
                const long columnSize = newWidthToDivide / numDividers;
                long widthRemainder = newWidthToDivide - columnSize * numDividers;
                for (; i < mCachedColumnCount; ++i)
                {
                    ColumnSizeInfo &csi = (*mColumnSizes)[static_cast<size_t>(i)];
                    csi.width = columnSize;
                    if (widthRemainder > 0)
                    {
                        ++csi.width;
                        --widthRemainder;
                    }
                }
            }
            for (ColumnSizeInfoVector::const_iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
            {
                if (it->constant)
                    widthToDivide -= it->width;
            }
            for (ColumnSizeInfoVector::iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
            {
                if (widthToDivide != 0 && !it->constant)
                    it->proportion = static_cast<float>(static_cast<double>(it->width) / static_cast<double>(widthToDivide));
            }
        }
    }

    SendNotification(UINotification::TableColumnsChanged, this);
    mUpdatingColumnWidths = false;
}

void UITable::SetSize(const UISize &size)
{
    if (size.x == GetSize().x && size.y == GetSize().y)
        return;
    UIWidget::SetSize(size);
    updateExtent();
    updateColumnWidths();
    SendNotification(UINotification::TableSizeChanged, this);
}

void UITable::SetCellPadding(const UISize &size)
{
    const long oldX = mCellPadding.x;
    mCellPadding = size;
    updateExtent();
    if (mCellPadding.x != oldX)
        updateColumnWidths();
}

void UITable::SetCellHeight(long height)
{
    mCellHeight = height;
    updateExtent();
}

void UITable::Link()
{
    UIBaseObject::Link();
    mDefaultRendererText->SetParent(this);
    mDefaultRendererText->Link();
    mDefaultRendererText->SetParent(nullptr);
    mDefaultRendererImage->SetParent(this);
    mDefaultRendererImage->Link();
    mDefaultRendererImage->SetParent(nullptr);
    updateCellCounts();
}

// the selection becomes exactly {row} (nothing when row is negative; a refused or out of range row clears it without a callback)
void UITable::SelectRow(long row)
{
    if (mSelectedRows->size() == 1 && mSelectedRows->front() == row)
        return;

    const bool wasEmpty = mSelectedRows->empty();
    mSelectedRows->clear();
    mSelectedRowsInternal->clear();

    if (row < 0)
    {
        if (wasEmpty)
            return;
    }
    else
    {
        if (!mSelectionAllowedRow)
            return;
        if (mCachedRowCount <= row)
            return;
        mSelectedRows->push_back(row);
        mSelectedRowsInternal->push_back(GetLogicalDataRowIndex(static_cast<int>(row)));
    }
    SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
}

void UITable::AddRowSelection(long row)
{
    if (row < 0 || !mSelectionAllowedRow)
        return;
    if (mSelectionAllowedRowMultiple)
    {
        const long logicalRow = GetLogicalDataRowIndex(static_cast<int>(row));
        eraseValue(*mSelectedRows, row);
        eraseValue(*mSelectedRowsInternal, logicalRow);
        mSelectedRows->push_back(row);
        mSelectedRowsInternal->push_back(logicalRow);
        SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
    }
    else
        SelectRow(row);
}

void UITable::RemoveRowSelection(long row)
{
    if (row < 0)
        return;
    if (mSelectionAllowedRowMultiple)
    {
        const long logicalRow = GetLogicalDataRowIndex(static_cast<int>(row));
        eraseValue(*mSelectedRows, row);
        eraseValue(*mSelectedRowsInternal, logicalRow);
        SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
    }
    else
        SelectRow(-1);
}

bool UITable::IsRowSelected(long row) const { return std::find(mSelectedRows->begin(), mSelectedRows->end(), row) != mSelectedRows->end(); }

// only the y coordinate is translated by the scroll location (the column comes from the unscrolled x)
bool UITable::GetCellFromPoint(const UIPoint &pt, long *row, long *col) const
{
    const long translatedY = GetScrollLocation().y + pt.y;
    if (row)
        *row = std::min(mCachedRowCount - 1, translatedY / (mCellPadding.y + mCellHeight));

    bool inside = true;
    if (pt.y < 0 || GetSize().y <= pt.y || translatedY < 0 || mTableExtent.y <= translatedY)
        inside = false;

    if (col)
    {
        *col = -1;
        long curX = 0;
        long index = 0;
        for (ColumnSizeInfoVector::const_iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it, ++index)
        {
            curX += it->width;
            if (curX > pt.x)
            {
                *col = index;
                break;
            }
        }
    }
    return inside;
}

void UITable::addRangeSelection(long one, long two)
{
    if (one <= two)
    {
        for (long i = one; i <= two; ++i)
            AddRowSelection(i);
    }
    else
    {
        for (long i = one; i >= two; --i)
            AddRowSelection(i);
    }
}

void UITable::removeRangeSelection(long one, long two)
{
    if (one <= two)
    {
        for (long i = one; i <= two; ++i)
            RemoveRowSelection(i);
    }
    else
    {
        for (long i = one; i >= two; --i)
            RemoveRowSelection(i);
    }
}

bool UITable::ProcessMessage(const UIMessage &msg)
{
    if (UIWidget::ProcessMessage(msg))
        return true;

    switch (msg.Type)
    {
    case UIMessage::LeftMouseDown:
    case UIMessage::RightMouseDown:
    {
        long row = -1;
        if (!GetCellFromPoint(msg.MouseCoords, &row, nullptr))
            return false;

        if (msg.Modifiers.LeftControl)
        {
            if (IsRowSelected(row))
                RemoveRowSelection(row);
            else if (mSelectionAllowedRowMultiple)
                AddRowSelection(row);
            else
                SelectRow(row);
        }
        else if (mSelectionAllowedRowMultiple && (msg.Modifiers.LeftShift || msg.Modifiers.RightShift))
            addRangeSelection(std::max(0L, GetLastSelectedRow()), row);
        else if (!(mSelectedRows->size() == 1 && mSelectedRows->front() == row))
        {
            // a right click inside the selection keeps it (the popup menu relies on this)
            if (msg.Type == UIMessage::LeftMouseDown || !IsRowSelected(row))
                SelectRow(row);
        }

        if (msg.Type == UIMessage::LeftMouseDown)
        {
            mMouseDown = true;
            mMouseDownCell.y = row;
            mMouseDragLastCell.y = row;
            UIClockNotifier::server().ListenPerFrame(static_cast<UINotification *>(this));
        }
        return true;
    }

    case UIMessage::LeftMouseUp:
    case UIMessage::MouseExit:
        mMouseDown = false;
        UIClockNotifier::server().StopListening(static_cast<UINotification *>(this));
        return false;

    case UIMessage::MouseMove:
    {
        if (!mMouseDown)
            return false;
        long row = -1;
        GetCellFromPoint(msg.MouseCoords, &row, nullptr);
        if (row >= 0 && row != mMouseDragLastCell.y)
        {
            if (mSelectionAllowedRowMultiple && mSelectionMultipleOnDrag)
            {
                removeRangeSelection(row, mMouseDragLastCell.y);
                addRangeSelection(mMouseDownCell.y, row);
            }
            else
                SelectRow(row);
            mMouseDragLastCell.y = row;
        }
        mMouseMoveLastPoint = msg.MouseCoords;
        return true;
    }

    case UIMessage::KeyDown:
    case UIMessage::KeyRepeat:
    {
        UISize pageSize(0, 0), lineSize(0, 0);
        GetScrollSizes(pageSize, lineSize);
        long targetRow = mMouseDragLastCell.y;

        if (msg.Keystroke == UIMessage::DownArrow)
        {
            if (targetRow >= mCachedRowCount)
                return true;
            ++targetRow;
        }
        else if (msg.Keystroke == UIMessage::UpArrow)
        {
            if (targetRow == 0)
                return true;
            --targetRow;
        }
        else if (msg.Keystroke == UIMessage::PageDown)
            targetRow += pageSize.y / (mCellPadding.y + mCellHeight);
        else if (msg.Keystroke == UIMessage::PageUp)
            targetRow -= pageSize.y / (mCellPadding.y + mCellHeight);
        else if (msg.Keystroke == UIMessage::Home)
            targetRow = 0;
        else if (msg.Keystroke == UIMessage::End)
            targetRow = mCachedRowCount - 1;
        else
            return false;

        MoveStuff(targetRow, true, msg.Modifiers.LeftShift || msg.Modifiers.RightShift);
        return true;
    }

    default:
        return false;
    }
}

bool UITable::MoveStuff(long targetRow, bool changesSelection, bool shifted)
{
    targetRow = std::max(0L, std::min(targetRow, mCachedRowCount - 1));

    if (!shifted)
    {
        mMouseDownCell.y = targetRow;
        if (changesSelection)
            SelectRow(targetRow);
    }
    else
    {
        if (targetRow == mMouseDragLastCell.y || !mSelectionAllowedRowMultiple)
            return false;
        removeRangeSelection(targetRow, mMouseDragLastCell.y);
        addRangeSelection(mMouseDownCell.y, targetRow);
    }
    mMouseDragLastCell.y = targetRow;
    ScrollToRow(static_cast<int>(targetRow));
    return true;
}

// In the wheel-selection mode the mouse wheel moves the selection one row; the message is then consumed (returns false).
bool UITable::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == this && msg.Type == UIMessage::MouseWheel && mScrollWheelSelection)
    {
        long targetRow = mMouseDragLastCell.y;
        if (msg.Data < 0)
            ++targetRow;
        else if (msg.Data > 0)
            --targetRow;
        else
            return true;
        if (MoveStuff(targetRow, true, false))
            return false;
    }
    return true;
}

bool UITable::GetTotalColumnExtents(int col, long &x, long &width) const
{
    if (!GetColumnWidth(col, width))
        return false;
    width += mCellPadding.x;
    x = mCellPadding.x * col;
    int i = 0;
    for (ColumnSizeInfoVector::const_iterator it = mColumnSizes->begin(); it != mColumnSizes->end() && i < col; ++it, ++i)
        x += it->width;
    return true;
}

bool UITable::GetColumnWidth(int col, long &width) const
{
    if (col < 0 || col >= static_cast<int>(mColumnSizes->size()))
        return false;
    width = (*mColumnSizes)[static_cast<size_t>(col)].width;
    return true;
}

bool UITable::GetTotalRowExtents(int row, long &top, long &bottom) const
{
    if (row < 0 || row >= mCachedRowCount)
        return false;
    top = (mCellHeight + (row == 0 ? 0 : mCellPadding.y)) * row;
    bottom = mCellPadding.y + mCellHeight + top;
    return true;
}

long UITable::GetLastSelectedRow() const { return mSelectedRows->empty() ? -1 : mSelectedRows->back(); }

int UITable::GetLogicalDataRowIndex(int row) const { return mTableModel ? mTableModel->GetLogicalDataRowIndex(row) : -1; }

// moves the border left of `rightColumn` by dx (both neighbours keep at least 24 pixels), then recomputes the proportions
bool UITable::ResizeColumns(int rightColumn, long dx)
{
    if (dx == 0 || rightColumn < 1 || rightColumn >= static_cast<int>(mColumnSizes->size()))
        return false;

    long &leftWidth = (*mColumnSizes)[static_cast<size_t>(rightColumn - 1)].width;
    long &rightWidth = (*mColumnSizes)[static_cast<size_t>(rightColumn)].width;
    const long totalWidth = leftWidth + rightWidth;

    long newLeft = std::min(leftWidth, kMinColumnSize);
    newLeft = std::max(newLeft, leftWidth + dx);
    newLeft = std::min(newLeft, totalWidth - kMinColumnSize);
    leftWidth = newLeft;
    rightWidth = totalWidth - newLeft;

    long widthToDivide = GetTotalColumnAvailableWidth();
    for (ColumnSizeInfoVector::const_iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
    {
        if (it->constant)
            widthToDivide -= it->width;
    }
    if (widthToDivide != 0)
    {
        for (ColumnSizeInfoVector::iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
        {
            if (!it->constant)
                it->proportion = static_cast<float>(static_cast<double>(it->width) / static_cast<double>(widthToDivide));
        }
    }
    updateColumnSizeDataSource();
    SendNotification(UINotification::TableSizeChanged, this);
    return true;
}

void UITable::GetColumnWidthProportions(FloatVector &fv) const
{
    fv.clear();
    fv.reserve(mColumnSizes->size());
    for (ColumnSizeInfoVector::const_iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
        fv.push_back(it->proportion);
}

bool UITable::RestoreColumnWidthProportions(const FloatVector &fv)
{
    if (mColumnSizes->size() != fv.size())
        return false;
    for (size_t i = 0; i < fv.size(); ++i)
        (*mColumnSizes)[i].proportion = fv[i];
    updateColumnWidths();
    return true;
}

// the model's drag widget for the cell under `point`; `offset` (in/out) becomes the offset of the cursor inside the widget, clamped to the widget
UIWidget *UITable::GetCustomDragWidget(const UIPoint &point, UIPoint &offset)
{
    long row = -1, col = -1;
    if (!GetCellFromPoint(point, &row, &col) || !mTableModel)
        return nullptr;
    UIWidget *const dragWidget = mTableModel->GetDragWidgetAt(static_cast<int>(row), static_cast<int>(col));
    if (!dragWidget)
        return nullptr;

    if (dragWidget->GetParent() == nullptr)
    {
        offset.x -= dragWidget->GetSize().x / 2;
        offset.y -= dragWidget->GetSize().y / 2;
    }
    else
    {
        const UIPoint dragWorld = dragWidget->GetWorldLocation();
        const UIPoint tableWorld = GetWorldLocation();
        const long dx = (dragWorld.x + dragWidget->GetSize().x / 2) - tableWorld.x;
        const long dy = (dragWorld.y + dragWidget->GetSize().y / 2) - tableWorld.y;
        offset.x -= dx;
        offset.y -= dy;
    }
    offset.x = std::min(0, offset.x);
    offset.y = std::min(0, offset.y);
    offset.x = -std::min(dragWidget->GetSize().x, -offset.x);
    offset.y = -std::min(dragWidget->GetSize().y, -offset.y);
    return dragWidget;
}

const UIString &UITable::GetLocalTooltip(const UIPoint &pt) const
{
    if (mTableModel)
    {
        long row = 0, col = 0;
        if (GetCellFromPoint(pt, &row, &col))
        {
            static UIString value;
            if (mTableModel->GetTooltipAt(static_cast<int>(row), static_cast<int>(col), value))
                return value;
        }
    }
    return UIWidget::GetLocalTooltip();
}

void UITable::SetColumnSizeDataSource(UIDataSource *ds)
{
    RemoveProperty(PropertyName::ColumnSizeDataSource);
    if (mColumnSizeDataSource)
        mColumnSizeDataSource->StopListening(static_cast<UINotification *>(this));
    if (ds != mColumnSizeDataSource)
    {
        if (ds)
            ds->Attach(this);
        if (mColumnSizeDataSource)
            mColumnSizeDataSource->Detach(this);
        mColumnSizeDataSource = ds;
        updateColumnWidths();
    }
    if (mColumnSizeDataSource)
        mColumnSizeDataSource->Listen(static_cast<UINotification *>(this));
}

// sizes the column vector to the model and reads the widths the data source has; returns the number of columns it had data for
int UITable::updateColumnSizeInfo()
{
    mColumnSizes->resize(static_cast<size_t>(mCachedColumnCount), ColumnSizeInfo());
    if (!mColumnSizeDataSource)
        return 0;

    const UIDataSource::UIDataList &data = mColumnSizeDataSource->GetDataList();
    int count = 0;
    UIDataSource::UIDataList::const_iterator dit = data.begin();
    for (ColumnSizeInfoVector::iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
    {
        if (dit == data.end())
            break;
        ++count;
        it->updateFromData(**dit);
        ++dit;
    }
    return count;
}

// writes the column widths back to the data source (adding rows as needed) without hearing about it
void UITable::updateColumnSizeDataSource()
{
    if (!mColumnSizeDataSource)
        return;

    mColumnSizeDataSource->StopListening(static_cast<UINotification *>(this));
    const UIDataSource::UIDataList &data = mColumnSizeDataSource->GetDataList();
    bool dataValid = true;
    UIDataSource::UIDataList::const_iterator dit = data.begin();
    for (ColumnSizeInfoVector::const_iterator it = mColumnSizes->begin(); it != mColumnSizes->end(); ++it)
    {
        UIData *row = nullptr;
        if (dataValid)
        {
            if (dit == data.end())
                dataValid = false;
            else
            {
                row = *dit;
                ++dit;
            }
        }
        if (!row)
        {
            row = new UIData;
            mColumnSizeDataSource->AddChild(row);
        }
        it->updateData(*row);
    }
    mColumnSizeDataSource->Listen(static_cast<UINotification *>(this));
}

void UITable::SetColumnSizeInfo(const ColumnSizeInfoVector &csiv)
{
    *mColumnSizes = csiv;
    mCachedColumnCount = static_cast<long>(csiv.size());
    updateColumnWidths();
}

int UITable::GetRowCount() const { return mTableModel ? mTableModel->GetRowCount() : 0; }
