// SwgCuiHudWindowManagerGround.h -- the ground (planet) HUD window manager: SwgCuiHudWindowManager plus the radar, all-targets, attribute modifier ("buff"), status and group
// mediators, the survey windows, the ship / droid windows and the group loot lottery windows.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIHUDWINDOWMANAGERGROUND_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIHUDWINDOWMANAGERGROUND_H

#include "SwgCuiHudWindowManager.h"

#include "NetworkId.h"

#include <map>

class SwgCuiAttributeModifiers;

class SwgCuiHudWindowManagerGround : public SwgCuiHudWindowManager
{
public:
    SwgCuiHudWindowManagerGround(CuiMediator &hud, CuiWorkspace &workspace);
    virtual ~SwgCuiHudWindowManagerGround();

    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    virtual void update();
    using SwgCuiHudWindowManager::update;                                         // update(float) stays reachable through the ground type

    void toggleSurveyWindow();
    static void spawnShipChoose(const NetworkId &terminal);
    static void spawnShipView(const NetworkId &ship, const NetworkId &owner);
    static void spawnDroidCommand(const NetworkId &droid);
    // the lottery window of a container.  When the container object is known it opens; otherwise the server is asked for it (message 0x43c) up to 0x100 times.
    void spawnGroupLootLottery(const NetworkId &container);
    void closeGroupLootLottery(const NetworkId &container);

    CuiMediator *getRadar() const { return m_radar; }
    SwgCuiAttributeModifiers *getAttributeModifiers() const { return m_attribMod; }
    // the number of pending requests for a container (the map, the original keeps it process wide)
    static int getPendingLotteryRequests(const NetworkId &container);
    static void clearPendingLotteryRequests();

private:
    CuiMediator *m_radar;                       // +0x68
    SwgCuiAttributeModifiers *m_attribMod;      // +0x6c
};

#endif
