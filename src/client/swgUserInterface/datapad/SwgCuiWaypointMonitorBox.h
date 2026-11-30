// SwgCuiWaypointMonitorBox.h -- the waypoint monitor box of the heads-up display: a page ("comp") holding one SwgCuiWaypointMonitor per active waypoint, rebuilt when
// the player's waypoints or the activation of a waypoint change, and a context menu that switches single waypoints on and off.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UIPage * "comp" | +0x8c UIPage * "sample" (the template of one monitor; attached once) | +0x90
//   std::vector<SwgCuiWaypointMonitor *> * | +0x94 MessageDispatch::Callback * | +0x98 bool dirty | +0x9c int / +0xa0 int (the minimum size of the page) | +0xa4 UIOpacityEffector *
//   "effectorFadeIn"  (sizeof 0xa8)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIWAYPOINTMONITORBOX_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIWAYPOINTMONITORBOX_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <vector>

namespace MessageDispatch { class Callback; }
class ClientWaypointObject;
class PlayerObject;
class SwgCuiWaypointMonitor;
class UIBaseObject;
class UIPage;

class SwgCuiWaypointMonitorBox : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "WS_WaypointMonitorBox"
    static const char *const PagePath;           // "/pda.waypointMon"

    explicit SwgCuiWaypointMonitorBox(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);   // the context request opens the menu of the waypoints of this planet
    virtual void OnPopupMenuSelection(UIWidget *context);              // the chosen waypoint is switched
    virtual bool close();                                              // slot 2: the monitor is switched off in the preferences
    virtual void update(float deltaTimeSecs);                          // slot 4: a pending change rebuilds the monitors

    void rebuild();
    bool isDirty() const { return m_dirty; }
    const std::vector<SwgCuiWaypointMonitor *> &getMonitors() const { return *m_monitors; }
    UIPage *getComp() const { return m_comp; }
    UIPage *getSample() const { return m_sample; }

protected:
    virtual ~SwgCuiWaypointMonitorBox();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiWaypointMonitorBox();
    SwgCuiWaypointMonitorBox(const SwgCuiWaypointMonitorBox &);
    SwgCuiWaypointMonitorBox &operator=(const SwgCuiWaypointMonitorBox &);

    void onWaypointsChanged(const PlayerObject &player);               // marks the box dirty
    void onActivatedChanged(const ClientWaypointObject &waypoint);     // marks the box dirty

    UIPage *m_comp;                                                    // +0x88
    UIPage *m_sample;                                                  // +0x8c
    std::vector<SwgCuiWaypointMonitor *> *m_monitors;                  // +0x90
    MessageDispatch::Callback *m_callback;                             // +0x94
    bool m_dirty;                                                      // +0x98
    int m_minimumWidth;                                                // +0x9c
    int m_minimumHeight;                                               // +0xa0
    UIBaseObject *m_effectorFadeIn;                                    // +0xa4
};

#endif
