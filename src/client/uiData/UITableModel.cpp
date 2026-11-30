// UITableModel.cpp -- see UITableModel.h.
#include "UITableModel.h"

#include "UIImageStyle.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <algorithm>

const char *const UITableModel::TypeName = "TableModel";
const UILowerString UITableModel::DataProperties::WidgetValue("WidgetValue");

namespace
{
    // Unicode::toLower: ASCII A-Z only
    UIString lowerString(const UIString &s)
    {
        UIString r(s);
        for (size_t i = 0; i < r.size(); ++i)
            if (r[i] >= u'A' && r[i] <= u'Z')
                r[i] = static_cast<UIChar>(r[i] + 32);
        return r;
    }

    template <class T> struct PairFirstUp
    {
        bool operator()(const std::pair<T, int> &a, const std::pair<T, int> &b) const { return a.first < b.first; }
    };
    template <class T> struct PairFirstDown
    {
        bool operator()(const std::pair<T, int> &a, const std::pair<T, int> &b) const { return b.first < a.first; }
    };
}

UITableModel::UITableModel()
    : mColumnCellTypes(new std::vector<int>), mColumnCellFlags(new std::vector<int>), mSortStateList(new std::list<ColumnSortState>), mRestoringSortState(false),
      mSortStateVector(new SortStateVector), mSortCaseSensitive(false)
{
}

UITableModel::~UITableModel()
{
    delete mSortStateList;
    mSortStateList = nullptr;
    delete mSortStateVector;
    mSortStateVector = nullptr;
    delete mColumnCellTypes;
    mColumnCellTypes = nullptr;
    delete mColumnCellFlags;
    mColumnCellFlags = nullptr;
}

bool UITableModel::IsA(const UITypeID type) const { return type == TUITableModel || UIBaseObject::IsA(type); }

const char *UITableModel::GetTypeName() const { return TypeName; }

// the column types and flags are cached by asking the subclass once per column
void UITableModel::cacheColumnCellTypes()
{
    mColumnCellTypes->clear();
    mColumnCellFlags->clear();
    const int columnCount = FindColumnCount();
    for (int i = 0; i < columnCount; ++i)
    {
        mColumnCellTypes->push_back(static_cast<int>(FindColumnCellType(i)));
        mColumnCellFlags->push_back(FindColumnCellFlags(i));
    }
}

// the default readers / writers
bool UITableModel::GetValueAtText(int, int, UIString &) const { return false; }
bool UITableModel::GetValueAtImage(int, int, UIImageStyle *&) const { return false; }
bool UITableModel::GetValueAtBool(int, int, bool &) const { return false; }
bool UITableModel::GetValueAtWidget(int, int, UIWidget *&) const { return false; }
bool UITableModel::GetValueAtInteger(int, int, int &) const { return false; }
bool UITableModel::GetValueAtFloat(int, int, float &) const { return false; }
bool UITableModel::SetValueAtText(int, int, const UIString &) { return false; }
bool UITableModel::SetValueAtImage(int, int, const UIImageStyle *) { return false; }
bool UITableModel::SetValueAtBool(int, int, bool) { return false; }
bool UITableModel::SetValueAtWidget(int, int, const UIWidget *) { return false; }
bool UITableModel::SetValueAtInteger(int, int, int) { return false; }
bool UITableModel::SetValueAtFloat(int, int, float) { return false; }
bool UITableModel::SetTooltipAt(int, int, const UIString &) { return false; }
UIWidget *UITableModel::GetDragWidgetAt(int, int) { return nullptr; }
int UITableModel::FindColumnCellFlags(int) const { return 0; }

bool UITableModel::verifyValueRequest(int row, int col, UITableTypes::CellType type)
{
    if (col < 0 || row < 0 || col >= GetColumnCount() || row >= GetRowCount())
        return false;
    return (*mColumnCellTypes)[static_cast<size_t>(col)] == static_cast<int>(type);
}

int UITableModel::GetColumnCount() const { return static_cast<int>(mColumnCellTypes->size()); }

int UITableModel::GetRowCount() const { return FindRowCount(); }

void UITableModel::fireDataChanged()
{
    cacheColumnCellTypes();
    resetSortStateVector();
    restoreSortState();
    SendNotification(UINotification::TableDataChanged, this);
}

void UITableModel::fireSortingChanged() { SendNotification(UINotification::TableSortingChanged, this); }
void UITableModel::fireRowAdded() { SendNotification(UINotification::TableDataChanged, this); }
void UITableModel::fireRowRemoved() { SendNotification(UINotification::TableDataChanged, this); }

void UITableModel::fireColumnsChanged()
{
    cacheColumnCellTypes();
    SendNotification(UINotification::TableColumnsChanged, this);
}

UITableTypes::CellType UITableModel::GetColumnCellType(int col) const
{
    if (col < 0 || col >= static_cast<int>(mColumnCellTypes->size()))
        return UITableTypes::CT_none;
    return static_cast<UITableTypes::CellType>((*mColumnCellTypes)[static_cast<size_t>(col)]);
}

int UITableModel::GetColumnCellFlags(int col) const
{
    if (col < 0 || col >= static_cast<int>(mColumnCellFlags->size()))
        return 0;
    return (*mColumnCellFlags)[static_cast<size_t>(col)];
}

void UITableModel::clearSortingHistory() { mSortStateList->clear(); }

bool UITableModel::getSortOnColumnState(int &column, SortDirection &direction) const
{
    if (!mSortStateList->empty())
    {
        column = mSortStateList->back().first;
        direction = static_cast<SortDirection>(mSortStateList->back().second);
        return true;
    }
    column = 0;
    direction = SD_down;
    return false;
}

// replays the sort history; a column that no longer exists is dropped from it
void UITableModel::restoreSortState()
{
    mRestoringSortState = true;
    if (mSortStateList->empty())
        resetSortStateVector();
    else
    {
        for (std::list<ColumnSortState>::iterator it = mSortStateList->begin(); it != mSortStateList->end();)
        {
            if (it->first >= static_cast<int>(mColumnCellTypes->size()))
                it = mSortStateList->erase(it);
            else
            {
                sortOnColumn(it->first, static_cast<SortDirection>(it->second));
                ++it;
            }
        }
    }
    mRestoringSortState = false;
}

void UITableModel::sortOnColumn(int col, SortDirection sd)
{
    if (col < 0 || col >= static_cast<int>(mColumnCellTypes->size()))
        return;
    if (!mRestoringSortState)
    {
        int current = SD_reverse;
        for (std::list<ColumnSortState>::iterator it = mSortStateList->begin(); it != mSortStateList->end(); ++it)
        {
            if (it->first == col)
            {
                current = it->second;
                mSortStateList->erase(it);
                break;
            }
        }
        if (sd == SD_reverse)
            sd = (current == SD_reverse || current == SD_down) ? SD_up : SD_down;
        mSortStateList->push_back(ColumnSortState(col, static_cast<int>(sd)));
    }
    performSortOnColumn(col, sd);
}

bool UITableModel::GetSortKeyAtString(int row, int col, UITableTypes::CellType type, UIString &value) const
{
    if (type != UITableTypes::CT_text)
        return false;
    if (!GetValueAtText(row, col, value))
        value.clear();
    return true;
}

bool UITableModel::GetSortKeyAtInteger(int row, int col, UITableTypes::CellType type, int &value) const
{
    switch (type)
    {
    case UITableTypes::CT_image:
    {
        UIImageStyle *style = nullptr;
        value = GetValueAtImage(row, col, style) ? static_cast<int>(reinterpret_cast<uintptr_t>(style)) : 0;
        return true;
    }
    case UITableTypes::CT_bool:
    {
        bool b = false;
        value = GetValueAtBool(row, col, b) ? (b ? 1 : 0) : -1;
        return true;
    }
    case UITableTypes::CT_widget:
    {
        UIWidget *widget = nullptr;
        if (GetValueAtWidget(row, col, widget) && widget)
        {
            if (!widget->GetPropertyInteger(DataProperties::WidgetValue, value))
                value = static_cast<int>(reinterpret_cast<uintptr_t>(widget));
        }
        else
            value = -1;
        return true;
    }
    case UITableTypes::CT_integer:
    case UITableTypes::CT_percent:
        return GetValueAtInteger(row, col, value);
    case UITableTypes::CT_float:
    {
        float f = 0.0f;
        if (GetValueAtFloat(row, col, f))
        {
            value = static_cast<int>(f * 10000.0f);   // sorted at a resolution of ten thousandths
            return true;
        }
        return false;
    }
    default:
        return false;
    }
}

// stable sort of the visual order by the column's sort keys (text keys lower-cased unless case sensitive)
void UITableModel::performSortOnColumn(int col, SortDirection sd)
{
    const int rowCount = GetRowCount();
    const UITableTypes::CellType type = GetColumnCellType(col);
    if (type == UITableTypes::CT_text)
    {
        typedef std::pair<UIString, int> Element;
        std::vector<Element> sv;
        sv.reserve(static_cast<size_t>(rowCount));
        for (int i = 0; i < rowCount; ++i)
        {
            UIString str;
            GetSortKeyAtString(i, col, type, str);
            if (!mSortCaseSensitive)
                str = lowerString(str);
            sv.push_back(Element(str, (*mSortStateVector)[static_cast<size_t>(i)]));
        }
        if (sd == SD_up)
            std::stable_sort(sv.begin(), sv.end(), PairFirstUp<UIString>());
        else
            std::stable_sort(sv.begin(), sv.end(), PairFirstDown<UIString>());
        mSortStateVector->clear();
        for (size_t i = 0; i < sv.size(); ++i)
            mSortStateVector->push_back(sv[i].second);
    }
    else if (type > UITableTypes::CT_text && type < UITableTypes::CT_numTypes)
    {
        typedef std::pair<int, int> Element;
        std::vector<Element> sv;
        sv.reserve(static_cast<size_t>(rowCount));
        for (int i = 0; i < rowCount; ++i)
        {
            int value = 0;
            GetSortKeyAtInteger(i, col, type, value);
            sv.push_back(Element(value, (*mSortStateVector)[static_cast<size_t>(i)]));
        }
        if (sd == SD_up)
            std::stable_sort(sv.begin(), sv.end(), PairFirstUp<int>());
        else
            std::stable_sort(sv.begin(), sv.end(), PairFirstDown<int>());
        mSortStateVector->clear();
        for (size_t i = 0; i < sv.size(); ++i)
            mSortStateVector->push_back(sv[i].second);
    }
    fireSortingChanged();
}

void UITableModel::resetSortStateVector()
{
    mSortStateVector->clear();
    const int rowCount = GetRowCount();
    for (int i = 0; i < rowCount; ++i)
        mSortStateVector->push_back(i);
}

int UITableModel::GetLogicalDataRowIndex(int row) const
{
    if (row < 0 || row >= static_cast<int>(mSortStateVector->size()))
        return -1;
    return (*mSortStateVector)[static_cast<size_t>(row)];
}

int UITableModel::GetVisualDataRowIndex(int logicalRow) const
{
    int i = 0;
    for (SortStateVector::const_iterator it = mSortStateVector->begin(); it != mSortStateVector->end(); ++it, ++i)
        if (*it == logicalRow)
            return i;
    return -1;
}

int UITableModel::FindInColumnText(const UIString &text, int col)
{
    if (col < 0 || col >= GetColumnCount() || GetColumnCellType(col) != UITableTypes::CT_text)
        return -1;
    UIString str;
    const int rowCount = GetRowCount();
    for (int i = 0; i < rowCount; ++i)
    {
        if (GetValueAtText(i, col, str) && str == text)
            return i;
    }
    return -1;
}

bool UITableModel::GetLocalizedColumnTooltip(int col, UIString &str) const { return GetLocalizedColumnName(col, str); }

bool UITableModel::GetTooltipAt(int row, int col, UIString &tooltip) const
{
    const UITableTypes::CellType type = GetColumnCellType(col);
    switch (type)
    {
    case UITableTypes::CT_text:
        return GetValueAtText(row, col, tooltip);
    case UITableTypes::CT_bool:
    {
        bool b = false;
        if (GetValueAtBool(row, col, b))
            return UIUtils::FormatBoolean(tooltip, b);
        return false;
    }
    case UITableTypes::CT_widget:
    {
        UIWidget *widget = nullptr;
        if (GetValueAtWidget(row, col, widget) && widget)
        {
            // the original calls the widget's virtual slot 39, GetLocalTooltip(UIPoint::zero), which first lets the widget's tooltip callback (+0xfc)
            // rewrite mLocalTooltip.  UIWidget has that callback slot now (GetLocalTooltipAt); a slot-39 override of a widget class (UITable's per cell one) is
            // still not reached through here
            tooltip = widget->GetLocalTooltipAt(UIPoint::zero);
            return true;
        }
        return false;
    }
    case UITableTypes::CT_integer:
    case UITableTypes::CT_percent:
    {
        int i = 0;
        if (GetValueAtInteger(row, col, i) && UIUtils::FormatLong(tooltip, i))
        {
            if (type == UITableTypes::CT_percent)
                tooltip.append(1, u'%');
            return true;
        }
        return false;
    }
    case UITableTypes::CT_float:
    {
        float f = 0.0f;
        if (GetValueAtFloat(row, col, f))
            return UIUtils::FormatFloat(tooltip, f);
        return false;
    }
    default:
        return false;
    }
}

void UITableModel::setSortStateVector(const SortStateVector &ssv)
{
    if (ssv.empty())
        resetSortStateVector();
    else if (mSortStateVector->size() == ssv.size())
    {
        if (&ssv != mSortStateVector)
            *mSortStateVector = ssv;
        fireSortingChanged();
    }
}
