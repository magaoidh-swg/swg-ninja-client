// UIList.cpp -- see UIList.h.
#include "UIList.h"

#include "UICanvas.h"
#include "UIClock.h"
#include "UIClockNotifier.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIImage.h"
#include "UIListStyle.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIRectangleStyle.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIWidgetRectangleStyles.h"

#include <algorithm>

const char *const UIList::TypeName = "List";

// the static initialisers
const UILowerString UIList::DataProperties::LOCALTEXT("LocalText");
const UILowerString UIList::DataProperties::TEXT("Text");
const UILowerString UIList::PropertyName::DataSource("DataSource");
const UILowerString UIList::PropertyName::RenderSeperatorLines("RenderSeperatorLines");
const UILowerString UIList::PropertyName::SelectedRow("SelectedRow");
const UILowerString UIList::PropertyName::SelectedRows("SelectedRows");
const UILowerString UIList::PropertyName::SelectedRowCount("SelectedRowCount");
const UILowerString UIList::PropertyName::SelectionAllowedMultiRow("SelectionAllowedMultiRow");
const UILowerString UIList::PropertyName::Style("Style");
const UILowerString UIList::PropertyName::ScrollWheelSelection("ScrollWheelSelection");
const UILowerString UIList::PropertyName::SelectedItem("SelectedItem");
const UILowerString UIList::PropertyName::OnSelectionChanged("OnSelectionChanged");

UIList::UIList()
    : mDataSource(nullptr), mSelectedRows(new std::list<long>), mSelectionAllowedRow(true), mSelectionAllowedRowMultiple(true), mMouseDown(false),
      mMouseDownRow(0), mMouseDragLastRow(0), mMouseMoveLastPoint(0, 0), mListExtent(0, 0), mStyle(nullptr), mSelectionMovesWithMouse(false),
      mSelectionMovingWithWheel(false), mSelectionFinalized(false), mScrollWheelSelection(false), mSuppressSelectionChangedCallback(false),
      mRenderSeperatorLines(true)
{
    SetBackgroundColor(UIColor(0xc8, 0xc8, 0xc8, 0xff));
    SetBackgroundOpacity(1.0f);
    AddCallback(this);
    SetSelectable(true);
}

UIList::~UIList()
{
    if (UIClock::GetSingleton())
        UIClockNotifier::server().StopListening(this);
    RemoveCallback(this);
    SetDataSource(nullptr);
    SetStyle(nullptr);
    delete mSelectedRows;
    mSelectedRows = nullptr;
}

bool UIList::IsA(const UITypeID type) const { return type == TUIList || UIWidget::IsA(type); }

const char *UIList::GetTypeName() const { return TypeName; }

UIBaseObject *UIList::Clone() const { return new UIList; }

void UIList::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::DataSource);
    out.push_back(PropertyName::Style);
    UIWidget::GetLinkPropertyNames(out);
}

// SelectedItem is a special property and is not listed
void UIList::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::DataSource);
    out.push_back(PropertyName::SelectedRow);
    out.push_back(PropertyName::SelectedRows);
    out.push_back(PropertyName::SelectedRowCount);
    out.push_back(PropertyName::SelectionAllowedMultiRow);
    out.push_back(PropertyName::Style);
    out.push_back(PropertyName::ScrollWheelSelection);
    out.push_back(PropertyName::OnSelectionChanged);
    out.push_back(PropertyName::RenderSeperatorLines);
    UIWidget::GetPropertyNames(out, forCopy);
}

bool UIList::SetProperty(const UILowerString &name, const UIString &value)
{
    const std::string &full = name.get();
    const std::string::size_type separator = full.find('.');
    if (separator != std::string::npos)
    {
        // "SelectedItem.<property>" is forwarded to the record of the last selected row
        if (name.equals(PropertyName::SelectedItem.c_str(), separator))
        {
            UIData *const selected = GetDataAtRow(GetLastSelectedRow());
            if (selected)
                selected->SetProperty(UILowerString(full.substr(separator + 1)), value);
            return true;
        }
    }

    if (name == PropertyName::Style)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIListStyle);
        if (object != nullptr || value.empty())
        {
            SetStyle(static_cast<UIListStyle *>(object));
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
    else if (name == PropertyName::SelectedRow)
    {
        long index = -1;
        if (!UIUtils::ParseLong(value, index))
            return false;
        SelectRow(index);
        return true;
    }
    else if (name == PropertyName::SelectedRows)
    {
        mSuppressSelectionChangedCallback = true;
        for (long row = GetLastSelectedRow(); row != -1; row = GetLastSelectedRow())
            RemoveRowSelection(row);
        UIUtils::LongList rows;
        if (UIUtils::ParseLongVector(value, rows) != 0)
        {
            for (size_t i = 0; i < rows.size(); ++i)
                AddRowSelection(rows[i]);
        }
        mSuppressSelectionChangedCallback = false;
        sendSelectionChanged();
        // falls through to UIWidget::SetProperty (as the original does)
    }
    else if (name == PropertyName::SelectedRowCount)
        return false;
    else if (name == PropertyName::SelectionAllowedMultiRow)
        return UIUtils::ParseBoolean(value, mSelectionAllowedRowMultiple);
    else if (name == PropertyName::ScrollWheelSelection)
        return UIUtils::ParseBoolean(value, mScrollWheelSelection);
    else if (name == PropertyName::RenderSeperatorLines)
        return UIUtils::ParseBoolean(value, mRenderSeperatorLines);

    return UIWidget::SetProperty(name, value);
}

bool UIList::GetProperty(const UILowerString &name, UIString &value) const
{
    const std::string &full = name.get();
    const std::string::size_type separator = full.find('.');
    if (separator != std::string::npos)
    {
        if (name.equals(PropertyName::SelectedItem.c_str(), separator))
        {
            const UIData *const selected = GetDataAtRow(GetLastSelectedRow());
            if (selected)
                selected->GetProperty(UILowerString(full.substr(separator + 1)), value);
            return true;
        }
    }

    if (name == PropertyName::Style && mStyle)
    {
        GetPathTo(value, mStyle);
        return true;
    }
    if (name == PropertyName::DataSource)
    {
        if (mDataSource)
        {
            GetPathTo(value, mDataSource);
            return true;
        }
    }
    else if (name == PropertyName::SelectedRow)
        return UIUtils::FormatLong(value, GetLastSelectedRow());
    else if (name == PropertyName::SelectedRows)
    {
        UIUtils::LongList rows(mSelectedRows->begin(), mSelectedRows->end());
        return UIUtils::FormatLongList(value, rows);
    }
    else if (name == PropertyName::SelectedRowCount)
        return UIUtils::FormatLong(value, static_cast<long>(mSelectedRows->size()));
    else if (name == PropertyName::SelectionAllowedMultiRow)
        return UIUtils::FormatBoolean(value, mSelectionAllowedRowMultiple);
    else if (name == PropertyName::ScrollWheelSelection)
        return UIUtils::FormatBoolean(value, mScrollWheelSelection);
    else if (name == PropertyName::RenderSeperatorLines)
        return UIUtils::FormatBoolean(value, mRenderSeperatorLines);

    return UIWidget::GetProperty(name, value);
}

void UIList::Render(UICanvas &canvas) const
{
    if (!mDataSource)
        return;

    bool renderDefault = true;
    const UIPoint &scrollLocation = GetScrollLocation();

    if (mStyle)
    {
        const UIRectangleStyle *const bgstyle = mStyle->GetRectangleStyles()->GetStyle(*this, nullptr);
        if (bgstyle)
        {
            canvas.PushState();
            canvas.ModifyOpacity(GetBackgroundOpacity());
            canvas.Translate(scrollLocation);
            bgstyle->Render(UIManager::gUIManager().GetAnimationState(), canvas, GetSize());
            canvas.PopState();
            renderDefault = false;
        }
    }
    if (renderDefault)
        RenderDefault(canvas);

    if (!mStyle)
        return;
    const long numRows = static_cast<long>(mDataSource->GetChildCount());
    if (numRows <= 0)
        return;

    const UIRect &margin = mStyle->GetMargin();
    const UIPoint &size = GetSize();
    UISize scrollExtent;
    GetScrollExtent(scrollExtent);

    const UISize &cellPadding = mStyle->GetCellPadding();
    const long cellHeight = mStyle->GetCellHeight();

    const UIColor oldColor = canvas.GetColor();
    const UISize halfCellPadding(cellPadding.x / 2, cellPadding.y / 2);

    const UIColor &selectionBackground = mStyle->GetSelectionColorBackground();
    const UIColor &selectionRect = mStyle->GetSelectionColorRect();
    const UIColor &gridColor = mStyle->GetGridColor();

    canvas.PushState();
    canvas.Clip(scrollLocation.x + margin.left, scrollLocation.y + margin.top, scrollLocation.x + size.x - margin.right, scrollLocation.y + size.y - margin.bottom);

    // the grid lines and the selection bars
    if (cellPadding.y > 0)
    {
        UILine line;
        long y = margin.top;

        line.p1.x = static_cast<float>(std::max(margin.left, scrollLocation.x));
        line.p2.x = static_cast<float>(std::min<long>(scrollExtent.x - margin.right, static_cast<long>(line.p1.x) + size.x));

        bool lastRowSelected = false;
        for (long row = 0; row <= numRows; ++row, y += cellHeight + cellPadding.y)
        {
            canvas.SetColor(oldColor);

            if (IsRowSelected(row))
            {
                if ((y + cellHeight + cellPadding.y) >= (scrollLocation.y + margin.top) && y < (scrollLocation.y + size.y - margin.bottom))
                {
                    canvas.ModifyColor(selectionBackground);
                    const long lineWidth = static_cast<long>(line.p2.x - line.p1.x);
                    canvas.BltFrom(nullptr, UIPoint::zero, UIPoint(static_cast<long>(line.p1.x), y + halfCellPadding.y), UISize(lineWidth, cellHeight));
                    canvas.SetColor(oldColor);
                }
            }

            if (y < (scrollLocation.y + margin.top))
                continue;
            if (y >= (scrollLocation.y + size.y - margin.bottom))
                break;

            line.p1.y = line.p2.y = static_cast<float>(y);
            const bool isRowSelected = IsRowSelected(row);
            if (isRowSelected || lastRowSelected)
                canvas.ModifyColor(selectionRect);
            else
                canvas.ModifyColor(gridColor);
            lastRowSelected = isRowSelected;
            if (mRenderSeperatorLines)
                canvas.RenderLine(line);
        }
    }

    // the row texts, drawn by the style's default text widget
    UIPoint pt(halfCellPadding.x + margin.left, halfCellPadding.y + margin.top);
    const long columnWidth = GetWidth() - (cellPadding.x * 2) - margin.left - margin.right;
    for (long row = 0; row < numRows; ++row, pt.y += cellHeight + cellPadding.y)
    {
        canvas.SetColor(oldColor);
        const UIData *const data = mDataSource->GetChildByPosition(static_cast<unsigned long>(row));
        if (!data)
            break;

        UIString str;
        if (!data->GetProperty(DataProperties::LOCALTEXT, str) || str.empty())
            data->GetProperty(DataProperties::TEXT, str);

        UIText &text = mStyle->GetDefaultText();
        if (IsRowSelected(row))
            text.SetTextColor(mStyle->GetSelectionTextColor());
        else
            text.SetTextColor(mStyle->GetDefaultTextColor());
        text.SetPreLocalized(true);
        text.SetMaxLines(1);
        text.SetTruncateElipsis(true);
        text.SetLocalText(str);
        text.SetSize(UISize(columnWidth, cellHeight));

        canvas.PushState();
        canvas.Translate(pt);
        canvas.Clip(text.GetRect());
        text.Render(canvas);
        canvas.PopState();
    }
    canvas.PopState();
}

// the property is dropped (it names the previous source), the old source is released, the new one is referenced and listened to
void UIList::SetDataSource(UIDataSource *dataSource)
{
    RemoveProperty(PropertyName::DataSource);
    if (mDataSource)
        mDataSource->StopListening(this);
    if (dataSource != mDataSource)
    {
        if (dataSource)
            dataSource->Attach(this);
        if (mDataSource)
            mDataSource->Detach(this);
        mDataSource = dataSource;
        updateExtent();
    }
    if (mDataSource)
        mDataSource->Listen(this);
}

// a structural change of the data source resets the selection and the extent; the clock drives the drag auto-scroll
void UIList::Notify(UINotificationServer *notifyingObject, UIBaseObject *, UINotification::Code code)
{
    UINotificationServer *const dataServer = mDataSource ? static_cast<UINotificationServer *>(static_cast<UIDataSourceBase *>(mDataSource)) : nullptr;
    if (notifyingObject == dataServer)
    {
        if (code == UINotification::ChildChanged || code == UINotification::ObjectChanged)
            return;
        SelectRow(-1);
        updateExtent();
        return;
    }
    if (notifyingObject != &UIClockNotifier::server())
        return;
    if (!mMouseDown)
        return;

    UIPoint scroll(GetScrollLocation());
    long y = mMouseMoveLastPoint.y;
    if (y < 0)
        scroll.y += y;
    else if (y > GetSize().y)
        scroll.y += y - GetSize().y;
    long x = mMouseMoveLastPoint.x;
    if (x < 0)
        scroll.x += x;
    else if (x > GetSize().x)
        scroll.x += x - GetSize().x;
    ScrollToPoint(scroll);
}

void UIList::updateExtent()
{
    if (!mStyle)
        return;
    UISize scrollExtent(0, 0);
    GetScrollExtent(scrollExtent);
    const long width = GetSize().x;
    const long rowCount = mDataSource ? static_cast<long>(mDataSource->GetChildCount()) : 0;
    const long y = (mStyle->GetCellPadding().y + mStyle->GetCellHeight()) * rowCount + mStyle->GetMargin().bottom + mStyle->GetMargin().top;
    mListExtent.y = y;
    mListExtent.x = width;
    scrollExtent.x = width;
    scrollExtent.y = y;
    SetMinimumScrollExtent(scrollExtent);
    SetScrollExtent(scrollExtent);
}

void UIList::ScrollToRow(int targetRow)
{
    long top = 0, bottom = 0;
    if (!GetTotalRowExtents(targetRow, top, bottom))
        return;
    const UIPoint &scrollLocation = GetScrollLocation();
    const UIPoint &size = GetSize();
    if (bottom >= scrollLocation.y + size.y)
        ScrollToPoint(UIPoint(0, bottom - size.y));
    else if (top < scrollLocation.y)
        ScrollToPoint(UIPoint(0, top));
}

bool UIList::GetTotalRowExtents(int row, long &top, long &bottom) const
{
    const long rowCount = mDataSource ? static_cast<long>(mDataSource->GetChildCount()) : 0;
    if (row < 0 || row >= rowCount)
        return false;
    const long cellHeight = mStyle->GetCellHeight();
    const UISize &cellPadding = mStyle->GetCellPadding();
    top = ((row == 0 ? 0 : cellPadding.y) + cellHeight) * row;
    bottom = cellPadding.y + top + cellHeight;
    return true;
}

// the original leaves the x component of the line size alone
void UIList::GetScrollSizes(UISize &pageSize, UISize &lineSize) const
{
    if (!mStyle)
    {
        UIWidget::GetScrollSizes(pageSize, lineSize);
        return;
    }
    pageSize.x = GetSize().x / 2;
    pageSize.y = GetSize().y / 2;
    lineSize.y = mStyle->GetCellPadding().y + mStyle->GetCellHeight();
}

void UIList::SetSize(const UISize &size)
{
    if (size != GetSize())
    {
        UIWidget::SetSize(size);
        updateExtent();
    }
}

void UIList::Link()
{
    UIBaseObject::Link();
    if (mStyle)
        mStyle->Link();
}

// the selection becomes exactly {row} (clamped to the last row, empty for a negative row); the callback is always sent when it changed
void UIList::SelectRow(long row)
{
    if (row < 0 && mSelectedRows->empty())
        return;
    if (!(mSelectedRows->size() == 1 && mSelectedRows->front() == row))
    {
        mSelectedRows->clear();
        row = std::min(row, static_cast<long>(GetRowCount()) - 1L);
        if (row >= 0)
            mSelectedRows->push_back(row);
        sendSelectionChanged();
    }
    mMouseDragLastRow = row;
}

void UIList::AddRowSelection(long row)
{
    if (row < 0)
        return;
    if (!mSelectionAllowedRowMultiple)
        SelectRow(row);
    else
    {
        mSelectedRows->remove(row);
        mSelectedRows->push_back(row);
    }
    if (!mSuppressSelectionChangedCallback)
        sendSelectionChanged();
}

void UIList::RemoveRowSelection(long row)
{
    if (row < 0)
        return;
    if (!mSelectionAllowedRowMultiple)
        SelectRow(-1);
    else
        mSelectedRows->remove(row);
    if (!mSuppressSelectionChangedCallback)
        sendSelectionChanged();
}

// the SendCallback(OnGenericSelectionChanged, "OnSelectionChanged") every selection change ends with (with the member)
void UIList::sendSelectionChanged() { SendCallback(&UIEventCallback::OnGenericSelectionChanged, PropertyName::OnSelectionChanged); }

bool UIList::IsRowSelected(long row) const { return std::find(mSelectedRows->begin(), mSelectedRows->end(), row) != mSelectedRows->end(); }

bool UIList::GetRowFromPoint(const UIPoint &pt, long &row) const
{
    if (!mStyle || !mDataSource)
    {
        row = -1;
        return false;
    }
    const long translatedY = (GetScrollLocation().y + pt.y) - mStyle->GetMargin().top;
    const long index = translatedY / (mStyle->GetCellPadding().y + mStyle->GetCellHeight());
    row = std::min(static_cast<long>(mDataSource->GetChildCount()) - 1L, index);
    return pt.y >= 0 && pt.y < GetSize().y && translatedY >= 0 && translatedY < mListExtent.y;
}

void UIList::addRangeSelection(long one, long two)
{
    if (one <= two)
    {
        for (long i = one; i <= two; ++i)
            AddRowSelection(i);
        return;
    }
    for (long i = one; i >= two; --i)
        AddRowSelection(i);
}

void UIList::removeRangeSelection(long one, long two)
{
    if (one <= two)
    {
        for (long i = one; i <= two; ++i)
            RemoveRowSelection(i);
        return;
    }
    for (long i = one; i >= two; --i)
        RemoveRowSelection(i);
}

bool UIList::ProcessMessage(const UIMessage &msg)
{
    if (UIWidget::ProcessMessage(msg))
        return true;
    if (!mStyle || !mDataSource)
        return false;

    const long rowCount = static_cast<long>(mDataSource->GetChildCount());
    const long cellHeight = mStyle->GetCellHeight();
    const long cellPaddingY = mStyle->GetCellPadding().y;

    switch (msg.Type)
    {
    case UIMessage::LeftMouseDown:
    {
        mSelectionFinalized = false;
        long row = -1;
        if (!GetRowFromPoint(msg.MouseCoords, row))
            return false;
        if (!msg.Modifiers.isControlDown())
        {
            if (mSelectionAllowedRowMultiple && msg.Modifiers.isShiftDown())
                addRangeSelection(std::max(0L, GetLastSelectedRow()), row);
            else
                SelectRow(row);
        }
        else if (IsRowSelected(row))
            RemoveRowSelection(row);
        else if (mSelectionAllowedRowMultiple)
            AddRowSelection(row);
        else
            SelectRow(row);
        mMouseDown = true;
        mMouseDownRow = row;
        mMouseDragLastRow = row;
        UIClockNotifier::server().ListenPerFrame(this);
        mSelectionMovingWithWheel = false;
        return true;
    }
    case UIMessage::LeftMouseUp:
    case UIMessage::MouseExit:
    {
        const bool mouseWasDown = mMouseDown;
        mMouseDown = false;
        UIClockNotifier::server().StopListening(this);
        if (mSelectionMovesWithMouse && msg.Type == UIMessage::LeftMouseUp)
        {
            if (!HitTest(msg.MouseCoords))
            {
                if (mouseWasDown)
                    return true;
            }
            else
            {
                mSelectionFinalized = true;
                sendSelectionChanged();
            }
        }
        return false;
    }
    case UIMessage::MouseMove:
    {
        if (!mMouseDown && (!mSelectionMovesWithMouse || mSelectionMovingWithWheel))
            return false;
        long row = -1;
        GetRowFromPoint(msg.MouseCoords, row);
        if (row >= 0 && row != mMouseDragLastRow)
        {
            if (!mSelectionAllowedRowMultiple)
                SelectRow(row);
            else
            {
                removeRangeSelection(row, mMouseDragLastRow);
                addRangeSelection(mMouseDownRow, row);
            }
        }
        mMouseDragLastRow = row;
        mMouseMoveLastPoint = msg.MouseCoords;
        return true;
    }
    case UIMessage::KeyDown:
    case UIMessage::KeyRepeat:
    {
        UISize pageSize(0, 0), lineSize(0, 0);
        GetScrollSizes(pageSize, lineSize);
        long targetRow = mMouseDragLastRow;
        bool changesSelection = false;
        if (msg.IsKeyMessage() && msg.Keystroke == UIMessage::DownArrow)
        {
            changesSelection = true;
            ++targetRow;
        }
        else if (msg.IsKeyMessage() && msg.Keystroke == UIMessage::UpArrow)
        {
            changesSelection = true;
            --targetRow;
        }
        else if (msg.Keystroke == UIMessage::PageDown)
            targetRow += pageSize.y / (cellPaddingY + cellHeight);
        else if (msg.Keystroke == UIMessage::PageUp)
            targetRow -= pageSize.y / (cellPaddingY + cellHeight);
        else if (msg.Keystroke == UIMessage::Home)
            targetRow = 0;
        else if (msg.Keystroke == UIMessage::End)
            targetRow = rowCount - 1;

        targetRow = std::max(0L, std::min(targetRow, rowCount - 1L));

        if (!msg.Modifiers.isShiftDown())
        {
            mMouseDownRow = targetRow;
            if (changesSelection)
                SelectRow(targetRow);
        }
        else
        {
            if (targetRow == mMouseDragLastRow || !mSelectionAllowedRowMultiple)
                return true;
            removeRangeSelection(targetRow, mMouseDragLastRow);
            addRangeSelection(mMouseDownRow, targetRow);
        }

        if (mMouseDragLastRow == targetRow && !(msg.IsKeyMessage() && changesSelection))
            return changesSelection;
        mMouseDragLastRow = targetRow;
        ScrollToRow(static_cast<int>(targetRow));
        return true;
    }
    case UIMessage::MouseWheel:
        return true;
    default:
        return false;
    }
}

bool UIList::MoveStuff(long targetRow, bool changesSelection, bool shifted)
{
    if (!mDataSource)
        return false;
    const long rowCount = static_cast<long>(mDataSource->GetChildCount());
    targetRow = std::max(0L, std::min(targetRow, rowCount - 1L));
    if (!shifted)
    {
        mMouseDownRow = targetRow;
        if (changesSelection)
            SelectRow(targetRow);
    }
    else
    {
        if (targetRow == mMouseDragLastRow || !mSelectionAllowedRowMultiple)
            return false;
        removeRangeSelection(targetRow, mMouseDragLastRow);
        addRangeSelection(mMouseDownRow, targetRow);
    }
    mMouseDragLastRow = targetRow;
    ScrollToRow(static_cast<int>(targetRow));
    return true;
}

// with the wheel-selection mode the wheel moves the selection one row; the message is then consumed (false)
bool UIList::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == this && msg.Type == UIMessage::MouseWheel && mScrollWheelSelection)
    {
        long targetRow;
        if (msg.Data < 0)
            targetRow = mMouseDragLastRow + 1;
        else if (msg.Data > 0)
            targetRow = mMouseDragLastRow - 1;
        else
            return true;
        if (MoveStuff(targetRow, true, false))
        {
            mSelectionMovingWithWheel = true;
            return false;
        }
    }
    return true;
}

long UIList::GetLastSelectedRow() const { return mSelectedRows->empty() ? -1 : mSelectedRows->back(); }

void UIList::SetStyle(UIListStyle *style)
{
    RemoveProperty(PropertyName::Style);
    if (style != mStyle)
    {
        if (style)
            style->Attach(this);
        if (mStyle)
            mStyle->Detach(this);
        mStyle = style;
    }
    updateExtent();
}

UIStyle *UIList::GetStyle() const { return mStyle ? static_cast<UIStyle *>(mStyle) : nullptr; }

void UIList::SetSelectionMovesWithMouse(bool b)
{
    mSelectionMovesWithMouse = b;
    mSelectionMovingWithWheel = false;
}

UIData *UIList::GetDataAtRow(long row) const
{
    if (mDataSource && row >= 0 && row < static_cast<long>(mDataSource->GetChildCount()))
        return mDataSource->GetChildByPosition(static_cast<unsigned long>(row));
    return nullptr;
}

int UIList::GetRowCount() const { return mDataSource ? static_cast<int>(mDataSource->GetChildCount()) : 0; }

void UIList::UpdateFromStyle()
{
    if (mStyle)
    {
        SetBackgroundColor(mStyle->GetBackgroundColor());
        SetBackgroundOpacity(mStyle->GetBackgroundOpacity());
    }
}

void UIList::Clear()
{
    if (mDataSource)
        mDataSource->Clear();
}

void UIList::AddRow(const UIString &localizedString, const UINarrowString &name)
{
    if (!mDataSource)
        return;
    UIData *const data = new UIData;
    data->SetProperty(DataProperties::LOCALTEXT, localizedString);
    data->SetName(name);
    mDataSource->AddChild(data);
}

bool UIList::RemoveRow(long row)
{
    UIData *const data = GetDataAtRow(row);
    if (data && mDataSource)
        return mDataSource->RemoveChild(data);
    return false;
}

bool UIList::GetLocalText(int row, UIString &text) const
{
    UIData *const data = GetDataAtRow(row);
    if (!data)
        return false;
    data->GetProperty(DataProperties::LOCALTEXT, text);
    return true;
}

bool UIList::SetLocalText(int row, const UIString &text)
{
    UIData *const data = GetDataAtRow(row);
    if (!data)
        return false;
    data->SetProperty(DataProperties::LOCALTEXT, text);
    return true;
}

bool UIList::GetText(int row, UINarrowString &text) const
{
    UIData *const data = GetDataAtRow(row);
    if (!data)
        return false;
    text = data->GetName();
    return true;
}
