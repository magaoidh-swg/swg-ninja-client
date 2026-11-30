// ClientCombatManagerSupport.h -- the set of combat action names known to the client combat playback system (combat/combat_manager.iff, FORM CBTM / 0002).
//
#ifndef SWG_SHARED_GAME_PLAYER_CLIENTCOMBATMANAGERSUPPORT_H
#define SWG_SHARED_GAME_PLAYER_CLIENTCOMBATMANAGERSUPPORT_H

class CrcString;

class ClientCombatManagerSupport
{
public:
    static void install(const char *clientCombatManagerPath);
    static bool doesCombatActionNameExist(const CrcString &combatActionName);

    // test support
    static bool isInstalled();
    static int getActionCount();
    static void remove();
};

#endif
