// ShipWeaponGroupsForShip.h -- the 8 weapon groups of one ship (client side user assignment), their defaults, persistence ('SWGI' chunks) and a debug dump.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SHIPWEAPONGROUPSFORSHIP_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SHIPWEAPONGROUPSFORSHIP_H

#include "NetworkId.h"
#include "Unicode.h"

#include <vector>

class Iff;
class IffWriter;
class ShipWeaponGroup;

class ShipWeaponGroupsForShip
{
public:
    enum { NUM_GROUPS = 8 };

    explicit ShipWeaponGroupsForShip(const NetworkId &shipId);
    ~ShipWeaponGroupsForShip();

    int getGroupCount() const;
    const NetworkId &getShipId() const;
    const ShipWeaponGroup &getGroup(int groupId) const;
    ShipWeaponGroup &getGroup(int groupId);

    void resetDefaults();
    bool isUserModified() const;

    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void save(IffWriter &iff);
    bool checkForModifications();
    void printInfo(Unicode::String &result) const;

private:
    ShipWeaponGroupsForShip(const ShipWeaponGroupsForShip &);
    ShipWeaponGroupsForShip &operator=(const ShipWeaponGroupsForShip &);

    NetworkId m_shipId;                          // +0
    std::vector<ShipWeaponGroup *> *m_weaponGroups;   // +8
    bool m_userModified;                         // +0xc
};

#endif
