// InputActivityManager.cpp -- see InputActivityManager.h.
#include "InputActivityManager.h"

#include "ClientLoginMessages.h"
#include "ExitChain.h"
#include "InstallTimer.h"
#include "IoWinManager.h"
#include "LocalMachineOptionManager.h"

namespace
{
    bool s_installed = false;
    float s_inactiveMinutes = 15.0f;                 // initial value read from the image
    InputActivityManager::Host *s_host = nullptr;
}

void InputActivityManager::setHost(Host *host) { s_host = host; }
InputActivityManager::Host *InputActivityManager::getHost() { return s_host; }

void InputActivityManager::install()
{
    InstallTimer const installTimer("InputActivityManager::install");

    s_installed = true;
    ExitChain::add(InputActivityManager::remove, "InputActivityManager::remove", 0, false);
    CurrentUserOptionManager::registerOption(s_inactiveMinutes, "ClientGame", "inactivityTimerMinutes");
    IoWinManager::registerInactivityCallback(setInactive, s_inactiveMinutes * 60.0f);
}

void InputActivityManager::remove()
{
    s_installed = false;
    IoWinManager::registerInactivityCallback(nullptr, 0.0f);
}

bool InputActivityManager::setInactive(bool const inactive)
{
    if (!s_host || !s_host->hasConnectionServerConnection())
        return false;

    GenericValueTypeMessage<bool> const message("ClientInactivityMessage", inactive);
    s_host->sendNetworkMessage(message, true);
    return true;
}

bool InputActivityManager::isInstalled() { return s_installed; }
float InputActivityManager::getInactiveMinutes() { return s_inactiveMinutes; }

void InputActivityManager::resetForTest()
{
    s_installed = false;
    s_inactiveMinutes = 15.0f;
    s_host = nullptr;
}
