// CuiIconViewer.h -- the part of CuiWidget3dObjectListViewer that CuiIconManager drives (the object icons of the inventory, toolbar and container screens).
//
// SEAM: CuiWidget3dObjectListViewer (src/client/cuiWidgets3d) is a UIWidget with a 3D camera and an object list; the icon manager only needs the calls below.
// The 3D widget library derives its class from UIWidget AND this interface (widget() returns *this; CuiIconManager finds the viewers among the children of a page
// with dynamic_cast<CuiIconViewer *>), and the host (CuiIconHost::createObjectListViewer) creates it.  Every method names the
// original CuiWidget3dObjectListViewer function the icon manager calls.
#ifndef SWG_CLIENT_CUIGAME_ICONS_CUIICONVIEWER_H
#define SWG_CLIENT_CUIGAME_ICONS_CUIICONVIEWER_H

#include "Unicode.h"

class Object;
class UICursor;
class UIRectangleStyle;
class UIWidget;
struct UIColor;

class CuiIconViewer
{
public:
    // CuiWidget3dObjectListViewer::TextOrigin as used by the icon manager (the second argument)
    enum TextOrigin
    {
        TOT_topRight = 0,   // the stack count / content / average resource quality
        TOT_topLeft = 1     // the "(i)" insured marker
    };

    virtual ~CuiIconViewer() {}

    virtual UIWidget &widget() = 0;                                       // the viewer as a widget (properties, parent, link, background, tooltip ...)
    virtual Object *getLastObject() const = 0;
    virtual void addObject(Object &object) = 0;
    virtual void setText(TextOrigin origin, const Unicode::String &text, const UIColor &color) = 0;
    virtual void setOverlay(UIRectangleStyle *overlay) = 0;
    virtual void setMouseCursor(UICursor *cursor) = 0;                    // UIWidget::SetMouseCursor
    virtual void setCustomDragWidget(CuiIconViewer *dragWidget) = 0;      // UIWidget::SetCustomDragWidget

    virtual void setAlterObjects(bool b) = 0;
    virtual void setCameraPitch(float pitch) = 0;
    virtual void setCameraLookAtCenter(bool b) = 0;
    virtual void setDragYawOk(bool b) = 0;
    virtual void setPaused(bool b) = 0;
    virtual void setRotateSpeed(float speed) = 0;
    virtual void setCameraLodBias(float bias) = 0;
    virtual void setCameraForceTarget(bool b) = 0;
    virtual void setAutoZoomOutOnly(bool b) = 0;
    virtual void setCameraTransformToObj(bool b) = 0;
    virtual void setCameraLodBiasOverride(bool b) = 0;
    virtual void setDrawName(bool b) = 0;
    virtual void setFitDistanceFactor(float factor) = 0;                  // the toolbar's object icons use 0.8
};

#endif
