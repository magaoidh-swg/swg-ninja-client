// ShipWeaponGroupManager.h -- the player's weapon group assignment of every ship: current projectile / missile group, firing, defaults and persistence
// (profiles/<login>/<cluster>/<character id>.wpg, form 'WPGS').
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SHIPWEAPONGROUPMANAGER_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SHIPWEAPONGROUPMANAGER_H

#include "NetworkId.h"

#include <string>
#include <utility>
#include <vector>

class ShipWeaponGroupsForShip;

class ShipWeaponGroupManager
{
public:
    enum GroupType { GT_Projectile, GT_Missile, GT_Types };

    struct Messages
    {
        struct WeaponGroupChanged { typedef std::pair<GroupType, int> Payload; };
        struct WeaponGroupsResetForShip { typedef NetworkId Payload; };
    };

    static void install();
    static void remove();
    static void reset();
    static void clear();
    static void update(float elapsedTimeSecs);

    static ShipWeaponGroupsForShip &getShipWeaponGroupsForShip(const NetworkId &shipId);
    typedef std::vector<const ShipWeaponGroupsForShip *> ShipWeaponGroupsForShipVector;
    static void getAllShipWeaponGroupsForShip(ShipWeaponGroupsForShipVector &result);

    static bool fireWeaponGroupForCurrentShip(int groupId);
    static bool fireCurrentWeaponGroupForShip(GroupType groupType);
    static int getCurrentGroup(GroupType groupType);
    static bool findCurrentGroup(int groupType, bool isPrevious);      // groupType GT_Types = both
    static bool fireCountermeasure();

    static int getMissileTypeIdFromCurrentGroup();
    static int getMissileTypeIdFromGroupId(int groupId);
    static int getWeaponIndexFromCurrentGroup(int groupType);

    static void resetDefaultsForShip(const NetworkId &shipId, bool override);
    static void resetDefaults();
    static void updateWeaponGroups();

    // Reconstruction additions (test / tool support): the profile file the manager reads and writes ("" when no player), and a loader that does not need the
    // Game::getPlayerPath seam.
    static const std::string &getFilePath();
    static void setFilePathForTest(const std::string &path);
    static void load();
    static void save();

private:
    static void load_0000(class Iff &iff);
    static void load_0001(class Iff &iff);
};

#endif
