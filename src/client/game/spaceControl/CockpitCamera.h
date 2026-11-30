// CockpitCamera.h -- the camera of the player's ship: first person in the cockpit (with the cockpit frame mesh around it) or third person behind the ship on a
// spring, free look with the mouse / head / POV hat, zoom steps, the rear view and the hyperspace camera offset.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_COCKPITCAMERA_H
#define SWG_CLIENT_GAME_SPACECONTROL_COCKPITCAMERA_H

#include "GameCamera.h"
#include "Transform.h"
#include "Vector.h"
#include "Watcher.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AppearanceTemplate;
class CellProperty;
class CockpitCameraDampener;
class Iff;
class MessageQueue;
class ShipObject;

#pragma pack(push, 4)
class CockpitCamera : public GameCamera
{
public:
    static void install();
    static void setShowCockpit(bool showCockpit);
    static bool getShowCockpit();

    // the pure angle helpers, exposed for the tests.  Both return the x87 register value (a double)
    static double calculateMinimumDeltaAngle(float angle, float angleTarget);
    static double clampAngleToRangePiNegPi(float angle);

    CockpitCamera();
    virtual ~CockpitCamera();

    virtual void setActive(bool active);
    virtual float alter(float elapsedTime);

    void setMessageQueue(const MessageQueue *queue) { m_queue = queue; }   // inline
    void setTarget(Object *object);
    const Object *getTarget() const { return m_target.getPointer(); }
    bool isFirstPerson() const;
    float getMaximumZoomOutSetting() const;

    // returns true when the camera really is first person
    bool calculatePilotCameraLocation(bool tryForFirstPerson, CellProperty *&targetCellProperty_p, Transform &targetTransform_p, Transform &targetTransform_w);
    // true when the cockpit frame object could be created
    bool createFrame(Object *&object, Transform *cameraOffset_p) const;

    void setCameraLockTarget(bool b);
    bool getCameraLockTarget() const { return m_cameraLockTarget; }
    const Transform &getHyperspaceCameraOffset() const { return m_hyperspaceOffset_p; }
    void setIsInHyperspace(bool isInHyperspace) { m_isInHyperspace = isInHyperspace; }
    bool isZoomWithinFirstPersonDistance() const { return m_zoom < m_firstPersonDistance; }

    void load(const char *fileName);
    void load_0000(Iff &iff);

    // state accessors (tests)
    float getYaw() const { return m_yaw; }
    float getPitch() const { return m_pitch; }
    float getYawTarget() const { return m_yawTarget; }
    float getPitchTarget() const { return m_pitchTarget; }
    bool isLocked() const { return m_locked; }
    int getZoomSetting() const { return m_zoomSetting; }
    float getZoom() const { return m_zoom; }
    float getCurrentZoom() const { return m_currentZoom; }
    float getFirstPersonDistance() const { return m_firstPersonDistance; }
    const std::vector<float> &getZoomSettings() const { return *m_zoomSettingList; }
    Object *getFrameObject() const { return m_frameObject.getPointer(); }
    const Object *getShipTarget() const { return m_shipTarget.getPointer(); }
    bool isRearView() const { return m_rearView; }
    bool isPovHatActive() const { return m_povHatActive; }
    bool isUsingRecenterTimer() const { return m_useTimerForCameraRecenter; }
    const Transform &getCameraOffset_p() const { return m_cameraOffset_p; }
    void setZoomSettingForTesting(int setting, float zoom, float currentZoom)
    {
        m_zoomSetting = setting;
        m_zoom = zoom;
        m_currentZoom = currentZoom;
    }
    // Test support: the ship the camera flies with, without a pilot creature in its seat (setActive finds it through the target creature)
    void setShipTargetForTesting(Object *ship) { m_shipTarget = ship; }
    static const Vector &get1stPersonCameraOffset();
    static const Vector &get3rdPersonCameraOffset();
    static const Vector &getHyperspaceCameraOffsetVector();

private:
    CockpitCamera(const CockpitCamera &);
    CockpitCamera &operator=(const CockpitCamera &);

    void setDustEnabled(bool dustEnabled);
    void setYawAndYawTarget(float yaw, float yawTarget);
    void setPitchAndPitchTarget(float pitch, float pitchTarget);
    void setFrameAppearanceTemplate(const AppearanceTemplate *newTemplate);

    typedef std::vector<float> ZoomSettingList;

    const MessageQueue *m_queue;                  // +0x248
    ConstWatcher<Object> m_target;                // +0x24c
    ConstWatcher<Object> m_shipTarget;            // +0x254
    float m_yaw;                                  // +0x25c
    float m_pitch;                                // +0x260
    bool m_locked;                                // +0x264
    Object *m_dustObject;                         // +0x268
    const AppearanceTemplate *m_frameAppearanceTemplate;   // +0x26c
    Watcher<Object> m_frameObject;                // +0x270
    Transform m_cameraOffset_p;                   // +0x278
    Transform m_hyperspaceOffset_p;               // +0x2a8
    ZoomSettingList *m_zoomSettingList;           // +0x2d8
    int m_zoomSetting;                            // +0x2dc
    float m_zoom;                                 // +0x2e0
    float m_currentZoom;                          // +0x2e4
    float m_firstPersonDistance;                  // +0x2e8
    CockpitCameraDampener *m_cameraDampener;      // +0x2ec
    float m_recenterTimerExpire;                  // +0x2f0 (a Timer of 0.3 s)
    float m_recenterTimerTime;                    // +0x2f4
    bool m_useTimerForCameraRecenter;             // +0x2f8
    float m_yawTarget;                            // +0x2fc
    float m_pitchTarget;                          // +0x300
    bool m_povHatActive;                          // +0x304
    float m_povHatPanLastSpeedFactor;             // +0x308
    bool m_cameraLockTarget;                      // +0x30c
    bool m_rearView;                              // +0x30d
    bool m_wasShowCockpitBeforeRearView;          // +0x30e
    bool m_isInHyperspace;                        // +0x30f
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(CockpitCamera) == 0x310, "CockpitCamera is 0x310 bytes");

#endif
