// ShipComponentDataWeapon.h -- client ship component data for ShipComponentType::SCT_weapon.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAWEAPON_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAWEAPON_H

#include "ClientShipComponentData.h"

class ShipComponentDataWeapon : public ClientShipComponentData
{
public:
    explicit ShipComponentDataWeapon(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataWeapon();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

    // public: instances are short-lived temporaries filled from a ShipObject
    float m_weaponDamageMaximum;            // +0x60
    float m_weaponDamageMinimum;            // +0x64
    float m_weaponEffectivenessShields;     // +0x68
    float m_weaponEffectivenessArmor;       // +0x6c
    float m_weaponEnergyPerShot;            // +0x70
    float m_weaponRefireRate;               // +0x74
    int m_weaponAmmoCurrent;                // +0x78
    int m_weaponAmmoMaximum;                // +0x7c
    unsigned int m_weaponAmmoType;          // +0x80

private:
    ShipComponentDataWeapon(const ShipComponentDataWeapon &);
    ShipComponentDataWeapon &operator=(const ShipComponentDataWeapon &);
};

#endif
