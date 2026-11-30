// CuiLocationManager.cpp -- see CuiLocationManager.h.
#include "CuiLocationManager.h"

#include "UtilityDiag.h"

#include <cstdio>
#include <cstring>

namespace
{
    char *changeUnderscoresToSpaces(char *const name)
    {
        for (char *current = name; *current; ++current)
            if (*current == '_')
                *current = ' ';
        return name;
    }

    const std::string s_emptyString;           // the static empty std::string of the snapshot / camera path lists
    const Vector s_origin(0.0f, 0.0f, 0.0f);
}

// ======================================================================================================================================== the planet

class CuiLocationManager::Planet
{
public:
    Planet(const std::string &name, const std::string &displayName)
        : m_name(name), m_displayName(displayName), m_locationNameList(), m_locationPositionList(), m_locationSnapshotList(), m_locationCameraPathList()
    {
    }

    void addLocation(const std::string &locationName, const Vector &locationPosition)
    {
        m_locationNameList.push_back(locationName);
        m_locationPositionList.push_back(locationPosition);
        m_locationSnapshotList.push_back(s_emptyString);
        m_locationCameraPathList.push_back(s_emptyString);
    }

    void setLastLocationSnapshotName(const std::string &snapshotName)
    {
        if (!m_locationSnapshotList.empty())
            m_locationSnapshotList.back() = snapshotName;
    }

    void setLastLocationCameraPathName(const std::string &cameraPathName)
    {
        if (!m_locationCameraPathList.empty())
            m_locationCameraPathList.back() = cameraPathName;
    }

    bool hasLocations() const { return !m_locationNameList.empty(); }
    const std::string &getName() const { return m_name; }
    const std::string &getDisplayName() const { return m_displayName; }
    int getNumberOfLocations() const { return static_cast<int>(m_locationNameList.size()); }
    const std::string &getLocationName(int index) const { return index >= 0 && index < getNumberOfLocations() ? m_locationNameList[static_cast<size_t>(index)] : s_emptyString; }
    const Vector &getLocationPosition(int index) const { return index >= 0 && index < static_cast<int>(m_locationPositionList.size()) ? m_locationPositionList[static_cast<size_t>(index)] : s_origin; }
    const std::string &getLocationSnapshotName(int index) const { return index >= 0 && index < static_cast<int>(m_locationSnapshotList.size()) ? m_locationSnapshotList[static_cast<size_t>(index)] : s_emptyString; }
    const std::string &getLocationCameraPathName(int index) const { return index >= 0 && index < static_cast<int>(m_locationCameraPathList.size()) ? m_locationCameraPathList[static_cast<size_t>(index)] : s_emptyString; }

private:
    std::string m_name;                                  // +0x00
    std::string m_displayName;                           // +0x0c
    std::vector<std::string> m_locationNameList;         // +0x18
    std::vector<Vector> m_locationPositionList;          // +0x24
    std::vector<std::string> m_locationSnapshotList;     // +0x30
    std::vector<std::string> m_locationCameraPathList;   // +0x3c
};

// ======================================================================================================================================== the manager

CuiLocationManager::CuiLocationManager(const std::string &filename) : m_planetList(new PlanetList)
{
    load(filename);
}

CuiLocationManager::~CuiLocationManager()
{
    for (PlanetList::iterator i = m_planetList->begin(); i != m_planetList->end(); ++i)
        delete *i;
    delete m_planetList;
    m_planetList = 0;
}

void CuiLocationManager::load(const std::string &filename)
{
    std::FILE *const infile = std::fopen(filename.c_str(), "rt");
    if (!infile)
        return;

    Planet *planet = 0;                       // the planet of THIS file's last 'P' line (a local of the call, as in the original: an included file starts without one)
    bool quit = false;
    char buffer[1000];
    while (!quit && std::fgets(buffer, 1000, infile))
    {
        std::string line(buffer);

        //-- trim whitespace
        std::string::size_type notwhite = line.find_first_not_of(" \t\n");
        line.erase(0, notwhite);

        notwhite = line.find_last_not_of(" \t\n");
        line.erase(notwhite + 1);

        //-- are we left with nothing?
        if (line.length() == 0)
            continue;

        char type[1000];
        std::sscanf(line.c_str(), "%s", type);

        switch (type[0])
        {
        case '/':
            continue;

        case '.':
            {
                char indirectName[1000];
                std::sscanf(line.c_str(), "%s %s", type, indirectName);
                load(indirectName);
            }
            break;

        case 'p':
        case 'P':
            {
                char name[1000];
                char displayName[1000];
                std::sscanf(line.c_str(), "%s %s %s", type, name, displayName);
                changeUnderscoresToSpaces(displayName);

                planet = new Planet(std::string(name), std::string(displayName));
                m_planetList->push_back(planet);
            }
            break;

        case 'l':
        case 'L':
            {
                char name[1000];
                Vector position;
                position.x = 0.0f;
                position.y = 0.0f;
                position.z = 0.0f;
                const int count = std::sscanf(line.c_str(), "%s %s %f %f %f", type, name, &position.x, &position.y, &position.z);
                if (count != 4 && count != 5)
                    UtilityDiag::warning("Malformed location line '%s'", line.c_str());
                if (count == 4)                                                                    // only xz specified
                {
                    position.z = position.y;
                    position.y = 0.0f;
                }
                changeUnderscoresToSpaces(name);

                if (planet)
                    planet->addLocation(name, position);
                else
                    UtilityDiag::warning("location line '%s' before the first planet is ignored", line.c_str());
            }
            break;

        case 's':
        case 'S':
            {
                char snapshotName[1000];
                std::sscanf(line.c_str(), "%s %s", type, snapshotName);
                if (planet)
                    planet->setLastLocationSnapshotName(snapshotName);
            }
            break;

        case 'c':
        case 'C':
            {
                char cameraPathName[1000];
                std::sscanf(line.c_str(), "%s %s", type, cameraPathName);
                if (planet)
                    planet->setLastLocationCameraPathName(cameraPathName);
            }
            break;

        default:
            quit = true;
            break;
        }
    }

    std::fclose(infile);
}

int CuiLocationManager::getNumberOfPlanets() const { return static_cast<int>(m_planetList->size()); }

const std::string &CuiLocationManager::getPlanetName(int planetIndex) const
{
    return planetIndex >= 0 && planetIndex < getNumberOfPlanets() ? (*m_planetList)[static_cast<size_t>(planetIndex)]->getName() : s_emptyString;
}

const std::string &CuiLocationManager::getPlanetDisplayName(int planetIndex) const
{
    return planetIndex >= 0 && planetIndex < getNumberOfPlanets() ? (*m_planetList)[static_cast<size_t>(planetIndex)]->getDisplayName() : s_emptyString;
}

int CuiLocationManager::getNumberOfLocations(int planetIndex) const
{
    return planetIndex >= 0 && planetIndex < getNumberOfPlanets() ? (*m_planetList)[static_cast<size_t>(planetIndex)]->getNumberOfLocations() : 0;
}

const std::string &CuiLocationManager::getLocationName(int planetIndex, int locationIndex) const
{
    return planetIndex >= 0 && planetIndex < getNumberOfPlanets() ? (*m_planetList)[static_cast<size_t>(planetIndex)]->getLocationName(locationIndex) : s_emptyString;
}

const Vector &CuiLocationManager::getLocationPosition(int planetIndex, int locationIndex) const
{
    return planetIndex >= 0 && planetIndex < getNumberOfPlanets() ? (*m_planetList)[static_cast<size_t>(planetIndex)]->getLocationPosition(locationIndex) : s_origin;
}

const std::string &CuiLocationManager::getLocationSnapshotName(int planetIndex, int locationIndex) const
{
    return planetIndex >= 0 && planetIndex < getNumberOfPlanets() ? (*m_planetList)[static_cast<size_t>(planetIndex)]->getLocationSnapshotName(locationIndex) : s_emptyString;
}

const std::string &CuiLocationManager::getLocationCameraPathName(int planetIndex, int locationIndex) const
{
    return planetIndex >= 0 && planetIndex < getNumberOfPlanets() ? (*m_planetList)[static_cast<size_t>(planetIndex)]->getLocationCameraPathName(locationIndex) : s_emptyString;
}
