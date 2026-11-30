// SpaceRuntimeHosts.cpp -- the CuiSystemMessageManager::sendFakeSystemMessage seams of the ship and the space controllers.
//
#include "ScreenHostsInternal.h"

#include "CuiSystemMessageManager.h"
#include "ShipObjectExternals.h"
#include "SpaceControlExternals.h"

namespace
{
    bool s_installed = false;
    void (*s_previousShip)(const Unicode::String &) = nullptr;
    void (*s_previousControl)(SpaceControlExternals::SystemMessage, const Unicode::String &) = nullptr;

    void shipSendSystemMessage(const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text, false); }
    void controlSendSystemMessage(SpaceControlExternals::SystemMessage, const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text, false); }
}

void ScreenHostsInternal::installSpaceRuntimeHosts()
{
    if (s_installed)
        return;
    s_previousShip = ShipObjectExternals::hooks().sendSystemMessage;
    s_previousControl = SpaceControlExternals::hooks().sendSystemMessage;
    ShipObjectExternals::hooks().sendSystemMessage = &shipSendSystemMessage;
    SpaceControlExternals::hooks().sendSystemMessage = &controlSendSystemMessage;
    s_installed = true;
}

void ScreenHostsInternal::removeSpaceRuntimeHosts()
{
    if (!s_installed)
        return;
    if (ShipObjectExternals::hooks().sendSystemMessage == &shipSendSystemMessage)
        ShipObjectExternals::hooks().sendSystemMessage = s_previousShip;
    if (SpaceControlExternals::hooks().sendSystemMessage == &controlSendSystemMessage)
        SpaceControlExternals::hooks().sendSystemMessage = s_previousControl;
    s_previousShip = nullptr;
    s_previousControl = nullptr;
    s_installed = false;
}

bool ScreenHostsInternal::isSpaceRuntimeHostsInstalled() { return s_installed; }
