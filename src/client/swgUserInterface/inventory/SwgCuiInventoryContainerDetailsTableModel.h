// SwgCuiInventoryContainerDetailsTableModel.h -- the table model behind the details (list) view of an inventory container: one row per object of the container,
// the columns depend on the container type (icon, name, type, volume for inventories and datapads; icon, name, planet for waypoints and points of interest; icon,
// name, type for crafting ingredients and draft schematics).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORYCONTAINERDETAILSTABLEMODEL_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORYCONTAINERDETAILSTABLEMODEL_H

#include "UITableModel.h"

class SwgCuiInventoryContainer;
class UITable;

class SwgCuiInventoryContainerDetailsTableModel : public UITableModel
{
public:
    // the column ids of the ColumnInfo namespace (the values 0 .. 6 are the ones the original switches on)
    enum ColumnId
    {
        I_none,
        I_icon,
        I_name,
        I_type,
        I_volume,
        I_equipped,
        I_planet,
        I_count
    };

    SwgCuiInventoryContainerDetailsTableModel();

    void setContainerMediator(SwgCuiInventoryContainer *containerMediator);
    SwgCuiInventoryContainer *getContainerMediator() const { return m_containerMediator; }

    virtual bool GetValueAtText(int visualRow, int col, UIString &value) const;
    virtual bool GetValueAtBool(int visualRow, int col, bool &value) const;
    virtual bool GetValueAtInteger(int visualRow, int col, int &value) const;
    virtual bool GetValueAtWidget(int visualRow, int col, UIWidget *&value) const;

    virtual UIBaseObject *Clone() const { return nullptr; }

    virtual bool GetLocalizedColumnName(int col, UIString &str) const;
    virtual bool GetLocalizedColumnTooltip(int col, UIString &str) const;
    virtual UIWidget *GetDragWidgetAt(int visualRow, int col);

    void setType(int type);
    int getType() const { return m_type; }
    void updateTableColumnSizes(UITable &table) const;
    int getDefaultSortColumn() const;

    // the column id of column `col` for a container type (0 for an unknown type)
    static int findColumnId(int type, int col);
    // the index of the first I_name entry of `ids` (0 when there is none)
    static int findNameColumn(const int *ids, int count);
    // the column count of a container type (the switch)
    static int columnCountForType(int type);
    // the column id table of a container type; null for an unknown type
    static const int *columnIdsForType(int type);
    // the body of for a container type (the index of the first name column of its table; 0 for an unknown type)
    static int defaultSortColumnForType(int type);

protected:
    virtual ~SwgCuiInventoryContainerDetailsTableModel();

    virtual UITableTypes::CellType FindColumnCellType(int col) const;
    virtual int FindColumnCount() const;
    virtual int FindRowCount() const;

private:
    SwgCuiInventoryContainerDetailsTableModel(const SwgCuiInventoryContainerDetailsTableModel &);
    SwgCuiInventoryContainerDetailsTableModel &operator=(const SwgCuiInventoryContainerDetailsTableModel &);

    int m_type;                                                                     // +48
    SwgCuiInventoryContainer *m_containerMediator;                                  // +4C
};

#endif
