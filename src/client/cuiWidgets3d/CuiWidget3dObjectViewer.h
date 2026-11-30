// CuiWidget3dObjectViewer.h -- a UI widget that renders one game object (a creature, a tangible, a ship, a schematic ...) with its own camera and two lights into the
// widget's rectangle, with mouse rotation / zoom, an automatic camera fit from the appearance's extent, an optional head-shot view and a name overlay.
#ifndef SWG_CLIENT_CUIWIDGETS3D_CUIWIDGET3DOBJECTVIEWER_H
#define SWG_CLIENT_CUIWIDGETS3D_CUIWIDGET3DOBJECTVIEWER_H

#include "ClientObject.h"   // Watcher<ClientObject> members
#include "Colors.h"
#include "ObjectListCamera.h"
#include "UIEventCallback.h"
#include "UINotification.h"
#include "UIWidget.h"
#include "Vector.h"
#include "Watcher.h"

class ClientObject;
class Extent;
class Light;
class ObjectList;
class UIRectangleStyle;
class UITextStyle;

class CuiWidget3dObjectViewer : public UIWidget, public UIEventCallback, public UINotification
{
public:
    static const char *const TypeName;   // "CuiWidget3dObjectViewer"

    struct PropertyName
    {
        static const UILowerString ObjectOriginOffsetY, ObjectYaw, ObjectPitch, LightYaw, LightPitch, LightAmbientColor, DefaultRotateSpeed, MouseDraggable,
            AutoComputeView, DragRemoveObject, TextStyle, HeadShot, RStyleOverlay, RStyleOverlayColor, RStyleOverlayOpacity;
    };

    // the flags word at +0x200
    enum Flags
    {
        F_MouseDraggable = 0x1,        // property MouseDraggable: the left button rotates, the wheel zooms
        F_AutoComputeView = 0x2,       // property AutoComputeView: fit the camera to the appearance extent
        F_DragRemoveObject = 0x4,
        F_Dragging = 0x8,              // a mouse drag is in progress
        F_ZoomAnimating = 0x10,        // the zoom approaches zoomTarget every frame
        F_DrawExtent = 0x20,           // debug: draw the extent
        F_AlterObject = 0x40,          // the object is altered every frame (animates creatures)
        F_OwnsObject = 0x80,           // the viewer deletes the source object
        F_ManufactureSchematic = 0x100, // the object is a ManufactureSchematicObject: drawn in fill mode 0
        F_ListenerStopped = 0x200,     // the per-frame listener is not registered (hidden)
        F_RotatePitchByMouse = 0x400,  // vertical mouse movement tilts the object
        F_DrawName = 0x800,            // draw the name text over the object
        F_HeadShot = 0x1000,
        F_HeadShotZoomIn = 0x2000      // a head shot is always fully zoomed in
    };

    CuiWidget3dObjectViewer();

    // ---- UIBaseObject / UIWidget virtuals
    virtual bool IsA(const UITypeID type) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void SetSize(const UISize &);
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;

    // UIWidget vtable slot 54 (GetCustomDragWidget; UIManager::ProcessMessage calls it when a drag starts, the paperdoll overrides it
    // again).  With DragRemoveObject a duplicate of the viewer takes the source object and this viewer is emptied; otherwise UIWidget's default.
    virtual UIWidget *GetCustomDragWidget(const UIPoint &point, UIPoint &offset);
    using UIWidget::GetCustomDragWidget;                                           // the CustomDragWidget property accessor stays visible

    // ---- UIEventCallback
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnShow(UIWidget *context);
    virtual void OnHide(UIWidget *context);

    // ---- UINotification
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);

    // Shows `object` (null clears the viewer).  zoomedOut / zoomedIn are (x, y, z) camera offsets in units of the appearance sphere radius, used
    // when the view is not computed from the extent.  Returns the previous source object.
    ClientObject *setObject(ClientObject *object, const float zoomedOut[3], const float zoomedIn[3]);
    ClientObject *getSourceObject() const { return m_sourceObject.getPointer(); }
    ClientObject *getObject() const { return m_object.getPointer(); }

    // ---- state accessors (the setters of the property / flag handlers)
    void setZoom(float zoom);                                                      // clamped to 0..1; updates the camera position
    float getZoom() const { return m_zoom; }
    void setZoomTarget(float zoomTarget);
    float getZoomTarget() const { return m_zoomTarget; }
    void setYaw(float radians) { m_yaw = radians; }
    float getYaw() const { return m_yaw; }
    float getPitch() const { return m_pitch; }
    void setRotateSpeed(float speed) { m_rotateSpeed = speed; }
    float getRotateSpeed() const { return m_rotateSpeed; }
    void setMouseDraggable(bool b);                                                // flag 1 + the byte at +0x180
    bool getMouseDraggable() const { return m_mouseDraggableByte; }
    void setAutoComputeView(bool b);                                               // flag 2 + view dirty
    void setRotatePitchByMouse(bool b);                                            // flag 0x400, pitch = objectPitch * pi
    void setZoomAnimating(bool b) { setFlag(F_ZoomAnimating, b); }
    void setAlterObject(bool b) { setFlag(F_AlterObject, b); }
    void setOwnsObject(bool b) { setFlag(F_OwnsObject, b); }
    void setDragRemoveObject(bool b) { setFlag(F_DragRemoveObject, b); }
    void setDrawName(bool b) { setFlag(F_DrawName, b); }
    void setHeadShot(bool b) { setFlag(F_HeadShot, b); }
    void setHeadShotZoomIn(bool b) { setFlag(F_HeadShotZoomIn, b); }
    void setListening(bool stopped);
    void setTextStyle(UITextStyle *style);
    void setRStyleOverlay(UIRectangleStyle *style);
    unsigned getFlags() const { return m_flags; }
    void setFlag(unsigned flag, bool on) { if (on) m_flags |= flag; else m_flags &= ~flag; }
    void setViewDirty() { m_viewDirty = true; }
    bool isViewDirty() const { return m_viewDirty; }
    const Vector &getCameraZoomedOut() const { return m_cameraZoomedOut; }
    const Vector &getCameraZoomedIn() const { return m_cameraZoomedIn; }
    const Vector &getCameraPosition() const { return m_cameraPosition; }
    float getObjectOriginOffsetY() const { return m_objectOriginOffsetY; }
    const UIColor &getLightAmbientColor() const { return m_lightAmbientColor; }
    UINotificationServer &getNotificationServer() { return m_notificationServer; }
    ObjectListCamera *getCamera() const { return m_camera; }
    Light *getKeyLight() const { return m_keyLight; }
    Light *getAmbientLight() const { return m_ambientLight; }
    const NetworkId &getObjectId() const { return m_objectId; }

    // The camera position that frames `extent` (its sphere, or its box when it is a BoxExtent) in the camera's current frustum; also records the
    // extent's sphere at +0x1e0.
    Vector computeCameraPosition(const Extent &extent);

protected:
    virtual ~CuiWidget3dObjectViewer();

    // draws the scene (the camera renders the object and the lights into the widget's rectangle)
    void renderObject(UICanvas &canvas);
    // the full render target viewport
    void restoreViewport() const;
    void updateTextExtent();

    // the paperdoll reads the object-to-world transform of the last frame (+0x138) and sets the wheel byte (+0x180) on its own
    const Transform &getObjectToWorld() const { return m_objectToWorld; }
    void setAllowMouseWheel(bool b) { m_mouseDraggableByte = b; }
    // UIWidget::GetCustomDragWidget, the base of slot 54 (the UI library's own implementation)
    UIWidget *defaultCustomDragWidget(const UIPoint &point, UIPoint &offset) { return UIWidget::GetCustomDragWidget(point, offset); }

    // geometry of the render rectangle the last frame used (set by renderObject): the clipped rectangle in render-target pixels
    UIRect m_renderRect;

    // collaborators the paperdoll reads
    mutable bool m_viewDirty;                                                      // +0x1d4

private:
    CuiWidget3dObjectViewer(const CuiWidget3dObjectViewer &);
    CuiWidget3dObjectViewer &operator=(const CuiWidget3dObjectViewer &);

    void updateAmbientLight();

    UINotificationServer m_notificationServer;       // +0x10c
    Watcher<ClientObject> m_sourceObject;            // +0x120
    Watcher<ClientObject> m_object;                  // +0x128
    ObjectListCamera *m_camera;                      // +0x130
    float m_objectOriginOffsetY;                     // +0x134
    Transform m_objectToWorld;                       // +0x138
    Vector m_cameraZoomedIn;                         // +0x168
    Vector m_cameraZoomedOut;                        // +0x174
    bool m_mouseDraggableByte;                       // +0x180
    ObjectList *m_objectList;                        // +0x184
    Light *m_keyLight;                               // +0x188
    Light *m_ambientLight;                           // +0x18c
    Vector m_cameraPosition;                         // +0x190
    float m_yaw;                                     // +0x19c
    float m_pitch;                                   // +0x1a0
    float m_lightPitch;                              // +0x1a4
    float m_lightYaw;                                // +0x1a8
    float m_objectPitch;                             // +0x1ac
    float m_objectYaw;                               // +0x1b0
    UIColor m_lightAmbientColor;                     // +0x1b4
    float m_rotateSpeed;                             // +0x1b8
    float m_defaultRotateSpeed;                      // +0x1bc
    float m_zoom;                                    // +0x1c0
    float m_zoomTarget;                              // +0x1c4
    int m_lastMouseX, m_lastMouseY;                  // +0x1c8 / +0x1cc
    int m_lastMouseTime;                             // +0x1d0
    float m_sphere[4];                               // +0x1e0 (x, y, z, radius of the appearance sphere)
    NetworkId m_objectId;                            // +0x1f8
    unsigned m_flags;                                // +0x200
    UITextStyle *m_textStyle;                        // +0x204
    UIString m_text;                                 // +0x208
    int m_textWidth;                                 // +0x214
    UIRectangleStyle *m_rStyleOverlay;               // +0x218
    UIColor m_rStyleOverlayColor;                    // +0x21c
    float m_rStyleOverlayOpacity;                    // +0x220
    int m_marginLeft, m_marginTop, m_marginRight, m_marginBottom;   // +0x224 .. +0x230
};

#endif
