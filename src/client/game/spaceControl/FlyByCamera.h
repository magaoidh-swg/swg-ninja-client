// FlyByCamera.h -- the "fly by" camera: it hovers near an object (a ship), swoops towards a goal position and looks at the object.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_FLYBYCAMERA_H
#define SWG_CLIENT_GAME_SPACECONTROL_FLYBYCAMERA_H

#include "GameCamera.h"
#include "ShipTimer.h"
#include "Vector.h"
#include "Watcher.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

#pragma pack(push, 4)
class FlyByCamera : public GameCamera
{
public:
    FlyByCamera();
    virtual ~FlyByCamera();

    virtual void setActive(bool active);
    virtual float alter(float elapsedTime);

    void setTarget(Object *object);
    const Object *getTarget() const { return m_lookAtObject.getPointer(); }

    // state accessors (tests)
    const Vector &getGoalCameraPosition_w() const { return m_goalCameraPosition_w; }
    float getRepositionCameraDistance() const { return m_repositionCameraDistance; }
    bool isLookAtObjectMoving() const { return m_lookAtObjectMoving; }

private:
    FlyByCamera(const FlyByCamera &);
    FlyByCamera &operator=(const FlyByCamera &);

    void calculateCameraPosition();

    ConstWatcher<Object> m_lookAtObject;        // +0x248
    ShipTimer m_lookAtObjectNotMovedTimer;      // +0x250
    ShipTimer m_cameraTooFarTimer;              // +0x258
    Vector m_goalCameraPosition_w;              // +0x260
    Vector m_previousTargetPosition_w;          // +0x26c
    float m_repositionCameraDistance;           // +0x278
    bool m_lookAtObjectMoving;                  // +0x27c
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(FlyByCamera) == 0x280, "FlyByCamera is 0x280 bytes");

#endif
