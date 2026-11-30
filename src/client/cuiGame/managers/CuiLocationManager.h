// CuiLocationManager.h -- the reader of the "locations.txt" file of the Locations dialog (SwgCuiLocations): the planets and the named places on them.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUILOCATIONMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUILOCATIONMANAGER_H

#include "Vector.h"

#include <string>
#include <vector>

class CuiLocationManager
{
public:
    explicit CuiLocationManager(const std::string &filename);
    ~CuiLocationManager();

    int getNumberOfPlanets() const;
    const std::string &getPlanetName(int planetIndex) const;
    const std::string &getPlanetDisplayName(int planetIndex) const;

    int getNumberOfLocations(int planetIndex) const;
    const std::string &getLocationName(int planetIndex, int locationIndex) const;
    const Vector &getLocationPosition(int planetIndex, int locationIndex) const;
    const std::string &getLocationSnapshotName(int planetIndex, int locationIndex) const;
    const std::string &getLocationCameraPathName(int planetIndex, int locationIndex) const;

private:
    CuiLocationManager(const CuiLocationManager &);
    CuiLocationManager &operator=(const CuiLocationManager &);

    class Planet;
    typedef std::vector<Planet *> PlanetList;

    void load(const std::string &filename);

    PlanetList *m_planetList;
};

#endif
