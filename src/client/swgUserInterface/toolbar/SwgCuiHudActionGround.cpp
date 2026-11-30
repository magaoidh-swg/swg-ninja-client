// SwgCuiHudActionGround.cpp -- see SwgCuiHudActionGround.h.
#include "SwgCuiHudActionGround.h"

#include "SwgCuiHudWindowManagerGround.h"
#include "UnicodeUtils.h"
#include "NetworkId.h"

#include <cstdlib>
#include <sstream>
#include <vector>

const char *const SwgCuiHudActionGround::s_actionIds[7] = {
    "showSurvey", "survey", "shipChoose", "shipView", "droidCommand", "spawnGroupLootLottery", "closeGroupLootLottery" };

namespace
{
    // splits the parameter string at white space; each token becomes a NetworkId through NetworkId(std::string) (sscanf "%I64i")
    std::vector<NetworkId> parseIds(const Unicode::String &params)
    {
        std::vector<NetworkId> ids;
        std::istringstream in(Unicode::wideToNarrow(params));
        std::string token;
        while (in >> token)
            ids.push_back(NetworkId(token));
        return ids;
    }

    // droidCommand / spawnGroupLootLottery / closeGroupLootLottery convert the whole parameter string (narrowed, then NetworkId(std::string)), without a split
    NetworkId wholeId(const Unicode::String &params)
    {
        return NetworkId(Unicode::wideToNarrow(params));
    }
}

SwgCuiHudActionGround::SwgCuiHudActionGround(SwgCuiHudWindowManagerGround &windowManager)
: m_windowManager(&windowManager),
  m_baseRouter(nullptr)
{
    for (int i = 0; i < 7; ++i)
        SwgCuiToolbarHost::addAction(s_actionIds[i], this);
}

SwgCuiHudActionGround::~SwgCuiHudActionGround()
{
    SwgCuiToolbarHost::removeAction(this);
}

bool SwgCuiHudActionGround::performAction(const std::string &id, const Unicode::String &params) const
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (id == s_actionIds[1])
    {
        if (host.doSurvey)
            host.doSurvey();
        else
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudActionGround: survey (CuiSurveyManager::doSurvey; hook not installed)");
        return true;
    }
    if (id == s_actionIds[2])
    {
        // the nearest space terminal within 16 metres of the player: ask the server (message 0x41c) and open the ship choose window
        if (!host.findClosestSpaceTerminal)
        {
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudActionGround: shipChoose needs the player and the world (findClosestSpaceTerminal hook not installed)");
            return true;
        }
        NetworkId terminal;
        const SwgCuiToolbarHost::Services::SpaceTerminalSearch found = host.findClosestSpaceTerminal(16.0f, terminal);
        if (found == SwgCuiToolbarHost::Services::STS_found)
        {
            if (host.sendSpaceTerminalRequest)
                host.sendSpaceTerminalRequest(terminal);            // controller message 0x41c, flags 0x83 (only when the player has a controller)
            SwgCuiHudWindowManagerGround::spawnShipChoose(terminal);
        }
        else if (found == SwgCuiToolbarHost::Services::STS_none && host.sendFakeSystemMessage)
            host.sendFakeSystemMessage(Unicode::narrowToWide("You must be near a terminal to do this."));
        return true;                                                // STS_noPlayer: nothing else happens
    }
    if (id == s_actionIds[3])
    {
        const std::vector<NetworkId> ids = parseIds(params);
        if (ids.size() == 2)
            SwgCuiHudWindowManagerGround::spawnShipView(ids[0], ids[1]);
        return true;
    }
    if (id == s_actionIds[4])
    {
        SwgCuiHudWindowManagerGround::spawnDroidCommand(wholeId(params));
        return true;
    }
    if (id == s_actionIds[5])
    {
        m_windowManager->spawnGroupLootLottery(wholeId(params));
        return true;
    }
    if (id == s_actionIds[6])
    {
        m_windowManager->closeGroupLootLottery(wholeId(params));
        return true;
    }
    // the base class router (the hot key actions, "showSurvey" among them)
    if (m_baseRouter)
        return m_baseRouter->performAction(id, params);
    SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudActionGround: the SwgCuiHudAction base performAction is not reconstructed");
    return false;
}
