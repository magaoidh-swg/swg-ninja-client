// CuiWidget3dObjectViewer.cpp -- see CuiWidget3dObjectViewer.h.
#include "CuiWidget3dObjectViewer.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "BoxExtent.h"
#include "CameraMath.h"
#include "ClientObject.h"
#include "Clock.h"
#include "CreatureObject.h"
#include "CuiLayerRenderer.h"
#include "CuiWidget3dCommon.h"
#include "Extent.h"
#include "Fatal.h"
#include "clientGraphics/Graphics.h"
#include "Light.h"
#include "ManufactureSchematicObject.h"
#include "NetworkId.h"
#include "ObjectList.h"
#include "ShaderTemplateList.h"
#include "SkeletalAppearance2.h"
#include "UICanvas.h"
#include "UIClock.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIRectangleStyle.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UIUtils.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>

namespace
{
    // initialiser: pi * 0.125 (the default horizontal field of view)
    float defaultFieldOfView() { return static_cast<float>(static_cast<double>(CuiWidget3d::kPi) * static_cast<double>(0.125f)); }

    const float kPiF = 3.1415927f;

    float F(double v) { return static_cast<float>(v); }
}

const char *const CuiWidget3dObjectViewer::TypeName = "CuiWidget3dObjectViewer";

// the UILowerString statics (initialisers)
const UILowerString CuiWidget3dObjectViewer::PropertyName::ObjectOriginOffsetY("ObjectOriginOffsetY");
const UILowerString CuiWidget3dObjectViewer::PropertyName::ObjectYaw("ObjectYaw");
const UILowerString CuiWidget3dObjectViewer::PropertyName::ObjectPitch("ObjectPitch");
const UILowerString CuiWidget3dObjectViewer::PropertyName::LightYaw("LightYaw");
const UILowerString CuiWidget3dObjectViewer::PropertyName::LightPitch("LightPitch");
const UILowerString CuiWidget3dObjectViewer::PropertyName::LightAmbientColor("LightAmbientColor");
const UILowerString CuiWidget3dObjectViewer::PropertyName::DefaultRotateSpeed("DefaultRotateSpeed");
const UILowerString CuiWidget3dObjectViewer::PropertyName::MouseDraggable("MouseDraggable");
const UILowerString CuiWidget3dObjectViewer::PropertyName::AutoComputeView("AutoComputeView");
const UILowerString CuiWidget3dObjectViewer::PropertyName::DragRemoveObject("DragRemoveObject");
const UILowerString CuiWidget3dObjectViewer::PropertyName::TextStyle("TextStyle");
const UILowerString CuiWidget3dObjectViewer::PropertyName::HeadShot("HeadShot");
const UILowerString CuiWidget3dObjectViewer::PropertyName::RStyleOverlay("RStyleOverlay");
const UILowerString CuiWidget3dObjectViewer::PropertyName::RStyleOverlayColor("RStyleOverlayColor");
const UILowerString CuiWidget3dObjectViewer::PropertyName::RStyleOverlayOpacity("RStyleOverlayOpacity");

// ------------------------------------------------------------------------------------------------------------------------------------ construction

CuiWidget3dObjectViewer::CuiWidget3dObjectViewer()
: UIWidget(),
  m_viewDirty(false),
  m_camera(nullptr),
  m_objectOriginOffsetY(0.0f),
  m_cameraZoomedIn(0.0f, 0.0f, 0.0f),
  m_cameraZoomedOut(0.0f, 0.0f, 0.0f),
  m_mouseDraggableByte(true),
  m_objectList(nullptr),
  m_keyLight(nullptr),
  m_ambientLight(nullptr),
  m_cameraPosition(0.0f, 0.0f, 0.0f),
  m_yaw(0.0f),
  m_pitch(0.0f),
  m_lightPitch(0.3f),                // 0x3e99999a
  m_lightYaw(1.8f),                  // 0x3fe66666
  m_objectPitch(0.0f),
  m_objectYaw(1.1f),                 // 0x3f8ccccd
  m_lightAmbientColor(200, 200, 200, 255),
  m_rotateSpeed(0.02f),              // 0x3ca3d70a
  m_defaultRotateSpeed(0.02f),
  m_zoom(0.0f),
  m_zoomTarget(0.0f),
  m_lastMouseX(0),
  m_lastMouseY(0),
  m_lastMouseTime(0),
  m_objectId(NetworkId::cms_invalid),
  m_flags(0x241),                    // F_MouseDraggable | F_AlterObject | F_ListenerStopped
  m_textStyle(nullptr),
  m_textWidth(0),
  m_rStyleOverlay(nullptr),
  m_rStyleOverlayColor(UIColor::white),
  m_rStyleOverlayOpacity(1.0f),
  m_marginLeft(4),
  m_marginTop(4),
  m_marginRight(4),
  m_marginBottom(4)
{
    m_objectToWorld.resetRotateTranslate_l2p();
    m_sphere[0] = m_sphere[1] = m_sphere[2] = m_sphere[3] = 0.0f;

    m_camera = new ObjectListCamera(1);
    m_camera->setNearPlane(0.01f);

    m_objectList = new ObjectList(10);
    m_camera->addObjectList(m_objectList);

    m_keyLight = new Light(Light::T_parallel, VectorArgb::solidWhite);
    CuiWidget3d::setLightSpecular(*m_keyLight, VectorArgb::solidWhite);  // +0xd0 .. +0xf8 from the same white
    m_objectList->addObject(m_keyLight);

    m_ambientLight = new Light(Light::T_ambient, VectorArgb(1.0f, 0.2f, 0.2f, 0.2f));
    m_objectList->addObject(m_ambientLight);

    AddCallback(this);
}

CuiWidget3dObjectViewer::~CuiWidget3dObjectViewer()
{
    setRStyleOverlay(nullptr);
    m_objectList->removeObject(m_keyLight);
    delete m_keyLight;
    m_keyLight = nullptr;
    m_objectList->removeObject(m_ambientLight);
    delete m_ambientLight;
    m_ambientLight = nullptr;
    m_objectList->removeAll(false);
    m_camera->removeObjectList(m_objectList);
    delete m_objectList;                                      // free
    delete m_camera;
    m_objectList = nullptr;
    m_camera = nullptr;
    if ((m_flags & F_OwnsObject) && m_sourceObject.getPointer())
        delete m_sourceObject.getPointer();                   // the object in +0x124, deleting destructor
    m_sourceObject = nullptr;
    m_object = nullptr;
    setTextStyle(nullptr);
    // ~UINotificationServer, ~UINotification, ~UIEventCallback: members / bases
}

bool CuiWidget3dObjectViewer::IsA(const UITypeID type) const { return type == TUIWidget || type == TUIObject; }
const char *CuiWidget3dObjectViewer::GetTypeName() const { return TypeName; }
UIBaseObject *CuiWidget3dObjectViewer::Clone() const { return new CuiWidget3dObjectViewer; }
UIStyle *CuiWidget3dObjectViewer::GetStyle() const { return nullptr; }

void CuiWidget3dObjectViewer::SetSize(const UISize &size)
{
    UIWidget::SetSize(size);
    m_viewDirty = true;
}

// ------------------------------------------------------------------------------------------------------------------------------------ properties

void CuiWidget3dObjectViewer::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::TextStyle);
    in.push_back(PropertyName::RStyleOverlay);
    in.push_back(PropertyName::RStyleOverlayColor);
    in.push_back(PropertyName::RStyleOverlayOpacity);
    UIWidget::GetLinkPropertyNames(in);
}

void CuiWidget3dObjectViewer::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::ObjectOriginOffsetY);
    in.push_back(PropertyName::ObjectYaw);
    in.push_back(PropertyName::ObjectPitch);
    in.push_back(PropertyName::LightYaw);
    in.push_back(PropertyName::LightPitch);
    in.push_back(PropertyName::DefaultRotateSpeed);
    in.push_back(PropertyName::LightAmbientColor);
    in.push_back(PropertyName::MouseDraggable);
    in.push_back(PropertyName::AutoComputeView);
    in.push_back(PropertyName::DragRemoveObject);
    in.push_back(PropertyName::TextStyle);
    in.push_back(PropertyName::HeadShot);
    in.push_back(PropertyName::RStyleOverlay);
    in.push_back(PropertyName::RStyleOverlayColor);
    in.push_back(PropertyName::RStyleOverlayOpacity);
    UIWidget::GetPropertyNames(in, forCopy);
}

bool CuiWidget3dObjectViewer::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::ObjectOriginOffsetY)
        return UIUtils::ParseFloat(value, m_objectOriginOffsetY);
    if (name == PropertyName::DefaultRotateSpeed)
        return UIUtils::ParseFloat(value, m_defaultRotateSpeed);
    if (name == PropertyName::ObjectYaw)
        return UIUtils::ParseFloat(value, m_objectYaw);
    if (name == PropertyName::ObjectPitch)
        return UIUtils::ParseFloat(value, m_objectPitch);
    if (name == PropertyName::MouseDraggable)
    {
        bool b = false;
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setMouseDraggable(b);
        return true;
    }
    if (name == PropertyName::AutoComputeView)
    {
        bool b = false;
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setAutoComputeView(b);
        return true;
    }
    if (name == PropertyName::DragRemoveObject)
    {
        bool b = false;
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setDragRemoveObject(b);
        return true;
    }
    if (name == PropertyName::LightYaw)
        return UIUtils::ParseFloat(value, m_lightYaw);
    if (name == PropertyName::LightPitch)
        return UIUtils::ParseFloat(value, m_lightPitch);
    if (name == PropertyName::LightAmbientColor)
    {
        if (!UIUtils::ParseColor(value, m_lightAmbientColor))
            return false;
        updateAmbientLight();
        return true;
    }
    if (name == PropertyName::TextStyle)
    {
        UITextStyle *const style = UITextStyleManager::GetInstance().GetTextStyle(value);
        if (style || value.empty())
        {
            setTextStyle(style);
            return true;
        }
    }
    else if (name == PropertyName::HeadShot)
    {
        bool b = false;
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        setHeadShot(b);
        return true;
    }
    else if (name == PropertyName::RStyleOverlay)
    {
        UIBaseObject *const object = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIRectangleStyle);
        if (object || value.empty())
        {
            setRStyleOverlay(static_cast<UIRectangleStyle *>(object));
            RemoveProperty(name);       // vtable +0x24
            return true;
        }
    }
    else if (name == PropertyName::RStyleOverlayColor)
        return UIUtils::ParseColor(value, m_rStyleOverlayColor);
    else if (name == PropertyName::RStyleOverlayOpacity)
        return UIUtils::ParseFloat(value, m_rStyleOverlayOpacity);
    return UIWidget::SetProperty(name, value);
}

bool CuiWidget3dObjectViewer::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::ObjectOriginOffsetY)
        return UIUtils::FormatFloat(value, m_objectOriginOffsetY);
    if (name == PropertyName::DefaultRotateSpeed)
        return UIUtils::FormatFloat(value, m_defaultRotateSpeed);
    if (name == PropertyName::ObjectYaw)
        return UIUtils::FormatFloat(value, m_objectYaw);
    if (name == PropertyName::ObjectPitch)
        return UIUtils::FormatFloat(value, m_objectPitch);
    if (name == PropertyName::LightYaw)
        return UIUtils::FormatFloat(value, m_lightYaw);
    if (name == PropertyName::LightPitch)
        return UIUtils::FormatFloat(value, m_lightPitch);
    if (name == PropertyName::LightAmbientColor)
        return UIUtils::FormatColor(value, m_lightAmbientColor);
    if (name == PropertyName::MouseDraggable)
        return UIUtils::FormatBoolean(value, (m_flags & F_MouseDraggable) != 0);
    if (name == PropertyName::AutoComputeView)
        return UIUtils::FormatBoolean(value, (m_flags & F_AutoComputeView) != 0);
    if (name == PropertyName::DragRemoveObject)
        return UIUtils::FormatBoolean(value, (m_flags & F_DragRemoveObject) != 0);
    if (name == PropertyName::TextStyle)
    {
        if (m_textStyle)
        {
            value = m_textStyle->GetFontName();       // the wstring at UITextStyle+0x430
            return true;
        }
    }
    else if (name == PropertyName::HeadShot)
        return UIUtils::FormatBoolean(value, (m_flags & F_HeadShot) != 0);
    else if (name == PropertyName::RStyleOverlay)
    {
        if (m_rStyleOverlay)
        {
            UINarrowString path;
            GetPathTo(path, m_rStyleOverlay);
            value = UIUnicode::narrowToWide(path);
            return true;
        }
    }
    else if (name == PropertyName::RStyleOverlayColor)
        return UIUtils::FormatColor(value, m_rStyleOverlayColor);
    else if (name == PropertyName::RStyleOverlayOpacity)
        return UIUtils::FormatFloat(value, m_rStyleOverlayOpacity);
    return UIWidget::GetProperty(name, value);
}

// the LightAmbientColor update: the colour bytes / 255 (x87 rounding), then the ambient light's diffuse block
void CuiWidget3dObjectViewer::updateAmbientLight()
{
    const X87::Rounder q;
    const double k = static_cast<double>(0.003921569f);
    const VectorArgb color(F(q(static_cast<double>(m_lightAmbientColor.a) * k)), F(q(static_cast<double>(m_lightAmbientColor.r) * k)),
                           F(q(static_cast<double>(m_lightAmbientColor.g) * k)), F(q(static_cast<double>(m_lightAmbientColor.b) * k)));
    CuiWidget3d::setLightDiffuse(*m_ambientLight, color);
}

// ------------------------------------------------------------------------------------------------------------------------------------ flag and state setters

void CuiWidget3dObjectViewer::setMouseDraggable(bool b)
{
    setFlag(F_MouseDraggable, b);
    m_mouseDraggableByte = b;
}

void CuiWidget3dObjectViewer::setAutoComputeView(bool b)
{
    setFlag(F_AutoComputeView, b);
    m_viewDirty = true;
}

void CuiWidget3dObjectViewer::setRotatePitchByMouse(bool b)
{
    setFlag(F_RotatePitchByMouse, b);
    m_pitch = F(static_cast<double>(m_objectPitch) * static_cast<double>(kPiF));
}

// clamp to [0, 1] and place the camera between the zoomed-out and the zoomed-in position.  The clamp is `0 < x ? x : 0`, then `1 < z ? 1 : z`
// (fcomp + test ah,5), so a NaN becomes 0.  The (in - out) * z + out chains stay on the FPU stack (z first, then y).
void CuiWidget3dObjectViewer::setZoom(float zoom)
{
    const X87::Rounder q;
    float z = (0.0f < zoom) ? zoom : 0.0f;
    if (1.0f < z)
        z = 1.0f;
    m_zoom = z;
    m_cameraPosition.z = F(q(q(q(static_cast<double>(m_cameraZoomedIn.z) - static_cast<double>(m_cameraZoomedOut.z)) * z) + static_cast<double>(m_cameraZoomedOut.z)));
    m_cameraPosition.y = F(q(q(q(static_cast<double>(m_cameraZoomedIn.y) - static_cast<double>(m_cameraZoomedOut.y)) * z) + static_cast<double>(m_cameraZoomedOut.y)));
}

// the same clamp as setZoom (a NaN becomes 0)
void CuiWidget3dObjectViewer::setZoomTarget(float zoomTarget)
{
    const float z = (0.0f < zoomTarget) ? zoomTarget : 0.0f;
    m_zoomTarget = (1.0f < z) ? 1.0f : z;
}

// `stopped` true removes the per-frame listener (hidden), false adds it (shown)
void CuiWidget3dObjectViewer::setListening(bool stopped)
{
    if (stopped != ((m_flags & F_ListenerStopped) != 0))
    {
        setFlag(F_ListenerStopped, stopped);
        UIClock &clock = UIClock::gUIClock();
        if (stopped)
            clock.StopListening(this);
        else
            clock.ListenPerFrame(this);
    }
}

void CuiWidget3dObjectViewer::setTextStyle(UITextStyle *style)
{
    if (style == m_textStyle)
        return;
    if (style)
        style->Attach(this);               // vtable +0x10
    if (m_textStyle)
        m_textStyle->Detach(this);         // vtable +0x14
    m_textStyle = style;
    updateTextExtent();
}

void CuiWidget3dObjectViewer::setRStyleOverlay(UIRectangleStyle *style)
{
    if (style == m_rStyleOverlay)
        return;
    if (style)
        style->Attach(this);
    if (m_rStyleOverlay)
        m_rStyleOverlay->Detach(this);
    m_rStyleOverlay = style;
}

void CuiWidget3dObjectViewer::updateTextExtent()
{
    if (m_textStyle && !m_text.empty())
    {
        int leading = 0;
        m_textStyle->GetTextExtent(m_text, m_textWidth, leading, true, true);
        return;
    }
    m_textWidth = 0;
}

// ------------------------------------------------------------------------------------------------------------------------------------ camera fit

Vector CuiWidget3dObjectViewer::computeCameraPosition(const Extent &extent)
{
    const X87::Rounder q;
    const Sphere &sphere = extent.getSphere();
    m_sphere[0] = sphere.getCenter().x;
    m_sphere[1] = sphere.getCenter().y;
    m_sphere[2] = sphere.getCenter().z;
    m_sphere[3] = sphere.getRadius();

    // Machine-code order: the horizontal radius is the larger of |max.xz| (stored as a float) and |min.xz| (compared unrounded, then reloaded as a float); the
    // vertical size stays on the FPU stack, the horizontal size (2 r) is stored as a float.  distanceV is computed first and stored; distanceH is compared unrounded
    // against it and the chosen distance is reloaded as a float.
    float radiusH;
    double sizeV;
    const BoxExtent *const box = dynamic_cast<const BoxExtent *>(&extent);
    if (!box)
    {
        radiusH = sphere.getRadius();                               // [extent + 0x14]
        sizeV = q(static_cast<double>(radiusH) + radiusH);
    }
    else
    {
        const Vector &mn = box->getMin();
        const Vector &mx = box->getMax();
        const float first = F(q(std::sqrt(q(q(static_cast<double>(mx.x) * mx.x) + q(static_cast<double>(mx.z) * mx.z)))));   // fsqrt, fstp [ebp+0xc]
        const double secondRaw = q(std::sqrt(q(q(static_cast<double>(mn.x) * mn.x) + q(static_cast<double>(mn.z) * mn.z))));
        radiusH = (secondRaw < first) ? first : F(secondRaw);       // fst [ebp-4]; fcomp [ebp+0xc]; test ah,5; jnp
        sizeV = q(static_cast<double>(mx.y) - mn.y);                // *(+0x2c) - *(+0x20)
    }
    const float sizeH = F(q(static_cast<double>(radiusH) + radiusH));
    const double nearPlane = m_camera->getNearPlane();
    const double height = q(static_cast<double>(m_camera->getFrustumVertex(Camera::FV_NearUpperLeft).y) - m_camera->getFrustumVertex(Camera::FV_NearLowerLeft).y);   // +0x114 - +0x138
    const float distanceV = F(q(q(q(nearPlane / height) * sizeV) + radiusH));
    const double width = q(static_cast<double>(m_camera->getFrustumVertex(Camera::FV_NearUpperRight).x) - m_camera->getFrustumVertex(Camera::FV_NearUpperLeft).x);   // +0x11c - +0x110
    const double distanceHRaw = q(q(q(nearPlane / width) * sizeH) + radiusH);
    const float distance = (distanceHRaw < distanceV) ? distanceV : F(distanceHRaw);
    return Vector(sphere.getCenter().x, sphere.getCenter().y, F(q(static_cast<double>(sphere.getCenter().z) - distance)));
}

// ------------------------------------------------------------------------------------------------------------------------------------ object

ClientObject *CuiWidget3dObjectViewer::setObject(ClientObject *object, const float zoomedOut[3], const float zoomedIn[3])
{
    const X87::Rounder q;
    ClientObject *const previous = m_sourceObject.getPointer();
    m_sourceObject = object;
    m_object = object;

    Appearance *appearance = nullptr;
    if (m_object.getPointer())
    {
        appearance = m_object->getAppearance();
        if (!appearance)
        {
            Warning("Attempt to set CuiWidget3dObjectViewer object with no appearance.");
            m_object = nullptr;
        }
    }
    setFlag(F_ManufactureSchematic, dynamic_cast<ManufactureSchematicObject *>(object) != nullptr);

    if (!m_object.getPointer())
        m_objectId = NetworkId::cms_invalid;
    else
    {
        m_objectId = m_object->getNetworkId();
        const Sphere *const sphere = appearance->getSphere();         // vtable +8: a pointer to the extent's sphere
        m_sphere[0] = sphere->getCenter().x;
        m_sphere[1] = sphere->getCenter().y;
        m_sphere[2] = sphere->getCenter().z;
        m_sphere[3] = sphere->getRadius();
        if ((m_flags & F_AlterObject) && dynamic_cast<CreatureObject *>(object))
        {
            if (m_object->alter(1.0f) == 0.0f)                        // vtable +0x10
                m_object = nullptr;
            else
                m_object->conclude();                                 // vtable +0x14
        }
        m_yaw = F(q(static_cast<double>(m_objectYaw) * static_cast<double>(kPiF)));
        m_pitch = F(q(static_cast<double>(m_objectPitch) * static_cast<double>(kPiF)));
        const double scale = m_sphere[3];
        if (!(m_flags & F_AutoComputeView))
        {
            m_cameraZoomedOut.x = 0.0f;
            m_cameraZoomedOut.y = F(q(scale * zoomedOut[1]));
            m_cameraZoomedOut.z = F(q(scale * zoomedOut[2]));
        }
        else
            m_viewDirty = true;
        m_cameraZoomedIn.x = 0.0f;
        m_cameraZoomedIn.y = F(q(scale * zoomedIn[1]));
        m_cameraZoomedIn.z = F(q(scale * zoomedIn[2]));
        m_cameraPosition = m_cameraZoomedOut;
        m_zoom = 0.0f;
        m_rotateSpeed = m_defaultRotateSpeed;
    }

    if (!m_sourceObject.getPointer())
        m_text.clear();
    else
        m_text = m_sourceObject->getLocalizedName();
    updateTextExtent();
    m_notificationServer.SendNotification(UINotification::ObjectChanged, this, false);
    return previous;
}

// ------------------------------------------------------------------------------------------------------------------------------------ drag

UIWidget *CuiWidget3dObjectViewer::GetCustomDragWidget(const UIPoint &point, UIPoint &offset)
{
    if (!m_object.getPointer())
        return nullptr;
    if (!(m_flags & F_DragRemoveObject))
        return defaultCustomDragWidget(point, offset);

    UIBaseObject *const duplicate = DuplicateObject();                       // vtable +0x6c
    CuiWidget3dObjectViewer *const viewer = dynamic_cast<CuiWidget3dObjectViewer *>(duplicate);
    if (!viewer)
        return nullptr;                                                      // (the original uses the duplicate unchecked)
    viewer->SetLocation(point, false);
    viewer->SetParent(GetParent());
    viewer->Link();                                                          // vtable +0x68
    viewer->SetParent(nullptr);
    const float zero[3] = { 0.0f, 0.0f, 0.0f };
    viewer->setObject(m_sourceObject.getPointer(), zero, zero);
    setObject(nullptr, zero, zero);
    return viewer;
}

// ------------------------------------------------------------------------------------------------------------------------------------ events

void CuiWidget3dObjectViewer::OnShow(UIWidget *context)
{
    if (context == this)
        setListening(false);
}

void CuiWidget3dObjectViewer::OnHide(UIWidget *context)
{
    if (context == this)
        setListening(true);
}

bool CuiWidget3dObjectViewer::OnMessage(UIWidget *, const UIMessage &msg)
{
    if (!m_object.getPointer())
        return true;
    const X87::Rounder q;
    switch (msg.Type)
    {
    case UIMessage::MouseWheel:
        if ((m_flags & F_MouseDraggable) || m_mouseDraggableByte)
        {
            setZoomTarget(F(q(static_cast<double>(m_zoomTarget) - q(static_cast<double>(static_cast<int>(msg.Data)) * static_cast<double>(0.1f)))));
            setZoomAnimating(true);
            return false;
        }
        return true;

    case UIMessage::MouseMove:
        if (m_flags & F_Dragging)
        {
            const float dx = static_cast<float>(msg.MouseCoords.x - m_lastMouseX);
            const int lastY = m_lastMouseY;
            const float frameTime = Clock::frameTime();
            if (msg.Modifiers.LeftMouseDown)
            {
                if (dx != 0.0f)
                {
                    // 0.01f * dx stays on the FPU stack: it is both divided by the frame time (fdivr st(1)) and added to the yaw unrounded
                    const double d = q(static_cast<double>(0.01f) * dx);
                    double speed = d;
                    if (frameTime != 0.0f)
                        speed = q(d / frameTime);
                    m_rotateSpeed = F(speed);
                    m_yaw = F(q(d + m_yaw));
                }
                if (m_flags & F_RotatePitchByMouse)
                {
                    const float p = F(q(static_cast<double>(static_cast<float>(msg.MouseCoords.y - lastY)) + m_pitch));
                    if (p <= -0.5f)
                        m_pitch = -0.5f;
                    else if (0.5f <= p)
                        m_pitch = 0.5f;
                    else
                        m_pitch = p;
                }
            }
            else if (msg.Modifiers.RightMouseDown)
            {
                if (dx != 0.0f)
                {
                    setZoom(F(q(static_cast<double>(m_zoom) - q(static_cast<double>(dx) * static_cast<double>(0.001f)))));
                    setZoomAnimating(false);
                }
            }
            else if (msg.Modifiers.MiddleMouseDown)
                return true;
            else
            {
                setFlag(F_Dragging, false);
                return true;
            }
            m_lastMouseX = msg.MouseCoords.x;
            m_lastMouseY = msg.MouseCoords.y;
            m_lastMouseTime = static_cast<int>(UIClock::gUIClock().GetTime());
            return true;
        }
        return true;

    case UIMessage::LeftMouseDown:
    case UIMessage::MiddleMouseDown:
    case UIMessage::RightMouseDown:
        if (m_flags & F_MouseDraggable)
        {
            if (msg.Type == UIMessage::LeftMouseDown)
                m_rotateSpeed = 0.0f;
            m_lastMouseX = msg.MouseCoords.x;
            m_lastMouseY = msg.MouseCoords.y;
            setFlag(F_Dragging, true);
            return false;
        }
        return true;

    case UIMessage::LeftMouseUp:
    case UIMessage::MiddleMouseUp:
    case UIMessage::RightMouseUp:
        if (m_flags & F_Dragging)
        {
            if (10 < static_cast<unsigned>(UIClock::gUIClock().GetTime() - static_cast<unsigned>(m_lastMouseTime)))
                m_rotateSpeed = 0.0f;
            setFlag(F_Dragging, false);
        }
        return true;

    default:
        return true;
    }
}

void CuiWidget3dObjectViewer::Notify(UINotificationServer *, UIBaseObject *, Code)
{
    if (!m_object.getPointer())
        return;
    Attach(nullptr);          // the widget is kept alive across the callbacks below (vtable +0x10 / +0x14)
    const X87::Rounder q;
    const float frameTime = Clock::frameTime();
    if (!(m_flags & F_Dragging))
    {
        if (5.0f < std::fabs(m_rotateSpeed))
            m_rotateSpeed = F(q(static_cast<double>(m_rotateSpeed) * static_cast<double>(0.9f)));   // fmul dword (0x3f666666)
        m_yaw = F(q(q(static_cast<double>(frameTime) * m_rotateSpeed) + m_yaw));
    }
    if (m_flags & F_ZoomAnimating)
    {
        // the difference stays on the FPU stack (fld st(0); fabs; compare with 0.001f; fmul frameTime; fmul 5.0f; fsubr zoom)
        const double difference = q(static_cast<double>(m_zoom) - m_zoomTarget);
        if (static_cast<double>(0.001f) <= std::fabs(difference))
            setZoom(F(q(static_cast<double>(m_zoom) - q(q(difference * frameTime) * 5.0))));
        else
        {
            m_zoom = m_zoomTarget;
            setZoomAnimating(false);
        }
    }
    if (m_flags & F_AlterObject)
    {
        if (m_object->alter(frameTime) != 0.0f)
        {
            m_object->conclude();
            Detach(nullptr);
            return;
        }
        m_object = nullptr;
    }
    Detach(nullptr);
}

// ------------------------------------------------------------------------------------------------------------------------------------ rendering

void CuiWidget3dObjectViewer::Render(UICanvas &canvas) const
{
    CuiWidget3dObjectViewer *const self = const_cast<CuiWidget3dObjectViewer *>(this);
    self->renderObject(canvas);
    self->restoreViewport();
}

void CuiWidget3dObjectViewer::restoreViewport() const
{
    if (m_object.getPointer())
        Graphics::setViewport(0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight(), 0.0f, 1.0f);
}

void CuiWidget3dObjectViewer::renderObject(UICanvas &canvas)
{
    RenderDefault(canvas);
    ClientObject *const object = m_object.getPointer();
    if (!object)
        return;

    CuiLayerRenderer::flush();
    const X87::Rounder q;
    const UIPoint translation = canvas.GetTranslation();

    const int top = m_marginTop;
    const int innerHeight = GetHeight() - (m_marginBottom + top);
    const int bottom = top + innerHeight;
    const int left = m_marginLeft;
    const int innerWidth = GetWidth() - (m_marginRight + left);
    const int right = left + innerWidth;

    Appearance *const appearance = object->getAppearance();
    if (appearance)
    {
        SkeletalAppearance2 *const skeletal = dynamic_cast<SkeletalAppearance2 *>(appearance);
        if (skeletal)
            skeletal->setShowMesh(true);      // *(char *)(skeletal + 0x64) = 1

        if (m_viewDirty && (m_flags & F_AutoComputeView))
        {
            CreatureObject *const creature = dynamic_cast<CreatureObject *>(object);
            const int clippedHeight = (std::min)(innerHeight, Graphics::getCurrentRenderTargetHeight());
            const int clippedWidth = (std::min)(innerWidth, Graphics::getCurrentRenderTargetWidth());
            if (clippedWidth < 1 || clippedHeight < 1)
                return;
            m_camera->setViewport(0, 0, clippedWidth, clippedHeight);
            float fieldOfView = defaultFieldOfView();
            if (clippedWidth < clippedHeight)
                fieldOfView = F(q(q(static_cast<double>(static_cast<float>(clippedWidth)) / static_cast<float>(clippedHeight)) * fieldOfView));
            m_camera->setHorizontalFieldOfView(fieldOfView);

            const Extent *extent = skeletal ? &skeletal->getExactMeshExtent() : appearance->getExtent();
            if (!extent)
            {
                const AppearanceTemplate *const appearanceTemplate = appearance->getAppearanceTemplate();
                Warning("null extent for appearance: %s", appearanceTemplate ? appearanceTemplate->getName() : "");
                return;
            }
            const Vector zoomedOut = computeCameraPosition(*extent);
            m_cameraZoomedOut = zoomedOut;
            if (!(m_flags & F_HeadShot) || !creature)
            {
                m_cameraZoomedIn = zoomedOut;
                m_cameraZoomedIn.z = F(q(static_cast<double>(m_cameraZoomedIn.z) * 0.5));
            }
            else
            {
                const BoxExtent *const box = dynamic_cast<const BoxExtent *>(extent);
                if (box)
                {
                    // the head: a sphere above the centre of the body sphere, sized and placed by the aspect of the viewport
                    const float aspect = F(q(2.0 - q(static_cast<double>(static_cast<float>(clippedHeight)) / static_cast<float>(clippedWidth))));
                    const float u = aspect < 1.0f ? aspect : 1.0f;
                    const double radius = box->getSphere().getRadius();
                    const double headScale = q(q(static_cast<double>(u) * 0.0) + 0.15);
                    const double factor = q(q(static_cast<double>(u) * static_cast<double>(0.100000024f)) + 0.7);
                    const Vector &up = Vector::unitY;
                    const double offsetZ = q(q(static_cast<double>(up.z) * radius) * factor);
                    const double offsetY = q(q(radius * up.y) * factor);
                    const double offsetX = q(q(radius * up.x) * factor);
                    const Vector center = box->getSphere().getCenter();
                    const Vector headCenter(F(q(offsetX + center.x)), F(q(offsetY + center.y)), F(q(offsetZ + center.z)));
                    const float headRadius = F(q(radius * headScale));
                    if (headRadius < 0.0f)
                        WarningStrictFatal("Sphere has negative radius!");
                    const Extent headExtent(headCenter, headRadius);
                    m_cameraZoomedIn = computeCameraPosition(headExtent);
                }
            }
            const bool zoomIn = creature && (m_flags & F_HeadShot) && (m_flags & F_HeadShotZoomIn);
            setZoom(zoomIn ? 1.0f : m_zoom);
            m_viewDirty = false;
        }
    }

    // the rectangle of the widget on the render target
    UIRect rect(left, top, right, bottom);
    const UIRect clip = canvas.GetClipRaw();
    if (UIUtils::ClipRect(rect, clip.left - translation.x, clip.top - translation.y, clip.right - translation.x, clip.bottom - translation.y))
    {
        rect += translation;
        if (UIUtils::ClipRect(rect, 0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight()))
        {
            m_renderRect = rect;
            m_camera->setViewport(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
            const int w = rect.right - rect.left;
            const int h = rect.bottom - rect.top;
            float fieldOfView = defaultFieldOfView();
            if (w < h)
                fieldOfView = F(q(q(static_cast<double>(static_cast<float>(w)) / static_cast<float>(h)) * fieldOfView));
            m_camera->setHorizontalFieldOfView(fieldOfView);

            m_camera->resetRotateTranslate_o2p();                                   // with the rotation / position notification
            m_camera->setTransform_o2p(object->getTransform_o2w());                  // the copy of the object's transform + notification (vtable +0x58)
            if (m_yaw != 0.0f)
                m_camera->yaw_o(m_yaw);
            if (m_pitch != 0.0f)
                m_camera->pitch_o(m_pitch);

            m_keyLight->setTransform_o2p(object->getTransform_o2w());
            const float lightYaw = F(q(q(static_cast<double>(m_lightYaw) * static_cast<double>(kPiF)) + m_yaw));
            if (lightYaw != 0.0f)
                m_keyLight->yaw_o(lightYaw);
            const float lightPitch = F(q(q(static_cast<double>(m_lightPitch) * static_cast<double>(kPiF)) + m_pitch));
            if (lightPitch != 0.0f)
                m_keyLight->pitch_o(lightPitch);

            m_camera->move_p(CameraMath::rotateL2P_4361f0(m_camera->getTransform_o2p(), m_cameraPosition));    // Object::move_p
            const Vector originOffset(0.0f, F(-q(static_cast<double>(m_sphere[3]) * m_objectOriginOffsetY)), 0.0f);
            m_camera->move_p(CameraMath::rotateL2P_4361f0(m_camera->getTransform_o2p(), originOffset));
            m_objectToWorld = object->getTransform_o2w();

            Graphics::clearViewport(false, 0, true, 1.0f, true, 0);
            const GlFillMode fillMode = Graphics::getFillMode();
            if (m_flags & F_ManufactureSchematic)
                Graphics::setFillMode(static_cast<GlFillMode>(0));
            m_objectList->addObject(object);
            m_camera->renderScene();
            m_objectList->removeObject(object);
            if (m_flags & F_ManufactureSchematic)
                Graphics::setFillMode(fillMode);

            if (m_flags & F_DrawExtent)
            {
                Graphics::setObjectToWorldTransformAndScale(m_objectToWorld, Vector::xyz111);
                Graphics::setStaticShader(ShaderTemplateList::get3dVertexColorZStaticShader(), 0);
                Graphics::drawExtent(object->getAppearance()->getExtent(), VectorArgb::solidWhite);
            }

            if ((m_flags & F_DrawName) && m_textStyle && !m_text.empty())
            {
                UITextStyle::LineState state;
                state.canvas = &canvas;
                state.alignment = UITextStyle::A_Center;
                state.begin = m_text.data();
                state.end = m_text.data() + m_text.size();
                state.x = 0;
                state.y = GetHeight() - m_textStyle->GetLeading();
                state.boxWidth = GetWidth();
                state.lineWidth = m_textWidth;
                state.truncate = true;
                state.baseColor = UIColor::white;
                m_textStyle->RenderLine(state, nullptr);
            }

            if (m_rStyleOverlay)
            {
                const UIColor savedColor = canvas.GetColor();
                const float savedOpacity = canvas.GetOpacity();
                canvas.ModifyColor(m_rStyleOverlayColor);              // the inlined r / g / b = canvas * overlay * (1 / 255) (fild, fimul, fmul 0x3b808081, __ftol)
                canvas.ModifyOpacity(m_rStyleOverlayOpacity);          // opacity *= overlay opacity, the alpha byte derived from it
                UISize size;
                GetScrollExtent(size);                                                // vtable +0x8c
                m_rStyleOverlay->Render(UIManager::gUIManager().GetAnimationState(), canvas, size);
                canvas.SetColor(savedColor);
                canvas.SetOpacity(savedOpacity);
            }
        }
    }
}
