// DataTableColumnType.cpp -- see DataTableColumnType.h.
#include "DataTableColumnType.h"
#include "CrcString.h"   // sharedFoundation
#include "DataTable.h"
#include "DataTableCell.h"
#include "DataTableManager.h"
#include "UtilityDiag.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace
{
    // text between the first `left` and the last `right`; "" when either is missing.  The original computes
    // substr(l + 1, r - l - 1) with an unsigned count: when the last `right` lies before the first `left` the count wraps
    // and everything after `left` is returned (size_t arithmetic reproduces that exactly).
    std::string getDelimStr(const std::string &str, char left, char right)
    {
        std::string::size_type l = str.find(left);
        std::string::size_type r = str.rfind(right);
        if (l == std::string::npos || r == std::string::npos)
            return std::string();
        return str.substr(l + 1, r - l - 1);
    }

    // trims " \n\r\t" from both ends (used for 'z' keys).  When there is no non-whitespace character the
    // original skips the substr and returns the input unchanged (an all-blank key stays blank, it is not emptied).
    std::string trimWhitespace(const std::string &s)
    {
        const char *ws = " \n\r\t";
        std::string::size_type b = s.find_first_not_of(ws);
        if (b == std::string::npos) return s;
        std::string::size_type e = s.find_last_not_of(ws);
        return s.substr(b, e - b + 1);
    }

    // consumePackedObjVarIntField: digits up to and including '|'
    bool consumePackedObjVarIntField(const char *&s)
    {
        while (*s)
        {
            char c = *s;
            ++s;
            if (c == '|') return true;
            if (!std::isdigit(static_cast<unsigned char>(c))) break;
        }
        return false;
    }

    // consumePackedObjVarStringField: anything up to and including '|'
    bool consumePackedObjVarStringField(const char *&s)
    {
        while (*s)
        {
            char c = *s++;
            if (c == '|') return true;
        }
        return false;
    }
}

DataTableColumnType::DataTableColumnType(const std::string &desc)
: m_typeSpecString(desc), m_type(DT_Unknown), m_basicType(DT_Unknown), m_defaultValue(), m_enumMap(nullptr), m_defaultCell(nullptr)
{
    // desc grammar (writer side): {ifshbcp}[default]  |  e(label=n,...)[default]  |  z(table path)[default]
    const int type = desc.empty() ? 0 : std::tolower(static_cast<unsigned char>(desc[0]));
    m_defaultValue = getDelimStr(desc, '[', ']');

    if (type == 'i')
    {
        m_type = m_basicType = DT_Int;
        if (m_defaultValue.empty()) m_defaultValue = "0";
    }
    else if (type == 'f')
    {
        m_type = m_basicType = DT_Float;
        if (m_defaultValue.empty()) m_defaultValue = "0";
    }
    else if (type == 's')
    {
        m_type = m_basicType = DT_String;
    }
    else if (type == 'c')
    {
        m_type = m_basicType = DT_Comment;
    }
    else if (type == 'h')
    {
        m_type = DT_HashString;
        m_basicType = DT_Int;
    }
    else if (type == 'p')
    {
        m_type = DT_PackedObjVars;
        m_basicType = DT_String;
    }
    else if (type == 'b')
    {
        m_type = DT_Bool;
        m_basicType = DT_Int;
        if (m_defaultValue != "1") m_defaultValue = "0";
    }
    else if (type == 'e')
    {
        m_enumMap = new std::map<std::string, int>;
        m_type = DT_Enum;
        m_basicType = DT_Int;
        // "foo=0,bar=1,life=42," : label before '=', value (atoi) between '=' and ','
        std::string list = getDelimStr(desc, '(', ')');
        list += ",";
        while (!list.empty())
        {
            std::string::size_type eq = list.find('=');
            if (eq == std::string::npos) break;
            std::string::size_type comma = list.find(',');
            std::string label = list.substr(0, eq);
            // substr(eq+1, comma-eq-1) with an unsigned count, as in the binary: a ',' before the '=' (or no ',' at all)
            // wraps the count and the value runs to the end of the list
            const std::string val = list.substr(eq + 1, comma - eq - 1);
            (*m_enumMap)[label] = std::atoi(val.c_str());
            list.erase(0, comma == std::string::npos ? list.size() : comma + 1);
        }
        if (m_enumMap->find(m_defaultValue) == m_enumMap->end())
        {
            UtilityDiag::warning("Default value [%s] is not a member of enumeration", m_defaultValue.c_str());
            m_basicType = DT_Unknown;
        }
    }
    else if (type == 'z')
    {
        m_enumMap = new std::map<std::string, int>;
        m_type = DT_Enum;
        m_basicType = DT_Int;
        std::string fileName = getDelimStr(desc, '(', ')');
        DataTable *enumTable = DataTableManager::getTable(fileName, true);
        if (!enumTable)
        {
            m_basicType = DT_Unknown;   // *(this+0x10) = 3 ; the binary returns here WITHOUT creating a default cell
            return;
        }
        const int enumCount = enumTable->getNumRows();
        std::string firstKey;
        for (int x = 0; x < enumCount; ++x)
        {
            std::string key = trimWhitespace(enumTable->getStringValue(0, x));
            const int value = enumTable->getIntValue(1, x);
            if (x == 0) firstKey = key;
            (*m_enumMap)[key] = value;
        }
        if (m_enumMap->find(m_defaultValue) == m_enumMap->end())
            m_defaultValue = firstKey;
    }
    else
    {
        m_basicType = DT_Unknown;
    }

    createDefaultCell();
}

DataTableColumnType::~DataTableColumnType()
{
    delete m_enumMap;
    delete m_defaultCell;
}

bool DataTableColumnType::areUniqueCellsRequired() const
{
    return m_defaultValue == "unique";
}

bool DataTableColumnType::lookupEnum(const std::string &label, int &result) const
{
    if (!m_enumMap) return false;
    std::map<std::string, int>::const_iterator i = m_enumMap->find(label);
    if (i == m_enumMap->end()) return false;
    result = i->second;
    return true;
}

bool DataTableColumnType::mangleValue(std::string &value) const
{
    if (value.empty())
    {
        if (m_defaultValue == "required" || m_defaultValue == "unique")
            return false;
        value = m_defaultValue;
    }

    if (m_type == DT_PackedObjVars)
    {
        // nameString|typeInt|valueString|...|$|    (terminated by the literal "$|")
        const char *s = value.c_str();
        while (*s)
        {
            if (s[0] == '$' && s[1] == '|' && s[2] == '\0') break;
            if (!consumePackedObjVarStringField(s)) return false;
            if (!consumePackedObjVarIntField(s)) return false;
            if (!consumePackedObjVarStringField(s)) return false;
        }
    }

    if (m_basicType != DT_Int || m_type == DT_Int)
        return true;

    char buf[16];
    switch (m_type)
    {
    case DT_HashString:
        {
            int val = 0;                                        // Crc::crcNull for ""
            if (!value.empty())
                val = static_cast<int>(CrcString::normalizeAndCalculate(value.c_str()));
            std::snprintf(buf, sizeof(buf), "%d", val);
            value = buf;
            return true;
        }
    case DT_Enum:
        {
            int val = 0;
            if (lookupEnum(value, val))
            {
                std::snprintf(buf, sizeof(buf), "%d", val);
                value = buf;
                return true;
            }
        }
        return false;
    case DT_Bool:
        return value == "0" || value == "1";
    default:
        return false;
    }
}

void DataTableColumnType::createDefaultCell()
{
    std::string value;
    mangleValue(value);   // result ignored: an unmangled value leaves "" -> 0 / 0.0 / ""

    if (m_basicType == DT_Int)
        m_defaultCell = new DataTableCellInt(std::atoi(value.c_str()));
    else if (m_basicType == DT_Float)
        m_defaultCell = new DataTableCellFloat(static_cast<float>(std::atof(value.c_str())));
    else
        m_defaultCell = new DataTableCellString(value);
}
