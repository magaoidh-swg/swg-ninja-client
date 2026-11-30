// SwgCuiHudActionSpace.cpp -- see SwgCuiHudActionSpace.h.
#include "SwgCuiHudActionSpace.h"

#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "SpaceHudHost.h"
#include "SwgCuiHudWindowManagerSpace.h"
#include "UnicodeUtils.h"

#include <cstdlib>

const char *const SwgCuiHudActionSpace::s_actionIds[12] = {
    "spaceConversation",
    "dogfightTauntPlayer",
    "autopilotLevelShip",
    "onPointerToggled",
    "boosterToggleDown",
    "boosterToggleUp",
    "weaponGroupAssignment",
    "shipComponentDetail",
    "hyperspaceMap",
    "targetLockDown",
    "targetLockUp",
    "spaceTargetStationAndComm"
};

namespace
{
    SpaceHud::Host &h() { return SpaceHud::host(); }

    // the white space of the parameter tokens (L" \n\r\t")
    const Unicode::unicode_char_t cs_whitespace[] = { ' ', '\n', '\r', '\t', 0 };

    enum Id { I_spaceConversation, I_dogfightTauntPlayer, I_autopilotLevelShip, I_onPointerToggled, I_boosterToggleDown, I_boosterToggleUp,
              I_weaponGroupAssignment, I_shipComponentDetail, I_hyperspaceMap, I_targetLockDown, I_targetLockUp, I_spaceTargetStationAndComm };

    // the system messages of the space interaction / weapon group tables (StringIds)
    void systemMessage(const char *table, const char *key)
    {
        h().sendSystemMessage(h().localize(table, key));                        // CuiSystemMessageManager::sendFakeSystemMessage(text, 0)
    }
}

SwgCuiHudActionSpace::SwgCuiHudActionSpace(SwgCuiHudWindowManagerSpace *windowManager)
: m_windowManager(windowManager),
  m_baseRouter(nullptr),
  m_boosterTimeStamp(0),
  m_targetLockTimeStamp(0)
{
    for (int i = 0; i < 12; ++i)
        SwgCuiToolbarHost::addAction(s_actionIds[i], this);                     // CuiActionManager::addAction(id, this, 0)
}

SwgCuiHudActionSpace::~SwgCuiHudActionSpace()
{
    SwgCuiToolbarHost::removeAction(this);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHudActionSpace::dogfightTaunt(const Unicode::String &params) const
{
    // "<target id> <value> <text>": the first two white space tokens, the rest of the line after the second one
    size_t end = 0;
    Unicode::String first;
    Unicode::getFirstToken(params, 0, end, first, cs_whitespace);
    const NetworkId target(Unicode::wideToNarrow(first));                       // NetworkId(std::string)
    Unicode::String second;
    Unicode::getFirstToken(params, end, end, second, cs_whitespace);
    const size_t textStart = end + 1;                                           // npos + 1 == 0: the whole line (as the original)
    const Unicode::String text = textStart <= params.size() ? params.substr(textStart) : Unicode::String();     // params, end + 1, npos
    const int value = std::atoi(Unicode::wideToNarrow(second).c_str());         // atoi

    if (CuiMediator *const window = CuiMediatorFactory::activateInWorkspace("WS_SpaceConversation", false, true))
        h().setSpaceConversation(*window, target, text, value);
    else
        SpaceHud::unimplemented("SwgCuiHudActionSpace dogfightTauntPlayer: the WS_SpaceConversation window is not registered");
    if (SpaceHud::ObjectHandle const player = h().getPlayer())
        h().showSpatialChat(target, h().getNetworkId(player), text);            // CuiSpatialChatManager::processMessage(chat, 1, 0)
}

void SwgCuiHudActionSpace::boosterDown() const
{
    const int now = h().getTimeMs();                                            // Clock::timeMs
    if (now <= m_boosterTimeStamp)                                              // cmp eax, [this + 0x18]; jle
        return;
    SpaceHud::ObjectHandle const ship = h().getPlayerPilotedShip();
    if (!ship)
    {
        systemMessage("space/space_interaction", "booster_pilot_only");
        return;
    }
    if (!h().isSlotInstalled(ship, SpaceHud::kSlotBooster))
    {
        systemMessage("space/space_interaction", "no_booster");
        return;
    }
    if (h().isBoosterActive(ship))
        return;
    if (h().isSinglePlayer())
        h().clientSetComponentActive(ship, SpaceHud::kSlotBooster, true);
    else
        h().enqueueCommand("boosterOn", NetworkId::cms_invalid, Unicode::String());
    m_boosterTimeStamp = cs_boosterDelayMs + now;
}

void SwgCuiHudActionSpace::boosterUp() const
{
    const int now = h().getTimeMs();
    if (now <= m_boosterTimeStamp)
        return;
    SpaceHud::ObjectHandle const ship = h().getPlayerPilotedShip();
    if (!ship)
    {
        systemMessage("space/space_interaction", "booster_pilot_only");
        return;
    }
    if (!h().isBoosterActive(ship))
        return;
    m_boosterTimeStamp = now;
    if (h().isSinglePlayer())
        h().clientSetComponentActive(ship, SpaceHud::kSlotBooster, false);
    else
        h().enqueueCommand("boosterOff", NetworkId::cms_invalid, Unicode::String());    // crc("boosterOff")
}

void SwgCuiHudActionSpace::targetLockDown() const
{
    const int now = h().getTimeMs();
    if (now <= m_targetLockTimeStamp)                                           // cmp eax, [this + 0x1c]; jle
        return;
    bool locked = false;
    if (!h().getCockpitCameraLockTarget(locked))                                // false when the game camera is not a CockpitCamera
        return;
    if (!locked)
    {
        h().setCockpitCameraLockTarget(true);
        m_targetLockTimeStamp = now + cs_targetLockDelayMs;                     // now
        return;
    }
    h().setCockpitCameraLockTarget(false);                                      // a second press unlocks at once
}

void SwgCuiHudActionSpace::targetLockUp() const
{
    const int now = h().getTimeMs();
    if (now <= m_targetLockTimeStamp)                                           // a release within 250 ms of the lock keeps it
        return;
    bool locked = false;
    if (!h().getCockpitCameraLockTarget(locked))
        return;
    m_targetLockTimeStamp = now;
    h().setCockpitCameraLockTarget(false);
}

bool SwgCuiHudActionSpace::performAction(const std::string &id, const Unicode::String &params) const
{
    int which = -1;
    for (int i = 0; i < 12 && which < 0; ++i)
        if (id == s_actionIds[i])
            which = i;

    switch (which)
    {
    case I_spaceConversation:
        if (!CuiMediatorFactory::activateInWorkspace("WS_SpaceConversation", false, true))
            SpaceHud::unimplemented("SwgCuiHudActionSpace spaceConversation: the WS_SpaceConversation window is not registered");
        break;
    case I_dogfightTauntPlayer:
        dogfightTaunt(params);
        break;
    case I_autopilotLevelShip:
        if (SpaceHud::ObjectHandle const ship = h().getPlayerPilotedShip())
            h().engageAutopilotFullyLevel(ship);
        break;
    case I_onPointerToggled:
        // with the pointer released (no UI pointer mode) the cursor goes back to the screen centre
        if (!CuiManager::getPointerToggledOn())
        {
            if (CuiIoWin *const ioWin = CuiManager::getIoWin())
            {
                UIPoint center(0, 0);
                ioWin->getScreenCenter(center);
                ioWin->warpCursor(center.x, center.y);
            }
        }
        break;
    case I_boosterToggleDown:
        boosterDown();
        break;
    case I_boosterToggleUp:
        boosterUp();
        break;
    case I_weaponGroupAssignment:
        if (h().getPlayerPilotedShip())
        {
            if (!CuiMediatorFactory::findConstructor("WS_WeaponGroupAssignment"))
                SpaceHud::unimplemented("SwgCuiHudActionSpace weaponGroupAssignment: the WS_WeaponGroupAssignment window is not registered");
            CuiMediatorFactory::toggleInWorkspace("WS_WeaponGroupAssignment");
        }
        else
            systemMessage("ui_weapongroupassignment", "not_a_pilot");
        break;
    case I_shipComponentDetail:
        SwgCuiHudWindowManagerSpace::spawnShipComponentDetail(NetworkId(Unicode::wideToNarrow(params)));   // window manager
        break;
    case I_hyperspaceMap:
        if (h().getPlayerPilotedShip())
            SwgCuiHudWindowManagerSpace::spawnHyperspaceMap();
        break;
    case I_targetLockDown:
        targetLockDown();
        break;
    case I_targetLockUp:
        targetLockUp();
        break;
    case I_spaceTargetStationAndComm:
        if (SpaceHud::ObjectHandle const ship = h().getPlayerContainingShip())
        {
            if (SpaceHud::ObjectHandle const station = h().closestCapShip(ship))    // ClientShipTargeting::closestCapShip
            {
                const NetworkId stationId = h().getNetworkId(station);
                h().setLookAtTarget(h().getPlayerCreature(), stationId);
                h().enqueueCommand("comm", stationId, Unicode::String());
            }
        }
        break;
    default:
        break;
    }

    // every branch ends in the base router, whose answer is the result
    if (m_baseRouter)
        return m_baseRouter->performAction(id, params);
    return false;
}
