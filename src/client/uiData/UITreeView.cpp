// UITreeView.cpp -- see UITreeView.h.
#include "UITreeView.h"
#include "UITreeView_DataNode.h"

#include "UIClock.h"
#include "UIClockNotifier.h"
#include "UICanvas.h"
#include "UIDataSourceContainer.h"
#include "UIImage.h"
#include "UIImageStyle.h"
#include "UIMessage.h"
#include "UIText.h"
#include "UITreeViewStyle.h"
#include "UIUtils.h"

#include <algorithm>

// the type ids the original passes (IsA, typed path lookups in SetProperty and in the DataNode constructor)
static_assert(TUITreeView == 0x25 && TUITreeViewStyle == 0x3f && TUIImageStyle == 0x2f && TUIDataSourceContainer == 0x5c, "UITreeView type ids");

const char *const UITreeView::TypeName = "TreeView";

// the static initialisers
const UILowerString UITreeView::DataProperties::LocalText("LocalText");
const UILowerString UITreeView::DataProperties::Text("Text");
const UILowerString UITreeView::DataProperties::Underline("Underline");
const UILowerString UITreeView::DataProperties::Icon("Icon");
const UILowerString UITreeView::DataProperties::Expanded("Expanded");
const UILowerString UITreeView::DataProperties::ColorIndex("ColorIndex");
const UILowerString UITreeView::DataProperties::Selectable("Selectable");
const UILowerString UITreeView::PropertyName::DataSourceContainer("DataSourceContainer");
const UILowerString UITreeView::PropertyName::ScrollWheelSelection("ScrollWheelSelection");
const UILowerString UITreeView::PropertyName::SelectedRow("SelectedRow");
const UILowerString UITreeView::PropertyName::SelectedRowCount("SelectedRowCount");
const UILowerString UITreeView::PropertyName::SelectionAllowedMultiRow("SelectionAllowedMultiRow");
const UILowerString UITreeView::PropertyName::ShowIcon("ShowIcon");
const UILowerString UITreeView::PropertyName::ShowNavigationIcons("ShowNavigationIcons");
const UILowerString UITreeView::PropertyName::Style("Style");

namespace
{
    // a DataNode child per UIDataSourceContainer child (other kinds of data source children are ignored), recursively
    void populateData(UITreeView::DataNode *parent, const UIDataSourceContainer &container)
    {
        const UIDataSourceContainer::DataSourceBaseList &children = container.GetDataSourceBaseList();
        for (UIDataSourceContainer::DataSourceBaseList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            UIDataSourceBase *const child = *it;
            if (child->IsA(TUIDataSourceContainer))
            {
                UIDataSourceContainer *const childContainer = static_cast<UIDataSourceContainer *>(child);
                UITreeView::DataNode *const node = new UITreeView::DataNode(childContainer, parent);
                populateData(node, *childContainer);
            }
        }
    }

    // the container with the pre-order number n below `parent` (count is the number of the container passed in)
    UIDataSourceContainer *getNthChild(UIDataSourceContainer &parent, long n, long &count)
    {
        if (count == n)
            return &parent;

        const UIDataSourceContainer::DataSourceBaseList &children = parent.GetDataSourceBaseList();
        for (UIDataSourceContainer::DataSourceBaseList::const_iterator it = children.begin(); count < n && it != children.end(); ++it)
        {
            UIDataSourceBase *const child = *it;
            if (child->IsA(TUIDataSourceContainer))
            {
                ++count;
                UIDataSourceContainer *const result = getNthChild(*static_cast<UIDataSourceContainer *>(child), n, count);
                if (result)
                    return result;
            }
        }
        return nullptr;
    }
}

UITreeView::UITreeView()
    : mDataSourceContainer(nullptr), mSelectedRows(new std::list<long>), mSelectionAllowedRow(true), mSelectionAllowedRowMultiple(true), mMouseDown(false),
      mMouseDownRow(0), mMouseDragLastRow(0), mMouseMoveLastPoint(0, 0), mListExtent(0, 0), mStyle(nullptr), mSelectionMovesWithMouse(false),
      mSelectionMovingWithWheel(false), mSelectionFinalized(false), mShowIcon(false), mShowNavigationIcons(true), mDataCache(nullptr),
      mScrollWheelSelection(false), mCachingInProgress(false)
{
    SetBackgroundColor(UIColor(0xc8, 0xc8, 0xc8, 0xff));
    SetBackgroundOpacity(1.0f);
    AddCallback(this);
}

UITreeView::~UITreeView()
{
    // the original leaves the per-frame listener registered when the tree dies with the mouse button down (the clock then calls a dead object); UIList stops listening here too
    if (UIClock::GetSingleton())
        UIClockNotifier::server().StopListening(this);
    RemoveCallback(this);
    SetDataSourceContainer(nullptr, true);
    SetStyle(nullptr);
    delete mSelectedRows;
    mSelectedRows = nullptr;
}

bool UITreeView::IsA(const UITypeID type) const { return type == TUITreeView || UIWidget::IsA(type); }

const char *UITreeView::GetTypeName() const { return TypeName; }

UIBaseObject *UITreeView::Clone() const { return new UITreeView; }

void UITreeView::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::DataSourceContainer);
    out.push_back(PropertyName::Style);
    UIWidget::GetLinkPropertyNames(out);
}

void UITreeView::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::DataSourceContainer);
    out.push_back(PropertyName::SelectedRow);
    out.push_back(PropertyName::SelectedRowCount);
    out.push_back(PropertyName::SelectionAllowedMultiRow);
    out.push_back(PropertyName::Style);
    out.push_back(PropertyName::ShowIcon);
    out.push_back(PropertyName::ShowNavigationIcons);
    out.push_back(PropertyName::ScrollWheelSelection);
    UIWidget::GetPropertyNames(out, forCopy);
}

bool UITreeView::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Style)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUITreeViewStyle);
        if (object != nullptr || value.empty())
        {
            SetStyle(static_cast<UITreeViewStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::DataSourceContainer)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIDataSourceContainer);
        if (object != nullptr || value.empty())
        {
            SetDataSourceContainer(static_cast<UIDataSourceContainer *>(object), true);
            return true;
        }
    }
    else if (name == PropertyName::SelectedRow)
    {
        long index = -1;
        if (UIUtils::ParseLong(value, index))
        {
            SelectRow(index);
            return true;
        }
        return false;
    }
    else if (name == PropertyName::SelectedRowCount)
        return false;
    else if (name == PropertyName::SelectionAllowedMultiRow)
        return UIUtils::ParseBoolean(value, mSelectionAllowedRowMultiple);
    else if (name == PropertyName::ShowIcon)
        return UIUtils::ParseBoolean(value, mShowIcon);
    else if (name == PropertyName::ShowNavigationIcons)
        return UIUtils::ParseBoolean(value, mShowNavigationIcons);
    else if (name == PropertyName::ScrollWheelSelection)
        return UIUtils::ParseBoolean(value, mScrollWheelSelection);

    return UIWidget::SetProperty(name, value);
}

bool UITreeView::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Style && mStyle)
    {
        GetPathTo(value, mStyle);
        return true;
    }
    if (name == PropertyName::DataSourceContainer)
    {
        if (mDataSourceContainer)
        {
            GetPathTo(value, mDataSourceContainer);
            return true;
        }
    }
    else if (name == PropertyName::SelectedRow)
        return UIUtils::FormatLong(value, GetLastSelectedRow());
    else if (name == PropertyName::SelectedRowCount)
        return UIUtils::FormatLong(value, static_cast<long>(mSelectedRows->size()));
    else if (name == PropertyName::SelectionAllowedMultiRow)
        return UIUtils::FormatBoolean(value, mSelectionAllowedRowMultiple);
    else if (name == PropertyName::ShowIcon)
        return UIUtils::FormatBoolean(value, mShowIcon);
    else if (name == PropertyName::ShowNavigationIcons)
        return UIUtils::FormatBoolean(value, mShowNavigationIcons);
    else if (name == PropertyName::ScrollWheelSelection)
        return UIUtils::FormatBoolean(value, mScrollWheelSelection);

    return UIWidget::GetProperty(name, value);
}

// the grid lines / selection bars of the visible rows, then every visible row (icon, navigation icon, text) drawn by the style's default image / text objects
void UITreeView::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);

    if (!mDataCache || !mStyle)
        return;

    const long numRows = static_cast<long>(mDataCache->countAllChildren());
    if (numRows <= 0)
        return;

    const UIPoint &scrollLocation = GetScrollLocation();
    const UIPoint &size = GetSize();

    const UISize &cellPadding = mStyle->GetCellPadding();
    const long cellHeight = mStyle->GetCellHeight();

    const UIColor oldColor = canvas.GetColor();
    const UISize halfCellPadding(cellPadding.x / 2, cellPadding.y / 2);

    const UIColor &selectionBackground = mStyle->GetSelectionColorBackground();
    const UIColor &selectionRect = mStyle->GetSelectionColorRect();
    const UIColor &gridColor = mStyle->GetGridColor();

    if (cellPadding.y > 0)
    {
        UILine line;
        long y = 0;

        line.p1.x = static_cast<float>(scrollLocation.x);
        line.p2.x = line.p1.x + static_cast<float>(size.x);

        bool lastRowSelected = false;
        bool lastRowUnderline = false;

        DataNode::Iterator it(mDataCache, true);
        it.skip();

        for (DataNode *cur = it.next();; cur = it.next(), y += cellHeight + cellPadding.y)
        {
            canvas.SetColor(oldColor);

            if (cur && IsRowSelected(it.getIndex()))
            {
                if (y + cellHeight + cellPadding.y >= scrollLocation.y && y < scrollLocation.y + size.y)
                {
                    canvas.ModifyColor(selectionBackground);
                    canvas.BltFrom(nullptr, UIPoint::zero, UIPoint(scrollLocation.x, y + halfCellPadding.y), UISize(size.x, cellHeight));
                    canvas.SetColor(oldColor);
                }
            }

            if (y >= scrollLocation.y + size.y)
                break;

            const bool isRowSelected = IsRowSelected(it.getIndex());

            if (y >= scrollLocation.y)
            {
                line.p1.y = line.p2.y = static_cast<float>(y);

                if (isRowSelected || lastRowSelected)
                {
                    canvas.ModifyColor(selectionRect);
                    canvas.RenderLine(line);
                }
                else if (lastRowUnderline)
                {
                    canvas.ModifyColor(gridColor);
                    canvas.RenderLine(line);
                }
            }

            if (!cur)
                break;

            lastRowUnderline = cur->underline;
            lastRowSelected = isRowSelected;
        }
    }

    UIPoint pt(halfCellPadding);
    const long columnWidth = GetWidth() - halfCellPadding.x;

    canvas.SetColor(oldColor);
    canvas.PushState();

    DataNode::Iterator it(mDataCache, true);
    it.skip();

    pt.x = 0;

    for (DataNode *cur = it.next(); cur; cur = it.next(), pt.y += cellHeight + cellPadding.y, pt.x = 0)
    {
        canvas.RestoreState();
        canvas.Translate(pt);

        const bool isRowSelected = IsRowSelected(it.getIndex());

        if (mShowIcon)
        {
            pt.x += halfCellPadding.x;
            canvas.Translate(halfCellPadding.x, 0);

            if (cur->icon)
            {
                UIImage &image = mStyle->GetDefaultImage(cur->icon);
                canvas.Translate(image.GetLocation());
                image.Render(canvas);
                canvas.Translate(-image.GetLocation().x, -image.GetLocation().y);
            }

            pt.x += cellHeight + halfCellPadding.x;
            canvas.Translate(cellHeight + halfCellPadding.x, 0);
        }

        const int indentationLevel = cur->countDepth() - 2;
        const long translateDiffX = indentationLevel * mStyle->GetIndentation();
        pt.x += translateDiffX;
        canvas.Translate(translateDiffX, 0);

        if (mShowNavigationIcons)
        {
            if (!cur->children.empty())
            {
                UIImage &image = mStyle->GetDefaultImage(cur->expanded ? UITreeViewStyle::IST_expanded : UITreeViewStyle::IST_collapsed);
                canvas.Translate(image.GetLocation());
                image.Render(canvas);
                canvas.Translate(-image.GetLocation().x, -image.GetLocation().y);
            }

            pt.x += mStyle->GetIndentation();
            pt.x += halfCellPadding.x;
            canvas.Translate(mStyle->GetIndentation() + halfCellPadding.x, 0);
        }

        UIText &text = mStyle->GetDefaultText(static_cast<UITreeViewStyle::DefaultTextColors>(cur->colorIndex), isRowSelected);
        text.SetPreLocalized(true);
        text.SetMaxLines(1);
        text.SetTruncateElipsis(true);
        text.SetLocalText(cur->text);
        text.SetSize(UISize(columnWidth - pt.x, cellHeight));

        canvas.Clip(text.GetRect());
        text.Render(canvas);
    }

    canvas.PopState();
}

// the property naming the previous container is dropped, the old container is released and the new one referenced and listened to; the rows are
// rebuilt unless `cache` is false
void UITreeView::SetDataSourceContainer(UIDataSourceContainer *container, bool cache)
{
    RemoveProperty(PropertyName::DataSourceContainer);

    if (mDataSourceContainer)
        mDataSourceContainer->StopListening(this);

    if (container != mDataSourceContainer)
    {
        if (container)
            container->Attach(this);
        if (mDataSourceContainer)
            mDataSourceContainer->Detach(this);
        mDataSourceContainer = container;
    }

    if (mDataSourceContainer)
        mDataSourceContainer->Listen(this);

    if (cache)
        CacheData();
}

// a change of the container rebuilds the rows; the clock drives the drag auto-scroll while the mouse is down
void UITreeView::Notify(UINotificationServer *notifyingObject, UIBaseObject *, UINotification::Code)
{
    UINotificationServer *const containerServer =
        mDataSourceContainer ? static_cast<UINotificationServer *>(static_cast<UIDataSourceBase *>(mDataSourceContainer)) : nullptr;
    if (notifyingObject == containerServer)
    {
        if (!mCachingInProgress)
            CacheData();
        return;
    }

    if (notifyingObject != &UIClockNotifier::server() || !mMouseDown)
        return;

    UIPoint scroll(GetScrollLocation());
    const long y = mMouseMoveLastPoint.y;
    if (y < 0)
        scroll.y += y;
    else if (y > GetSize().y)
        scroll.y += y - GetSize().y;
    const long x = mMouseMoveLastPoint.x;
    if (x < 0)
        scroll.x += x;
    else if (x > GetSize().x)
        scroll.x += x - GetSize().x;
    ScrollToPoint(scroll);
}

// the list extent is the widget width by the height of the visible rows
void UITreeView::updateExtent()
{
    if (!mStyle)
        return;
    UISize scrollExtent(0, 0);
    GetScrollExtent(scrollExtent);
    const long width = GetSize().x;
    const long cellHeight = mStyle->GetCellHeight();
    const long rowCount = mDataCache ? static_cast<long>(mDataCache->countAllVisibleChildren()) : 0;
    scrollExtent.x = width;
    scrollExtent.y = (mStyle->GetCellPadding().y + cellHeight) * rowCount;
    mListExtent = scrollExtent;
    SetMinimumScrollExtent(scrollExtent);
    SetScrollExtent(scrollExtent);
}

void UITreeView::ScrollToRow(int targetRow)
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

void UITreeView::GetScrollSizes(UISize &pageSize, UISize &lineSize) const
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

void UITreeView::SetSize(const UISize &size)
{
    if (size != GetSize())
    {
        UIWidget::SetSize(size);
        updateExtent();
    }
}

void UITreeView::Link()
{
    UIBaseObject::Link();
    if (mStyle)
        mStyle->Link();
}

// the selection becomes exactly {row} (empty for a negative row)
void UITreeView::SelectRow(long row)
{
    mSelectedRows->clear();
    if (row >= 0)
        mSelectedRows->push_back(row);
    SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
}

void UITreeView::AddRowSelection(long row)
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
    SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
}

void UITreeView::RemoveRowSelection(long row)
{
    if (row < 0)
        return;
    if (!mSelectionAllowedRowMultiple)
        SelectRow(-1);
    else
        mSelectedRows->remove(row);
    SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
}

bool UITreeView::IsRowSelected(long row) const { return std::find(mSelectedRows->begin(), mSelectedRows->end(), row) != mSelectedRows->end(); }

// the row under a widget-relative point (the node is optional); false when the point is outside the rows (the row and node are still reported when the
// point is below the widget or the extent)
bool UITreeView::GetRowFromPoint(const UIPoint &pt, long &row, DataNode **node) const
{
    if (!mStyle || !mDataCache)
    {
        row = -1;
        return false;
    }

    const UIPoint &scrollLocation = GetScrollLocation();
    const UIPoint &size = GetSize();
    const UIPoint translatedPt(pt.x + scrollLocation.x, pt.y + scrollLocation.y);
    const long cellHeight = mStyle->GetCellHeight();
    const UISize &cellPadding = mStyle->GetCellPadding();

    row = -1;
    long curY = cellPadding.y / 2;

    DataNode::Iterator it(mDataCache, true);
    it.skip();

    for (DataNode *cur = it.next(); cur; cur = it.next(), curY += cellHeight + cellPadding.y)
    {
        if (translatedPt.y >= curY && translatedPt.y < curY + cellHeight + cellPadding.y)
        {
            row = it.getIndex();
            if (node)
                *node = cur;
            if (pt.y < 0 || pt.y >= size.y || translatedPt.y < 0 || translatedPt.y >= mListExtent.y)
                return false;
            break;
        }
    }
    return true;
}

void UITreeView::addRangeSelection(long one, long two)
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

void UITreeView::removeRangeSelection(long one, long two)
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

bool UITreeView::ProcessMessage(const UIMessage &msg)
{
    // a context request is processed after the row under the cursor has been picked
    if (msg.Type != UIMessage::ContextRequest)
    {
        if (UIWidget::ProcessMessage(msg))
            return true;
    }

    if (!mStyle || !mDataCache)
        return false;

    const long rowCount = static_cast<long>(mDataCache->countAllChildren());
    const long cellHeight = mStyle->GetCellHeight();
    const UISize &cellPadding = mStyle->GetCellPadding();

    if (msg.Type == UIMessage::LeftMouseDown || msg.Type == UIMessage::ContextRequest)
    {
        mSelectionFinalized = false;

        DataNode *node = nullptr;
        long row = -1;
        if (!GetRowFromPoint(msg.MouseCoords, row, &node))
            return false;

        if (node)
        {
            int depth = node->countDepth() - 1;
            if (!mShowNavigationIcons)
                depth = std::max(0, depth - 1);

            long maxX = depth * mStyle->GetIndentation();
            long minX = 0;
            if (mShowIcon)
            {
                minX = cellHeight + cellPadding.x;
                maxX += minX;
            }

            // a click on the navigation icons toggles the node
            if (msg.MouseCoords.x < maxX && msg.MouseCoords.x > minX)
            {
                ToggleExpanded(static_cast<int>(row), *node);
                return true;
            }
        }

        if (msg.Modifiers.LeftControl)
        {
            if (node && node->selectable)
            {
                if (IsRowSelected(row))
                    RemoveRowSelection(row);
                else if (mSelectionAllowedRowMultiple)
                    AddRowSelection(row);
                else
                    SelectRow(row);
            }
        }
        else if (mSelectionAllowedRowMultiple && (msg.Modifiers.LeftShift || msg.Modifiers.RightShift))
        {
            if (node && node->selectable)
                addRangeSelection(std::max(0L, GetLastSelectedRow()), row);
        }
        else if (node && node->selectable)
            SelectRow(row);

        mMouseDown = true;
        mMouseDownRow = row;
        mMouseDragLastRow = row;

        UIClockNotifier::server().ListenPerFrame(this);

        mSelectionMovingWithWheel = false;

        if (msg.Type == UIMessage::ContextRequest)
        {
            if (!UIWidget::ProcessMessage(msg))
                return false;
        }
        return true;
    }

    if (msg.Type == UIMessage::LeftMouseDoubleClick)
    {
        mSelectionFinalized = false;

        DataNode *node = nullptr;
        long row = -1;
        if (!GetRowFromPoint(msg.MouseCoords, row, &node))
            return false;
        if (node)
        {
            ToggleExpanded(static_cast<int>(row), *node);
            return true;
        }
        return false;
    }

    if (msg.Type == UIMessage::LeftMouseUp || msg.Type == UIMessage::MouseExit)
    {
        const bool mouseWasDown = mMouseDown;
        mMouseDown = false;
        UIClockNotifier::server().StopListening(this);

        if (msg.Type == UIMessage::LeftMouseUp)
        {
            if (HitTest(msg.MouseCoords))
            {
                mSelectionFinalized = true;
                SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
            }
            else
                return mouseWasDown;
        }
        return false;
    }

    if (msg.Type == UIMessage::MouseMove)
    {
        if (!mMouseDown && (!mSelectionMovesWithMouse || mSelectionMovingWithWheel))
            return false;

        long row = -1;
        DataNode *node = nullptr;
        GetRowFromPoint(msg.MouseCoords, row, &node);

        if (row >= 0)
        {
            if (mSelectionAllowedRowMultiple)
            {
                if (row != mMouseDragLastRow)
                {
                    removeRangeSelection(row, mMouseDragLastRow);
                    addRangeSelection(mMouseDownRow, row);
                }
            }
            else if (node && node->selectable)
                SelectRow(row);
        }

        mMouseDragLastRow = row;
        mMouseMoveLastPoint = msg.MouseCoords;
        return true;
    }

    if (msg.Type == UIMessage::KeyDown || msg.Type == UIMessage::KeyRepeat)
    {
        UISize pageSize(0, 0);
        UISize lineSize(0, 0);
        GetScrollSizes(pageSize, lineSize);

        long targetRow = mMouseDragLastRow;
        bool changesSelection = false;
        if ((msg.IsKeyMessage() && msg.Keystroke == UIMessage::DownArrow) || (msg.Type == UIMessage::MouseWheel && msg.Data < 0))
        {
            changesSelection = true;
            ++targetRow;
        }
        else if ((msg.IsKeyMessage() && msg.Keystroke == UIMessage::UpArrow) || (msg.Type == UIMessage::MouseWheel && msg.Data > 0))
        {
            changesSelection = true;
            --targetRow;
        }
        else if (msg.Keystroke == UIMessage::PageDown)
            targetRow += pageSize.y / (cellHeight + cellPadding.y);
        else if (msg.Keystroke == UIMessage::PageUp)
            targetRow -= pageSize.y / (cellHeight + cellPadding.y);
        else if (msg.Keystroke == UIMessage::Home)
            targetRow = 0;
        else if (msg.Keystroke == UIMessage::End)
            targetRow = rowCount - 1;

        return MoveStuff(targetRow, changesSelection, msg.Modifiers.LeftShift || msg.Modifiers.RightShift);
    }

    if (msg.Type == UIMessage::Character)
    {
        if (msg.Keystroke == UIMessage::Space)
        {
            DataNode::Iterator it(mDataCache, false);
            it.skip();
            DataNode *const node = it.advance(static_cast<int>(mMouseDragLastRow) + 1);
            if (node)
            {
                ToggleExpanded(static_cast<int>(mMouseDragLastRow), *node);
                return true;
            }
        }
        return false;
    }

    if (msg.Type == UIMessage::MouseWheel)
        return true;

    return false;
}

// moves the keyboard cursor row (and the selection when `changesSelection`) to the visible row nearest to targetRow
bool UITreeView::MoveStuff(long targetRow, bool changesSelection, bool shifted)
{
    if (!mDataSourceContainer || !mDataCache)
        return false;

    const long rowCount = static_cast<long>(mDataCache->countAllChildren());
    targetRow = std::max(0L, std::min(targetRow, rowCount - 1L));

    DataNode::Iterator it(mDataCache, true);
    it.skip();

    const bool down = targetRow > mMouseDragLastRow;
    int lastRow = -1;
    bool found = false;

    for (DataNode *cur = it.next(); cur; cur = it.next())
    {
        const int index = it.getIndex();
        if (down)
        {
            if (index >= targetRow)
            {
                targetRow = index;
                found = true;
                break;
            }
        }
        else
        {
            if (index == targetRow)
            {
                targetRow = index;
                found = true;
                break;
            }
            if (index > targetRow)
                break;
        }
        lastRow = index;
    }

    if (!found)
        targetRow = lastRow;

    if (!shifted)
    {
        if (mMouseDownRow != targetRow)
        {
            mMouseDownRow = targetRow;
            if (changesSelection)
            {
                SelectRow(targetRow);
                mMouseDragLastRow = targetRow;
                ScrollToRow(static_cast<int>(targetRow));
                return true;
            }
        }
        return false;
    }

    if (targetRow == mMouseDragLastRow || !mSelectionAllowedRowMultiple)
        return false;

    removeRangeSelection(targetRow, mMouseDragLastRow);
    addRangeSelection(mMouseDownRow, targetRow);
    mMouseDragLastRow = targetRow;
    ScrollToRow(static_cast<int>(targetRow));
    return true;
}

// In the wheel-selection mode the mouse wheel moves the cursor one row; the message is then consumed (returns false).
bool UITreeView::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == this && mScrollWheelSelection && msg.Type == UIMessage::MouseWheel)
    {
        long targetRow = mMouseDragLastRow;
        if (msg.Data < 0)
            ++targetRow;
        else if (msg.Data > 0)
            --targetRow;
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

// the top / bottom (list coordinates) of a visible row
bool UITreeView::GetTotalRowExtents(int row, long &top, long &bottom)
{
    if (!mDataCache)
        return false;
    const long rowCount = static_cast<long>(mDataCache->countAllChildren());
    if (row < 0 || row >= rowCount)
        return false;

    const long cellHeight = mStyle->GetCellHeight();
    const UISize &cellPadding = mStyle->GetCellPadding();

    DataNode::Iterator it(mDataCache, true);
    it.skip();

    long tmpTop = 0;
    for (DataNode *cur = it.next(); cur; cur = it.next())
    {
        if (it.getIndex() > row)
            return false;
        if (it.getIndex() == row)
        {
            top = tmpTop;
            bottom = top + cellHeight + cellPadding.y;
            return true;
        }
        tmpTop += cellHeight + cellPadding.y;
    }
    return false;
}

long UITreeView::GetLastSelectedRow() const { return mSelectedRows->empty() ? -1 : mSelectedRows->back(); }

void UITreeView::SetStyle(UITreeViewStyle *style)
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

UIStyle *UITreeView::GetStyle() const { return mStyle ? static_cast<UIStyle *>(mStyle) : nullptr; }

void UITreeView::SetSelectionMovesWithMouse(bool b)
{
    mSelectionMovesWithMouse = b;
    mSelectionMovingWithWheel = false;
}

// the expansion state of the old rows is written back to the data objects, then the rows are rebuilt from the container
void UITreeView::CacheData()
{
    if (mCachingInProgress)
        return;
    mCachingInProgress = true;

    if (mDataCache && mDataSourceContainer)
    {
        mDataSourceContainer->StopListening(this);
        mDataCache->saveStateRecursive();
        mDataSourceContainer->Listen(this);
    }

    delete mDataCache;
    mDataCache = nullptr;

    if (mDataSourceContainer)
    {
        mDataCache = new DataNode(nullptr, nullptr);
        mDataCache->expanded = true;
        populateData(mDataCache, *mDataSourceContainer);
    }

    updateExtent();
    mCachingInProgress = false;
}

void UITreeView::ToggleExpanded(int row, DataNode &node)
{
    SetNodeExpanded(node, row, !node.expanded, false);
    updateExtent();

    // collapsing may have moved the selection onto a row that cannot be selected
    const long selected = GetLastSelectedRow();
    DataNode *const selectedNode = GetDataNodeAtRow(selected);
    if (selectedNode && !selectedNode->selectable)
        RemoveRowSelection(selected);

    SendTreeRowExpansionToggledCallback(row);
}

// collapsing deselects the rows of the hidden descendants (the selection moves to the node itself); applyToChildren sets the state of the whole subtree
bool UITreeView::SetNodeExpanded(DataNode &node, long row, bool expanded, bool applyToChildren)
{
    node.expanded = expanded;

    if (expanded && !applyToChildren)
        return false;

    DataNode::Iterator it(&node, false);
    it.next();

    bool found = false;
    for (DataNode *cur = it.next(); cur; cur = it.next())
    {
        const int index = static_cast<int>(row) + it.getIndex();
        if (!node.expanded && IsRowSelected(index))
        {
            found = true;
            RemoveRowSelection(index);
        }
        if (applyToChildren)
            cur->expanded = expanded;
    }

    if (found)
        AddRowSelection(row);
    return found;
}

UIDataSourceContainer *UITreeView::GetDataSourceContainerAtRow(long row)
{
    if (row < 0)
        return nullptr;
    long count = 0;
    return mDataSourceContainer ? getNthChild(*mDataSourceContainer, row + 1, count) : nullptr;
}

// the visible row number `row` (the cache needs a style as well)
UITreeView::DataNode *UITreeView::GetDataNodeAtRow(long row)
{
    if (!mStyle || !mDataCache)
        return nullptr;

    long theRow = 0;
    DataNode::Iterator it(mDataCache, true);
    it.skip();
    for (DataNode *cur = it.next(); cur; cur = it.next(), ++theRow)
    {
        if (row == theRow)
            return cur;
    }
    return nullptr;
}

void UITreeView::SetAllRowsExpanded(bool expanded)
{
    if (mDataCache)
    {
        SetNodeExpanded(*mDataCache, 0, expanded, true);
        updateExtent();
    }
}

// the node (and its pre-order row number) of a data object
UITreeView::DataNode *UITreeView::FindDataNodeByDataSource(const UIBaseObject &dataSource, int &row) const
{
    // the original walks the cache without testing it: a call before any container was set crashes there; here it finds nothing
    if (!mDataCache)
    {
        row = 0;
        return nullptr;
    }
    DataNode::Iterator it(mDataCache, false);
    it.skip();

    row = 0;
    for (DataNode *cur = it.next(); cur; cur = it.next())
    {
        if (cur->getDataObject() == &dataSource)
            return cur;
        ++row;
    }
    return nullptr;
}

void UITreeView::ExpandParentNodes(DataNode &node)
{
    for (DataNode *applyToNode = node.parent; applyToNode; applyToNode = applyToNode->parent)
        SetNodeExpanded(*applyToNode, 0, true, false);
    updateExtent();
}

void UITreeView::ClearData()
{
    if (mDataSourceContainer)
        mDataSourceContainer->Clear();
    delete mDataCache;
    mDataCache = nullptr;
}

long UITreeView::GetRowCount() const { return mDataCache ? static_cast<long>(mDataCache->countAllChildren()) : 0; }
