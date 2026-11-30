// NebulaManager.h -- the per scene nebula data of the space zones and the sphere tree the nebulas of the current scene live in.
//
#ifndef SWG_SHARED_GAME_SPACE_NEBULAMANAGER_H
#define SWG_SHARED_GAME_SPACE_NEBULAMANAGER_H

#include "Vector.h"

#include <string>
#include <vector>

class Nebula;

class NebulaManager
{
public:
    typedef void (*ImplementationClearFunction)();
    typedef std::vector<const Nebula *> NebulaVector;

    static void install();
    static void remove();
    static void setClearFunction(ImplementationClearFunction func);

    static void clear();
    static void loadSceneData(const std::string &sceneId);
    static bool hasSceneData(const std::string &sceneId);
    static void loadScene(const std::string &sceneId);

    static NebulaVector &getNebulaVector(const std::string &sceneId);       // std::map::operator
    static NebulaVector &getNebulaVector();

    static void getNebulasAtPosition(const Vector &pos, NebulaVector &nebulaVector);
    static void getNebulasInSphere(const Vector &pos, float radius, NebulaVector &nebulaVector);
    static const Nebula *getClosestNebula(const Vector &pos, float maxDistance, float &outMinDistance, float &outMaxDistance);
    static const Nebula *getNebulaById(int id);

private:
    NebulaManager(const NebulaManager &);
    NebulaManager &operator=(const NebulaManager &);

    static void addNebula(const Nebula &nebula);
};

#endif
