// ShipWeaponGroup.h -- one user-assignable weapon group of a ship: three bit arrays (weapons, missile weapons, countermeasure weapons) and the user modified flag.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SHIPWEAPONGROUP_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SHIPWEAPONGROUP_H

#include "SpaceBitArray.h"

class ShipWeaponGroup
{
public:
    explicit ShipWeaponGroup(int groupId);
    ~ShipWeaponGroup();

    bool hasWeapon(int weaponIndex) const;
    bool isUserModified() const;
    int getGroupId() const;
    bool isEmpty() const;
    int getWeaponCount() const;

    bool canWeaponAdd(bool isMissile, bool isCountermeasure) const;
    void addWeapon(int weaponIndex, bool isMissile, bool isCountermeasure);
    void removeWeapon(int weaponIndex);
    void clear();
    void clearUserModified();

    bool hasMissiles() const;
    bool hasMissile(int weaponIndex) const;
    bool hasCountermeasures() const;
    bool hasCountermeasure(int weaponIndex) const;

private:
    ShipWeaponGroup(const ShipWeaponGroup &);
    ShipWeaponGroup &operator=(const ShipWeaponGroup &);

    int m_groupId;                         // +0
    SpaceBitArray *m_weaponIndices;        // +4
    SpaceBitArray *m_missileIndices;       // +8
    SpaceBitArray *m_countermeasureIndices;   // +0xc
    bool m_userModified;                   // +0x10
};

#endif
