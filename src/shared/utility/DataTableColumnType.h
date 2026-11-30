// DataTableColumnType.h -- parsed column type specifier of a DataTable (e.g. "i[0]", "e(a=1,b=2)[a]", "z(path)[x]").
//
#ifndef SWG_SHARED_UTILITY_DATATABLECOLUMNTYPE_H
#define SWG_SHARED_UTILITY_DATATABLECOLUMNTYPE_H

#include <map>
#include <string>

class DataTableCell;

class DataTableColumnType
{
public:
    // values stored at +0x0c / +0x10
    enum DataType
    {
        DT_Int = 0, DT_Float = 1, DT_String = 2, DT_Unknown = 3, DT_Comment = 4,
        // specializations of DT_Int
        DT_HashString = 5, DT_Enum = 6, DT_Bool = 7,
        // specialization of DT_String
        DT_PackedObjVars = 8
    };

    explicit DataTableColumnType(const std::string &desc);
    ~DataTableColumnType();

    DataType getType() const { return static_cast<DataType>(m_type); }
    DataType getBasicType() const { return static_cast<DataType>(m_basicType); }
    const std::string &getTypeSpecString() const { return m_typeSpecString; }
    const std::string &getDefaultValue() const { return m_defaultValue; }
    const DataTableCell *getDefaultCell() const { return m_defaultCell; }         // +0x24
    bool areUniqueCellsRequired() const;
    bool mangleValue(std::string &value) const;
    bool lookupEnum(const std::string &label, int &result) const;
    const std::map<std::string, int> *getEnumMap() const { return m_enumMap; }

private:
    void createDefaultCell();
    DataTableColumnType(const DataTableColumnType &);
    DataTableColumnType &operator=(const DataTableColumnType &);

    std::string m_typeSpecString;                                // +0x00
    int m_type;                                                  // +0x0c
    int m_basicType;                                             // +0x10
    std::string m_defaultValue;                                  // +0x14
    std::map<std::string, int> *m_enumMap;                       // +0x20
    DataTableCell *m_defaultCell;                                // +0x24
};

#endif
