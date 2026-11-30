// DataTable.cpp -- see DataTable.h for the layout.
#include "DataTable.h"
#include "DataTableCell.h"
#include "UtilityDiag.h"
#include "Tag.h"
#include <cstdlib>
#include <cstring>

namespace
{
    const Tag TAG_DTII = TAG_STR("DTII");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_COLS = TAG_STR("COLS");
    const Tag TAG_TYPE = TAG_STR("TYPE");
    const Tag TAG_ROWS = TAG_STR("ROWS");

    // The original (release build) ignores the result of enterForm/enterChunk(tag, validate=1); a mismatch would
    // leave the Iff in an undefined position.  The reconstruction treats it as Fatal.
    void requireForm(Iff &iff, Tag t, const char *what)
    {
        if (!iff.enterForm(t))
            UtilityDiag::fatal("DataTable: expected FORM %s", what);
    }
    void requireChunk(Iff &iff, Tag t, const char *what)
    {
        if (!iff.enterChunk(t))
            UtilityDiag::fatal("DataTable: expected chunk %s", what);
    }
}

// per-column lazily created search index: value -> row (multimap keeps insertion order
// lookups return the first = lowest row, exactly the original find()).
struct DataTable::ColumnIndex
{
    std::multimap<int, int> ints;
    std::multimap<float, int> floats;
    std::multimap<std::string, int> strings;
};

DataTable::DataTable()
: m_columns(), m_index(), m_cells(), m_types(), m_columnIndexMap(new std::unordered_map<std::string, int>(17))
{
}

DataTable::~DataTable()
{
    // search indexes
    for (size_t c = 0; c < m_index.size(); ++c)
    {
        if (!m_index[c]) continue;
        const int basic = c < m_types.size() ? m_types[c]->getBasicType() : DataTableColumnType::DT_Unknown;
        if (basic != DataTableColumnType::DT_Int && basic != DataTableColumnType::DT_Float && basic != DataTableColumnType::DT_String)
            UtilityDiag::warning("Bad column Index %d. Unsupported datatype.  This may leak memory.", static_cast<int>(c));
        delete m_index[c];
    }
    // cells: a cell that is the column's default cell is shared by every row and owned by the column type
    for (size_t r = 0; r < m_cells.size(); ++r)
    {
        std::vector<DataTableCell *> *row = m_cells[r];
        for (size_t c = 0; c < row->size(); ++c)
        {
            DataTableCell *cell = (*row)[c];
            if (cell != m_types[c]->getDefaultCell() && cell != nullptr)
                delete cell;
        }
        delete row;
    }
    for (size_t t = 0; t < m_types.size(); ++t)
        delete m_types[t];
    delete m_columnIndexMap;
}

DataTableCell *DataTable::readCell(Iff &iff, int column)
{
    const DataTableColumnType *type = m_types[static_cast<size_t>(column)];
    const DataTableCell *def = type->getDefaultCell();
    switch (type->getBasicType())
    {
    case DataTableColumnType::DT_Int:
        {
            const int v = iff.read_int32();
            if (v == static_cast<const DataTableCellInt *>(def)->getValue())
                return const_cast<DataTableCell *>(def);
            return new DataTableCellInt(v);
        }
    case DataTableColumnType::DT_Float:
        {
            const float v = iff.read_float();
            if (v == static_cast<const DataTableCellFloat *>(def)->getValue())
                return const_cast<DataTableCell *>(def);
            return new DataTableCellFloat(v);
        }
    case DataTableColumnType::DT_String:
        {
            const std::string v = iff.read_string();
            if (v == static_cast<const DataTableCellString *>(def)->getValue())
                return const_cast<DataTableCell *>(def);
            return new DataTableCellString(v);
        }
    default:
        // comment / unknown columns: the stream carries no data for them and the cell is null (original returns 0)
        return nullptr;
    }
}

void DataTable::load(Iff &iff)
{
    requireForm(iff, TAG_DTII, "DTII");
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else
        UtilityDiag::fatal("unknown DataTable file format [%s]", tagToString(version).c_str());
    iff.exitForm();

    // one (null) search-index slot per column
    for (size_t c = 0; c < m_columns.size(); ++c)
        m_index.push_back(nullptr);
    rebuildColumnMap();
}

void DataTable::load_0000(Iff &iff)
{
    requireForm(iff, TAG_0000, "0000");

    requireChunk(iff, TAG_COLS, "COLS");
    const int numColumns = iff.read_int32();
    for (int i = 0; i < numColumns; ++i)
        m_columns.push_back(iff.read_string());
    iff.exitChunk();

    requireChunk(iff, TAG_TYPE, "TYPE");
    for (int i = 0; i < numColumns; ++i)
    {
        const int t = iff.read_int32();
        const char *spec = nullptr;
        if (t == 0) spec = "i";
        else if (t == 1) spec = "f";
        else if (t == 2) spec = "s";
        else UtilityDiag::fatal("unknown column type loaded from version 0000");
        m_types.push_back(new DataTableColumnType(spec));
    }
    iff.exitChunk();

    requireChunk(iff, TAG_ROWS, "ROWS");
    const int numRows = iff.read_int32();
    for (int r = 0; r < numRows; ++r)
    {
        std::vector<DataTableCell *> *row = new std::vector<DataTableCell *>();
        for (int c = 0; c < numColumns; ++c)
            row->push_back(readCell(iff, c));
        m_cells.push_back(row);
    }
    iff.exitChunk();
    iff.exitForm();
}

void DataTable::load_0001(Iff &iff)
{
    requireForm(iff, TAG_0001, "0001");

    requireChunk(iff, TAG_COLS, "COLS");
    const int numColumns = iff.read_int32();
    for (int i = 0; i < numColumns; ++i)
        m_columns.push_back(iff.read_string());
    iff.exitChunk();

    requireChunk(iff, TAG_TYPE, "TYPE");
    for (int i = 0; i < numColumns; ++i)
        m_types.push_back(new DataTableColumnType(iff.read_string()));
    iff.exitChunk();

    requireChunk(iff, TAG_ROWS, "ROWS");
    const int numRows = iff.read_int32();
    for (int r = 0; r < numRows; ++r)
    {
        std::vector<DataTableCell *> *row = new std::vector<DataTableCell *>();
        for (int c = 0; c < numColumns; ++c)
            row->push_back(readCell(iff, c));
        m_cells.push_back(row);
    }
    iff.exitChunk();
    iff.exitForm();
}

// later duplicate column names overwrite earlier ones (operator assignment loop)
void DataTable::rebuildColumnMap()
{
    for (size_t i = 0; i < m_columns.size(); ++i)
        (*m_columnIndexMap)[m_columns[i]] = static_cast<int>(i);
}

bool DataTable::doesColumnExist(const std::string &column) const
{
    return m_columnIndexMap->find(column) != m_columnIndexMap->end();
}

int DataTable::findColumnNumber(const std::string &column) const
{
    std::unordered_map<std::string, int>::const_iterator i = m_columnIndexMap->find(column);
    return i == m_columnIndexMap->end() ? -1 : i->second;
}

const std::string &DataTable::getColumnName(int column) const
{
    if (column < 0 || column >= getNumColumns())
        UtilityDiag::fatal("DataTable::getColumnName: bad column index %d (columns=%d)", column, getNumColumns());
    return m_columns[static_cast<size_t>(column)];
}

const DataTableColumnType &DataTable::getDataTypeForColumn(int column) const
{
    if (column < 0 || column >= getNumColumns())
        UtilityDiag::fatal("DataTable::getDataTypeForColumn: bad column index %d (columns=%d)", column, getNumColumns());
    return *m_types[static_cast<size_t>(column)];
}

const DataTableColumnType &DataTable::getDataTypeForColumn(const std::string &column) const
{
    return getDataTypeForColumn(findColumnNumber(column));
}

void DataTable::checkCell(int column, int row, const char *what) const
{
    if (column < 0 || column >= getNumColumns())
        UtilityDiag::fatal("DataTable::%s: bad column index %d (columns=%d)", what, column, getNumColumns());
    if (row < 0 || row >= getNumRows())
        UtilityDiag::fatal("DataTable::%s: bad row index %d (rows=%d)", what, row, getNumRows());
}

const DataTableCell *DataTable::getCell(int column, int row) const
{
    checkCell(column, row, "getCell");
    return (*m_cells[static_cast<size_t>(row)])[static_cast<size_t>(column)];
}

int DataTable::getIntValue(int column, int row) const
{
    const DataTableCell *c = getCell(column, row);
    if (!c || c->kind() != DataTableCell::K_Int)
        UtilityDiag::fatal("DataTable::getIntValue: column %d row %d is not an int cell", column, row);
    return static_cast<const DataTableCellInt *>(c)->getValue();
}

int DataTable::getIntValue(const std::string &column, int row) const
{
    const int c = findColumnNumber(column);
    if (c < 0) UtilityDiag::fatal("DataTable::getIntValue: no column named [%s]", column.c_str());
    return getIntValue(c, row);
}

float DataTable::getFloatValue(int column, int row) const
{
    const DataTableCell *c = getCell(column, row);
    if (!c || c->kind() != DataTableCell::K_Float)
        UtilityDiag::fatal("DataTable::getFloatValue: column %d row %d is not a float cell", column, row);
    return static_cast<const DataTableCellFloat *>(c)->getValue();
}

float DataTable::getFloatValue(const std::string &column, int row) const
{
    const int c = findColumnNumber(column);
    if (c < 0) UtilityDiag::fatal("DataTable::getFloatValue: no column named [%s]", column.c_str());
    return getFloatValue(c, row);
}

const std::string &DataTable::getStringValue(int column, int row) const
{
    const DataTableCell *c = getCell(column, row);
    if (!c || c->kind() != DataTableCell::K_String)
        UtilityDiag::fatal("DataTable::getStringValue: column %d row %d is not a string cell", column, row);
    return static_cast<const DataTableCellString *>(c)->getValue();
}

const std::string &DataTable::getStringValue(const std::string &column, int row) const
{
    const int c = findColumnNumber(column);
    if (c < 0) UtilityDiag::fatal("DataTable::getStringValue: no column named [%s]", column.c_str());
    return getStringValue(c, row);
}

// mangleValue("") then atoi
int DataTable::getIntDefaultForColumn(int column) const
{
    std::string v;
    getDataTypeForColumn(column).mangleValue(v);
    return std::atoi(v.c_str());
}
int DataTable::getIntDefaultForColumn(const std::string &column) const { return getIntDefaultForColumn(findColumnNumber(column)); }

// mangleValue("") then atof
float DataTable::getFloatDefaultForColumn(int column) const
{
    std::string v;
    getDataTypeForColumn(column).mangleValue(v);
    return static_cast<float>(std::atof(v.c_str()));
}
float DataTable::getFloatDefaultForColumn(const std::string &column) const { return getFloatDefaultForColumn(findColumnNumber(column)); }

// mangleValue("") returned as a string
std::string DataTable::getStringDefaultForColumn(int column) const
{
    std::string v;
    getDataTypeForColumn(column).mangleValue(v);
    return v;
}
std::string DataTable::getStringDefaultForColumn(const std::string &column) const { return getStringDefaultForColumn(findColumnNumber(column)); }

void DataTable::getIntColumn(int column, std::vector<int> &out) const
{
    out.clear();
    for (int r = 0; r < getNumRows(); ++r) out.push_back(getIntValue(column, r));
}
void DataTable::getIntColumn(const std::string &column, std::vector<int> &out) const { getIntColumn(findColumnNumber(column), out); }
void DataTable::getIntColumn(int column, std::vector<uint32_t> &out) const
{
    out.clear();
    for (int r = 0; r < getNumRows(); ++r) out.push_back(static_cast<uint32_t>(getIntValue(column, r)));
}
void DataTable::getIntColumn(const std::string &column, std::vector<uint32_t> &out) const { getIntColumn(findColumnNumber(column), out); }
void DataTable::getFloatColumn(int column, std::vector<float> &out) const
{
    out.clear();
    for (int r = 0; r < getNumRows(); ++r) out.push_back(getFloatValue(column, r));
}
void DataTable::getFloatColumn(const std::string &column, std::vector<float> &out) const { getFloatColumn(findColumnNumber(column), out); }
void DataTable::getStringColumn(int column, std::vector<std::string> &out) const
{
    out.clear();
    for (int r = 0; r < getNumRows(); ++r) out.push_back(getStringValue(column, r));
}
void DataTable::getStringColumn(const std::string &column, std::vector<std::string> &out) const { getStringColumn(findColumnNumber(column), out); }

int DataTable::searchColumnString(int column, const std::string &value) const
{
    getDataTypeForColumn(column);
    ColumnIndex *&idx = m_index[static_cast<size_t>(column)];
    if (!idx)
    {
        idx = new ColumnIndex;
        for (int r = 0; r < getNumRows(); ++r)
            idx->strings.insert(std::make_pair(getStringValue(column, r), r));
    }
    std::multimap<std::string, int>::const_iterator i = idx->strings.find(value);
    return i == idx->strings.end() ? -1 : i->second;
}

int DataTable::searchColumnFloat(int column, float value) const
{
    getDataTypeForColumn(column);
    ColumnIndex *&idx = m_index[static_cast<size_t>(column)];
    if (!idx)
    {
        idx = new ColumnIndex;
        for (int r = 0; r < getNumRows(); ++r)
            idx->floats.insert(std::make_pair(getFloatValue(column, r), r));
    }
    std::multimap<float, int>::const_iterator i = idx->floats.find(value);
    return i == idx->floats.end() ? -1 : i->second;
}

int DataTable::searchColumnInt(int column, int value) const
{
    getDataTypeForColumn(column);
    ColumnIndex *&idx = m_index[static_cast<size_t>(column)];
    if (!idx)
    {
        idx = new ColumnIndex;
        for (int r = 0; r < getNumRows(); ++r)
            idx->ints.insert(std::make_pair(getIntValue(column, r), r));
    }
    std::multimap<int, int>::const_iterator i = idx->ints.find(value);
    return i == idx->ints.end() ? -1 : i->second;
}
