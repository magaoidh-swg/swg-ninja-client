// SwgCuiInventoryContainerDetailsTableModel.cpp -- see SwgCuiInventoryContainerDetailsTableModel.h.
#include "SwgCuiInventoryContainerDetailsTableModel.h"

#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CuiIconViewer.h"
#include "InventoryHost.h"
#include "InventoryStringIds.h"
#include "StringId.h"
#include "SwgCuiInventoryContainer.h"
#include "UITable.h"
#include "UIWidget.h"

#include <algorithm>

namespace
{
    typedef SwgCuiInventoryContainerDetailsTableModel Model;

    // ColumnInfo::ColumnData (0x20 bytes at + 0x20 * id: the StringId at +0, the cell type at +0x1C)
    struct ColumnData
    {
        ColumnData() : name(), cellType(UITableTypes::CT_none) {}
        ColumnData(const StringId &n, UITableTypes::CellType t) : name(n), cellType(t) {}
        StringId name;
        UITableTypes::CellType cellType;
    };

    ColumnData s_data[Model::I_count];

    // fills the seven records once (the name of record 0 is the StringId of the string "NONE")
    void installColumnData()
    {
        static bool installed = false;
        if (installed)
            return;
        installed = true;
        s_data[Model::I_none] = ColumnData(StringId(std::string("NONE")), UITableTypes::CT_none);
        s_data[Model::I_icon] = ColumnData(InventoryStringIds::inv_details_icon(), UITableTypes::CT_widget);
        s_data[Model::I_name] = ColumnData(InventoryStringIds::inv_details_name(), UITableTypes::CT_text);
        s_data[Model::I_type] = ColumnData(InventoryStringIds::inv_details_type(), UITableTypes::CT_text);
        s_data[Model::I_volume] = ColumnData(InventoryStringIds::inv_details_volume(), UITableTypes::CT_integer);
        s_data[Model::I_equipped] = ColumnData(InventoryStringIds::inv_details_equipped(), UITableTypes::CT_bool);
        s_data[Model::I_planet] = ColumnData(InventoryStringIds::inv_details_planet(), UITableTypes::CT_text);
    }

    // the id tables the original keeps at (inventory / datapad) (waypoints) (points of interest) (crafting
    // ingredients) and (draft schematics); read from the executable image
    const int kInventorySelf[4] = { Model::I_icon, Model::I_name, Model::I_type, Model::I_volume };
    const int kWaypoints[3] = { Model::I_icon, Model::I_name, Model::I_planet };
    const int kPoi[3] = { Model::I_icon, Model::I_name, Model::I_planet };
    const int kCraftIngredients[3] = { Model::I_icon, Model::I_name, Model::I_type };
    const int kDraftSchematics[3] = { Model::I_icon, Model::I_name, Model::I_type };

    // UIWidget::GetCustomDragWidget (virtual slot 54; CuiWidget3dObjectListViewer's slot 54, forwards to it): the custom drag widget
    // (+0xE0, a TUIWidget property) when one is set, otherwise the widget itself.  The drag offset it also computes is a dummy here.
    UIWidget *customDragWidgetOrSelf(UIWidget &widget)
    {
        UIBaseObject *const custom = widget.GetCustomDragWidget();
        return custom ? static_cast<UIWidget *>(custom) : &widget;
    }
}

const int *SwgCuiInventoryContainerDetailsTableModel::columnIdsForType(int type)
{
    switch (type)
    {
    case 0:   // SwgCuiInventoryContainer::T_inventorySelf
    case 1:   // T_datapadSelf
        return kInventorySelf;
    case 2:   // T_craftIngredients
        return kCraftIngredients;
    case 3:   // T_draftSchematics
        return kDraftSchematics;
    case 4:   // T_waypointsSelf
        return kWaypoints;
    case 5:   // T_poi
        return kPoi;
    default:
        return nullptr;
    }
}

int SwgCuiInventoryContainerDetailsTableModel::columnCountForType(int type)   // the switch
{
    switch (type)
    {
    case 0:
    case 1:
        return 4;
    case 2:
    case 3:
    case 4:
    case 5:
        return 3;
    default:
        return 0;
    }
}

int SwgCuiInventoryContainerDetailsTableModel::findColumnId(int type, int col)
{
    const int *const ids = columnIdsForType(type);
    if (!ids || col < 0 || col >= columnCountForType(type))   // the original indexes the table without a range check in release builds (DEBUG_FATAL "bad col")
        return I_none;
    return ids[col];
}

int SwgCuiInventoryContainerDetailsTableModel::findNameColumn(const int *ids, int count)
{
    for (int i = 0; i < count; ++i)
        if (ids[i] == I_name)
            return i;
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiInventoryContainerDetailsTableModel::SwgCuiInventoryContainerDetailsTableModel()
: UITableModel(), m_type(0), m_containerMediator(nullptr)
{
    installColumnData();
    SetName("SwgCuiInventoryContainerDetailsTableModel");
}

SwgCuiInventoryContainerDetailsTableModel::~SwgCuiInventoryContainerDetailsTableModel()   // clears the container pointer without releasing it
{
    m_containerMediator = nullptr;
}

void SwgCuiInventoryContainerDetailsTableModel::setContainerMediator(SwgCuiInventoryContainer *containerMediator)
{
    if (containerMediator)
        containerMediator->fetch();
    if (m_containerMediator)
        m_containerMediator->release();
    m_containerMediator = containerMediator;
}

bool SwgCuiInventoryContainerDetailsTableModel::GetValueAtText(int visualRow, int col, UIString &value) const
{
    if (!m_containerMediator)
        return false;
    ClientObject *const obj = m_containerMediator->getObjectAtPosition(GetLogicalDataRowIndex(visualRow));
    if (!obj)
        return false;

    switch (findColumnId(m_type, col))
    {
    case I_name:
        value = obj->getLocalizedName();
        return true;

    case I_type:
    {
        const int gameObjectType = obj->getGameObjectType();
        const int superType = static_cast<int>(static_cast<unsigned int>(gameObjectType) & 0xffffff00u);
        if (gameObjectType != superType)
        {
            value = InventoryHost::get().getTypeLocalizedName(superType);
            value.push_back(static_cast<UIChar>(0x2c));                              // ','
            value.push_back(static_cast<UIChar>(0x20));                              // ' '
            value += InventoryHost::get().getObjectTypeLocalizedName(*obj);
        }
        else
            value = InventoryHost::get().getObjectTypeLocalizedName(*obj);
        return true;
    }

    case I_planet:
    {
        const ClientWaypointObject *const waypoint = dynamic_cast<const ClientWaypointObject *>(obj);
        if (waypoint)
            value = StringId("planet_n", waypoint->getPlanetName()).localize();
        return true;                                                                 // true even without a waypoint (value untouched)
    }

    default:
        return false;
    }
}

bool SwgCuiInventoryContainerDetailsTableModel::GetValueAtBool(int visualRow, int col, bool &value) const
{
    if (!m_containerMediator)
        return false;
    if (!m_containerMediator->getObjectAtPosition(GetLogicalDataRowIndex(visualRow)))
        return false;
    if (findColumnId(m_type, col) != I_equipped)
        return false;
    value = true;
    return true;
}

bool SwgCuiInventoryContainerDetailsTableModel::GetValueAtInteger(int visualRow, int col, int &value) const
{
    if (!m_containerMediator)
        return false;
    ClientObject *const obj = m_containerMediator->getObjectAtPosition(GetLogicalDataRowIndex(visualRow));
    if (!obj)
        return false;
    if (findColumnId(m_type, col) != I_volume)
        return false;
    value = std::max(1, obj->getVolume());   // virtual slot 34 (0x88): ClientObject::getVolume
    return true;
}

bool SwgCuiInventoryContainerDetailsTableModel::GetValueAtWidget(int visualRow, int col, UIWidget *&value) const
{
    if (!m_containerMediator)
        return false;
    const int row = GetLogicalDataRowIndex(visualRow);
    if (!m_containerMediator->getObjectAtPosition(row))
        return false;
    if (findColumnId(m_type, col) != I_icon)
        return false;
    CuiIconViewer *const viewer = m_containerMediator->getWidgetAtPosition(row);
    value = viewer ? &viewer->widget() : nullptr;
    return true;
}

bool SwgCuiInventoryContainerDetailsTableModel::GetLocalizedColumnName(int col, UIString &str) const
{
    if (col < 0 || col >= GetColumnCount())
        return false;
    if (!columnIdsForType(m_type))
        return false;
    str = s_data[findColumnId(m_type, col)].name.localize();
    return true;
}

bool SwgCuiInventoryContainerDetailsTableModel::GetLocalizedColumnTooltip(int col, UIString &str) const   // virtual GetLocalizedColumnName
{
    return GetLocalizedColumnName(col, str);
}

UITableTypes::CellType SwgCuiInventoryContainerDetailsTableModel::FindColumnCellType(int col) const
{
    if (col < 0 || col >= FindColumnCount())
        return UITableTypes::CT_none;
    if (!columnIdsForType(m_type))
        return UITableTypes::CT_none;
    return s_data[findColumnId(m_type, col)].cellType;
}

int SwgCuiInventoryContainerDetailsTableModel::FindColumnCount() const
{
    return columnCountForType(m_type);
}

int SwgCuiInventoryContainerDetailsTableModel::FindRowCount() const
{
    if (!m_containerMediator)
        return 0;
    return static_cast<int>(m_containerMediator->getObjects().size());   // refreshes a dirty container first
}

void SwgCuiInventoryContainerDetailsTableModel::setType(int type)
{
    m_type = type;
    fireColumnsChanged();
    fireDataChanged();
}

UIWidget *SwgCuiInventoryContainerDetailsTableModel::GetDragWidgetAt(int visualRow, int)
{
    if (!m_containerMediator)
        return nullptr;
    CuiIconViewer *const viewer = m_containerMediator->getWidgetAtPosition(GetLogicalDataRowIndex(visualRow));
    if (!viewer)
        return nullptr;
    return customDragWidgetOrSelf(viewer->widget());   // slot 54 with the zero point: the viewer itself when it has no custom drag widget
}

void SwgCuiInventoryContainerDetailsTableModel::updateTableColumnSizes(UITable &table) const
{
    UITable::ColumnSizeInfoVector csiv = table.GetColumnSizeInfo();   // the copy of table +0x138
    const int columnCount = FindColumnCount();                        // virtual slot 52
    csiv.resize(static_cast<size_t>(columnCount));                    // new entries are zero {false, 0, 0}

    table.GetTotalColumnAvailableWidth();                             // the result is dropped by the 2005 code

    int numToDivide = columnCount;
    for (int i = 0; i < columnCount; ++i)
    {
        UITable::ColumnSizeInfo &csi = csiv[static_cast<size_t>(i)];
        switch (findColumnId(m_type, i))
        {
        case I_icon:
        case I_volume:
            csi.constant = true;
            csi.width = table.GetCellHeight() * 2;   // *(table + 0x12C) * 2
            --numToDivide;
            break;
        case I_equipped:
            csi.constant = true;
            csi.width = table.GetCellHeight();
            --numToDivide;
            break;
        default:
            break;
        }

        if (numToDivide != 0)
        {
            const float proportion = 1.0f / static_cast<float>(numToDivide);
            for (UITable::ColumnSizeInfoVector::iterator it = csiv.begin(); it != csiv.end(); ++it)
                it->proportion = proportion;
        }
    }

    table.SetColumnSizeInfo(csiv);
}

int SwgCuiInventoryContainerDetailsTableModel::defaultSortColumnForType(int type)
{
    const int *const ids = columnIdsForType(type);
    if (!ids)
        return 0;
    return findNameColumn(ids, columnCountForType(type));
}

int SwgCuiInventoryContainerDetailsTableModel::getDefaultSortColumn() const
{
    return defaultSortColumnForType(m_type);
}
