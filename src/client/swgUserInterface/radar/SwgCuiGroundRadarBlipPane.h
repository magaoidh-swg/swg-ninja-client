// SwgCuiGroundRadarBlipPane.h -- SwgCuiGroundRadar::BlipPane: the layer of the ground radar that draws the blips (the round markers of creatures, players, corpses,
// structures, group members and waypoints, the target brackets and the con-mode rings) and remembers where it drew them for the tooltip.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADARBLIPPANE_H
#define SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADARBLIPPANE_H

#include "NetworkId.h"
#include "SwgCuiGroundRadar.h"
#include "UIWidget.h"
#include "Vector.h"

class ClientObject;
class UIImage;

class SwgCuiGroundRadar::BlipPane : public UIWidget
{
public:
    BlipPane(const CuiWidgetGroundRadar &groundRadar, UIImage &blip, UIImage &blipCorpse, UIImage &blipWaypoint, UIImage &blipStructure, UIImage &bracket, UIImage &blipGroup,
             UIImage &blipRing, WaypointPane &waypointPane, bool conMode);

    virtual UIBaseObject *Clone() const { return nullptr; }
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &canvas) const;

    void setConMode(bool conMode) { m_conMode = conMode; }
    bool getConMode() const { return m_conMode; }
    void resetSearchCache() const;

    // world x / z -> blip pane space (the rotation by the radar angle, scaled to pixels).  With abortOutOfRange an object outside the radar circle leaves
    // x / y as the offset from the center and returns false; otherwise it is pulled to 90% of the range.  m_cosAngle / m_sinAngle must be current (Render sets them).
    bool convertToWidgetSpace(const Vector &radarCenter, float &x, float &y, bool abortOutOfRange) const;
    // draws one blip, or, outside the range, queues an arrow on the waypoint pane (when allowed) and registers the tooltip hit rectangle
    void renderBlip(ClientObject const &object, UICanvas &canvas, const Vector &worldPos, float worldRadius, UIImage &blip, const UIColor &color, bool allowWaypointArrow,
                    bool isWaypoint, bool isBracket, bool isTargetGroup, bool isRing) const;
    // decides whether / how an object is drawn (colour, blip image, range filter, bracket / ring) and draws it (and the rider of a mount)
    void renderWorldObject(UICanvas &canvas, const ClientObject &object, const NetworkId &lookAtTargetGroupId) const;
    // the object whose blip rectangle contains `point` (world coordinates of the page), and its colour
    const ClientObject *getToolTipObjectAtPoint(const UIPoint &point, UIColor &color) const;

    // the current angle terms (Render computes them from the radar angle)
    void setAngleTerms(float cosAngle, float sinAngle) const { m_cosAngle = cosAngle; m_sinAngle = sinAngle; }
    float getCosAngle() const { return m_cosAngle; }
    float getSinAngle() const { return m_sinAngle; }

    // test access to the process-wide state of the translation unit (the object cache and the tooltip rectangles)
    static size_t getCachedObjectCount();
    static size_t getTooltipEntryCount();
    static void clearStaticStateForTest();

protected:
    virtual ~BlipPane();

private:
    BlipPane(const BlipPane &);
    BlipPane &operator=(const BlipPane &);

    const CuiWidgetGroundRadar &m_groundRadar;     // +104
    UIImage &m_blipImage;                          // +108
    UIImage &m_blipImageCorpse;                    // +10c
    UIImage &m_blipImageWaypoint;                  // +110
    UIImage &m_blipImageStructure;                 // +114
    UIImage &m_blipImageGroup;                     // +118
    UIImage &m_blipImageRing;                      // +11c
    UIImage &m_blipImageTargetBracket;             // +120
    WaypointPane &m_waypointPane;                  // +124
    mutable float m_cosAngle;                      // +128
    mutable float m_sinAngle;                      // +12c
    bool m_conMode;                                // +130
};

#endif
