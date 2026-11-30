// CuiServiceBindings.h -- binds the customer service listener and the knowledge base manager into the places of the client that call them, and gives CustomerServiceManager
// (src/client/game/community) its production Host.
//
#ifndef SWG_CLIENT_CUIGAME_SERVICE_CUISERVICEBINDINGS_H
#define SWG_CLIENT_CUIGAME_SERVICE_CUISERVICEBINDINGS_H

#include "CustomerServiceManager.h"

class ConfigFile;

namespace CuiServiceBindings
{
    // The config file the production Host answers getConfigKeyInt from (null: every key has its default).  Not owned.
    void setConfigFile(const ConfigFile *config);

    // The production Host of CustomerServiceManager (a function-static instance).
    CustomerServiceManager::Host &getProductionHost();

    // CuiManagerManager steps: install, remove, and the knowledge base option provider.
    void bindManagerManagerSteps();

    // CustomerServiceManager::setHost(production host) when no host is set yet.
    void bindCustomerServiceHost();

    // the install step: bindCustomerServiceHost, then CustomerServiceManager::install unless it is installed.
    void installCustomerServiceManager();

    // the per-frame step: CustomerServiceManager::alter(deltaTime) when installed.
    void alterCustomerServiceManager(float deltaTime);
}

#endif
