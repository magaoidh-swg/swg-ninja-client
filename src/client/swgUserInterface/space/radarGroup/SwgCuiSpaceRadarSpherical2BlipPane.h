// SwgCuiSpaceRadarSpherical2BlipPane.h -- SwgCuiSpaceRadarSpherical2::BlipPane: the widget that draws the blips of the second spherical space radar.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARSPHERICAL2BLIPPANE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARSPHERICAL2BLIPPANE_H

#include "NetworkId.h"
#include "SwgCuiSpaceRadarSpherical2.h"
#include "UIWidget.h"
#include "Vector.h"

#include <map>

class ClientObject;
class Object;
class UIImage;
struct ShipDamageMessage;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiSpaceRadarSpherical2::BlipPane : public UIWidget
{
public:
    typedef std::map<NetworkId, float> DamagerMap;

    static const float BlinkTimer;                  // 3.0f   a hit keeps the blip of its attacker blinking this many more seconds (0x40400000)
    static const float MaxBlinkDuration;            // 15.0f
    static const float BlinkInterval;               // 0.2f   0x3e4ccccd: the blinking toggles this often

    BlipPane(UIImage &blipImage, UIImage &blipImageCorpse, UIImage &blipImageWaypoint, UIImage &blipImageStructure, UIImage &bracket, UIImage &blipImageGroup);

    virtual UIBaseObject *Clone() const { return nullptr; }
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &canvas) const;

    void update(float deltaSeconds);
    void onShipDamaged(const ShipDamageMessage &message);                           // damagerAdd
    void damagerAdd(const NetworkId &attacker);
    bool isDamager(const NetworkId &id) const;

    // the world position of an object as a pixel offset from the center of the pane (see SpaceRadarBlip::convertToWidgetSpace)
    bool convertToWidgetSpace(const Object *ship, Vector &widgetPosition, bool abortOutOfRange, float &targetDistance) const;
    void renderBlip(const Object *ship, UICanvas &canvas, const Vector &worldPos, float worldRadius, UIImage &blip, const UIColor &color, bool allowWaypointArrow, bool isWaypoint,
                    bool isBracket, bool isTargetGroup, bool isBlinking, bool isLargeShip) const;
    // decides whether / how an object is drawn (colour, blip image, range filter, target bracket) and draws it (and the rider of a mount)
    void renderWorldObject(const Object *ship, UICanvas &canvas, const ClientObject &object, const NetworkId &lookAtTargetGroupId) const;

    // test access
    const DamagerMap &getDamagers() const { return *m_damagers; }
    bool isBlinkEnabled() const { return m_blinkEnabled; }
    float getBlinkTime() const { return m_blinkTime; }
    UIImage &getBlipImage() const { return m_blipImage; }
    UIImage &getBlipImageCorpse() const { return m_blipImageCorpse; }
    UIImage &getBlipImageWaypoint() const { return m_blipImageWaypoint; }
    UIImage &getBlipImageStructure() const { return m_blipImageStructure; }
    UIImage &getBlipImageGroup() const { return m_blipImageGroup; }
    UIImage &getBlipImageTargetBracket() const { return m_blipImageTargetBracket; }
    static UICanvas *getMaskCanvas();               // the canvas the constructor fetched

protected:
    virtual ~BlipPane();

private:
    BlipPane();
    BlipPane(const BlipPane &);
    BlipPane &operator=(const BlipPane &);

    UIImage &m_blipImage;                           // +0x104
    UIImage &m_blipImageCorpse;                     // +0x108
    UIImage &m_blipImageWaypoint;                   // +0x10c
    UIImage &m_blipImageStructure;                  // +0x110
    UIImage &m_blipImageGroup;                      // +0x114
    UIImage &m_blipImageTargetBracket;              // +0x118
    MessageDispatch::Callback *m_callback;          // +0x11c
    DamagerMap *m_damagers;                         // +0x120
    float m_blinkInterval;                          // +0x124
    float m_blinkTime;                              // +0x128
    bool m_blinkEnabled;                            // +0x12c
};

#endif
