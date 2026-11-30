#ifndef SWG_PLANET_INFO_MANAGER_CLIENT_H
#define SWG_PLANET_INFO_MANAGER_CLIENT_H
#include <string>
class TangibleObject;
struct PlanetInfoClient
{
    std::string name, objectTemplate;
    float pitchRadians = 0, appearanceRotationPeriod = 0, appearanceRadius = 0;
    std::string mapTexturePath;
};
// Original lazy six-column table, lookup and factory.
class PlanetInfoManagerClient
{
public:
    static const PlanetInfoClient *findInfoForPlanet(const std::string &name);
    static std::string findMapTexturePathForPlanet(const std::string &name);
    static TangibleObject *createObjectForPlanet(const std::string &name, bool dummyOnFailure);
    static void reset(); // reconstruction lifecycle cleanup, original map is process-lived
};
#endif
