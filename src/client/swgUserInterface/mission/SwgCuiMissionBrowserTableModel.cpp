// SwgCuiMissionBrowserTableModel.cpp -- see SwgCuiMissionBrowserTableModel.h.
#include "SwgCuiMissionBrowserTableModel.h"

#include "CuiMissionHost.h"
#include "CuiStringIdsMission.h"
#include "Location.h"
#include "MissionLocationMath.h"
#include "UnicodeUtils.h"

#include <cstdio>

namespace
{
    typedef SwgCuiMissionBrowser::TableModel TM;

    // the column table (initialises the four entries at + 0x20 * id)
    enum ColumnId { I_creator = 0, I_title = 1, I_payment = 2, I_start = 3, I_none = 4 };

    struct ColumnData
    {
        const StringId &(*name)();
        UITableTypes::CellType cellType;
    };

    const ColumnData s_columns[4] =
    {
        { &CuiStringIdsMission::table_creator, UITableTypes::CT_text },
        { &CuiStringIdsMission::table_title, UITableTypes::CT_text },
        { &CuiStringIdsMission::table_payment, UITableTypes::CT_integer },     // cell type 5
        { &CuiStringIdsMission::table_start, UITableTypes::CT_text },
    };

    // the arrays at laid end to end: 4 + 4 + 3 + 7 * 4 ints.  A column past the end of its type's array reads the next array, as the original does.
    const int s_columnIds[] =
    {
        0, 1, 2, 3,         // Destroy
        0, 1, 2, 3,         // Deliver
        0, 1, 2,            // Bounty
        0, 1, 2, 3,         // Dancer
        0, 1, 2, 3,         // Musician
        0, 1, 2, 3,         // Crafting
        0, 1, 2, 3,         // Survey
        0, 1, 2, 3,         // Hunting
        0, 1, 2, 3,         // Assassin
        0, 1, 2, 3          // Recon
    };
    const int s_columnBase[TM::T_Count] = { 0, 4, 8, 11, 15, 19, 23, 27, 31, 35 };
    const int s_columnCount[TM::T_Count] = { 4, 4, 3, 4, 4, 4, 4, 4, 4, 4 };

    const ColumnData *columnOf(int id)
    {
        return id >= 0 && id < 4 ? &s_columns[id] : nullptr;
    }
}

int SwgCuiMissionBrowser::TableModel::findColumnId(int type, int col)
{
    if (type < 0 || type >= T_Count)
        return 4;                                                                       // the default of the switch
    const int index = s_columnBase[type] + col;
    if (index < 0 || index >= static_cast<int>(sizeof(s_columnIds) / sizeof(s_columnIds[0])))
        return 4;
    return s_columnIds[index];
}

SwgCuiMissionBrowser::TableModel::TableModel()
: UITableModel(),
  m_type(T_Destroy),
  m_data(new DataVector[T_Count])
{
    fireDataChanged();
    fireColumnsChanged();
    sortOnColumn(0, SD_down);                                                           // start with the browser sorting on the creator
}

SwgCuiMissionBrowser::TableModel::~TableModel()
{
    delete[] m_data;                                                                    // array deleting destructor of the vectors
    m_data = nullptr;
}

const SwgCuiMissionBrowser::TableModel::DataElement *SwgCuiMissionBrowser::TableModel::findDataElement(int visualRow) const
{
    if (visualRow < 0)
        return nullptr;
    const int row = GetLogicalDataRowIndex(visualRow);
    const DataVector &list = m_data[m_type];
    if (row < 0 || row >= static_cast<int>(list.size()))
        return nullptr;
    return list[static_cast<size_t>(row)].getPointer();
}

bool SwgCuiMissionBrowser::TableModel::GetValueAtText(int row, int col, UIString &value) const
{
    const DataElement *const elem = findDataElement(row);
    if (!elem)
        return false;

    const int id = findColumnId(m_type, col);
    if (id == I_creator)
    {
        value = elem->getMissionCreator();
        if (value.empty())
            value = Unicode::narrowToWide(std::string("Dynamic Mission"));
        return true;
    }
    if (id == I_title)
    {
        value = elem->getTitle().localize();
        return true;
    }
    if (id != I_start)
        return false;                                                                   // payment is an integer column, everything else has no text

    const Location &location = elem->getStartLocation();
    const std::string planet = location.getSceneId();
    const StringId sid("planet_n", planet);
    if (planet.empty())
    {
        value = CuiStringIdsMission::table_unknown_planet().localize();                 // ECX
        return true;
    }

    CuiMissionHost &host = CuiMissionHost::get();
    if (location.getSceneIdCrc() != Location::getCrcBySceneName(host.getSceneId()))     // vs(Game::getSceneId)
    {
        value = sid.localize();                                                         // another planet: its name
        return true;
    }

    Vector playerPosition;
    if (host.getPlayerPosition(playerPosition))                                         // Game::getPlayer
    {
        const int distance = MissionLocationMath::distanceBetween(playerPosition, location.getCoordinates());
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer), "%d", distance);                          // _itoa(value, buffer, 10)
        value = Unicode::narrowToWide(std::string(buffer));
        value += Unicode::narrowToWide(std::string("m to the "));
        value += Unicode::narrowToWide(std::string(MissionLocationMath::cardinalDirection(playerPosition, location.getCoordinates())));
    }
    return true;
}

bool SwgCuiMissionBrowser::TableModel::GetValueAtBool(int row, int col, bool &) const
{
    // a bool cell is asked only when the column's cell type is bool, which none of the mission columns is; the element is looked up and the answer is false
    if (GetColumnCellType(col) == UITableTypes::CT_bool)
        findDataElement(row);
    return false;
}

bool SwgCuiMissionBrowser::TableModel::GetValueAtInteger(int row, int col, int &value) const
{
    const DataElement *const elem = findDataElement(row);
    if (!elem)
        return false;
    if (findColumnId(m_type, col) != I_payment)
        return false;
    value = elem->getReward();
    return true;
}

void SwgCuiMissionBrowser::TableModel::getMissionDataId(int row, NetworkId &id) const
{
    if (row >= 0 && row < GetRowCount())
    {
        if (const DataElement *const elem = findDataElement(row))
        {
            id = elem->getNetworkId();
            return;
        }
    }
    id = NetworkId::cms_invalid;
}

bool SwgCuiMissionBrowser::TableModel::GetLocalizedColumnName(int col, UIString &str) const
{
    if (col < 0 || col >= GetColumnCount())
        return false;
    if (m_type < 0 || m_type >= T_Count)
        return false;
    const ColumnData *const column = columnOf(findColumnId(m_type, col));
    if (!column)
        return false;
    str = column->name().localize();
    return true;
}

UITableTypes::CellType SwgCuiMissionBrowser::TableModel::FindColumnCellType(int col) const
{
    if (col < 0 || col >= FindColumnCount())
        return UITableTypes::CT_none;
    if (m_type < 0 || m_type >= T_Count)
        return UITableTypes::CT_none;
    const ColumnData *const column = columnOf(findColumnId(m_type, col));
    return column ? column->cellType : UITableTypes::CT_none;
}

int SwgCuiMissionBrowser::TableModel::FindColumnCount() const
{
    return m_type >= 0 && m_type < T_Count ? s_columnCount[m_type] : 0;
}

int SwgCuiMissionBrowser::TableModel::FindRowCount() const
{
    return static_cast<int>(m_data[m_type].size());
}

void SwgCuiMissionBrowser::TableModel::setType(Type type)
{
    m_type = type;
    fireDataChanged();
    fireColumnsChanged();
}

void SwgCuiMissionBrowser::TableModel::setData(Type type, const DataVector &dv)
{
    m_data[type] = dv;
    if (type == m_type)
    {
        fireDataChanged();
        fireColumnsChanged();
    }
}

void SwgCuiMissionBrowser::TableModel::clearAll()
{
    for (int i = 0; i < T_Count; ++i)
        m_data[i].clear();
    fireDataChanged();
    fireColumnsChanged();
}

void SwgCuiMissionBrowser::TableModel::updateTableColumnSizes(UITable &table) const
{
    UITable::ColumnSizeInfoVector csiv = table.GetColumnSizeInfo();                     // a copy of the table's vector (+0x138)
    const int columnCount = FindColumnCount();                                          // vtable +0xd0
    csiv.resize(static_cast<size_t>(columnCount));                                      // erases the tail or inserts default entries

    // divide the width: the third column has a fixed width of 60, every other column gets an equal share of what is left
    int numToDivide = columnCount;
    for (int i = 0; i < columnCount; ++i)
    {
        if (i == 2)
        {
            csiv[2].constant = true;
            csiv[2].width = 0x3c;
            --numToDivide;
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
