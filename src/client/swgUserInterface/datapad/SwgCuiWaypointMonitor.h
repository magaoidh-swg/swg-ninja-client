// SwgCuiWaypointMonitor.h -- one entry of the waypoint monitor on the heads-up display: the name and the distance of an active waypoint, an arrow that points at it and
// the waypoint icon shown when it is in front of the camera.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UIText * "textName" | +0x8c UIText * "textDistance" | +0x90 UIImage * "arrow" | +0x94 UIImage * "waypoint"
//   | +0x98 MessageDispatch::Callback * (allocated and never connected) | +0x9c NetworkId * (the waypoint, heap) | +0xa0 int last distance (-1) | +0xa4 float seconds since the
//   last text update  (sizeof 0xa8)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIWAYPOINTMONITOR_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIWAYPOINTMONITOR_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

namespace MessageDispatch { class Callback; }
class UIImage;
class UIPage;
class UIText;

class SwgCuiWaypointMonitor : public CuiMediator, public UIEventCallback
{
public:
    SwgCuiWaypointMonitor(UIPage &page, const NetworkId &waypoint);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);   // a double click on the page switches the waypoint off
    virtual void update(float deltaTimeSecs);                          // slot 4: the elapsed time grows, updateWaypoint(elapsed)

    void setWaypoint(const NetworkId &waypoint);                       // remembers the waypoint and refreshes with an elapsed time of 100 seconds
    const NetworkId &getWaypoint() const { return *m_waypointId; }
    int getLastDistance() const { return m_lastDistance; }
    UIText *getTextName() const { return m_textName; }
    UIText *getTextDistance() const { return m_textDistance; }
    UIImage *getArrow() const { return m_arrow; }
    UIImage *getWaypointIcon() const { return m_waypointIcon; }

protected:
    virtual ~SwgCuiWaypointMonitor();
    virtual void performActivate();                                    // slot 9: updating on, refresh
    virtual void performDeactivate();                                  // slot 10: updating off

private:
    SwgCuiWaypointMonitor();
    SwgCuiWaypointMonitor(const SwgCuiWaypointMonitor &);
    SwgCuiWaypointMonitor &operator=(const SwgCuiWaypointMonitor &);

    void updateWaypoint(float elapsed);

    UIText *m_textName;                                                // +0x88
    UIText *m_textDistance;                                            // +0x8c
    UIImage *m_arrow;                                                  // +0x90
    UIImage *m_waypointIcon;                                           // +0x94
    MessageDispatch::Callback *m_callback;                             // +0x98
    NetworkId *m_waypointId;                                           // +0x9c
    int m_lastDistance;                                                // +0xa0
    float m_elapsed;                                                   // +0xa4
};

#endif
