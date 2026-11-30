// SwgCuiImageDesignerViewer.h -- the part of CuiWidget3dObjectListViewer that the recipient window drives.
//
// SEAM: the recipient finds its two viewers ("viewerBefore" / "viewerAfter", the doll of the player before and after the designer's changes) with
// dynamic_cast<SwgCuiImageDesignerViewer *> on the widgets of its CodeData (the original casts to CuiWidget3dObjectListViewer, RTTI).  The 3D widget
// package derives its class from UIWidget AND this interface (widget() returns *this).  Every method names the CuiWidget3dObjectListViewer function the window calls
#ifndef SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERVIEWER_H
#define SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERVIEWER_H

#include <string>

class Object;
class UIWidget;

class SwgCuiImageDesignerViewer
{
public:
    virtual ~SwgCuiImageDesignerViewer() {}

    virtual UIWidget &widget() = 0;                                       // the viewer as a widget (SetLocalTooltip, the Default* properties)
    virtual float getCameraPitch() const = 0;                             // the float at +0x128
    virtual float getCameraYaw() const = 0;                               // the float at +0x124
    virtual void setCameraPitch(float pitch) = 0;
    virtual void setCameraYaw(float yaw, bool immediate) = 0;
    virtual void setPaused(bool paused) = 0;
    virtual void addObject(Object &object) = 0;
    virtual void setCameraLookAtBone(const std::string &bone) = 0;
    virtual void setFitDistanceFactor(float factor) = 0;                  // also marks the view dirty
    virtual void setCameraCompensateScale(bool compensate) = 0;
    virtual void setViewDirty(bool dirty) = 0;
    virtual void setCameraLookAtBoneDirty(bool dirty) = 0;
    virtual void setAutoZoomOutOnly(bool b) = 0;
    virtual void setCameraForceTarget(bool b) = 0;
    virtual void setCameraZoomInWhileTurn(bool b) = 0;
    virtual void recomputeZoom() = 0;
};

#endif
