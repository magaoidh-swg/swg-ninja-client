// SpaceNavigationBindings.cpp -- the links of the space navigation package to the rest of the client.
//   * the ten space command functions of CommandCppFuncs (SpaceCommandHandlers, bound under their original addresses);
//   * the "nebula" console parser below the default command parser (SwgCuiCommandParserDefault adds it beside the ship and chat room parsers);
//   * after the HUD bound its router (ClientScreenHosts::installAfterGame) the zone map branches of SwgCuiHudAction::performAction: "planetMap" while the player is in a ship and
//     "spaceZoneMap" (SwgCuiSpaceNavigationSetup::routeAction).
// Installed by ClientScreenHosts::installAll beside the host list (the host count of the tests stays 16) and installAfterGame.
#include "ScreenHostsInternal.h"

#include "CommandParser.h"
#include "SpaceCommandHandlers.h"
#include "SwgCuiCommandParserDefault.h"
#include "SwgCuiCommandParserNebula.h"
#include "SwgCuiSpaceNavigationSetup.h"
#include "SwgCuiToolbarHost.h"

#include <functional>
#include <vector>

namespace
{
    bool s_installed = false;
    bool s_routesWrapped = false;
    std::function<bool(const std::string &, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *)> s_previousRoute;
    std::function<std::vector<CommandParser *>()> s_previousSubParsers;
}

void ScreenHostsInternal::installSpaceNavigation()
{
    if (s_installed)
        return;
    SpaceCommandHandlers::install();
    SwgCuiCommandParserDefault::Host &parserHost = SwgCuiCommandParserDefault::host();
    s_previousSubParsers = parserHost.createSubParsers;
    parserHost.createSubParsers = []()
    {
        std::vector<CommandParser *> parsers = s_previousSubParsers ? s_previousSubParsers() : std::vector<CommandParser *>();
        parsers.push_back(new SwgCuiCommandParserNebula);                                  // added by the default parser constructor
        return parsers;
    };
    s_installed = true;
}

void ScreenHostsInternal::removeSpaceNavigation()
{
    if (!s_installed)
        return;
    SwgCuiCommandParserDefault::host().createSubParsers = s_previousSubParsers;
    s_previousSubParsers = nullptr;
    SpaceCommandHandlers::remove();
    s_installed = false;
}

bool ScreenHostsInternal::isSpaceNavigationInstalled() { return s_installed && SpaceCommandHandlers::isInstalled(); }

void ScreenHostsInternal::installSpaceNavigationRoutes()
{
    if (s_routesWrapped)
        return;
    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    s_previousRoute = services.routeAction;
    s_routesWrapped = true;
    services.routeAction = [](const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager) -> bool
    {
        if (SwgCuiSpaceNavigationSetup::routeActionLive(id, params))
            return true;
        return s_previousRoute ? s_previousRoute(id, params, hud, windowManager) : false;
    };
}

void ScreenHostsInternal::removeSpaceNavigationRoutes()
{
    if (!s_routesWrapped)
        return;
    SwgCuiToolbarHost::services().routeAction = s_previousRoute;
    s_previousRoute = nullptr;
    s_routesWrapped = false;
}

bool ScreenHostsInternal::isSpaceNavigationRoutesInstalled() { return s_routesWrapped; }
