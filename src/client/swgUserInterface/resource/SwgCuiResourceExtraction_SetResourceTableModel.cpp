// SwgCuiResourceExtraction_SetResourceTableModel.cpp -- SwgCuiResourceExtraction_SetResource::TableModel, see SwgCuiResourceExtraction_SetResource.h.
#include "SwgCuiResourceExtraction_SetResource.h"

#include "CuiStringIdsDialogs.h"
#include "CuiIconViewer.h"
#include "ResourceIconManager.h"
#include "ResourceTypeManager.h"
#include "Texture.h"
#include "UITable.h"
#include "UIString.h"
#include "UIWidget.h"

typedef SwgCuiResourceExtraction_SetResource::TableModel SetResourceTableModel;

namespace
{
    const int c_columnKinds[3] = { 1, 2, 3 };               // icon, name, efficiency
}

int SetResourceTableModel::getColumnKind(int mode, int col)
{
    if (mode != 0)
        return 0;
    return (col >= 0 && col < 3) ? c_columnKinds[col] : 0;
}

// the static column descriptions: [1] widget (4), [2] text (1), [3] integer (5)
UITableTypes::CellType SetResourceTableModel::getCellTypeOfKind(int kind)
{
    switch (kind)
    {
    case K_icon: return UITableTypes::CT_widget;
    case K_name: return UITableTypes::CT_text;
    case K_efficiency: return UITableTypes::CT_integer;
    default: return UITableTypes::CT_none;
    }
}

SetResourceTableModel::TableModel(SwgCuiResourceExtraction_SetResource &page)
: UITableModel(),
  m_mode(0),
  m_page(&page)
{
}

SetResourceTableModel::~TableModel()
{
}

UIBaseObject *SetResourceTableModel::Clone() const
{
    return nullptr;
}

bool SetResourceTableModel::GetValueAtText(int row, int col, UIString &value) const
{
    const int logicalRow = GetLogicalDataRowIndex(row);
    const NetworkId id = m_page->getResourceAtPosition(logicalRow);
    switch (getColumnKind(m_mode, col))
    {
    case K_icon:
    case K_efficiency:
        return true;
    case K_name:
    {
        UIString label;
        ResourceTypeManager::createTypeDisplayLabel(id, label);
        value = label;
        return true;
    }
    default:
        return false;
    }
}

bool SetResourceTableModel::GetValueAtBool(int, int, bool &) const
{
    return true;
}

bool SetResourceTableModel::GetValueAtInteger(int row, int col, int &value) const
{
    const int logicalRow = GetLogicalDataRowIndex(row);
    const int kind = getColumnKind(m_mode, col);
    if (kind <= 0)
        return false;
    if (kind > 2)
    {
        if (kind != K_efficiency)
            return false;
        value = m_page->getEfficiencyAtPosition(logicalRow);
    }
    return true;
}

bool SetResourceTableModel::GetValueAtWidget(int row, int col, UIWidget *&value) const
{
    const int logicalRow = GetLogicalDataRowIndex(row);
    const int kind = getColumnKind(m_mode, col);
    if (kind == K_icon)
        value = m_page->getIconAtPosition(logicalRow);
    else if (kind < 2 || kind > 3)
        return false;
    return true;
}

bool SetResourceTableModel::GetSortKeyAtInteger(int row, int col, UITableTypes::CellType type, int &value) const
{
    const int logicalRow = GetLogicalDataRowIndex(row);
    if (type != UITableTypes::CT_widget)
        return UITableModel::GetSortKeyAtInteger(row, col, type, value);

    const NetworkId id = m_page->getResourceAtPosition(logicalRow);
    UIWidget *const icon = m_page->getIconAtPosition(logicalRow);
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

bool SetResourceTableModel::GetLocalizedColumnName(int col, UIString &str) const
{
    if (col < 0 || col >= GetColumnCount() || m_mode != 0)
        return false;

    switch (getColumnKind(m_mode, col))
    {
    case K_icon: str = CuiStringIdsDialogs::res_hopper_icon().localize(); break;
    case K_name: str = CuiStringIdsDialogs::res_hopper_name().localize(); break;
    case K_efficiency: str = CuiStringIdsDialogs::res_hopper_efficiency().localize(); break;
    default: str = UIString(); break;
    }
    return true;
}

bool SetResourceTableModel::GetLocalizedColumnTooltip(int col, UIString &str) const
{
    return GetLocalizedColumnName(col, str);                                             // vtable +0xac
}

UIWidget *SetResourceTableModel::GetDragWidgetAt(int, int)
{
    return nullptr;
}

UITableTypes::CellType SetResourceTableModel::FindColumnCellType(int col) const
{
    if (col >= 0 && col < FindColumnCount() && m_mode == 0)
        return getCellTypeOfKind(getColumnKind(m_mode, col));
    return UITableTypes::CT_none;
}

int SetResourceTableModel::FindColumnCount() const
{
    return m_mode != 0 ? 0 : 3;
}

int SetResourceTableModel::FindRowCount() const
{
    return m_page->getNumResources();
}

void SetResourceTableModel::setMode(int mode)
{
    m_mode = mode;
    fireColumnsChanged();
    fireDataChanged();
}

void SetResourceTableModel::updateTableColumnSizes(UITable &table)
{
    UITable::ColumnSizeInfoVector csiv = table.GetColumnSizeInfo();
    const int columnCount = FindColumnCount();
    csiv.resize(static_cast<size_t>(columnCount));

    int numToDivide = columnCount;
    for (int i = 0; i < columnCount; ++i)
    {
        const int kind = getColumnKind(0, i);
        if (kind == K_icon || kind == K_efficiency)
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
