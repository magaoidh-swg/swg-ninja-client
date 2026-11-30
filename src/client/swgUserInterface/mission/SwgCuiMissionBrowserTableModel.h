// SwgCuiMissionBrowserTableModel.h -- SwgCuiMissionBrowser::TableModel: the data model behind the mission table of the browser.  One watcher list per mission type, the
// current type decides the columns (creator, title, payment and, except for bounty missions, the start location) and the rows.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_SWGCUIMISSIONBROWSERTABLEMODEL_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_SWGCUIMISSIONBROWSERTABLEMODEL_H

#include "ClientMissionObject.h"
#include "NetworkId.h"
#include "SwgCuiMissionBrowser.h"
#include "UITable.h"
#include "UITableModel.h"
#include "Watcher.h"

#include <vector>

class SwgCuiMissionBrowser::TableModel : public UITableModel
{
public:
    enum Type
    {
        T_Destroy,
        T_Deliver,
        T_Bounty,
        T_Dancer,
        T_Musician,
        T_Crafting,
        T_Survey,
        T_Hunting,
        T_Assassin,
        T_Recon,
        T_Count
    };

    typedef ClientMissionObject DataElement;
    typedef std::vector<ConstWatcher<DataElement> > DataVector;

    TableModel();

    virtual bool GetValueAtText(int row, int col, UIString &value) const;
    virtual bool GetValueAtBool(int row, int col, bool &value) const;
    virtual bool GetValueAtInteger(int row, int col, int &value) const;
    virtual UIBaseObject *Clone() const { return nullptr; }
    virtual bool GetLocalizedColumnName(int col, UIString &str) const;

    void setType(Type type);
    void setData(Type type, const DataVector &dv);
    Type getType() const { return m_type; }
    void updateTableColumnSizes(UITable &table) const;
    void getMissionDataId(int row, NetworkId &id) const;
    const DataElement *findDataElement(int visualRow) const;
    void clearAll();
    const DataVector &getData(Type type) const { return m_data[type]; }

    // the column id (0 creator, 1 title, 2 payment, 3 start; 4 for a column the type does not have) of column `col` in the table of `type`
    static int findColumnId(int type, int col);

protected:
    virtual UITableTypes::CellType FindColumnCellType(int col) const;
    virtual int FindColumnCount() const;
    virtual int FindRowCount() const;
    virtual ~TableModel();

private:
    TableModel(const TableModel &);
    TableModel &operator=(const TableModel &);

    Type m_type;                                                                       // +0x48
    DataVector *m_data;                                                                // +0x4c
};

#endif
