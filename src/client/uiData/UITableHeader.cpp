// UITableHeader.cpp -- see UITableHeader.h.
#include "UITableHeader.h"

#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UICursor.h"
#include "UIImageStyle.h"
#include "UIMessage.h"
#include "UITable.h"
#include "UITableModel.h"
#include "UIUtils.h"

const char *const UITableHeader::TypeName = "TableHeader";   // string

// the static initialisers
const UILowerString UITableHeader::PropertyName::PadBack("PadBack");
const UILowerString UITableHeader::PropertyName::PadFront("PadFront");
const UILowerString UITableHeader::PropertyName::CursorResize("CursorResize");
const UILowerString UITableHeader::PropertyName::ImageSortDown("ImageSortDown");
const UILowerString UITableHeader::PropertyName::ImageSortUp("ImageSortUp");
const UILowerString UITableHeader::PropertyName::ButtonStyle("ButtonStyle");
const UILowerString UITableHeader::PropertyName::Table("Table");

namespace
{
    // the position of `button` among the button children, or -1
    int findButtonIndex(UIBaseObject *button, const UIBaseObject::UIObjectList &children)
    {
        int index = 0;
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            if ((*it)->IsA(TUIButton))
            {
                if (*it == button)
                    return index;
                ++index;
            }
        }
        return -1;
    }

    // the number of the column to the right of the resizer page `page` (the first column is 1), or -1
    int findDividerColumnRight(UIBaseObject *page, const UIBaseObject::UIObjectList &children)
    {
        int index = 1;
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            if ((*it)->IsA(TUIPage))
            {
                if (*it == page)
                    return index;
                ++index;
            }
        }
        return -1;
    }
}

UITableHeader::UITableHeader()
    : UIPage(), UINotification(), UIEventCallback(), mTable(nullptr), mButtonStyle(nullptr), mImageSortUp(nullptr), mImageSortDown(nullptr), mCursorResize(nullptr),
      mResizerWidth(4), mDividerButtonDown(false), mDividerColumnRight(-1), mLastDragPoint(0, 0), mPadFront(false), mPadBack(false), mHasRecreated(false)
{
    SetBackgroundColor(UIColor(200, 200, 200, 255));
    SetBackgroundOpacity(1.0f);
}

UITableHeader::~UITableHeader()
{
    SetTable(nullptr);
    SetButtonStyle(nullptr);
    SetImageSortUp(nullptr);
    SetImageSortDown(nullptr);
    SetCursorResize(nullptr);
}

bool UITableHeader::IsA(const UITypeID type) const { return type == TUITableHeader || UIPage::IsA(type); }

const char *UITableHeader::GetTypeName() const { return TypeName; }

UIBaseObject *UITableHeader::Clone() const { return new UITableHeader; }

UIStyle *UITableHeader::GetStyle() const { return nullptr; }

void UITableHeader::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::Table);
    out.push_back(PropertyName::ButtonStyle);
    out.push_back(PropertyName::ImageSortUp);
    out.push_back(PropertyName::ImageSortDown);
    out.push_back(PropertyName::CursorResize);
    UIPage::GetLinkPropertyNames(out);
}

void UITableHeader::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::Table);
    out.push_back(PropertyName::ButtonStyle);
    out.push_back(PropertyName::ImageSortUp);
    out.push_back(PropertyName::ImageSortDown);
    out.push_back(PropertyName::CursorResize);
    out.push_back(PropertyName::PadFront);
    out.push_back(PropertyName::PadBack);
    UIPage::GetPropertyNames(out, forCopy);
}

// both image properties set the sort-down image, as the original does
bool UITableHeader::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Table)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUITable);
        if (object != nullptr || value.empty())
        {
            SetTable(static_cast<UITable *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ButtonStyle)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIButtonStyle);
        if (object != nullptr || value.empty())
        {
            SetButtonStyle(static_cast<UIButtonStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ImageSortDown || name == PropertyName::ImageSortUp)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIImageStyle);
        if (object != nullptr || value.empty())
        {
            SetImageSortDown(static_cast<UIImageStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::CursorResize)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUICursor);
        if (object != nullptr || value.empty())
        {
            SetCursorResize(static_cast<UICursor *>(object));
            return true;
        }
    }
    else if (name == PropertyName::PadFront)
        return UIUtils::ParseBoolean(value, mPadFront);
    else if (name == PropertyName::PadBack)
        return UIUtils::ParseBoolean(value, mPadBack);
    return UIPage::SetProperty(name, value);
}

bool UITableHeader::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Table)
    {
        if (mTable)
        {
            GetPathTo(value, mTable);
            return true;
        }
    }
    else if (name == PropertyName::ButtonStyle)
    {
        if (mButtonStyle)
        {
            GetPathTo(value, mButtonStyle);
            return true;
        }
    }
    else if (name == PropertyName::ImageSortDown)
    {
        if (mImageSortDown)
        {
            GetPathTo(value, mImageSortDown);
            return true;
        }
    }
    else if (name == PropertyName::ImageSortUp)
    {
        if (mImageSortUp)
        {
            GetPathTo(value, mImageSortUp);
            return true;
        }
    }
    else if (name == PropertyName::CursorResize)
    {
        if (mCursorResize)
        {
            GetPathTo(value, mCursorResize);
            return true;
        }
    }
    else if (name == PropertyName::PadFront)
        return UIUtils::FormatBoolean(value, mPadFront);
    else if (name == PropertyName::PadBack)
        return UIUtils::FormatBoolean(value, mPadBack);
    return UIPage::GetProperty(name, value);
}

void UITableHeader::Render(UICanvas &canvas) const { UIPage::Render(canvas); }

bool UITableHeader::ProcessMessage(const UIMessage &msg) { return UIPage::ProcessMessage(msg); }   // the original answers `result != 0`

// the table's width / column changes
void UITableHeader::Notify(UINotificationServer *notifyingObject, UIBaseObject *, UINotification::Code code)
{
    if (notifyingObject != (mTable ? static_cast<UINotificationServer *>(mTable) : nullptr))
        return;
    if (code == UINotification::TableSizeChanged)
    {
        SetMinimumScrollExtent(UIPoint::zero);
        UISize extent(0, 0);
        mTable->GetScrollExtent(extent);
        extent.y = 0;
        SetMinimumScrollExtent(extent);
        SetScrollExtent(extent);
        UpdateButtonLayout();
    }
    else if (code == UINotification::TableColumnsChanged)
        RecreateButtons(false);
}

void UITableHeader::SetSize(const UISize &size)
{
    const long oldHeight = GetHeight();
    UIWidget::SetSize(size);
    if (oldHeight != size.y)
        UpdateButtonLayout();
}

void UITableHeader::Link()
{
    UIPage::Link();
    if (mButtonStyle)
        mButtonStyle->Link();
    if (mImageSortUp)
        mImageSortUp->Link();
    if (mImageSortDown)
        mImageSortDown->Link();
    if (mCursorResize)
        mCursorResize->Link();
    RecreateButtons(true);
}

// a header button sorts the table on its column (reversing the direction)
void UITableHeader::OnButtonPressed(UIWidget *context)
{
    const int index = findButtonIndex(context, GetChildrenRef());
    if (mTable)
    {
        if (UITableModel *const model = mTable->GetTableModel())
            model->sortOnColumn(index, UITableModel::SD_reverse);
    }
}

// dragging a resizer page moves the border between its two columns
bool UITableHeader::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context->IsA(TUIPage) && context->GetParent() == this)
    {
        if (msg.Type == UIMessage::LeftMouseDown)
        {
            mDividerColumnRight = findDividerColumnRight(context, GetChildrenRef());
            mDividerButtonDown = true;
            mLastDragPoint = msg.MouseCoords;
            return false;
        }
        if (msg.Type == UIMessage::LeftMouseUp)
        {
            mDividerButtonDown = false;
            return false;
        }
        if (mDividerButtonDown && msg.Type == UIMessage::MouseMove)
        {
            if (mTable)
            {
                if (UITableModel *const model = mTable->GetTableModel())
                {
                    if (mDividerColumnRight > 0 && mDividerColumnRight < model->GetColumnCount())
                        mTable->ResizeColumns(static_cast<int>(mDividerColumnRight), msg.MouseCoords.x - mLastDragPoint.x);
                }
            }
            return false;
        }
    }
    return true;
}

void UITableHeader::SetTable(UITable *table)
{
    RemoveProperty(PropertyName::Table);
    if (mTable)
        mTable->StopListening(static_cast<UINotification *>(this));

    bool changed = false;
    if (table != mTable)
    {
        if (table)
            table->Attach(this);
        if (mTable)
            mTable->Detach(this);
        mTable = table;
        changed = true;
    }
    if (mTable)
        mTable->Listen(static_cast<UINotification *>(this));
    if (changed)
        RecreateButtons(true);
}

void UITableHeader::SetButtonStyle(UIButtonStyle *style)
{
    RemoveProperty(PropertyName::ButtonStyle);
    if (AttachMember(mButtonStyle, style))
        RecreateButtons(true);
}

void UITableHeader::SetImageSortUp(UIImageStyle *style)
{
    RemoveProperty(PropertyName::ImageSortUp);
    if (AttachMember(mImageSortUp, style))
        RecreateButtons(true);
}

void UITableHeader::SetImageSortDown(UIImageStyle *style)
{
    RemoveProperty(PropertyName::ImageSortDown);
    if (AttachMember(mImageSortDown, style))
        RecreateButtons(true);
}

void UITableHeader::SetCursorResize(UICursor *cursor)
{
    RemoveProperty(PropertyName::CursorResize);
    AttachMember(mCursorResize, cursor);
}

void UITableHeader::ClearHeaderChildren()
{
    const UIObjectList &children = GetChildrenRef();
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if ((*it)->IsA(TUIWidget))
            static_cast<UIWidget *>(*it)->RemoveCallback(this);
    }
    Clear();
}

void UITableHeader::RecreateButtons(bool force)
{
    UITableModel *const model = (mTable && mButtonStyle) ? mTable->GetTableModel() : nullptr;
    if (!mTable || !mButtonStyle || !model)
    {
        ClearHeaderChildren();
        return;
    }

    const long numColumns = model->GetColumnCount();
    bool rebuild = true;
    if (!force && mHasRecreated && numColumns * 2 - 1 == static_cast<long>(GetChildrenRef().size()))
        rebuild = false;

    if (rebuild)
    {
        ClearHeaderChildren();
        mDividerButtonDown = false;
        for (long i = 0; i < numColumns; ++i)
        {
            if (i != 0)
            {
                UIPage *const resizer = new UIPage;
                resizer->SetCursor(mCursorResize);
                AddChild(resizer);
                resizer->SetName("th_resizer");
                resizer->Link();
                resizer->AddCallback(this);
                resizer->SetTransient(true);
            }

            UIButton *const button = new UIButton;
            button->SetStyle(mButtonStyle);
            AddChild(button);
            button->Link();
            button->SetName("th_butt");
            button->AddCallback(this);
            button->SetDragable(false);
            button->SetTransient(true);
        }
        mHasRecreated = true;
    }

    UpdateButtonLabels();
    UpdateButtonLayout();
}

// buttons sit on the column extents, the resizer pages on the borders (half of the resizer width into each neighbour)
void UITableHeader::UpdateButtonLayout()
{
    UITableModel *const model = mTable ? mTable->GetTableModel() : nullptr;
    if (!model)
        return;
    const long numColumns = model->GetColumnCount();
    if (static_cast<long>(GetChildCount()) < numColumns)
        return;

    const UIObjectList &children = GetChildrenRef();
    const long halfResizerWidth = mResizerWidth / 2;
    long i = 0;
    long x = 0;
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (i >= numColumns)
            return;
        if ((*it)->IsA(TUIButton))
        {
            UIButton *const button = static_cast<UIButton *>(*it);
            long width = 0;
            if (mTable->GetTotalColumnExtents(static_cast<int>(i), x, width))
            {
                if (i == 0)
                {
                    if (mPadFront)
                    {
                        width -= mResizerWidth;
                        x += halfResizerWidth;
                    }
                    else
                        width -= halfResizerWidth;
                }
                else if (i + 1 == numColumns)
                {
                    x += halfResizerWidth;
                    width -= mPadBack ? mResizerWidth : halfResizerWidth;
                }
                else
                {
                    x += halfResizerWidth;
                    width -= mResizerWidth;
                }
                button->SetLocation(x, 0, false);
                button->SetWidth(width);
                button->SetHeight(GetHeight());
                button->SetTransient(true);
            }
            else
                width = 0;
            x += width;
            ++i;
        }
        else if ((*it)->IsA(TUIPage))
        {
            UIPage *const resizer = static_cast<UIPage *>(*it);
            resizer->SetWidth(mResizerWidth);
            resizer->SetHeight(GetHeight());
            resizer->SetBackgroundColor(UIColor::red);
            resizer->SetBackgroundOpacity(0.0f);
            resizer->SetLocation(x, 0, false);
            resizer->SetTransient(true);
        }
    }
}

// the button text and tooltip are the column's localized name (the tooltip query asks for the name again in the original)
void UITableHeader::UpdateButtonLabels()
{
    UITableModel *const model = mTable ? mTable->GetTableModel() : nullptr;
    if (!model)
        return;
    const long numColumns = model->GetColumnCount();
    if (static_cast<long>(GetChildCount()) < numColumns)
        return;

    const UIObjectList &children = GetChildrenRef();
    long i = 0;
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (i >= numColumns)
            return;
        if ((*it)->IsA(TUIButton))
        {
            UIString name;
            model->GetLocalizedColumnName(static_cast<int>(i), name);

            UIButton *const button = static_cast<UIButton *>(*it);
            button->SetText(name);

            UIString tooltip;
            if (!model->GetLocalizedColumnName(static_cast<int>(i), tooltip) || tooltip.empty())
                tooltip = name;
            button->SetTooltip(tooltip);
            ++i;
        }
    }
}
