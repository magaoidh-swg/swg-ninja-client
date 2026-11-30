// ShipTurretCamera.h -- the camera of a gunner: it sits on the "turretcamera1" hardpoint of the muzzle object of the gunner's turret and trails behind it by a zoom.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_SHIPTURRETCAMERA_H
#define SWG_CLIENT_GAME_SPACECONTROL_SHIPTURRETCAMERA_H

#include "GameCamera.h"
#include "Transform.h"
#include "Watcher.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MessageQueue;

#pragma pack(push, 4)
class ShipTurretCamera : public GameCamera
{
public:
    ShipTurretCamera();
    virtual ~ShipTurretCamera();

    virtual void setActive(bool active);
    virtual float alter(float elapsedTime);

    void setMessageQueue(const MessageQueue *queue) { m_queue = queue; }
    void setTarget(Object *object);
    const Object *getTarget() const { return m_target.getPointer(); }

    // the muzzle object of the turret the creature (the gunner) sits in, with its "turretcamera1" hardpoint transform; NULL when there is none
    static Object *findTurretMuzzleObject(Object *target, Transform &cameraTransform);

    // state accessors (tests)
    const std::vector<float> &getZoomSettings() const { return *m_zoomSettingList; }
    int getZoomSetting() const { return m_zoomSetting; }
    float getZoom() const { return m_zoom; }
    float getCurrentZoom() const { return m_currentZoom; }
    const Object *getTurretTarget() const { return m_turretTarget.getPointer(); }
    const Transform &getCameraTransform() const { return m_cameraTransform; }

private:
    ShipTurretCamera(const ShipTurretCamera &);
    ShipTurretCamera &operator=(const ShipTurretCamera &);

    void setDustEnabled(bool dustEnabled);

    const MessageQueue *m_queue;                  // +0x248
    ConstWatcher<Object> m_target;                // +0x24c
    ConstWatcher<Object> m_turretTarget;          // +0x254
    Transform m_cameraTransform;                  // +0x25c
    Object *m_dustObject;                         // +0x28c
    std::vector<float> *m_zoomSettingList;        // +0x290
    int m_zoomSetting;                            // +0x294
    float m_zoom;                                 // +0x298
    float m_currentZoom;                          // +0x29c
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(ShipTurretCamera) == 0x2a0, "ShipTurretCamera is 0x2a0 bytes");

#endif
