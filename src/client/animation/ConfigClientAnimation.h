// ConfigClientAnimation.h -- [ClientAnimation] configuration read once at startup.
#ifndef SWG_CLIENT_ANIMATION_CONFIGCLIENTANIMATION_H
#define SWG_CLIENT_ANIMATION_CONFIGCLIENTANIMATION_H

class ConfigFile;

class ConfigClientAnimation
{
public:
    static void install(const ConfigFile *config);
    static bool getLogPriorityHandling();
    static bool getDisableCombatTrumping();
    static void setLogPriorityHandling(bool enable);     // DebugFlag write
    static void setDisableCombatTrumping(bool enable);   // DebugFlag write
};

#endif
