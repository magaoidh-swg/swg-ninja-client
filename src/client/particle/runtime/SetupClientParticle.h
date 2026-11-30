// SetupClientParticle.h -- install of the clientParticle runtime.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_SETUPCLIENTPARTICLE_H
#define SWG_CLIENT_PARTICLE_RUNTIME_SETUPCLIENTPARTICLE_H

class ConfigFile;
class Object;

class SetupClientParticle
{
public:
    typedef void (*AddNotificationsFunction)(Object &object);

    static void install(const ConfigFile *config);
    static void remove();                                                         // test support: the reverse of install for the pools owned by this package
    static bool isInstalled();

    static void setAddNotificationsFunction(AddNotificationsFunction function);
    static void addNotifications(Object &object);

private:
    SetupClientParticle();
};

#endif
