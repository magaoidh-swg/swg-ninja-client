// CuiWidget3dPaperdoll.h -- the CuiWidget3dObjectViewer of the equipment page: it shows a character with what it wears, picks the worn item / attached appearance under
// the cursor (highlighted with its extent), and is the drop target / drag source of wearables: dragging an item over the figure collects the arrangements of the
// figure's slotted container the item fits (with the hardpoint transforms of the skeleton for rigid attachments), dropping equips it, dragging a worn item off the
// figure unequips it into a small object viewer that follows the cursor.
#ifndef SWG_CLIENT_CUIWIDGETS3D_CUIWIDGET3DPAPERDOLL_H
#define SWG_CLIENT_CUIWIDGETS3D_CUIWIDGET3DPAPERDOLL_H

#include "BoxExtent.h"
#include "CuiContainerSelectionChanged.h"
#include "CuiWidget3dObjectViewer.h"
#include "Transform.h"

#include <functional>
#include <vector>

class ClientObject;
class SlotId;
class TangibleObject;
class UIBaseObject;

class CuiWidget3dPaperdoll : public CuiWidget3dObjectViewer
{
public:
    static const char *const TypeName;   // "CuiWidget3dPaperdoll"

    // one place a dragged item can go: the arrangement of the figure's slotted container, the transform of its hardpoint (identity for a skeletal wearable), whether
    // the cursor ray hits it, and the first slot of the arrangement (its name is the tooltip).  0x3c bytes.
    struct DragTargetInfo
    {
        int arrangement;          // +0x00
        Transform transform;      // +0x04
        bool selected;            // +0x34
        int firstSlotIdNumber;    // +0x38
    };
    typedef std::vector<DragTargetInfo> DragTargetInfoVector;

    // CuiInventoryManager (src/client/cuiGame/managers): unequipItem(obj, target), equipItem(obj, target), equipItem(obj, target, arrangement)
    struct Services
    {
        std::function<bool(ClientObject &object, ClientObject &target)> unequipItem;
        std::function<bool(ClientObject &object, ClientObject &target)> equipItem;
        std::function<bool(ClientObject &object, ClientObject &target, int arrangement)> equipItemInArrangement;
    };
    static Services &services();
    static void unimplemented(const char *what);        // logs "UNIMPLEMENTED: <what>" once per distinct text (stderr)
    static bool wasReported(const char *what);

    CuiWidget3dPaperdoll();

    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();
    virtual void Render(UICanvas &) const;
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);
    virtual bool IsDropOk(const UIWidget &widget, const UIString &dragType, const UIPoint &point);
    virtual UIWidget *GetCustomDragWidget(const UIPoint &point, UIPoint &offset);
    using CuiWidget3dObjectViewer::GetCustomDragWidget;

    TangibleObject *findSelectedObject();
    void setAllowManipulation(bool b) { m_allowManipulation = b; }
    bool getAllowManipulation() const { return m_allowManipulation; }
    CuiContainerSelectionChanged::TransceiverType &getTransceiverSelection() { return *m_transceiverSelection; }

    // state (tests, the equipment page)
    UIBaseObject *getEquipCursor() const { return m_equipCursor; }
    const UIPoint &getLastCursorPos() const { return m_lastCursorPos; }
    int getSelectedWearableIndex() const { return m_selectedWearableIndex; }
    int getSelectedAttachableIndex() const { return m_selectedAttachableIndex; }
    const Transform &getSelectedAttachableTransform() const { return m_selectedAttachableTransform; }
    const BoxExtent &getSelectedBoxExtent() const { return m_selectedBoxExtent; }
    const BoxExtent &getDraggingBoxExtent() const { return m_draggingBoxExtent; }
    bool isDragInProgress() const { return m_dragInProgress; }
    const DragTargetInfoVector &getDragTargetInfo() const { return *m_dragTargetInfo; }
    const SlotId &getHairSlot() const { return *m_hairSlot; }

    // The x87 order of the inlined Transform::rotateTranslate_p2l copies of Notify (exposed for the tests).  d = point - position; dragTarget: d stored as floats,
    // z = (m22 dz + m12 dy) + m02 dx, y = (m11 dy + m01 dx) + m21 dz, x = (m00 dx + m20 dz) + m10 dy; hoverStart: dx, dy floats, dz kept
    // unrounded for z only, z = (dz m22 + dx m02) + dy m12, y = (dz m21 + dx m01) + dy m11, x = (dz m20 + dy m10) + dx m00; hoverEnd: d unrounded
    // same sums as hoverStart; attachable: d unrounded, z = (dx m02 + dz m22) + dy m12, y = (dx m01 + dz m21) + dy m11, x = (dx m00 + dz m20) + dy m10
    enum P2lOrder { P2L_DragTarget, P2L_HoverStart, P2L_HoverEnd, P2L_Attachable };
    static Vector rotateTranslateP2l(const Transform &transform, const Vector &point, P2lOrder order);
    // the cursor ray in world space (camera position, and that position + 10000 * the camera-to-world rotated reverse projection of the cursor)
    static void computeCursorRay(const Camera &camera, const UIPoint &cursor, Vector &worldStart, Vector &worldEnd);

protected:
    virtual ~CuiWidget3dPaperdoll();

private:
    CuiWidget3dPaperdoll(const CuiWidget3dPaperdoll &);
    CuiWidget3dPaperdoll &operator=(const CuiWidget3dPaperdoll &);

    void handleDragOver(const UIMessage &msg);                                     // the DragOver branch
    void handleDragEnd(const UIMessage &msg);                                      // the DragEnd branch

    UIBaseObject *m_equipCursor;                       // +0x238 (a UICursor, "/styles.cursors.equip")
    UIPoint m_lastCursorPos;                           // +0x23c
    BoxExtent m_selectedBoxExtent;                     // +0x244
    int m_selectedWearableIndex;                       // +0x278
    Transform m_selectedAttachableTransform;           // +0x27c
    int m_selectedAttachableIndex;                     // +0x2ac
    bool m_dragInProgress;                             // +0x2b0
    BoxExtent m_draggingBoxExtent;                     // +0x2b4
    DragTargetInfoVector *m_dragTargetInfo;            // +0x2e8
    SlotId *m_hairSlot;                                // +0x2ec
    CuiContainerSelectionChanged::TransceiverType *m_transceiverSelection;   // +0x2f0
    bool m_allowManipulation;                          // +0x2f4
};

#endif
