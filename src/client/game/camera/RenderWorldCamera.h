// RenderWorldCamera.h -- a Camera that renders the RenderWorld (portal / DPVS scene), with a list of objects that are hidden while it draws.
//
#ifndef SWG_CLIENT_GAME_CAMERA_RENDERWORLDCAMERA_H
#define SWG_CLIENT_GAME_CAMERA_RENDERWORLDCAMERA_H

#include "clientGraphics/Camera.h"
#include "Watcher.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

#pragma pack(push, 4)
class RenderWorldCamera : public Camera
{
public:
    RenderWorldCamera();
    virtual ~RenderWorldCamera();

    void addObjectToHide(const Object *object);
    void clearObjectsToHide();
    void setObjectToHide(const Object *object);   // clearObjectsToHide, then addObjectToHide when not NULL
    int  getNumberOfObjectsToHide() const { return static_cast<int>(m_hideEnd - m_hideBegin); }
    const Object *getObjectToHide(int index) const { return m_hideBegin[index].getPointer(); }

protected:
    virtual void drawScene() const;

private:
    RenderWorldCamera(const RenderWorldCamera &);
    RenderWorldCamera &operator=(const RenderWorldCamera &);

    typedef Watcher<Object> ObjectWatcher;
    int            m_padding1f4;          // +0x1f4 alignment gap of the original (the 8 byte aligned classes start their members on 8)
    ObjectWatcher *m_hideBegin;                   // +0x1f8
    ObjectWatcher *m_hideEnd;                     // +0x1fc
    ObjectWatcher *m_hideCapacity;                // +0x200
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(RenderWorldCamera) == 0x204, "RenderWorldCamera is 0x204 bytes (Camera 0x1f4 + a 12 byte array)");

#endif
