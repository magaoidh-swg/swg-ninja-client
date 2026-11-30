// SwgCuiHudAction.h -- the base of the HUD action handlers: the CuiAction that registers the ~80 named actions of the HUD (window toggles, targeting, chat starters ...) with the
// CuiActionManager and routes them in performAction.  SwgCuiHudActionGround derives from it in the original; here the ground handler delegates to it (setBaseRouter), so the
// ground handler keeps its documented 7-id registration when it is used alone.
//
// Implemented routes: the window toggles that the CuiMediatorFactory serves (notepad, persistentMessageBrowser / Composer, chatRoomBrowser,
// options, skills, dataPad, debugPrint, missionBrowser, netStatus, expMonitor, waypointMonitor, questJournal, ticketPurchase, keymap), toggleHud, inventoryClose (the inventory window),
// community / characterSheet (the window manager's spawn helpers through SwgCuiToolbarHost::toggleHudWindow), the targeting routes (untarget,
// targetSelf, targetAtCursor / targetAtCursorStop), radialMenu, defaultAction and examine (the object the parameter names, SwgCuiHudServices::findActionObject).
// Every other id of the original is registered like the original and answers false with an UNIMPLEMENTED report.
// "harvester" is not registered here: SwgCuiResourceSetup registers the CuiAction of that id (a router branch of
// the original) and a second registration of an id is ignored by the CuiActionManager.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIHUDACTION_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIHUDACTION_H

#include "SwgCuiToolbarHost.h"

#include <string>
#include <vector>

class SwgCuiHud;
class SwgCuiHudWindowManager;

class SwgCuiHudAction : public SwgCuiToolbarHost::Action
{
public:
    SwgCuiHudAction(SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager);          // registers the ids
    virtual ~SwgCuiHudAction();                                                       // removes them again

    // the ids of in registration order (no "harvester", see above)
    static const std::vector<std::string> &getActionIds();

    virtual bool performAction(const std::string &id, const Unicode::String &params) const;

    SwgCuiHud *getHud() const { return m_hud; }
    SwgCuiHudWindowManager *getWindowManager() const { return m_windowManager; }

private:
    SwgCuiHudAction(const SwgCuiHudAction &);
    SwgCuiHudAction &operator=(const SwgCuiHudAction &);

    SwgCuiHud *m_hud;                                                                 // +4
    SwgCuiHudWindowManager *m_windowManager;                                          // the window manager of the HUD (the original reads hud +0x1a4)
};

#endif
