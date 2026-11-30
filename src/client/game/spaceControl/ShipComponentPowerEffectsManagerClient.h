// ShipComponentPowerEffectsManagerClient.h -- the sounds played when a ship component is powered up or knocked out.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_SHIPCOMPONENTPOWEREFFECTSMANAGERCLIENT_H
#define SWG_CLIENT_GAME_SPACECONTROL_SHIPCOMPONENTPOWEREFFECTSMANAGERCLIENT_H

#include <string>

class ShipObject;

class ShipComponentPowerEffectsManagerClient
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static void playEnableEffect(ShipObject &ship, int chassisSlot);
    static void playDisableEffect(ShipObject &ship, int chassisSlot);

    // the sound name of a component type of the ship (disableEnable true = the disabled sound, false = the enabled sound); empty when none
    static const std::string &findSoundNameForComponent(const ShipObject &ship, int componentType, bool disableEnable);
    static const std::string &findSoundNameForSlot(const ShipObject &ship, int chassisSlot, bool disableEnable);
    // the number of loaded rows (tests)
    static int getRowCount();

private:
    ShipComponentPowerEffectsManagerClient();
};

#endif
