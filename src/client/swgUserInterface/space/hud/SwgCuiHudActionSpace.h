// SwgCuiHudActionSpace.h -- the space HUD actions: the space conversation window, the dogfight taunt, the level-ship autopilot, the pointer recentring, the booster key
// (press / release), the weapon group / component detail / hyperspace map windows, the cockpit camera's target lock key and "comm" with the nearest station.
//
// Original layout (0x20 bytes): SwgCuiHudAction 0x18 | +18 int the booster key's time stamp (Clock ms) | +1c int the target lock key's time stamp.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUIHUDACTIONSPACE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUIHUDACTIONSPACE_H

#include "SwgCuiToolbarHost.h"

class SwgCuiHudWindowManagerSpace;

class SwgCuiHudActionSpace : public SwgCuiToolbarHost::Action
{
public:
    explicit SwgCuiHudActionSpace(SwgCuiHudWindowManagerSpace *windowManager);   // registers the action ids
    virtual ~SwgCuiHudActionSpace();

    // the ids the constructor registers, in its order (the strings)
    static const char *const s_actionIds[12];

    virtual bool performAction(const std::string &id, const Unicode::String &params) const;

    void setBaseRouter(const SwgCuiToolbarHost::Action *router) { m_baseRouter = router; }
    const SwgCuiToolbarHost::Action *getBaseRouter() const { return m_baseRouter; }
    int getBoosterTimeStamp() const { return m_boosterTimeStamp; }
    int getTargetLockTimeStamp() const { return m_targetLockTimeStamp; }

    // the key repeat delays (250 ms each)
    static const int cs_boosterDelayMs = 250;
    static const int cs_targetLockDelayMs = 250;

private:
    SwgCuiHudActionSpace(const SwgCuiHudActionSpace &);
    SwgCuiHudActionSpace &operator=(const SwgCuiHudActionSpace &);

    void dogfightTaunt(const Unicode::String &params) const;
    void boosterDown() const;
    void boosterUp() const;
    void targetLockDown() const;
    void targetLockUp() const;

    SwgCuiHudWindowManagerSpace *m_windowManager;                                 // the original reads hud +0x1a4
    const SwgCuiToolbarHost::Action *m_baseRouter;                                // SwgCuiHudAction, not owned
    mutable int m_boosterTimeStamp;                                               // +18
    mutable int m_targetLockTimeStamp;                                            // +1c
};

#endif
