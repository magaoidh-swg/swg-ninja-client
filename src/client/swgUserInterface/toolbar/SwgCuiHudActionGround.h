// SwgCuiHudActionGround.h -- the ground HUD actions.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIHUDACTIONGROUND_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIHUDACTIONGROUND_H

#include "SwgCuiToolbarHost.h"

class SwgCuiHudWindowManagerGround;

class SwgCuiHudActionGround : public SwgCuiToolbarHost::Action
{
public:
    explicit SwgCuiHudActionGround(SwgCuiHudWindowManagerGround &windowManager);   // registers the action ids
    virtual ~SwgCuiHudActionGround();

    // the ids this class answers (in registration order of the constructor; the first, is handled by the base)
    static const char *const s_actionIds[7];

    virtual bool performAction(const std::string &id, const Unicode::String &params) const;

    // the base class router (SwgCuiHudAction) that the original reaches through inheritance; an id that is not one of the ground ids goes to it.  Not owned.
    void setBaseRouter(const SwgCuiToolbarHost::Action *router) { m_baseRouter = router; }
    const SwgCuiToolbarHost::Action *getBaseRouter() const { return m_baseRouter; }

private:
    SwgCuiHudWindowManagerGround *m_windowManager;
    const SwgCuiToolbarHost::Action *m_baseRouter;
};

#endif
