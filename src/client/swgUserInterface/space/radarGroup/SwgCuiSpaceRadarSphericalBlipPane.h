// SwgCuiSpaceRadarSphericalBlipPane.h -- SwgCuiSpaceRadarSpherical::BlipPane: the widget that draws the blips of the first spherical space radar.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARSPHERICALBLIPPANE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARSPHERICALBLIPPANE_H

#include "NetworkId.h"
#include "SwgCuiSpaceRadarSpherical.h"
#include "UIWidget.h"
#include "Vector.h"

#include <cstddef>
#include <map>

class ClientObject;
class Object;
class UIImage;
struct ShipDamageMessage;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiSpaceRadarSpherical::BlipPane : public UIWidget
{
public:
    typedef std::map<NetworkId, float> DamagerMap;

    static const float BlinkTimer;                  // 3.0f   a hit keeps the blip of its attacker blinking this many more seconds
    static const float MaxBlinkDuration;            // 15.0f
    static const float BlinkInterval;               // 0.2f   0x3e4ccccd: the blinking toggles this often
    static const float SearchInterval;              // 0.5f  0x3f000000: the objects around the ship are searched again this often

    BlipPane(UIImage &blipImage, UIImage &blipImageCorpse, UIImage &blipImageWaypoint, UIImage &blipImageStructure, UIImage &bracket, UIImage &blipImageGroup);

    virtual UIBaseObject *Clone() const { return nullptr; }
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &canvas) const;

    void update(float deltaSeconds);
    void onShipDamaged(const ShipDamageMessage &message);                           // damagerAdd
    void damagerAdd(const NetworkId &attacker);
    bool isDamager(const NetworkId &id) const;

    bool convertToWidgetSpace(const Object *ship, Vector &widgetPosition, bool abortOutOfRange, float &targetDistance) const;
    void renderBlip(const Object *ship, UICanvas &canvas, const Vector &worldPos, float worldRadius, UIImage &blip, const UIColor &color, bool allowWaypointArrow, bool isWaypoint,
                    bool isBracket, bool isTargetGroup, bool isBlinking, bool isLargeShip) const;
    // decides whether / how an object is drawn (colour, blip image, range filter, target / mission critical bracket) and draws it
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
    // the statics of the translation unit
    static float getSearchTimer();                  // the seconds since the last search (the update adds the frame time)
    static size_t getGroupMemberCount();            // the map: the group's members and their ships, true for the leader (and the leader's ship)
    static bool findGroupMember(const NetworkId &id, bool &isLeader);
    static size_t getSearchedObjectCount();         // the vector: the ids of the last search
    static size_t getDrawListCount();               // the map at as the last Render left it
    static void clearStaticStateForTest();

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
