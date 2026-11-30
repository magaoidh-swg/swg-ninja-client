// Location.cpp -- see Location.h.
#include "Location.h"

#include "CrcStringTable.h"

#include <memory>

namespace
{
    std::unique_ptr<CrcStringTable> s_planetCrcStringTable;

    // TableAllocator: creates the table on first use (guarded static in Location::Location in the original)
    CrcStringTable &planetTable()
    {
        if (!s_planetCrcStringTable)
            s_planetCrcStringTable.reset(new CrcStringTable("misc/planet_crc_string_table.iff"));
        return *s_planetCrcStringTable;
    }
}

void Location::resetPlanetTable() { s_planetCrcStringTable.reset(); }

Location::Location() : m_coordinates(), m_cell(), m_sceneIdCrc(0)
{
    planetTable();
}

Location::Location(const Vector &coordinates, const NetworkId &cell, unsigned int sceneIdCrc)
    : m_coordinates(coordinates), m_cell(cell), m_sceneIdCrc(sceneIdCrc)
{
}

Location::Location(const Location &source)
    : m_coordinates(source.m_coordinates), m_cell(source.m_cell), m_sceneIdCrc(source.m_sceneIdCrc)
{
}

Location &Location::operator=(const Location &rhs)
{
    if (&rhs != this)
    {
        m_coordinates = rhs.m_coordinates;
        m_cell = rhs.m_cell;
        m_sceneIdCrc = rhs.m_sceneIdCrc;
    }
    return *this;
}

bool Location::operator!=(const Location &rhs) const
{
    // x87 compares: x, y, z as floats (NaN is unequal to everything, as with C++ ==), then cell low/high and crc as integers
    return !(m_coordinates.x == rhs.m_coordinates.x && m_coordinates.y == rhs.m_coordinates.y && m_coordinates.z == rhs.m_coordinates.z &&
             m_cell == rhs.m_cell && m_sceneIdCrc == rhs.m_sceneIdCrc);
}

const char *Location::getSceneNameByCrc(unsigned int crc)
{
    // CrcStringTable::lookUp(uint32): binary search of the crc array; a miss yields ConstCharCrcString("", 0)
    const CrcStringTable &table = planetTable();
    int lo = 0;
    int hi = table.getNumberOfEntries() - 1;
    while (lo <= hi)
    {
        const int mid = (hi + lo) / 2;
        const uint32_t v = table.getCrcAt(mid);
        if (crc == v)
            return table.getStringAt(mid);
        if (v < crc)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return "";
}

unsigned int Location::getCrcBySceneName(const char *name)
{
    return planetTable().lookUp(name).crc;
}

unsigned int Location::getCrcBySceneName(const std::string &name)
{
    return getCrcBySceneName(name.c_str());
}

const char *Location::getSceneId() const
{
    return getSceneNameByCrc(m_sceneIdCrc);
}

void Location::setSceneId(const char *sceneId)
{
    m_sceneIdCrc = getCrcBySceneName(sceneId);
}
