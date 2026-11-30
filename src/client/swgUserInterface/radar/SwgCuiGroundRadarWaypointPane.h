// SwgCuiGroundRadarWaypointPane.h -- SwgCuiGroundRadar::WaypointPane: the layer of the ground radar that draws the arrows at the edge of the radar for objects and
// waypoints that are outside its range (and the target bracket arrow).  BlipPane::renderBlip collects one Info per arrow, render draws them.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADARWAYPOINTPANE_H
#define SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADARWAYPOINTPANE_H

#include "SwgCuiGroundRadar.h"
#include "UIWidget.h"

#include <vector>

class UIImage;

class SwgCuiGroundRadar::WaypointPane : public UIWidget
{
public:
    // one arrow: its colour, the rotation (in turns) around the center of the pane and the squared distance beyond the radar range
    struct Info
    {
        Info(const UIColor &theColor, float theAngle, float theDistance, bool waypoint, bool bracket, bool group)
        : color(theColor), angle(theAngle), distance(theDistance), isWaypoint(waypoint), isBracket(bracket), isGroup(group) {}
        UIColor color;          // +0
        float angle;            // +4
        float distance;         // +8
        bool isWaypoint;        // +c
        bool isBracket;         // +d
        bool isGroup;           // +e
    };

    WaypointPane(const CuiWidgetGroundRadar &groundRadar, UIImage &arrow, UIImage &arrowWaypoint, UIImage &arrowGroup, UIImage &bracket);

    virtual UIBaseObject *Clone() const { return nullptr; }
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &canvas) const;

    void clearWaypoints();
    void addWaypoint(const Info &info);
    const std::vector<Info> &getWaypoints() const { return *m_infoVector; }

protected:
    virtual ~WaypointPane();

private:
    WaypointPane(const WaypointPane &);
    WaypointPane &operator=(const WaypointPane &);

    const CuiWidgetGroundRadar &m_groundRadar;                     // +104
    UIImage *m_arrow;                                              // +108
    UIImage *m_arrowWaypoint;                                      // +10c
    UIImage *m_arrowGroup;                                         // +110
    UIImage *m_bracket;                                            // +114
    std::vector<Info> *m_infoVector;                               // +118
};

#endif
