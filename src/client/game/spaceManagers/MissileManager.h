// MissileManager.h -- the missile and countermeasure type tables (datatables/space/missiles.iff, countermeasures.iff), the live missiles by id and the
// countermeasure launcher.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_MISSILEMANAGER_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_MISSILEMANAGER_H

#include "NetworkId.h"
#include "Vector.h"

#include <cstddef>
#include <string>

class Countermeasure;
class Missile;
class Object;

class MissileManager
{
public:
    static void install();
    static void remove();

    static void addMissile(int missileId, const NetworkId &source, const NetworkId &target, const Vector &sourceLocation, const Vector &targetLocation,
                           int impactTime, int missileTypeId, int weaponIndex, int targetComponent);
    static void removeMissile(int missileId);

    static void addCountermeasure(Countermeasure *countermeasure);
    static void removeCountermeasure(const Countermeasure *countermeasure);

    static void onServerMissileHitTarget(int missileId);
    static void onServerMissileMissedTarget(int missileId);
    static void onServerMissileCountermeasured(int missileId, int countermeasureVisualType);
    static void onServerMissileCountermeasureFailed(const NetworkId &shipId, int countermeasureVisualType);

    static float getTargetAcquisitionSeconds(int missileTypeId);   // 2.0 and a Warning when the type is unknown
    static float getTargetAcquisitionAngle(int missileTypeId);     // 10.0 and a Warning when the type is unknown
    static float getTime(int missileTypeId);                       // 0.0 and a Warning when unknown
    static float getRange(int missileTypeId);                      // time * speed
    static float getSpeed(int missileTypeId);

    // test support
    static bool isInstalled();
    static int getMissileTypeCount();
    static int getCountermeasureTypeCount();
    static std::size_t getCountermeasureCount();
    static bool getMissileTypeData(int typeId, float &speed, float &acquisitionSeconds, float &acquisitionAngle, float &time, std::string names[5]);
    static bool getCountermeasureTypeData(int typeId, std::string &appearanceName, int &minNumber, int &maxNumber, float &minSpeed, float &maxSpeed, float &maxScatterAngle);
    // an installed manager with empty data tables (no data table access) and one row of the missile table (the last row of a type replaces the earlier ones)
    static void installEmptyForTest();
    static void setMissileTypeForTest(int typeId, float speed, float acquisitionSeconds, float acquisitionAngle, float time);
    static Missile *getMissileForTest(int missileId) { return getMissile(missileId); }   // the live missile of an id

private:
    static Missile *getMissile(int missileId);
    static Countermeasure *launchCountermeasure(Object &sourceObject, int countermeasureType);
};

#endif
