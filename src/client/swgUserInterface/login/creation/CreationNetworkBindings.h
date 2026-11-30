#ifndef SWG_CREATION_NETWORK_BINDINGS_H
#define SWG_CREATION_NETWORK_BINDINGS_H
// Install after the base viewer hooks, remove before resetting creation hosts.
namespace CreationNetworkBindings
{
    void install();
    void remove();
    bool isInstalled();
}
#endif
