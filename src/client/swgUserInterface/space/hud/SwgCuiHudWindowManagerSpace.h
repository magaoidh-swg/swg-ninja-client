// SwgCuiHudWindowManagerSpace.h -- the space HUD window manager: SwgCuiHudWindowManager plus the space radar, the all-targets overlay, the ship reticle, the fly out page, the
// group window and the missile count of the HUD page, the ship component detail / hyperspace map windows, and the two space debug windows.
//
// Original layout (0x78 bytes): SwgCuiHudWindowManager 0x68 | +68 SwgCuiSpaceRadar * ("RadarPage") | +6c SwgCuiSpaceFlyOutPage * ("FlyOut") | +70 SwgCuiShipReticle * ("ShipReticle") |
//   +74 SwgCuiSpaceMissileCount * ("MissileCount").  The all-targets overlay ("AllTargets") and the group window ("GroupStatus") are added to the workspace and not kept.
// The radar, all-targets, fly out and group mediators belong to other libraries (space/radarGroup and space/allTargets): they are created through
// SpaceHud::Host::createHudMediator and the window manager works without them (each missing one is reported once).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUIHUDWINDOWMANAGERSPACE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUIHUDWINDOWMANAGERSPACE_H

#include "SwgCuiHudWindowManager.h"

class CuiMediator;
class CuiWorkspace;
class NetworkId;
class SwgCuiShipReticle;
class SwgCuiSpaceMissileCount;
class UIPage;

class SwgCuiHudWindowManagerSpace : public SwgCuiHudWindowManager
{
public:
    SwgCuiHudWindowManagerSpace(CuiMediator &hud, CuiWorkspace &workspace);
    virtual ~SwgCuiHudWindowManagerSpace();

    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    using SwgCuiHudWindowManager::update;                                         // slot 2 is the base update

    static void spawnShipComponentDetail(const NetworkId &ship);
    static void spawnHyperspaceMap();
    void setReticleVisible(bool visible);

    CuiMediator *getRadar() const { return m_radar; }
    CuiMediator *getFlyOut() const { return m_flyOut; }
    SwgCuiShipReticle *getShipReticle() const { return m_shipReticle; }
    SwgCuiSpaceMissileCount *getMissileCount() const { return m_missileCount; }
    CuiMediator *getAllTargets() const { return m_allTargets; }
    CuiMediator *getGroup() const { return m_group; }

private:
    SwgCuiHudWindowManagerSpace(const SwgCuiHudWindowManagerSpace &);
    SwgCuiHudWindowManagerSpace &operator=(const SwgCuiHudWindowManagerSpace &);

    CuiMediator *m_radar;                                                         // +68
    CuiMediator *m_flyOut;                                                        // +6c
    SwgCuiShipReticle *m_shipReticle;                                             // +70
    SwgCuiSpaceMissileCount *m_missileCount;                                      // +74
    CuiMediator *m_allTargets;                                                    // not kept by the original (workspace only)
    CuiMediator *m_group;                                                         // not kept by the original (workspace only)
};

#endif
