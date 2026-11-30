// SwgCuiSpaceRadarPlanar.h -- the planar space radar ("radarPlanar"): every object in the radar range is a head image (a dot) at its place on a plane that is rotated 30 degrees
// in yaw and pitch against the player's ship, with a tail image (a vertical line) down to the plane.  The images are drawn depth sorted through a UIGBuffer.
//
//
// Original layout (0xe4): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 Transform m_transformView (identity, then yaw 30 degrees, pitch 30 degrees) | +0xb8 float viewOffset.x (1) |
// +0xbc viewOffset.y (1) | +0xc0 viewOffset.z (0) | +0xc4 viewScale.x (page width / 2) | +0xc8 viewScale.y (page height / 2) | +0xcc viewScale.z (1) | +0xd0 set<Blip *> blip cache |
// +0xd4 map<NetworkId, Blip *> blip map | +0xd8 UIWidget *head image ("blipHead") | +0xdc UIWidget *tail image ("blipTail") | +0xe0 UIGBuffer *gbuffer.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARPLANAR_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARPLANAR_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "Transform.h"
#include "UIEventCallback.h"
#include "UITypes.h"
#include "Vector.h"

#include <map>
#include <set>

class ClientObject;
class Object;
class UIGBuffer;
class UIWidget;

class SwgCuiSpaceRadarPlanar : public CuiMediator, public UIEventCallback
{
public:
    // one tracked object: the head and tail image, how long it stays without being seen (3 seconds) and where it was (0x20 bytes)
    class Blip
    {
    public:
        explicit Blip(SwgCuiSpaceRadarPlanar &radar);
        ~Blip();
        void setVisible(bool visible);

        SwgCuiSpaceRadarPlanar *m_radar;                    // +0
        float m_decayTimer;                                 // +4
        Vector m_blipvert;                                  // +8
        bool m_unused;                                      // +0x14
        UIWidget *m_imageHead;                              // +0x18
        UIWidget *m_imageTail;                              // +0x1c
    };

    static const char *const MediatorName;                  // "SwgCuiSpaceRadarPlanar"
    static const float DecayTime;                           // 3.0f
    static const float ViewAngle;                           // 0.5235988f: the 30 degrees of the yaw and the pitch of the view plane

    explicit SwgCuiSpaceRadarPlanar(UIPage &page);

    virtual void update(float deltaTimeSecs);

    void resetViewInfo();                                   // view offset (1, 1, 0), view scale (width / 2, height / 2, 1)
    // the plane position `v` (the player's local space after the view rotation) as a pixel of the radar page
    void getViewOffset(const Vector &v, UIPoint &out) const;
    void updateBlipFor(const Object *obj, const Transform &playerTransform_o2w);   // the "player transform" is the world to object frame of the player
    void decayBlips(float timeDelta);
    void blipRelinquish(Blip *blip);
    void blipRelinquishById(const NetworkId &id);
    Blip *getBlipReference(const NetworkId &id);
    Blip *blipAcquire();

    UIWidget *newHeadImage();
    UIWidget *newTailImage();
    void deleteWidget(UIWidget *widget);

    // test / tool access
    UIGBuffer *getGBuffer() const { return m_gbuffer; }
    UIWidget *getHeadTemplate() const { return m_headImage; }
    UIWidget *getTailTemplate() const { return m_tailImage; }
    const Transform &getViewTransform() const { return m_transformView; }
    size_t getBlipCount() const { return m_blipMap->size(); }
    size_t getBlipCacheCount() const { return m_blipCache->size(); }
    Blip *findBlip(const NetworkId &id) const;
    float getViewOffsetX() const { return m_viewOffset[0]; }
    float getViewScaleX() const { return m_viewScale[0]; }
    float getViewOffsetY() const { return m_viewOffset[1]; }
    float getViewScaleY() const { return m_viewScale[1]; }

protected:
    virtual ~SwgCuiSpaceRadarPlanar();
    virtual void performActivate();                         // slot 9
    virtual void performDeactivate();                       // slot 10

private:
    SwgCuiSpaceRadarPlanar();
    SwgCuiSpaceRadarPlanar(const SwgCuiSpaceRadarPlanar &);
    SwgCuiSpaceRadarPlanar &operator=(const SwgCuiSpaceRadarPlanar &);

    UIWidget *duplicate(const UIWidget *source);

    Transform m_transformView;                              // +0x88
    float m_viewOffset[3];                                  // +0xb8
    float m_viewScale[3];                                   // +0xc4
    std::set<Blip *> *m_blipCache;                          // +0xd0
    std::map<NetworkId, Blip *> *m_blipMap;                 // +0xd4
    UIWidget *m_headImage;                                  // +0xd8
    UIWidget *m_tailImage;                                  // +0xdc
    UIGBuffer *m_gbuffer;                                   // +0xe0
};

#endif
