// HyperspaceManager.h -- the hyperspace destinations (named points inside a scene) and the relative position of every space system, used to
// point a ship at its hyperspace destination.
//
#ifndef SWG_SHARED_GAME_SPACE_HYPERSPACEMANAGER_H
#define SWG_SHARED_GAME_SPACE_HYPERSPACEMANAGER_H

#include "Vector.h"

#include <string>
#include <vector>

class HyperspaceManager
{
public:
    struct HyperspaceLocation
    {
        std::string name;
        std::string sceneName;
        Vector location;
        std::string requiredCommand;
        HyperspaceLocation() : location(0.0f, 0.0f, 0.0f) {}
    };

    static void install();
    static void remove();

    static Vector getDirectionToHyperspacePoint_w(const std::string &fromSceneName, const Vector &fromLocation_w, const std::string &hyperspacePoint);
    static Vector getDirectionToHyperspacePoint_w(const std::string &fromSceneName, const Vector &fromLocation_w, const std::string &toSceneName, const Vector &toLocation_w);
    static bool isValidHyperspacePoint(const std::string &hyperspacePointName);
    static bool getHyperspacePoint(const std::string &hyperspacePointName, HyperspaceLocation &location);
    static bool getHyperspacePoints(const std::string &sceneName, std::vector<HyperspaceLocation> &locations);
};

#endif
