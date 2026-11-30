// UITableModel.h -- the abstract data model behind a UITable: typed cell access, column descriptions, tooltips, multi-column sorting with a logical /
// visual row mapping, and change notifications.
#ifndef SWG_CLIENT_UIDATA_UITABLEMODEL_H
#define SWG_CLIENT_UIDATA_UITABLEMODEL_H

#include "UIBaseObject.h"
#include "UINotification.h"
#include "UITableTypes.h"

#include <list>
#include <utility>
#include <vector>

class UIImageStyle;
class UIWidget;

class UITableModel : public UIBaseObject, public UINotificationServer
{
public:
    static const char *const TypeName;   // "TableModel"

    struct DataProperties
    {
        static const UILowerString WidgetValue;
    };

    enum SortDirection { SD_up = 0, SD_down = 1, SD_reverse = 2 };
    typedef std::vector<int> SortStateVector;

    UITableModel();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;

    // [29..34] typed reads (the defaults return false ...)
    virtual bool GetValueAtText(int row, int col, UIString &value) const;
    virtual bool GetValueAtImage(int row, int col, UIImageStyle *&value) const;
    virtual bool GetValueAtBool(int row, int col, bool &value) const;
    virtual bool GetValueAtWidget(int row, int col, UIWidget *&value) const;
    virtual bool GetValueAtInteger(int row, int col, int &value) const;
    virtual bool GetValueAtFloat(int row, int col, float &value) const;
    // [35..40] typed writes
    virtual bool SetValueAtText(int row, int col, const UIString &value);
    virtual bool SetValueAtImage(int row, int col, const UIImageStyle *value);
    virtual bool SetValueAtBool(int row, int col, bool value);
    virtual bool SetValueAtWidget(int row, int col, const UIWidget *value);
    virtual bool SetValueAtInteger(int row, int col, int value);
    virtual bool SetValueAtFloat(int row, int col, float value);
    // [41] [42]
    virtual bool GetSortKeyAtString(int row, int col, UITableTypes::CellType type, UIString &value) const;
    virtual bool GetSortKeyAtInteger(int row, int col, UITableTypes::CellType type, int &value) const;
    // [43] [44]
    virtual bool GetLocalizedColumnName(int col, UIString &str) const = 0;
    virtual bool GetLocalizedColumnTooltip(int col, UIString &str) const;
    // [45] [46] [47]
    virtual bool GetTooltipAt(int row, int col, UIString &tooltip) const;
    virtual bool SetTooltipAt(int row, int col, const UIString &tooltip);
    virtual UIWidget *GetDragWidgetAt(int row, int col);
    // [48]
    virtual int GetColumnCellFlags(int col) const;

    int GetRowCount() const;
    int GetColumnCount() const;
    UITableTypes::CellType GetColumnCellType(int col) const;

    void fireDataChanged();
    void fireSortingChanged();
    void fireRowAdded();
    void fireRowRemoved();
    void fireColumnsChanged();

    void restoreSortState();
    void sortOnColumn(int col, SortDirection sd);
    int GetLogicalDataRowIndex(int visualRow) const;
    int GetVisualDataRowIndex(int logicalRow) const;
    int FindInColumnText(const UIString &text, int col);
    bool GetSortCaseSensitive() const { return mSortCaseSensitive; }
    void SetSortCaseSensitive(bool b) { mSortCaseSensitive = b; }
    void clearSortingHistory();
    bool getSortOnColumnState(int &column, SortDirection &direction) const;
    const SortStateVector &getSortStateVector() const { return *mSortStateVector; }
    // the sort history: (column, direction) in the order the sorts were applied
    const std::list<std::pair<int, int> > &getSortHistory() const { return *mSortStateList; }
    bool isRestoringSortState() const { return mRestoringSortState; }
    void setSortStateVector(const SortStateVector &ssv);

protected:
    virtual ~UITableModel();
    bool verifyValueRequest(int row, int col, UITableTypes::CellType type);
    // [49]
    virtual void performSortOnColumn(int col, SortDirection sd);
    // [50..53]
    virtual UITableTypes::CellType FindColumnCellType(int col) const = 0;
    virtual int FindColumnCellFlags(int col) const;
    virtual int FindColumnCount() const = 0;
    virtual int FindRowCount() const = 0;

private:
    UITableModel(const UITableModel &);
    UITableModel &operator=(const UITableModel &);

    void cacheColumnCellTypes();
    void resetSortStateVector();

    typedef std::pair<int, int> ColumnSortState;
    std::vector<int> *mColumnCellTypes;
    std::vector<int> *mColumnCellFlags;
    std::list<ColumnSortState> *mSortStateList;
    bool mRestoringSortState;
    SortStateVector *mSortStateVector;
    bool mSortCaseSensitive;
};

#endif
