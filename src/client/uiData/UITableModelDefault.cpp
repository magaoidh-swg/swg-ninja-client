// UITableModelDefault.cpp -- see UITableModelDefault.h.
#include "UITableModelDefault.h"

#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIImageStyle.h"
#include "UIUtils.h"
#include "UIWidget.h"

const char *const UITableModelDefault::TypeName = "TableModelDefault";

const UILowerString UITableModelDefault::PropertyName::DataSourceContainer("DataSourceContainer");
const UILowerString UITableModelDefault::DataProperties::Value("Value");
const UILowerString UITableModelDefault::DataProperties::LocalValue("LocalValue");
const UILowerString UITableModelDefault::DataProperties::LocalTooltip("LocalTooltip");
const UILowerString UITableModelDefault::DataProperties::SortValue("SortValue");

namespace
{
    // column data source properties: Flags, Type, LocalTooltip, Tooltip, Label, LocalLabel
    const UILowerString &colFlags() { static const UILowerString n("Flags"); return n; }
    const UILowerString &colType() { static const UILowerString n("Type"); return n; }
    const UILowerString &colLocalTooltip() { static const UILowerString n("LocalTooltip"); return n; }
    const UILowerString &colTooltip() { static const UILowerString n("Tooltip"); return n; }
    const UILowerString &colLabel() { static const UILowerString n("Label"); return n; }
    const UILowerString &colLocalLabel() { static const UILowerString n("LocalLabel"); return n; }

    // the integer-compatible pair of cell types (integer and percent may be read through each other)
    bool integerCompatible(UITableTypes::CellType a, UITableTypes::CellType b)
    {
        return (a == UITableTypes::CT_integer && b == UITableTypes::CT_percent) || (a == UITableTypes::CT_percent && b == UITableTypes::CT_integer);
    }
}

UITableModelDefault::UITableModelDefault() : mDataContainer(nullptr) {}

UITableModelDefault::~UITableModelDefault() { SetDataSourceContainer(nullptr); }

bool UITableModelDefault::IsA(const UITypeID type) const { return type == TUITableModelDefault || UITableModel::IsA(type); }

const char *UITableModelDefault::GetTypeName() const { return TypeName; }

UIBaseObject *UITableModelDefault::Clone() const { return new UITableModelDefault; }

void UITableModelDefault::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::DataSourceContainer);
    UIBaseObject::GetLinkPropertyNames(out);
}

void UITableModelDefault::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::DataSourceContainer);
    UIBaseObject::GetPropertyNames(out, forCopy);
}

bool UITableModelDefault::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::DataSourceContainer)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIDataSourceContainer);
        if (object != nullptr || value.empty())
        {
            SetDataSourceContainer(static_cast<UIDataSourceContainer *>(object));
            return true;
        }
    }
    return UIBaseObject::SetProperty(name, value);
}

bool UITableModelDefault::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::DataSourceContainer && mDataContainer)
    {
        GetPathTo(value, mDataContainer);
        return true;
    }
    return UIBaseObject::GetProperty(name, value);
}

void UITableModelDefault::SetDataSourceContainer(UIDataSourceContainer *container)
{
    if (mDataContainer)
        mDataContainer->StopListening(this);
    if (container != mDataContainer)
    {
        if (container)
            container->Attach(this);
        if (mDataContainer)
            mDataContainer->Detach(this);
        mDataContainer = container;
        fireColumnsChanged();
        fireDataChanged();
    }
    if (mDataContainer)
        mDataContainer->Listen(this);
}

void UITableModelDefault::Notify(UINotificationServer *notifyingObject, UIBaseObject *, UINotification::Code)
{
    UINotificationServer *const server = mDataContainer ? static_cast<UINotificationServer *>(static_cast<UIDataSourceBase *>(mDataContainer)) : nullptr;
    if (notifyingObject == server)
    {
        fireColumnsChanged();
        fireDataChanged();
    }
}

UIDataSource *UITableModelDefault::GetColumnDataSource(int col) const
{
    if (!mDataContainer || col < 0 || col >= static_cast<int>(mDataContainer->GetChildCount()))
        return nullptr;
    UIDataSourceBase *const child = mDataContainer->GetChildByPositionLinear(static_cast<unsigned long>(col));
    if (!child || !child->IsA(TUIDataSource))
        return nullptr;
    return static_cast<UIDataSource *>(child);
}

// a missing child crashes the original; here it yields null
UIDataSource *UITableModelDefault::GetColumnDataSource(const char *name) const
{
    if (!mDataContainer)
        return nullptr;
    UIBaseObject *const object = mDataContainer->GetChild(name);
    if (!object || !object->IsA(TUIDataSource))
        return nullptr;
    return static_cast<UIDataSource *>(object);
}

UIData *UITableModelDefault::GetCellDataLogical(int row, int col) const
{
    UIDataSource *const ds = GetColumnDataSource(col);
    if (!ds || row < 0 || row >= static_cast<int>(ds->GetChildCount()))
        return nullptr;
    return ds->GetChildByPosition(static_cast<unsigned long>(row));
}

// `type` must be the column's type (none accepts any; integer and percent are interchangeable)
UIData *UITableModelDefault::GetCellDataVisual(int row, int col, UITableTypes::CellType type) const
{
    if (row < 0 || row >= FindRowCount())
        return nullptr;
    const UITableTypes::CellType columnType = GetColumnCellType(col);
    if (type != UITableTypes::CT_none && columnType != type && !integerCompatible(columnType, type))
        return nullptr;
    return GetCellDataLogical(GetLogicalDataRowIndex(row), col);
}

bool UITableModelDefault::GetValueAtText(int row, int col, UIString &value) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_text);
    if (!data)
        return false;
    return data->GetProperty(DataProperties::LocalValue, value) || data->GetProperty(DataProperties::Value, value);
}

bool UITableModelDefault::GetValueAtImage(int row, int col, UIImageStyle *&value) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_image);
    if (!data)
        return false;
    UIString str;
    if (!data->GetProperty(DataProperties::Value, str))
        return false;
    value = static_cast<UIImageStyle *>(data->GetObjectFromPath(str, TUIImageStyle));
    return true;
}

bool UITableModelDefault::GetValueAtBool(int row, int col, bool &value) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_bool);
    return data && data->GetPropertyBoolean(DataProperties::Value, value);
}

bool UITableModelDefault::GetValueAtInteger(int row, int col, int &value) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_integer);
    if (!data)
        return false;
    long l = 0;
    if (!data->GetPropertyLong(DataProperties::Value, l))
        return false;
    value = static_cast<int>(l);
    return true;
}

bool UITableModelDefault::GetValueAtFloat(int row, int col, float &value) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_float);
    return data && data->GetPropertyFloat(DataProperties::Value, value);
}

bool UITableModelDefault::GetValueAtWidget(int row, int col, UIWidget *&widget) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_widget);
    if (!data)
        return false;
    UIString value;
    if (!data->GetProperty(DataProperties::Value, value))
        return false;
    widget = static_cast<UIWidget *>(data->GetObjectFromPath(value, TUIWidget));
    return true;
}

bool UITableModelDefault::SetValueAtText(int row, int col, const UIString &value)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_text);
    return data && data->SetProperty(DataProperties::Value, value);
}

bool UITableModelDefault::SetValueAtImage(int row, int col, const UIImageStyle *value)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_image);
    if (!data)
        return false;
    UIString str;
    data->GetPathTo(str, value);
    return data->SetProperty(DataProperties::Value, str);
}

bool UITableModelDefault::SetValueAtBool(int row, int col, bool value)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_bool);
    return data && data->SetPropertyBoolean(DataProperties::Value, value);
}

bool UITableModelDefault::SetValueAtWidget(int row, int col, const UIWidget *value)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_widget);
    if (!data)
        return false;
    UIString str;
    data->GetPathTo(str, value);
    return data->SetProperty(DataProperties::Value, str);
}

bool UITableModelDefault::SetValueAtInteger(int row, int col, int value)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_integer);
    return data && data->SetPropertyInteger(DataProperties::Value, value);
}

bool UITableModelDefault::SetValueAtFloat(int row, int col, float value)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_float);
    return data && data->SetPropertyFloat(DataProperties::Value, value);
}

bool UITableModelDefault::GetLocalizedColumnName(int col, UIString &str) const
{
    const UIDataSource *const ds = GetColumnDataSource(col);
    if (!ds)
        return false;
    return ds->GetProperty(colLocalLabel(), str) || ds->GetProperty(colLabel(), str);
}

bool UITableModelDefault::GetLocalizedColumnTooltip(int col, UIString &str) const
{
    const UIDataSource *const ds = GetColumnDataSource(col);
    if (!ds)
        return false;
    return ds->GetProperty(colLocalTooltip(), str) || ds->GetProperty(colTooltip(), str);
}

// the child count of the first column's data source
int UITableModelDefault::FindRowCount() const
{
    const UIDataSource *const ds = GetColumnDataSource(0);
    return ds ? static_cast<int>(ds->GetChildCount()) : 0;
}

// the "Type" property names a cell type (case-insensitive whole-string match); anything else is none
UITableTypes::CellType UITableModelDefault::FindColumnCellType(int col) const
{
    const UIDataSource *const ds = GetColumnDataSource(col);
    if (ds)
    {
        UIString value;
        if (ds->GetProperty(colType(), value))
        {
            for (int i = 0; i < UITableTypes::CT_numTypes; ++i)
            {
                const char *const name = UITableTypes::cellTypeName(i);
                size_t length = 0;
                while (name[length])
                    ++length;
                if (value.size() != length || length == 0)
                    continue;
                bool same = true;
                for (size_t k = 0; k < length && same; ++k)
                    same = UICType::toLower(value[k]) == UICType::toLower(static_cast<unsigned char>(name[k]));
                if (same)
                    return static_cast<UITableTypes::CellType>(i);
            }
        }
    }
    return UITableTypes::CT_none;
}

// the "Flags" property is hexadecimal; every character shifts the value by four bits and a hex digit is or-ed in
int UITableModelDefault::FindColumnCellFlags(int col) const
{
    unsigned int result = 0;
    const UIDataSource *const ds = GetColumnDataSource(col);
    if (ds)
    {
        UIString value;
        if (ds->GetProperty(colFlags(), value))
        {
            for (size_t i = 0; i < value.size() && value[i] != 0; ++i)
            {
                const UIChar c = value[i];
                result <<= 4;
                if (c >= u'0' && c <= u'9')
                    result |= static_cast<unsigned int>(c - u'0');
                else if (c > u'`' && c < u'g')
                    result |= static_cast<unsigned int>(c - 0x57);
                else if (c > u'@' && c < u'G')
                    result |= static_cast<unsigned int>(c - 0x37);
            }
        }
    }
    return static_cast<int>(result);
}

int UITableModelDefault::FindColumnCount() const { return mDataContainer ? static_cast<int>(mDataContainer->GetChildCount()) : 0; }

void UITableModelDefault::ClearData(UIDataSourceContainer &container)
{
    const UIDataSourceContainer::DataSourceBaseList &list = container.GetDataSourceBaseList();
    for (UIDataSourceContainer::DataSourceBaseList::const_iterator it = list.begin(); it != list.end(); ++it)
    {
        if ((*it)->IsA(TUIDataSource))
            static_cast<UIDataSource *>(*it)->Clear();
    }
}

void UITableModelDefault::ClearData()
{
    if (!mDataContainer)
        return;
    mDataContainer->StopListening(this);
    ClearData(*mDataContainer);
    mDataContainer->Listen(this);
}

UIData *UITableModelDefault::AppendCell(int col, const char *name, const UIString &value)
{
    UIDataSource *const ds = GetColumnDataSource(col);
    if (!ds)
        return nullptr;
    UIData *const data = new UIData;
    if (name)
        data->SetName(name);
    data->SetProperty(DataProperties::Value, value);
    ds->AddChild(data);
    return data;
}

void UITableModelDefault::ClearTable()
{
    ClearData();
    fireColumnsChanged();
}

bool UITableModelDefault::GetTooltipAt(int row, int col, UIString &tooltip) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_none);
    if (data && data->GetProperty(DataProperties::LocalTooltip, tooltip))
        return true;
    return UITableModel::GetTooltipAt(row, col, tooltip);
}

bool UITableModelDefault::SetTooltipAt(int row, int col, const UIString &tooltip)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_none);
    return data && data->SetProperty(DataProperties::LocalTooltip, tooltip);
}

bool UITableModelDefault::SetSortKeyAtString(int row, int col, const UIString &value)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_none);
    return data && data->SetProperty(DataProperties::SortValue, value);
}

bool UITableModelDefault::SetSortKeyAtInteger(int row, int col, int value)
{
    UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_none);
    return data && data->SetPropertyInteger(DataProperties::SortValue, value);
}

bool UITableModelDefault::GetSortKeyAtString(int row, int col, UITableTypes::CellType type, UIString &value) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_none);
    if (data && data->GetProperty(DataProperties::SortValue, value))
        return true;
    return UITableModel::GetSortKeyAtString(row, col, type, value);
}

bool UITableModelDefault::GetSortKeyAtInteger(int row, int col, UITableTypes::CellType type, int &value) const
{
    const UIData *const data = GetCellDataVisual(row, col, UITableTypes::CT_none);
    if (data && data->GetPropertyInteger(DataProperties::SortValue, value))
        return true;
    return UITableModel::GetSortKeyAtInteger(row, col, type, value);
}
