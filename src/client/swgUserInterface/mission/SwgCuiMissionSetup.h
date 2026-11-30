// SwgCuiMissionSetup.h -- the mediator factory registrations of the mission screens, in the order SwgCuiMediatorFactorySetup::install makes them, and the places the
// manager is installed / updated by the client.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_SWGCUIMISSIONSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_SWGCUIMISSIONSETUP_H

namespace SwgCuiMissionSetup
{
    // adds the two constructors to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone
    void installMediators();

    // CuiMissionManager::install / remove / update(deltaTime) at the places
    void installManager();
    void removeManager();
    void updateManager(float deltaTimeSeconds);
}

#endif
