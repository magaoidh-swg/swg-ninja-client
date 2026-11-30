// InstallationObject.h -- a harvester / factory / generator that stands in the world: tangible object plus an activation flag and power values.
//
#ifndef SWG_CLIENT_GAME_OBJECT_INSTALLATIONOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_INSTALLATIONOBJECT_H

#include "TangibleObject.h"

class InstallationObject : public TangibleObject
{
public:
    explicit InstallationObject(const SharedObjectTemplate *newTemplate);
    virtual ~InstallationObject();

    bool getActivated() const { return m_activated.get(); }
    float getPower() const { return m_power.get(); }
    float getPowerRate() const { return m_powerRate.get(); }

    void setHarvesterActive(Object &player, bool active);
    void listenToHarvester(Object &player, bool listen);
    void getHarvesterResourceData(Object &player);
    void selectHarvesterResource(Object &player, const NetworkId &resourcePoolId);

    void setTurretObject(Object *turretObject) { m_turretObject = turretObject; }
    Object *getTurretObject() { return m_turretObject; }

private:
    InstallationObject(const InstallationObject &);
    InstallationObject &operator=(const InstallationObject &);

    Archive::AutoDeltaVariable<bool> m_activated;   // +0x3c8
    Archive::AutoDeltaVariable<float> m_power;      // +0x3e0
    Archive::AutoDeltaVariable<float> m_powerRate;  // +0x3f4
    Object *m_turretObject;                         // +0x408
};

#endif
