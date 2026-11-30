// DataTable.h -- IFF "DTII" data table (rows x typed columns), read-only at runtime.
//
//
// Reconstruction notes / deliberate divergences (the original performs NO range checks and reads a cell's +4 member
// blindly, i.e. undefined behavior on bad input):
//   * out-of-range column/row and type-mismatched or null cells call UtilityDiag::fatal (testable) instead of UB.
//   * a Fatal() in load() leaves the object partially filled; discard it (the original terminates).
#ifndef SWG_SHARED_UTILITY_DATATABLE_H
#define SWG_SHARED_UTILITY_DATATABLE_H

#include "DataTableColumnType.h"
#include "Iff.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class DataTableCell;

class DataTable
{
public:
    DataTable();
    virtual ~DataTable();

    void load(Iff &iff);

    int getNumRows() const { return static_cast<int>(m_cells.size()); }
    int getNumColumns() const { return static_cast<int>(m_columns.size()); }

    bool doesColumnExist(const std::string &column) const;
    int findColumnNumber(const std::string &column) const;
    const std::string &getColumnName(int column) const;
    const DataTableColumnType &getDataTypeForColumn(int column) const;
    const DataTableColumnType &getDataTypeForColumn(const std::string &column) const;

    int getIntValue(int column, int row) const;
    int getIntValue(const std::string &column, int row) const;
    float getFloatValue(int column, int row) const;
    float getFloatValue(const std::string &column, int row) const;
    const std::string &getStringValue(int column, int row) const;
    const std::string &getStringValue(const std::string &column, int row) const;

    int getIntDefaultForColumn(int column) const;
    int getIntDefaultForColumn(const std::string &column) const;
    float getFloatDefaultForColumn(int column) const;
    float getFloatDefaultForColumn(const std::string &column) const;
    std::string getStringDefaultForColumn(int column) const;
    std::string getStringDefaultForColumn(const std::string &column) const;

    void getIntColumn(int column, std::vector<int> &out) const;
    void getIntColumn(const std::string &column, std::vector<int> &out) const;
    void getIntColumn(int column, std::vector<uint32_t> &out) const;                // same body, 2nd overload
    void getIntColumn(const std::string &column, std::vector<uint32_t> &out) const;
    void getFloatColumn(int column, std::vector<float> &out) const;
    void getFloatColumn(const std::string &column, std::vector<float> &out) const;
    void getStringColumn(int column, std::vector<std::string> &out) const;
    void getStringColumn(const std::string &column, std::vector<std::string> &out) const;

    // first row whose cell equals the value, -1 when none (lazy per-column index)
    int searchColumnString(int column, const std::string &value) const;
    int searchColumnFloat(int column, float value) const;
    int searchColumnInt(int column, int value) const;

    // test support: the cell object (shared default cells are returned as is), nullptr for comment/unknown columns
    const DataTableCell *getCell(int column, int row) const;

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    DataTableCell *readCell(Iff &iff, int column);
    void rebuildColumnMap();
    void checkCell(int column, int row, const char *what) const;

    struct ColumnIndex;                                        // multimap value->row, one kind per basic type

    std::vector<std::string> m_columns;                        // +0x04
    mutable std::vector<ColumnIndex *> m_index;                // +0x10 (per-column lazily created search index)
    std::vector<std::vector<DataTableCell *> *> m_cells;       // +0x1c
    std::vector<DataTableColumnType *> m_types;                // +0x28
    std::unordered_map<std::string, int> *m_columnIndexMap;    // +0x34

    DataTable(const DataTable &);
    DataTable &operator=(const DataTable &);
};

#endif
