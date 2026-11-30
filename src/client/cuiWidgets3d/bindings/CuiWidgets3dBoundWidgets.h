// CuiWidgets3dBoundWidgets.h -- the widget classes CuiWidgets3dBindings registers under the loader tags (see CuiWidgets3dBindings.h).
#ifndef SWG_CLIENT_CUIWIDGETS3D_BINDINGS_CUIWIDGETS3DBOUNDWIDGETS_H
#define SWG_CLIENT_CUIWIDGETS3D_BINDINGS_CUIWIDGETS3DBOUNDWIDGETS_H

#include "CraftResultHost.h"
#include "CraftingHost.h"
#include "CuiDragInfo.h"
#include "CuiIconViewer.h"
#include "CuiMissionHost.h"
#include "CuiWidget3dObjectListViewer.h"
#include "CuiWidget3dObjectViewer.h"
#include "CuiWidget3dPaperdoll.h"
#include "ExamineHost.h"
#include "InventoryHost.h"
#include "SwgCuiImageDesignerViewer.h"
#include "SwgCuiTradeHost.h"

class CuiWidget3dObjectListViewerBound : public CuiWidget3dObjectListViewer,
                                         public CuiIconViewer,
                                         public InventoryObjectViewer,
                                         public CraftResultHost::ObjectListViewer,
                                         public CraftObjectViewer,
                                         public SwgCuiSplitterViewer,
                                         public CuiMissionViewer,
                                         public SwgCuiImageDesignerViewer,
                                         public CuiDragObjectSource
{
public:
    CuiWidget3dObjectListViewerBound();

    virtual UIBaseObject *Clone() const;                                                       // a new viewer of the same class

    // ---- shared by several faces
    virtual UIWidget &widget();
    virtual float getCameraPitch() const;                                                      // +0x128
    virtual float getCameraPitch();                                                            // +0x128 (CuiMissionViewer)
    virtual void addObject(Object &object);
    using CuiWidget3dObjectListViewer::addObject;
    virtual void clearObjects();
    virtual void setObject(Object *object);
    virtual void setAlterObjects(bool b);
    virtual void setCameraPitch(float pitch);
    virtual void setCameraLookAtCenter(bool b);
    virtual void setDragYawOk(bool b);
    virtual void setPaused(bool b);
    virtual void setRotateSpeed(float speed);
    virtual void setCameraLodBias(float bias);
    virtual void setCameraForceTarget(bool b);
    virtual void setAutoZoomOutOnly(bool b);
    virtual void setCameraTransformToObj(bool b);
    virtual void setCameraLodBiasOverride(bool b);
    virtual void setCameraZoomInWhileTurn(bool b);
    virtual void recomputeZoom();

    // ---- CuiIconViewer
    virtual Object *getLastObject() const;
    virtual void setText(CuiIconViewer::TextOrigin origin, const Unicode::String &text, const UIColor &color);
    virtual void setOverlay(UIRectangleStyle *overlay);
    virtual void setMouseCursor(UICursor *cursor);                                             // UIWidget::SetMouseCursor
    virtual void setCustomDragWidget(CuiIconViewer *dragWidget);                               // UIWidget::SetCustomDragWidget
    virtual void setDrawName(bool b);

    // ---- InventoryObjectViewer
    virtual void setDragPitchOk(bool b);
    virtual void setTextFadeOut(int origin, bool fadeOut);

    // ---- CraftResultHost::ObjectListViewer / CraftObjectViewer
    virtual void setViewDirty(bool dirty);
    virtual void removeObject(Object &object);
    using CuiWidget3dObjectListViewer::removeObject;
    virtual void setUseOverrideShader(const std::string &name, bool use);

    // ---- CuiMissionViewer (the UIWidget calls of the mission details page)
    virtual void setLocalTooltip(const Unicode::String &text);                                 // UIWidget::SetLocalTooltip
    virtual void setDragable(bool b);                                                          // UIWidget::SetDragable
    virtual void setContextCapable(bool a, bool b);                                            // UIWidget::SetContextCapable
    virtual void setCameraTransformToObject(bool b);

    // SwgCuiImageDesignerViewer (the two doll viewers of SwgCuiImageDesignerRecipient find the widget with dynamic_cast, RTTI)
    virtual float getCameraYaw() const;                                                        // +0x124
    virtual void setCameraYaw(float yaw, bool immediate);
    virtual void setCameraLookAtBone(const std::string &bone);
    virtual void setFitDistanceFactor(float factor);
    virtual void setCameraCompensateScale(bool compensate);
    virtual void setCameraLookAtBoneDirty(bool dirty);

    // ---- CuiDragObjectSource
    virtual Object *getDragSourceObject() const;

protected:
    virtual ~CuiWidget3dObjectListViewerBound();
};

class CuiWidget3dPaperdollBound : public CuiWidget3dPaperdoll, public ExamineHost::Paperdoll, public CuiDragObjectSource
{
public:
    CuiWidget3dPaperdollBound();

    virtual UIBaseObject *Clone() const;

    // ---- ExamineHost::Paperdoll (the CuiWidget3dObjectViewer members SwgCuiInventoryEquipment calls)
    virtual UIWidget &widget();
    virtual float getObjectYaw() const;                                                        // +0x19c
    virtual float getTargetZoom() const;                                                       // +0x1c4
    virtual void setPaused(bool b);
    virtual void setAutoComputeMinimumVectorFromExtent(bool b);
    virtual void setAlterObject(bool b);
    virtual void setObject(ClientObject *object, const Vector &cameraOffsetMin, const Vector &cameraOffsetMax);
    using CuiWidget3dPaperdoll::setObject;
    virtual void setTargetZoom(float zoom);
    virtual void setZoomInterpolating(bool b);
    virtual void setObjectYaw(float yaw);
    virtual void setRotateSpeed(float speed);

    // ---- CuiDragObjectSource
    virtual Object *getDragSourceObject() const;                                               // CuiWidget3dObjectViewer +0x128

protected:
    virtual ~CuiWidget3dPaperdollBound();
};

class CuiWidget3dObjectViewerBound : public CuiWidget3dObjectViewer, public CuiDragObjectSource
{
public:
    CuiWidget3dObjectViewerBound();

    virtual UIBaseObject *Clone() const;
    virtual Object *getDragSourceObject() const;                                               // CuiWidget3dObjectViewer +0x128

protected:
    virtual ~CuiWidget3dObjectViewerBound();
};

#endif
