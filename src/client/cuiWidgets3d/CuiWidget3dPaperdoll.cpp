// CuiWidget3dPaperdoll.cpp -- see CuiWidget3dPaperdoll.h.
#include "CuiWidget3dPaperdoll.h"

#include "Appearance.h"
#include "AxialBox.h"
#include "CameraMath.h"
#include "ClientObject.h"
#include "ContainedByProperty.h"
#include "CreatureObject.h"
#include "CrcName.h"
#include "CuiDragInfo.h"
#include "Extent.h"
#include "Fatal.h"
#include "ObjectListCamera.h"
#include "ShaderTemplateList.h"
#include "SkeletalAppearance2.h"
#include "Skeleton.h"
#include "SlotId.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "Sphere.h"
#include "StringId.h"
#include "TangibleObject.h"
#include "CrcStrings.h"
#include "UICanvas.h"
#include "UICursor.h"
#include "UIMessage.h"
#include "UIWidget.h"
#include "X87Precision.h"
#include "clientGraphics/Graphics.h"

#include <cstdio>
#include <set>
#include <string>

namespace
{
    inline float F(double v) { return static_cast<float>(v); }

    // the tooltip of the figure: this translation unit's own copy of StringId("ui", "tooltip_viewer_3d_controls")
    const StringId &tooltipViewer3dControls()
    {
        static const StringId s_id("ui", "tooltip_viewer_3d_controls");
        return s_id;
    }

    std::set<std::string> &reportedUnimplemented()
    {
        static std::set<std::string> *const reported = new std::set<std::string>;
        return *reported;
    }

    // the inlined Sphere constructor: a negative radius is WarningStrictFatal("Sphere has negative radius!")
    Sphere makeSphere(const Vector &center, float radius)
    {
        if (radius < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");
        return Sphere(center, radius);
    }

    // BoxExtent::set(min, max, center, radius) as the paperdoll inlines it: the box first (+0x1c / +0x28), then the sphere (+0x8)
    void setBoxExtent(BoxExtent &extent, const Vector &min, const Vector &max, const Sphere &sphere)
    {
        AxialBox box;
        box.setMin(min);
        box.setMax(max);
        extent.setBoxKeepSphere(box);
        extent.setSphere(sphere);
    }

    // CuiInventoryManager seams (not reconstructed)
    bool callUnequipItem(ClientObject &object, ClientObject &target)
    {
        CuiWidget3dPaperdoll::Services &s = CuiWidget3dPaperdoll::services();
        if (!s.unequipItem)
        {
            CuiWidget3dPaperdoll::unimplemented("CuiWidget3dPaperdoll: CuiInventoryManager::unequipItem (services.unequipItem not set)");
            return false;
        }
        return s.unequipItem(object, target);
    }

    bool callEquipItem(ClientObject &object, ClientObject &target)
    {
        CuiWidget3dPaperdoll::Services &s = CuiWidget3dPaperdoll::services();
        if (!s.equipItem)
        {
            CuiWidget3dPaperdoll::unimplemented("CuiWidget3dPaperdoll: CuiInventoryManager::equipItem (services.equipItem not set)");
            return false;
        }
        return s.equipItem(object, target);
    }

    bool callEquipItemInArrangement(ClientObject &object, ClientObject &target, int arrangement)
    {
        CuiWidget3dPaperdoll::Services &s = CuiWidget3dPaperdoll::services();
        if (!s.equipItemInArrangement)
        {
            CuiWidget3dPaperdoll::unimplemented("CuiWidget3dPaperdoll: CuiInventoryManager::equipItem(arrangement) (services.equipItemInArrangement not set)");
            return false;
        }
        return s.equipItemInArrangement(object, target, arrangement);
    }

    // ContainerInterface::getSlottedContainer / getSlottedContainmentProperty (Object::getProperty)
    SlottedContainer *getSlottedContainer(Object &object)
    {
        return static_cast<SlottedContainer *>(object.getSlottedContainerProperty());
    }

    const SlottedContainmentProperty *getSlottedContainmentProperty(Object &object)
    {
        return static_cast<const SlottedContainmentProperty *>(object.getProperty(SlottedContainmentProperty::getClassPropertyId()));
    }
}

const char *const CuiWidget3dPaperdoll::TypeName = "CuiWidget3dPaperdoll";

CuiWidget3dPaperdoll::Services &CuiWidget3dPaperdoll::services()
{
    static Services s;
    return s;
}

void CuiWidget3dPaperdoll::unimplemented(const char *what)
{
    const std::string text(what ? what : "");
    if (reportedUnimplemented().insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

bool CuiWidget3dPaperdoll::wasReported(const char *what)
{
    return reportedUnimplemented().count(std::string(what ? what : "")) != 0;
}

// ------------------------------------------------------------------------------------------------------------------------------------ construction

CuiWidget3dPaperdoll::CuiWidget3dPaperdoll()
: CuiWidget3dObjectViewer(),
  m_equipCursor(nullptr),
  m_lastCursorPos(0, 0),
  m_selectedBoxExtent(),
  m_selectedWearableIndex(-1),
  m_selectedAttachableTransform(),
  m_selectedAttachableIndex(-1),
  m_dragInProgress(false),
  m_draggingBoxExtent(),
  m_dragTargetInfo(new DragTargetInfoVector),                                // new 0xc
  m_hairSlot(new SlotId(SlotIdManager::findSlotId(CrcName("hair")))),       // ConstCharCrcLowerString
  m_transceiverSelection(new CuiContainerSelectionChanged::TransceiverType), // new 0x38
  m_allowManipulation(false)
{
    m_selectedAttachableTransform.resetRotateTranslate_l2p();                 // the identity stores +0x27c .. +0x2a8
    SetLocalTooltip(tooltipViewer3dControls().localize());
}

CuiWidget3dPaperdoll::~CuiWidget3dPaperdoll()
{
    delete m_transceiverSelection;
    m_transceiverSelection = nullptr;
    delete m_dragTargetInfo;
    m_dragTargetInfo = nullptr;
    m_equipCursor = nullptr;
    delete m_hairSlot;
    m_hairSlot = nullptr;
}

const char *CuiWidget3dPaperdoll::GetTypeName() const { return TypeName; }
UIBaseObject *CuiWidget3dPaperdoll::Clone() const { return new CuiWidget3dPaperdoll; }

// no properties of its own
void CuiWidget3dPaperdoll::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const { CuiWidget3dObjectViewer::GetPropertyNames(in, forCopy); }
bool CuiWidget3dPaperdoll::SetProperty(const UILowerString &name, const UIString &value) { return CuiWidget3dObjectViewer::SetProperty(name, value); }
bool CuiWidget3dPaperdoll::GetProperty(const UILowerString &name, UIString &value) const { return CuiWidget3dObjectViewer::GetProperty(name, value); }

void CuiWidget3dPaperdoll::Link()
{
    m_equipCursor = dynamic_cast<UICursor *>(GetObjectFromPath("/styles.cursors.equip", TUICursor));   // __RTDynamicCast
    CuiWidget3dObjectViewer::Link();                                           // UIBaseObject::Link
}

// ------------------------------------------------------------------------------------------------------------------------------------ geometry helpers

Vector CuiWidget3dPaperdoll::rotateTranslateP2l(const Transform &transform, const Vector &point, P2lOrder order)
{
    const X87::Rounder q;
    const float(&m)[3][4] = transform.matrix;
    const double dxr = q(static_cast<double>(point.x) - m[0][3]);
    const double dyr = q(static_cast<double>(point.y) - m[1][3]);
    const double dzr = q(static_cast<double>(point.z) - m[2][3]);
    switch (order)
    {
    case P2L_DragTarget:
    {
        const double dx = F(dxr), dy = F(dyr), dz = F(dzr);                    // fstp [ebp-0x14] / [ebp-0x1c] / [ebp-0x18]
        const float z = F(q(q(q(m[2][2] * dz) + q(m[1][2] * dy)) + q(m[0][2] * dx)));
        const float y = F(q(q(q(m[1][1] * dy) + q(m[0][1] * dx)) + q(m[2][1] * dz)));
        const float x = F(q(q(q(m[0][0] * dx) + q(m[2][0] * dz)) + q(m[1][0] * dy)));
        return Vector(x, y, z);
    }
    case P2L_HoverStart:
    {
        const double dx = F(dxr), dy = F(dyr), dzf = F(dzr);                   // dz: fst (the unrounded value is used once, for z)
        const float z = F(q(q(q(dzr * m[2][2]) + q(dx * m[0][2])) + q(dy * m[1][2])));
        const float y = F(q(q(q(dzf * m[2][1]) + q(dx * m[0][1])) + q(dy * m[1][1])));
        const float x = F(q(q(q(dzf * m[2][0]) + q(dy * m[1][0])) + q(dx * m[0][0])));
        return Vector(x, y, z);
    }
    case P2L_HoverEnd:
    {
        const float z = F(q(q(q(dzr * m[2][2]) + q(dyr * m[1][2])) + q(dxr * m[0][2])));
        const float y = F(q(q(q(dzr * m[2][1]) + q(dyr * m[1][1])) + q(dxr * m[0][1])));
        const float x = F(q(q(q(dzr * m[2][0]) + q(dyr * m[1][0])) + q(dxr * m[0][0])));
        return Vector(x, y, z);
    }
    case P2L_Attachable:
    default:
    {
        const float z = F(q(q(q(dxr * m[0][2]) + q(dzr * m[2][2])) + q(dyr * m[1][2])));
        const float y = F(q(q(q(dxr * m[0][1]) + q(dzr * m[2][1])) + q(dyr * m[1][1])));
        const float x = F(q(q(q(dxr * m[0][0]) + q(dzr * m[2][0])) + q(dyr * m[1][0])));
        return Vector(x, y, z);
    }
    }
}

void CuiWidget3dPaperdoll::computeCursorRay(const Camera &camera, const UIPoint &cursor, Vector &worldStart, Vector &worldEnd)
{
    const X87::Rounder q;
    worldStart = camera.getTransform_o2w().getPosition_p();                   // Vector(m03, m13, m23)
    const Vector viewDirection = camera.reverseProjectInViewportSpace(cursor.x - camera.getViewportX0(), cursor.y - camera.getViewportY0());
    const Vector direction = CameraMath::rotateL2P_4361f0(camera.getTransform_o2w(), viewDirection);
    const double k = static_cast<double>(10000.0f);
    const float dx = F(q(static_cast<double>(direction.x) * k));              // the x product is stored ([ebp-0x24]) ...
    const double dy = q(static_cast<double>(direction.y) * k);                // ... y and z stay on the FPU stack
    const double dz = q(static_cast<double>(direction.z) * k);
    worldEnd.z = F(q(static_cast<double>(worldStart.z) + dz));
    worldEnd.y = F(q(static_cast<double>(worldStart.y) + dy));
    worldEnd.x = F(q(static_cast<double>(dx) + worldStart.x));
}

// ------------------------------------------------------------------------------------------------------------------------------------ rendering

void CuiWidget3dPaperdoll::Render(UICanvas &canvas) const
{
    CuiWidget3dPaperdoll *const self = const_cast<CuiWidget3dPaperdoll *>(this);
    self->renderObject(canvas);
    if (m_allowManipulation)
    {
        Graphics::setStaticShader(ShaderTemplateList::get3dVertexColorZStaticShader(), 0);
        if (m_dragInProgress)
        {
            for (DragTargetInfoVector::const_iterator it = m_dragTargetInfo->begin(); it != m_dragTargetInfo->end(); ++it)
            {
                Transform full;
                full.multiply(getObjectToWorld(), it->transform);
                Graphics::setObjectToWorldTransformAndScale(full, Vector::xyz111);
                Graphics::drawExtent(&m_draggingBoxExtent, it->selected ? VectorArgb::solidGreen : VectorArgb::solidYellow);
            }
        }
        if (m_selectedWearableIndex >= 0)
        {
            Graphics::setObjectToWorldTransformAndScale(getObjectToWorld(), Vector::xyz111);
            Graphics::drawExtent(&m_selectedBoxExtent, VectorArgb::solidGreen);
        }
        if (m_selectedAttachableIndex >= 0)
        {
            Graphics::setObjectToWorldTransformAndScale(m_selectedAttachableTransform, Vector::xyz111);
            Graphics::drawExtent(&m_selectedBoxExtent, VectorArgb::solidGreen);
        }
    }
    self->restoreViewport();
}

// ------------------------------------------------------------------------------------------------------------------------------------ selection

TangibleObject *CuiWidget3dPaperdoll::findSelectedObject()
{
    ClientObject *const figure = getObject();
    if (!figure)
        return nullptr;
    SkeletalAppearance2 *const skeletal = dynamic_cast<SkeletalAppearance2 *>(figure->getAppearance());
    if (!skeletal)
        return nullptr;                                                       // (the original dereferences it unchecked)
    const Appearance *appearance = nullptr;
    if (m_selectedWearableIndex >= 0)
        appearance = static_cast<const SkeletalAppearance2 *>(skeletal)->getWearableAppearance(m_selectedWearableIndex);
    else if (m_selectedAttachableIndex >= 0)
        appearance = skeletal->getAttachedAppearance(m_selectedAttachableIndex);
    else
        return nullptr;
    if (!appearance)
        return nullptr;
    return dynamic_cast<TangibleObject *>(const_cast<Object *>(appearance->getOwner()));   // +0xc, Object -> TangibleObject
}

// ------------------------------------------------------------------------------------------------------------------------------------ messages

bool CuiWidget3dPaperdoll::OnMessage(UIWidget *context, const UIMessage &msg)
{
    ClientObject *const figure = getObject();
    if (!figure)
        return true;

    if (msg.Type == UIMessage::LeftMouseDoubleClick && m_allowManipulation)
    {
        TangibleObject *const object = findSelectedObject();
        if (object)
        {
            TangibleObject *const target = dynamic_cast<TangibleObject *>(figure);
            if (target)
                callUnequipItem(*object, *target);
            return false;
        }
    }

    if (msg.Type == UIMessage::LeftMouseDown && m_allowManipulation)
    {
        TangibleObject *const object = findSelectedObject();
        m_transceiverSelection->emitMessage(CuiContainerSelectionChanged::Payload(0, object));   // the inlined Transceiver emit
    }

    if (msg.Type == UIMessage::MouseMove)
    {
        const UIPoint world = GetWorldLocation();
        m_lastCursorPos.x = msg.MouseCoords.x + world.x;
        m_lastCursorPos.y = msg.MouseCoords.y + world.y;
    }

    switch (msg.Type)
    {
    case UIMessage::DragOver:
        if (!m_dragInProgress && msg.DragObject)
            handleDragOver(msg);
        return false;

    case UIMessage::DragStart:
        return false;

    case UIMessage::DragEnd:
        if (!msg.DragObject)
            return false;
        handleDragEnd(msg);
        return false;

    case UIMessage::DragCancel:
        m_dragInProgress = false;
        if (msg.DragSource == this)
        {
            msg.DragObject->Detach(nullptr);                                  // vtable +0x14
            return false;
        }
        return true;

    case UIMessage::MouseExit:
        m_dragInProgress = false;
        return true;

    default:
        return CuiWidget3dObjectViewer::OnMessage(context, msg);
    }
}

// the DragOver branch: collect the places the dragged item can go
void CuiWidget3dPaperdoll::handleDragOver(const UIMessage &msg)
{
    SetCursor(nullptr);
    m_dragInProgress = true;
    m_dragTargetInfo->clear();

    const CuiDragInfo dragInfo(*msg.DragObject);
    ClientObject *const moving = dragInfo.getClientObject();
    if (!moving)
        return;
    TangibleObject *const tangible = dynamic_cast<TangibleObject *>(moving);
    if (!tangible)
        return;

    ClientObject *const figure = getObject();
    Appearance *const appearance = moving->getAppearance();                   // +0x28
    SkeletalAppearance2 *const movingSkeletal = dynamic_cast<SkeletalAppearance2 *>(appearance);
    SlottedContainer *const slotted = getSlottedContainer(*figure);
    const SlottedContainmentProperty *const slottedProperty = getSlottedContainmentProperty(*tangible);
    CreatureObject *const creature = dynamic_cast<CreatureObject *>(figure);
    if (creature && !creature->isAppearanceWearable(*moving, nullptr))
        return;
    if (!slotted || !slottedProperty)
        return;

    if (movingSkeletal)
    {
        // a wearable: every valid arrangement whose slot list is not empty, at the figure's origin
        std::vector<int> validArrangements;
        Container::ContainerErrorCode error = Container::CEC_Success;
        slotted->getValidArrangements(*moving, validArrangements, error, false, false);
        for (std::vector<int>::const_iterator it = validArrangements.begin(); it != validArrangements.end(); ++it)
        {
            const SlottedContainmentProperty::SlotArrangement &slotIds = slottedProperty->getSlotArrangement(*it);
            if (slotIds.empty())
                continue;
            DragTargetInfo info;
            info.arrangement = *it;
            info.transform = Transform::identity;
            info.selected = false;
            info.firstSlotIdNumber = slotIds.front().getSlotId();
            m_dragTargetInfo->push_back(info);
        }
        const BoxExtent &box = movingSkeletal->getExactMeshExtent();
        setBoxExtent(m_draggingBoxExtent, box.getMin(), box.getMax(), makeSphere(box.getSphere().getCenter(), box.getSphere().getRadius()));
        return;
    }

    if (!appearance)
        return;                                                               // (the original dereferences it unchecked)
    const Extent *const extent = appearance->getExtent();                     // vtable +0x14
    if (!extent)
        return;
    const Sphere &sphere = extent->getSphere();
    const BoxExtent *const box = dynamic_cast<const BoxExtent *>(extent);
    if (box)
        setBoxExtent(m_draggingBoxExtent, box->getMin(), box->getMax(), makeSphere(sphere.getCenter(), sphere.getRadius()));
    else
    {
        // every product and sum is stored as a float
        const float radius = sphere.getRadius();
        const Vector &center = sphere.getCenter();
        const float cz = Vector::xyz111.z * radius;
        const float cy = Vector::xyz111.y * radius;
        const float cx = radius * Vector::xyz111.x;
        const Vector boxMax(cx + center.x, cy + center.y, cz + center.z);
        const Vector boxMin(center.x - cx, center.y - cy, center.z - cz);
        setBoxExtent(m_draggingBoxExtent, boxMin, boxMax, makeSphere(center, radius));
    }

    // a rigid item: the hardpoint of every appearance related slot of every valid arrangement, in the figure's skeleton
    SkeletalAppearance2 *const figureSkeletal = dynamic_cast<SkeletalAppearance2 *>(figure->getAppearance());
    if (!figureSkeletal)
        return;
    const Skeleton *const skeleton = static_cast<const SkeletalAppearance2 *>(figureSkeletal)->getDisplayLodSkeleton();
    if (!skeleton)
        return;
    const Transform *const jointToRoot = skeleton->getJointToRootTransformArray();
    std::vector<int> returnList;
    Container::ContainerErrorCode error = Container::CEC_Success;
    slotted->getValidArrangements(*moving, returnList, error, false, false);
    for (std::vector<int>::const_iterator it = returnList.begin(); it != returnList.end(); ++it)
    {
        const SlottedContainmentProperty::SlotArrangement &slotIds = slottedProperty->getSlotArrangement(*it);
        for (SlottedContainmentProperty::SlotArrangement::const_iterator slot = slotIds.begin(); slot != slotIds.end(); ++slot)
        {
            if (!SlotIdManager::isSlotAppearanceRelated(*slot))
                continue;
            const CrcName &hardpointName = SlotIdManager::getSlotHardpointName(*slot);
            if (hardpointName.getString()[0] == '\0')                         // CrcString::isEmpty
                continue;
            int transformIndex = 0;
            bool found = false;
            const TemporaryCrcString name(hardpointName.getString(), false);
            skeleton->findTransformIndex(name, &transformIndex, &found);
            if (!found || transformIndex < 0)
                continue;
            DragTargetInfo info;
            info.arrangement = *it;
            info.transform = jointToRoot[transformIndex];
            info.selected = false;
            info.firstSlotIdNumber = slotIds.front().getSlotId();
            m_dragTargetInfo->push_back(info);
        }
    }
}

// the DragEnd branch: equip the dropped item (in the selected arrangement when the figure can be manipulated)
void CuiWidget3dPaperdoll::handleDragEnd(const UIMessage &msg)
{
    const CuiDragInfo dragInfo(*msg.DragObject);
    ClientObject *const moving = dragInfo.getClientObject();
    TangibleObject *const target = dynamic_cast<TangibleObject *>(getObject());
    if (moving && m_dragInProgress && !m_dragTargetInfo->empty())
    {
        TangibleObject *const tangible = dynamic_cast<TangibleObject *>(moving);
        if (!m_allowManipulation)
        {
            if (!tangible || !target || !callEquipItem(*tangible, *target))
                Warning("somehow could not add the item in default arrangement.\n");
        }
        else
        {
            for (DragTargetInfoVector::const_iterator it = m_dragTargetInfo->begin(); it != m_dragTargetInfo->end(); ++it)
            {
                if (!it->selected)
                    continue;
                if (!tangible || !target || !callEquipItemInArrangement(*tangible, *target, it->arrangement))
                    Warning("somehow could not add the item in the specified arrangement.\n");
                break;
            }
        }
    }
    m_dragInProgress = false;
    if (msg.DragSource == this)
        msg.DragObject->Detach(nullptr);
}

void CuiWidget3dPaperdoll::Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode)
{
    ClientObject *const figure = getObject();
    if (!figure)
        return;
    m_selectedAttachableIndex = -1;
    m_selectedWearableIndex = -1;

    if (IsUnderMouse())                                                       // the attribute bit 0x10 at +0x7c
    {
        SetLocalTooltip(UIString());
        Vector worldStart, worldEnd;
        computeCursorRay(*getCamera(), m_lastCursorPos, worldStart, worldEnd);

        if (m_dragInProgress)
        {
            if (m_allowManipulation)
            {
                float minIntersection = 10000.0f;                             // 0x461c4000
                DragTargetInfo *minInfo = nullptr;
                for (DragTargetInfoVector::iterator it = m_dragTargetInfo->begin(); it != m_dragTargetInfo->end(); ++it)
                {
                    it->selected = false;
                    Transform full;
                    full.multiply(getObjectToWorld(), it->transform);
                    const Vector objectStart = rotateTranslateP2l(full, worldStart, P2L_DragTarget);
                    const Vector objectEnd = rotateTranslateP2l(full, worldEnd, P2L_DragTarget);
                    float t = 0.0f;
                    if (m_draggingBoxExtent.intersect(objectStart, objectEnd, &t) && t < minIntersection)
                    {
                        minIntersection = t;
                        minInfo = &*it;
                    }
                }
                if (minInfo)
                {
                    minInfo->selected = true;
                    const CrcName &slotName = SlotIdManager::getSlotName(SlotId(minInfo->firstSlotIdNumber));
                    SetLocalTooltip(UIUnicode::narrowToWide(slotName.getString()));
                }
            }
            else
                SetLocalTooltip(UIString());
        }
        else if (m_allowManipulation)
        {
            const Vector objectStart = rotateTranslateP2l(getObjectToWorld(), worldStart, P2L_HoverStart);
            const Vector objectEnd = rotateTranslateP2l(getObjectToWorld(), worldEnd, P2L_HoverEnd);
            SkeletalAppearance2 *const skeletal = dynamic_cast<SkeletalAppearance2 *>(figure->getAppearance());
            if (skeletal)                                                     // (the original dereferences it unchecked)
            {
                float minIntersection = 10000.0f;
                const Appearance *minAppearance = nullptr;
                const Extent *minExtent = nullptr;

                // the attached (rigid) appearances, in the space of their hardpoint
                const int attachedCount = skeletal->getAttachedAppearanceCount();
                const Skeleton *const skeleton = static_cast<const SkeletalAppearance2 *>(skeletal)->getDisplayLodSkeleton();
                if (skeleton)
                {
                    const Transform *const jointToRoot = skeleton->getJointToRootTransformArray();
                    for (int i = 0; i < attachedCount; ++i)
                    {
                        Appearance *const attached = skeletal->getAttachedAppearance(i);
                        if (!attached)
                            continue;
                        const Extent *const extent = attached->getExtent();
                        const int transformIndex = skeleton->getTransformIndex(skeletal->getAttachedAppearanceTransformName(i));
                        if (!extent || transformIndex < 0)
                            continue;
                        const Transform &transform = jointToRoot[transformIndex];
                        const Vector attachedStart = rotateTranslateP2l(transform, objectStart, P2L_Attachable);
                        const Vector attachedEnd = rotateTranslateP2l(transform, objectEnd, P2L_Attachable);
                        float t = 0.0f;
                        if (extent->intersect(attachedStart, attachedEnd, &t) && t < minIntersection)
                        {
                            minIntersection = t;
                            minAppearance = attached;
                            minExtent = extent;
                            m_selectedAttachableIndex = i;
                            m_selectedAttachableTransform.multiply(getObjectToWorld(), transform);
                        }
                    }
                }

                // the worn skeletal appearances (not the hair, only what the figure itself contains)
                const int wearableCount = skeletal->getWearableCount();
                SlottedContainer *const slotted = getSlottedContainer(*figure);
                Object *hair = nullptr;
                if (slotted)
                {
                    Container::ContainerErrorCode error = Container::CEC_Success;
                    hair = slotted->getObjectInSlot(*m_hairSlot, error).getObject();
                }
                for (int i = 0; i < wearableCount; ++i)
                {
                    SkeletalAppearance2 *const wearable = const_cast<SkeletalAppearance2 *>(static_cast<const SkeletalAppearance2 *>(skeletal)->getWearableAppearance(i));
                    if (!wearable)
                        continue;
                    const Object *const owner = wearable->getOwner();
                    if (!owner || owner == hair)
                        continue;
                    const ContainedByProperty *const containedBy = owner->getContainedByProperty();   // vtable +0x24
                    if (!containedBy || containedBy->getContainedBy() != figure)
                        continue;
                    const BoxExtent &extent = wearable->getExactMeshExtent();
                    float t = 0.0f;
                    if (extent.intersect(objectStart, objectEnd, &t) && t < minIntersection)
                    {
                        minIntersection = t;
                        minAppearance = wearable;
                        minExtent = &extent;
                        m_selectedWearableIndex = i;
                        m_selectedAttachableIndex = -1;
                    }
                }

                if (minAppearance && minExtent)
                {
                    SetCursor(m_equipCursor);
                    setMouseDraggable(false);
                    setAllowMouseWheel(true);                                 // +0x180 := 1
                    SetDragable(true);
                    const Sphere &sphere = minExtent->getSphere();
                    const BoxExtent *const box = dynamic_cast<const BoxExtent *>(minExtent);
                    if (box)
                        setBoxExtent(m_selectedBoxExtent, box->getMin(), box->getMax(), makeSphere(sphere.getCenter(), sphere.getRadius()));
                    else
                    {
                        // x * r stays on the FPU stack, y * r and z * r are stored
                        const X87::Rounder q;
                        const float radius = sphere.getRadius();
                        const Vector &center = sphere.getCenter();
                        const double cx = q(static_cast<double>(Vector::xyz111.x) * radius);
                        const float cy = F(q(static_cast<double>(radius) * Vector::xyz111.y));
                        const float cz = F(q(static_cast<double>(radius) * Vector::xyz111.z));
                        const Vector boxMax(F(q(cx + center.x)), F(q(static_cast<double>(cy) + center.y)), F(q(static_cast<double>(cz) + center.z)));
                        const Vector boxMin(F(q(static_cast<double>(center.x) - cx)), F(q(static_cast<double>(center.y) - cy)), F(q(static_cast<double>(center.z) - cz)));
                        setBoxExtent(m_selectedBoxExtent, boxMin, boxMax, makeSphere(center, radius));
                    }
                    const Object *const owner = minAppearance->getOwner();
                    ClientObject *const ownerClient = owner ? const_cast<Object *>(owner)->asClientObject() : nullptr;
                    if (ownerClient)
                        SetLocalTooltip(ownerClient->getLocalizedName());
                }
                else
                {
                    SetCursor(nullptr);
                    setMouseDraggable(true);
                    SetDragable(false);
                }
            }
        }
    }
    CuiWidget3dObjectViewer::Notify(notifyingObject, contextObject, notificationCode);
}

// ------------------------------------------------------------------------------------------------------------------------------------ drag and drop

bool CuiWidget3dPaperdoll::IsDropOk(const UIWidget &, const UIString &, const UIPoint &)
{
    if (!m_dragInProgress || m_dragTargetInfo->empty())
        return false;
    if (!m_allowManipulation)
        return true;
    for (DragTargetInfoVector::const_iterator it = m_dragTargetInfo->begin(); it != m_dragTargetInfo->end(); ++it)
        if (it->selected)
            return true;
    return false;
}

// dragging a worn item off the figure unequips it into a small object viewer
UIWidget *CuiWidget3dPaperdoll::GetCustomDragWidget(const UIPoint &point, UIPoint &)
{
    ClientObject *const figure = getObject();
    if (!figure)
        return nullptr;
    TangibleObject *const target = dynamic_cast<TangibleObject *>(figure);
    TangibleObject *const objectToRemove = findSelectedObject();
    if (!objectToRemove || !target)
        return nullptr;
    if (!callUnequipItem(*objectToRemove, *target))
        return nullptr;

    CuiWidget3dObjectViewer *const viewer = new CuiWidget3dObjectViewer;      // new 0x238
    const float zero[3] = { 0.0f, 0.0f, 0.0f };
    viewer->setObject(objectToRemove, zero, zero);
    viewer->setAutoComputeView(true);
    viewer->setRotateSpeed(1.0f);
    viewer->setMouseDraggable(false);
    viewer->SetName("IconViewerTransferWearableFromPlayer");
    viewer->setListening(false);
    viewer->SetProperty(UIWidget::PropertyName::DragType, UIUnicode::narrowToWide("GameObject"));   // vtable +0x2c
    viewer->SetSize(UISize(64, 64));                                          // vtable +0x78
    viewer->SetLocation(point, false);
    viewer->setYaw(getYaw());
    viewer->Attach(nullptr);                                                  // vtable +0x10

    // the lighting of the viewer is linked through the paperdoll's parent
    UIBaseObject *const parent = GetParent();
    if (parent && parent->IsA(TUIWidget))
    {
        if (parent->AddChild(viewer))                                         // vtable +0x40
        {
            viewer->Link();                                                   // vtable +0x68
            parent->RemoveChild(viewer);                                      // vtable +0x44
        }
    }
    return viewer;
}
