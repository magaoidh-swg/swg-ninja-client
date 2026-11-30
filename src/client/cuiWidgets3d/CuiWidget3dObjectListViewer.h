// CuiWidget3dObjectListViewer.h -- the UI widget that shows a list of game objects (an inventory item, a creature, the contents of a UIDataSource) in a camera orbiting them:
// automatic fit of the camera to the objects' extents, mouse yaw / pitch drag, zoom, key / fill / ambient lights, name labels, optional override shader.
#ifndef SWG_CLIENT_CUIWIDGETS3D_CUIWIDGET3DOBJECTLISTVIEWER_H
#define SWG_CLIENT_CUIWIDGETS3D_CUIWIDGET3DOBJECTLISTVIEWER_H

#include "Colors.h"
#include "CuiObjectDataSource.h"
#include "ObjectWatcherList.h"
#include "UINotification.h"
#include "UIWidget.h"
#include "Vector.h"
#include "Watcher.h"

#include <string>
#include <vector>

class BoxExtent;
class CuiWidget3dLabel;
class Light;
class Object;
class ShaderTemplate;
class Texture;
class UIRectangleStyle;
class UITextStyle;

class CuiWidget3dObjectListViewer : public UIWidget, public UINotification
{
public:
    static const char *const TypeName;   // "CuiWidget3dObjectListViewer"

    struct PropertyName
    {
        static const UILowerString AutoZoomOutOnly, CameraAutoZoom, CameraCompensateScale, CameraFitBone, CameraForceTarget, CameraLodBias, CameraLodBiasOverride,
            CameraLookAt, CameraLookAtBone, CameraLookAtCenter, CameraPitch, CameraRoll, CameraTransformToObj, CameraYaw, DragPitchMax, DragPitchMin, DragPitchOk,
            DragYawOk, DrawName, FieldOfView, FitDistanceFactor, FitRect, LightAmbientColor, LightColor, LightColor2, LightLockToCamera, LightPitch, LightPitch2, LightYaw,
            LightYaw2, LookAtBoneOnlyY, ObjectDataSource, OverrideShader, OverrideShaderTexture, Paused, RenderObjectEffects, RStyleOverlay, RStyleOverlayColor,
            RStyleOverlayOpacity, RotateSpeed, ScaleMaxOverride, Shadows, TextStyleBottom, TextStyleTop, SetObject, ClearObjects;
    };

    // the flags word at +0x1a0 (the initial value is 0x07a048e1)
    enum Flags
    {
        F_AlterObjects = 0x1,               // objects are altered every frame (and once when added)
        F_AutoZoomOutOnly = 0x2,            // AutoZoomOutOnly: the fitted distance may only grow
        F_CompensateScale = 0x4,            // CameraCompensateScale: the look-at point is scaled by the object's scale compensation
        F_FitBone = 0x8,                    // CameraFitBone: fit the extent of the named bone
        F_ForceTarget = 0x10,               // CameraForceTarget: the camera jumps to its target instead of easing
        F_AnimateCamera = 0x20,             // the camera eases towards its targets
        F_CameraDirty = 0x40,               // the look-at has to be recomputed (stamped with the frame number)
        F_DragYawOk = 0x80,                 // DragYawOk
        F_MouseDown = 0x100,                // a left button drag is in progress
        F_DebugDrag = 0x200,                // the middle button is down (the DebugControls flag turns its drag into a free yaw / pitch)
        F_Paused = 0x800,                   // Paused: the per-frame listener is stopped
        F_ViewDirty = 0x1000,               // the fit has to be recomputed (stamped with the frame number)
        F_Wireframe = 0x2000,               // the scene is drawn with fill mode 0 (no setter in this build)
        F_LookAtBoneOnlyY = 0x4000,         // LookAtBoneOnlyY
        F_LookAtCenter = 0x8000,            // CameraLookAtCenter
        F_OverrideShader = 0x10000,         // OverrideShader
        F_Shadows = 0x20000,                // Shadows
        F_DrawName = 0x40000,               // the name of the last object is drawn
        F_TransformToObject = 0x80000,      // CameraTransformToObj
        F_DragPitchOk = 0x100000,           // DragPitchOk
        F_LightLockToCamera = 0x200000,     // LightLockToCamera
        F_RecomputeCamera = 0x400000,       // the render size changed: AutoZoomOutOnly may shrink the distance once
        F_LodBiasOverride = 0x800000,       // CameraLodBiasOverride
        F_AutoZoom = 0x1000000,             // CameraAutoZoom
        F_ZoomInWhileTurn = 0x2000000,      // the distance follows its target while the camera turns
        F_OverrideShaderTexture = 0x4000000, // OverrideShaderTexture: the override shader replaces the scene (the plain scene is not drawn first)
        F_DragNeedsControl = 0x8000000      // a left button drag starts only with a control key down
    };

    // the text origins of the three labels
    enum TextOrigin
    {
        TO_topRight = 0,
        TO_topLeft = 1,
        TO_bottom = 2
    };

    // an object shown by the viewer: the object and the object that is in the render list (the same object; 0x10 bytes, two Watchers)
    struct Entry
    {
        Watcher<Object> object;          // +0
        Watcher<Object> renderObject;    // +8
    };

    // a text drawn at a projected point of the scene (0x20 bytes: Vector, wide string, UIColor, float background opacity)
    struct PointText
    {
        Vector position;                 // +0 (world)
        UIString text;                   // +0xc
        UIColor color;                   // +0x18
        float backgroundOpacity;         // +0x1c
    };

    // CuiObjectDataSourceCallback of the viewer -> addObject -> removeObject, deleting destructor
    class MyObjectDataSourceCallback : public CuiObjectDataSource::Callback
    {
    public:
        explicit MyObjectDataSourceCallback(CuiWidget3dObjectListViewer *viewer) : m_viewer(viewer) {}
        virtual void onObjectAdded(Object *object);
        virtual void onObjectRemoved(Object *object);
    private:
        CuiWidget3dObjectListViewer *m_viewer;
    };

    // The services of the application layer the viewer needs (a hook that is not set reports UNIMPLEMENTED once and answers neutrally):
    //   getElapsedTime  the elapsed game time in seconds
    //   isSceneActive  Game::getScene != 0, handed to SkeletalAppearance2::setUiContextEnabled while drawing
    //   getTextStyle  CuiTextManager::getTextStyle: the text style for a pixel height (the point texts use 4)
    //   the two name colours of CuiIconManager (the second for objects with condition bit 0x20)
    struct Services
    {
        Services() : getElapsedTime(nullptr), isSceneActive(nullptr), getTextStyle(nullptr), normalNameColor(UIColor::white), attackableNameColor(UIColor::white) {}
        float (*getElapsedTime)();
        bool (*isSceneActive)();
        UITextStyle *(*getTextStyle)(long pixelHeight);
        UIColor normalNameColor;
        UIColor attackableNameColor;
    };
    static Services &services();

    // the four debug flags of section "ClientUserInterface" (registered by install)
    struct DebugFlagValues
    {
        bool drawExtents;      // "CuiWidget3dObjectListViewer"
        bool printCamera;      // "CuiWidget3dObjectListViewerCamera"
        bool debugControls;    // "CuiWidget3dObjectListViewerDebugControls"
        bool drawFitRect;      // "CuiWidget3dObjectListViewerFitRect"
    };
    static DebugFlagValues &debugFlags();
    static void install();
    static void remove();

    CuiWidget3dObjectListViewer();

    virtual bool IsA(const UITypeID type) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void Destroy();
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void SetVisible(bool visible);
    virtual void SetSize(const UISize &);
    virtual bool CanSelect() const;
    virtual UIStyle *GetStyle() const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual void Render(UICanvas &) const;
    virtual void OnSizeChanged(const UISize &newSize, const UISize &oldSize);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);

    // ---- objects
    void addObject(Object *object);
    void removeObject(Object *object);
    void clearObjects();
    Object *getLastObject() const;
    Object *getLastRenderObject() const;
    int getNumberOfObjects() const { return m_renderList->getNumberOfObjects(); }  // the render list holds the three lights too
    Object *getObject(int index) const { return m_renderList->getObject(index); }
    const std::vector<Entry> &getEntries() const { return *m_entries; }
    void setObjectDataSource(UIBaseObject *dataSource);
    CuiObjectDataSource *getObjectDataSource() const { return m_objectDataSource; }
    void setSingleObject(Object *object);                                          // clearObjects, then addObject when not null
    int getCreatureCount() const { return m_creatureCount; }

    // ---- camera
    void setCameraYaw(float radians, bool stopRotation);                           // wrapped; yaw and target yaw
    void setCameraTargetYaw(float radians, bool stopRotation);
    void setCameraPitch(float radians);                                            // wrapped; pitch and target pitch
    void setCameraRoll(float radians);
    void setCameraLookAt(const Vector &lookAt, bool stopRotation);
    Vector getCameraForward() const;                                               // the camera's k axis: m02, m12, m22
    void setCameraLookAtBone(const std::string &boneName);
    void setRotateSpeed(float speed) { m_rotateSpeed = speed; }
    float getRotateSpeed() const { return m_rotateSpeed; }
    void setFitRect(const UIRect &rect);
    void setFitDistanceFactor(float factor);
    void setCameraLodBias(float bias);
    void setCameraLodBiasOverride(bool b);
    void setScaleMaxOverride(float scale);
    void setLightYaw(float radians) { m_lightYaw = radians; }
    void setLightYaw2(float radians) { m_lightYaw2 = radians; }
    void setCameraTexture(Texture *texture);                                       // the render target texture of the camera
    void forceUpdate();                                                            // runs the per-frame Notify once
    void recomputeZoom() { updateCamera(); }
    void setPaused(bool paused);
    void setAlterObjects(bool b) { setFlag(F_AlterObjects, b); }
    void setCameraCompensateScale(bool b);
    void setCameraForceTarget(bool b) { setFlag(F_ForceTarget, b); }
    void setAutoZoomOutOnly(bool b) { setFlag(F_AutoZoomOutOnly, b); }
    void setCameraFitBone(bool b);
    void setCameraLookAtCenter(bool b);
    void setDragYawOk(bool b) { setFlag(F_DragYawOk, b); }
    void setDragPitchOk(bool b) { setFlag(F_DragPitchOk, b); }
    void setDrawName(bool b);
    void setCameraTransformToObj(bool b) { setFlag(F_TransformToObject, b); }
    void setDragNeedsControl(bool b) { setFlag(F_DragNeedsControl, b); }
    void setCameraAutoZoom(bool b);
    void setCameraZoomInWhileTurn(bool b);
    void setTextStyle(int origin, UITextStyle *style);                             // origin 0, 1 or 2 -> the label
    void setLabelText(int origin, const UIString &text, const UIColor &color);
    void setTextFadeOut(int origin, bool fadeOut);
    void setRStyleOverlay(UIRectangleStyle *style);
    void setOverrideTexture(const std::string &shaderTemplateName, bool on);       // the name is a shader template; flag 0x10000
    void setViewDirty(bool dirty);
    void setCameraDirty(bool dirty);
    void addPointText(const Vector &position, const UIString &text, const UIColor &color, float backgroundOpacity);
    void clearPointTexts();
    unsigned getFlags() const { return m_flags; }
    void setFlag(unsigned flag, bool on) { if (on) m_flags |= flag; else m_flags &= ~flag; }
    float getCameraYaw() const { return m_yaw; }
    float getCameraPitch() const { return m_pitch; }
    float getCameraDistance() const { return m_distance; }
    float getTargetDistance() const { return m_targetDistance; }
    float getCameraRoll() const { return m_roll; }
    float getTargetYaw() const { return m_targetYaw; }
    float getFieldOfView() const { return m_fieldOfView; }
    const Vector &getCameraLookAt() const { return m_lookAt; }
    const Vector &getCameraLookAtTarget() const { return m_lookAtTarget; }
    float getMouseYaw() const { return m_mouseYaw; }
    float getMousePitch() const { return m_mousePitch; }
    float getPitchLimit() const { return m_pitchLimit; }
    int getMaxDetailLevel() const { return m_maxDetailLevel; }
    ObjectWatcherListCamera *getCamera() const { return m_camera; }
    Light *getKeyLight() const { return m_keyLight; }
    Light *getFillLight() const { return m_fillLight; }
    Light *getAmbientLight() const { return m_ambientLight; }
    const UIRect &getRenderRect() const { return m_renderRect; }
    const UIRect &getFitRect() const { return m_fitRect; }
    const ShaderTemplate *getOverrideShaderTemplate() const { return m_overrideShaderTemplate; }
    CuiWidget3dLabel *getLabel(int origin) const { return m_labels[origin]; }
    const std::vector<PointText *> *getPointTexts() const { return m_pointTexts; }

    // ---- geometry (also tested directly)
    // the box (min xyz, max xyz) becomes the AABB of its eight corners transformed by a 3x4 matrix.
    static void transformBoxCorners(float box[6], const float matrix[12]);
    // the distance at which every corner of the objects' extents (gathered by collectExtentCorners) fits into the FitRect with the current fields of view
    // the value the x87 code returns in st(0) (rounded to the precision control), multiplied by the fit distance factor.  `ready` is cleared when a skeleton is not built.
    double computeFitDistance(bool &ready);
    // the extent of one object (the bone / mesh extents of a skeletal hierarchy, or the transformed tangible extent); `drawDebug` draws every box (the
    // DebugFlag path).  The box of `out` is empty when the object has none.
    void computeObjectExtent(Object *object, BoxExtent &out, bool drawDebug) const;
    bool computeObjectExtent(Object *object, float outMin[3], float outMax[3]) const;   // the same, as min / max (false when empty)
    // no caller in this build: every skeletal appearance of the shown objects has its mesh built
    bool allObjectsReady() const;
    // the picking ray through the widget-relative point (camera position .. 10000 m along the view direction); false without a render rectangle
    bool computePickRay(const UIPoint &point, Vector &start, Vector &end);
    // the object under the widget-relative point (the closest hit of the ray with an object's extent)
    Object *pickObject(const UIPoint &point);
    // the widget-relative pixel the given point of the object projects to; false when it is outside the view
    bool projectObjectPoint(Object *object, const float point[3], UIPoint &out);

protected:
    virtual ~CuiWidget3dObjectListViewer();

private:
    CuiWidget3dObjectListViewer(const CuiWidget3dObjectListViewer &);
    CuiWidget3dObjectListViewer &operator=(const CuiWidget3dObjectListViewer &);

    friend struct CuiWidget3dObjectListViewerTestAccess;                           // tests: the camera work of one frame without a device

    void renderScene(UICanvas &canvas);
    void positionCamera();                                                         // the fit when the view is dirty, then the camera transform
    void renderPointTexts(UICanvas &canvas);                                       // the point text block
    void renderOverlay(UICanvas &canvas);                                          // the RStyleOverlay block
    void renderDebug();
    void restoreViewport() const;
    void updateCameraTransform(bool forPicking);
    void updateCamera();
    void updateClipPlanes();
    void updateLastNameLabel();
    void refreshLightProperty(Light *light, const VectorArgb &color);              // the inlined LightColor / LightColor2 updates of (and the constructor)
    void updatePitchLimit();
    bool computeBoneExtent(void *skeletalAppearance, BoxExtent &out) const;
    void collectExtentCorners(std::vector<float> &corners, bool &ready);
    bool isVisibleInParents() const;                                               // the parent walk at the top
    CuiWidget3dLabel *getOrCreateLabel(int origin);                                // the lazy `new CuiWidget3dLabel`

    ObjectWatcherListCamera *m_camera;        // +0x108
    Vector m_lookAt;                          // +0x10c
    Vector m_lookAtTarget;                    // +0x118
    float m_yaw;                              // +0x124
    float m_pitch;                            // +0x128
    float m_distance;                         // +0x12c
    float m_roll;                             // +0x130
    float m_lastYaw, m_lastPitch, m_lastDistance;   // +0x134 / +0x138 / +0x13c
    float m_targetYaw, m_targetPitch, m_targetDistance;   // +0x140 / +0x144 / +0x148
    std::vector<Entry> *m_entries;            // +0x14c
    ObjectWatcherList *m_renderList;          // +0x150
    Light *m_keyLight;                        // +0x154
    Light *m_fillLight;                       // +0x158
    Light *m_ambientLight;                    // +0x15c
    float m_lightPitch, m_lightPitch2, m_lightYaw, m_lightYaw2;   // +0x160 .. +0x16c
    VectorArgb m_lightAmbientColor;           // +0x170
    VectorArgb m_lightColor;                  // +0x180
    VectorArgb m_lightColor2;                 // +0x190
    unsigned m_flags;                         // +0x1a0
    int m_lastMouseX, m_lastMouseY;           // +0x1a4 / +0x1a8
    float m_fieldOfView;                      // +0x1ac
    UIRect m_renderRect;                      // +0x1b0
    UIRect m_fitRect;                         // +0x1c0 (percent of the widget)
    std::string m_boneName;                   // +0x1d0
    float m_mouseYaw, m_mousePitch;           // +0x1dc / +0x1e0
    int m_unused1e4;                          // +0x1e4
    bool m_flag1e8;                           // 0x1e8 (cleared, never read)
    float m_rotateSpeed;                      // +0x1ec
    int m_lastMouseTime;                      // +0x1f0
    float m_scaleMaxOverride;                 // +0x1f4
    int m_dirtyFrame;                         // +0x1f8
    const ShaderTemplate *m_overrideShaderTemplate;   // +0x1fc
    float m_fitDistanceFactor;                // +0x200
    CuiObjectDataSource *m_objectDataSource;  // +0x204
    MyObjectDataSourceCallback *m_callback;   // +0x208
    UIRectangleStyle *m_rStyleOverlay;        // +0x20c
    UIColor m_rStyleOverlayColor;             // +0x210
    float m_rStyleOverlayOpacity;             // +0x214
    int m_marginLeft, m_marginTop, m_marginRight, m_marginBottom;   // +0x218 .. (4 each, never read in this build)
    float m_dragPitchMax, m_dragPitchMin;     // +0x228 / +0x22c
    float m_pitchLimit;                       // +0x230
    int m_renderWidth, m_renderHeight;        // +0x234 / +0x238
    CuiWidget3dLabel *m_labels[3];            // +0x23c
    float m_cameraLodBias;                    // +0x248
    int m_creatureCount;                      // +0x24c
    float m_distanceSpeed;                    // +0x250 (2.0)
    float m_labelTime;                        // +0x254
    int m_maxDetailLevel;                     // +0x258 (3, or 1 when an object is of game object type 0x200000)
    bool m_renderObjectEffects;               // +0x25c
    float m_deformScale[3];                   // +0x260
    std::vector<PointText *> *m_pointTexts;   // +0x26c
};

#endif
