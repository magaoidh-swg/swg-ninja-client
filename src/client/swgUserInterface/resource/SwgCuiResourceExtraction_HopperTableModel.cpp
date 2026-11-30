// SwgCuiResourceExtraction_HopperTableModel.cpp -- SwgCuiResourceExtraction_Hopper::TableModel, see SwgCuiResourceExtraction_Hopper.h.
#include "SwgCuiResourceExtraction_Hopper.h"

#include "CuiStringIdsDialogs.h"
#include "CuiIconViewer.h"
#include "ResourceIconManager.h"
#include "ResourceTypeManager.h"
#include "Texture.h"
#include "UITable.h"
#include "UIString.h"
#include "UIWidget.h"

#include <cmath>

typedef SwgCuiResourceExtraction_Hopper::TableModel HopperTableModel;

namespace
{
    const int c_columnKinds[3] = { 1, 2, 3 };               // icon, name, amount
}

int HopperTableModel::getColumnKind(int mode, int col)
{
    if (mode != 0)
        return 0;
    return (col >= 0 && col < 3) ? c_columnKinds[col] : 0;
}

// the static column descriptions: [1] widget (4), [2] text (1), [3] integer (5)
UITableTypes::CellType HopperTableModel::getCellTypeOfKind(int kind)
{
    switch (kind)
    {
    case K_icon: return UITableTypes::CT_widget;
    case K_name: return UITableTypes::CT_text;
    case K_amount: return UITableTypes::CT_integer;
    default: return UITableTypes::CT_none;
    }
}

HopperTableModel::TableModel(SwgCuiResourceExtraction_Hopper &hopper)
: UITableModel(),
  m_mode(0),
  m_hopper(&hopper)
{
}

HopperTableModel::~TableModel()
{
}

UIBaseObject *HopperTableModel::Clone() const
{
    return nullptr;
}

bool HopperTableModel::GetValueAtText(int row, int col, UIString &value) const
{
    const int logicalRow = GetLogicalDataRowIndex(row);
    const NetworkId id = m_hopper->getResourceAtPosition(logicalRow);
    if (id == NetworkId::cms_invalid || getColumnKind(m_mode, col) != K_name)
        return false;

    UIString label;
    ResourceTypeManager::createTypeDisplayLabel(id, label);
    value = label;
    return true;
}

bool HopperTableModel::GetValueAtBool(int, int, bool &) const
{
    return true;
}

bool HopperTableModel::GetValueAtInteger(int row, int col, int &value) const
{
    const int logicalRow = GetLogicalDataRowIndex(row);
    const NetworkId id = m_hopper->getResourceAtPosition(logicalRow);
    if (getColumnKind(m_mode, col) != K_amount)
        return false;

    const float amount = m_hopper->getHopperSizeForResource(id);
    value = static_cast<int>(std::floor(static_cast<double>(amount)));                   // __ftol
    return true;
}

bool HopperTableModel::GetValueAtWidget(int row, int col, UIWidget *&value) const
{
    const int logicalRow = GetLogicalDataRowIndex(row);
    if (getColumnKind(m_mode, col) != K_icon)
        return false;

    UIWidget *const icon = m_hopper->getResourceIconAtPosition(logicalRow);
    value = icon;
    return icon != nullptr;
}

bool HopperTableModel::GetSortKeyAtInteger(int row, int col, UITableTypes::CellType type, int &value) const
{
    const int logicalRow = GetLogicalDataRowIndex(row);
    if (type != UITableTypes::CT_widget)
        return UITableModel::GetSortKeyAtInteger(row, col, type, value);

    const NetworkId id = m_hopper->getResourceAtPosition(logicalRow);
    UIWidget *const icon = m_hopper->getResourceIconAtPosition(logicalRow);
    CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(icon);
    if (!viewer || !viewer->getLastObject())                                             // the render list's first entry; the icon shows its object
        return false;

    const Texture *const texture = static_cast<const Texture *>(ResourceIconManager::fetchTextureForType(id));
    if (!texture)
        return false;                                                                    // the original reads the texture without a test
    value = static_cast<int>(texture->getCrcString().getCrc());                          // *(Texture + 8)
    texture->release();
    return true;
}

bool HopperTableModel::GetLocalizedColumnName(int col, UIString &str) const
{
    if (col < 0 || col >= GetColumnCount() || m_mode != 0)
        return false;

    switch (getColumnKind(m_mode, col))
    {
    case K_icon: str = CuiStringIdsDialogs::res_hopper_icon().localize(); break;
    case K_name: str = CuiStringIdsDialogs::res_hopper_name().localize(); break;
    case K_amount: str = CuiStringIdsDialogs::res_hopper_amount().localize(); break;
    default: str = UIString(); break;                                                    // the "NONE" description (kind 0) localizes to an empty string
    }
    return true;
}

bool HopperTableModel::GetLocalizedColumnTooltip(int col, UIString &str) const
{
    return GetLocalizedColumnName(col, str);                                             // vtable +0xac
}

UIWidget *HopperTableModel::GetDragWidgetAt(int, int)
{
    return nullptr;
}

UITableTypes::CellType HopperTableModel::FindColumnCellType(int col) const
{
    if (col >= 0 && col < FindColumnCount() && m_mode == 0)
        return getCellTypeOfKind(getColumnKind(m_mode, col));
    return UITableTypes::CT_none;
}

int HopperTableModel::FindColumnCount() const
{
    return m_mode != 0 ? 0 : 3;
}

int HopperTableModel::FindRowCount() const
{
    return m_hopper->getNumResources();
}

void HopperTableModel::setMode(int mode)
{
    m_mode = mode;
    fireColumnsChanged();
    fireDataChanged();
}

void HopperTableModel::updateTableColumnSizes(UITable &table)
{
    UITable::ColumnSizeInfoVector csiv = table.GetColumnSizeInfo();                      // the copy loop
    const int columnCount = FindColumnCount();                                           // vtable +0xd0
    csiv.resize(static_cast<size_t>(columnCount));

    int numToDivide = columnCount;
    for (int i = 0; i < columnCount; ++i)
    {
        const int kind = getColumnKind(0, i);
        if (kind == K_icon || kind == K_amount)
        {
            --numToDivide;
            UITable::ColumnSizeInfo &csi = csiv[static_cast<size_t>(i)];
            csi.constant = true;
            csi.width = 0x50;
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
