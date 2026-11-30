// Location.h -- a world position: coordinates, the cell (building room) it is in, and the scene (planet) as a crc.
//
#ifndef SWG_SHARED_GAME_PACKAGING_LOCATION_H
#define SWG_SHARED_GAME_PACKAGING_LOCATION_H

#include "NetworkId.h"
#include "Vector.h"

#include <string>

class Location
{
public:
    Location();
    Location(const Vector &coordinates, const NetworkId &cell, unsigned int sceneIdCrc);
    Location(const Location &source);
    Location &operator=(const Location &rhs);
    ~Location() {}

    bool operator!=(const Location &rhs) const;
    bool operator==(const Location &rhs) const { return !(*this != rhs); }

    const Vector &getCoordinates() const { return m_coordinates; }
    const NetworkId &getCell() const { return m_cell; }
    unsigned int getSceneIdCrc() const { return m_sceneIdCrc; }
    const char *getSceneId() const;

    static const char *getSceneNameByCrc(unsigned int crc);
    static unsigned int getCrcBySceneName(const char *name);
    static unsigned int getCrcBySceneName(const std::string &name);

    void setCoordinates(const Vector &coordinates) { m_coordinates = coordinates; }
    void setCell(const NetworkId &cell) { m_cell = cell; }
    void setSceneIdCrc(unsigned int crc) { m_sceneIdCrc = crc; }
    void setSceneId(const char *sceneId);

    // test support: drop the cached planet table so the next use reloads misc/planet_crc_string_table.iff
    static void resetPlanetTable();

private:
    Vector m_coordinates;
    NetworkId m_cell;
    unsigned int m_sceneIdCrc;
};

#endif
