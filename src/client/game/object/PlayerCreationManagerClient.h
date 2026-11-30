// PlayerCreationManagerClient.h -- sets up a newly created player creature for a profession and strips its equipment.
#ifndef SWG_PLAYERCREATIONMANAGERCLIENT_H
#define SWG_PLAYERCREATIONMANAGERCLIENT_H
#include <string>
class ConfigFile;
class CreatureObject;
class PlayerCreationManagerClient
{
public:
    static void install(const ConfigFile &config);
    static bool setupPlayer(CreatureObject &creature, const std::string &profession);
    static void stripEquipment(CreatureObject &creature);
    static bool getLoadoutsEnabled();
};
#endif
