// CuiWidget3dObjectListViewer.cpp -- construction, objects, input, the per-frame update and the scene of CuiWidget3dObjectListViewer.  The camera / extent part is in
// CuiWidget3dObjectListViewerCamera.cpp, the properties in CuiWidget3dObjectListViewerProperties.cpp.  See CuiWidget3dObjectListViewer.h.
// x87: X87::Rounder q() rounds an intermediate to the precision control, F() is the fstp to a float; the expressions follow the machine code of the listed function.
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "CuiWidget3dObjectListViewer.h"

#include "AlterResult.h"
#include "Appearance.h"
#include "BoxExtent.h"
#include "CameraMath.h"
#include "ClientObject.h"
#include "Clock.h"
#include "CreatureObject.h"
#include "CuiLayerRenderer.h"
#include "CuiWidget3dCommon.h"
#include "CuiWidget3dLabel.h"
#include "DebugFlags.h"
#include "DetailAppearance.h"
#include "ExitChain.h"
#include "FadingTextAppearance.h"
#include "Fatal.h"
#include "Light.h"
#include "Object.h"
#include "OwnerProxyShader.h"
#include "Report.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "ShadowManager.h"
#include "SkeletalAppearance2.h"
#include "StaticShader.h"
#include "TangibleObject.h"
#include "UICanvas.h"
#include "UIClock.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIRectangleStyle.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UIUtils.h"
#include "X87Precision.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/Texture.h"

#include <cmath>
#include <cstring>
#include <map>
#include <utility>

typedef CuiWidget3dObjectListViewer Viewer;
using CuiWidget3d::F;

const char *const Viewer::TypeName = "CuiWidget3dObjectListViewer";

namespace
{
    const Tag kTagMain = 0x4d41494e;                                   // TAG_MAIN

    // initialiser: pi * (1/3) (the drag pitch limits)
    float piThird()
    {
        const X87::Rounder q;
        return F(q(static_cast<double>(SharedMath::PI) * static_cast<double>(0.33333334f)));
    }

    // initialiser: pi * 0.125 (the default field of view)
    float defaultFieldOfView()
    {
        const X87::Rounder q;
        return F(q(static_cast<double>(SharedMath::PI) * 0.125));
    }

    // the empty wide string
    const UIString &emptyString()
    {
        static const UIString s;
        return s;
    }

    bool s_installed = false;

    // the override shader cache (a map (shader template, MAIN texture) -> the modifiable static shader with that texture) and the
    // shader template of the viewer that is drawing
    typedef std::map<std::pair<const ShaderTemplate *, const Texture *>, StaticShader *> OverrideCache;
    OverrideCache &overrideCache()
    {
        static OverrideCache cache;
        return cache;
    }
    const ShaderTemplate *s_overrideShaderTemplate = nullptr;

    // the ShaderPrimitiveSorter "prepare to view" override while a viewer with an override shader draws: a primitive whose shader has a MAIN texture is
    // drawn with the override template's static shader carrying that texture (one shader per (template, texture), cached)
    const StaticShader &overridePrepareToView(const ShaderPrimitive &primitive)
    {
        const StaticShader &shader = primitive.prepareToView();
        if (!s_overrideShaderTemplate)
            return shader;
        const Texture *texture = nullptr;
        if (!shader.getTexture(kTagMain, texture))
            return shader;
        const OverrideCache::key_type key(s_overrideShaderTemplate, texture);
        const OverrideCache::iterator found = overrideCache().find(key);
        if (found != overrideCache().end())
            return *found->second;
        Shader *const modifiable = s_overrideShaderTemplate->fetchModifiableShader();
        StaticShader *const staticShader = modifiable->getStaticShader();
        if (!staticShader)
        {
            modifiable->release();
            return shader;
        }
        texture->fetch();                                                                    // the cache key holds a reference
        staticShader->setTexture(kTagMain, *texture);
        overrideCache().insert(OverrideCache::value_type(key, staticShader));
        return staticShader->prepareToView();
    }

    void clearOverrideCache()
    {
        OverrideCache &cache = overrideCache();
        for (OverrideCache::iterator i = cache.begin(); i != cache.end(); ++i)
        {
            i->first.second->release();                                                      // Texture::release
            i->second->release();
        }
        cache.clear();
    }

    float elapsedTime()
    {
        if (Viewer::services().getElapsedTime)
            return Viewer::services().getElapsedTime();
        CuiWidget3d::reportUnimplemented("CuiWidget3dObjectListViewer: the elapsed game time - Services::getElapsedTime not set");
        return 0.0f;
    }

    bool sceneActive()
    {
        if (Viewer::services().isSceneActive)
            return Viewer::services().isSceneActive();
        CuiWidget3d::reportUnimplemented("CuiWidget3dObjectListViewer: Game::getScene - Services::isSceneActive not set");
        return false;
    }
}

Viewer::Services &Viewer::services()
{
    static Services s;
    return s;
}

Viewer::DebugFlagValues &Viewer::debugFlags()
{
    static DebugFlagValues s = { false, false, false, false };
    return s;
}

// the memory block manager is the C++ heap here
void Viewer::install()
{
    if (s_installed)
        return;
    s_installed = true;
    DebugFlagValues &flags = debugFlags();
    DebugFlags::registerFlag(flags.drawFitRect, "ClientUserInterface", "CuiWidget3dObjectListViewerFitRect");
    DebugFlags::registerFlag(flags.drawExtents, "ClientUserInterface", "CuiWidget3dObjectListViewer");
    DebugFlags::registerFlag(flags.printCamera, "ClientUserInterface", "CuiWidget3dObjectListViewerCamera");
    DebugFlags::registerFlag(flags.debugControls, "ClientUserInterface", "CuiWidget3dObjectListViewerDebugControls");
    ExitChain::add(&Viewer::remove, "CuiWidget3dObjectListViewer::remove", 0, false);
}

void Viewer::remove()
{
    if (!s_installed)
        return;
    DebugFlagValues &flags = debugFlags();
    DebugFlags::unregisterFlag(flags.drawFitRect);
    DebugFlags::unregisterFlag(flags.drawExtents);
    DebugFlags::unregisterFlag(flags.printCamera);
    DebugFlags::unregisterFlag(flags.debugControls);
    s_installed = false;                                                // deletes the memory block manager
}

// ------------------------------------------------------------------------------------------------------------------------------------ construction

Viewer::CuiWidget3dObjectListViewer()
: UIWidget(),
  UINotification(),
  m_camera(new ObjectWatcherListCamera()),
  m_lookAt(0.0f, 0.0f, 0.0f),
  m_lookAtTarget(0.0f, 0.0f, 0.0f),
  m_yaw(SharedMath::PI),
  m_pitch(0.0f),
  m_distance(0.0f),
  m_roll(0.0f),
  m_lastYaw(SharedMath::PI),
  m_lastPitch(0.0f),
  m_lastDistance(0.0f),
  m_targetYaw(SharedMath::PI),
  m_targetPitch(0.0f),
  m_targetDistance(0.0f),
  m_entries(new std::vector<Entry>()),
  m_renderList(new ObjectWatcherList(0)),
  m_keyLight(new Light(Light::T_parallel, VectorArgb::solidWhite)),
  m_fillLight(new Light(Light::T_parallel, VectorArgb::solidWhite)),
  m_ambientLight(new Light(Light::T_ambient, VectorArgb::solidWhite)),
  m_lightPitch(0.4f),                                                  // 0x3ecccccd
  m_lightPitch2(0.4f),
  m_lightYaw(0.5f),
  m_lightYaw2(-2.0f),
  m_lightAmbientColor(1.0f, 0.13f, 0.13f, 0.13f),                      // 0x3e051eb8
  m_lightColor(1.0f, 1.0f, 1.0f, 1.0f),
  m_lightColor2(1.0f, 1.0f, 1.0f, 1.0f),
  m_flags(0x07a048e1),
  m_lastMouseX(0),
  m_lastMouseY(0),
  m_fieldOfView(defaultFieldOfView()),
  m_renderRect(0, 0, 0, 0),
  m_fitRect(0, 0, 100, 100),
  m_boneName(),
  m_mouseYaw(0.0f),
  m_mousePitch(0.0f),
  m_unused1e4(0),
  m_flag1e8(false),
  m_rotateSpeed(0.0f),
  m_lastMouseTime(0),
  m_scaleMaxOverride(0.0f),
  m_dirtyFrame(0),
  m_overrideShaderTemplate(nullptr),
  m_fitDistanceFactor(1.0f),
  m_objectDataSource(nullptr),
  m_callback(nullptr),
  m_rStyleOverlay(nullptr),
  m_rStyleOverlayColor(UIColor::white),
  m_rStyleOverlayOpacity(1.0f),
  m_marginLeft(4),
  m_marginTop(4),
  m_marginRight(4),
  m_marginBottom(4),
  m_dragPitchMax(piThird()),
  m_dragPitchMin(-piThird()),
  m_pitchLimit(-piThird()),
  m_renderWidth(0),
  m_renderHeight(0),
  m_cameraLodBias(1.0f),
  m_creatureCount(0),
  m_distanceSpeed(2.0f),
  m_labelTime(0.0f),
  m_maxDetailLevel(3),
  m_renderObjectEffects(false),
  m_pointTexts(nullptr)
{
    m_labels[0] = m_labels[1] = m_labels[2] = nullptr;
    m_deformScale[0] = m_deformScale[1] = m_deformScale[2] = 0.0f;

    m_camera->setNearPlane(0.1f);
    m_camera->setFarPlane(1024.0f);
    m_camera->addObjectList(m_renderList);

    refreshLightProperty(m_keyLight, m_lightColor);                    // the inlined diffuse / specular stores, specular scale 0.5
    refreshLightProperty(m_fillLight, m_lightColor2);
    m_ambientLight->setDiffuseColor(m_lightAmbientColor);

    m_renderList->addObject(m_keyLight);
    m_renderList->addObject(m_fillLight);
    m_renderList->addObject(m_ambientLight);

    m_callback = new MyObjectDataSourceCallback(this);
}

Viewer::~CuiWidget3dObjectListViewer()
{
    setObjectDataSource(nullptr);
    setRStyleOverlay(nullptr);

    m_renderList->removeObject(m_keyLight);
    delete m_keyLight;
    m_keyLight = nullptr;
    m_renderList->removeObject(m_fillLight);
    delete m_fillLight;
    m_fillLight = nullptr;
    m_renderList->removeObject(m_ambientLight);
    delete m_ambientLight;
    m_ambientLight = nullptr;
    m_renderList->removeAll(false);
    m_camera->removeObjectList(m_renderList);

    delete m_entries;
    delete m_renderList;
    delete m_camera;
    m_entries = nullptr;
    m_renderList = nullptr;
    m_camera = nullptr;

    clearOverrideCache();
    if (m_overrideShaderTemplate)
    {
        m_overrideShaderTemplate->release();
        m_overrideShaderTemplate = nullptr;
    }
    delete m_objectDataSource;
    m_objectDataSource = nullptr;
    delete m_callback;
    m_callback = nullptr;
    for (int i = 0; i < 3; ++i)
    {
        delete m_labels[i];
        m_labels[i] = nullptr;
    }
    clearPointTexts();
}

bool Viewer::IsA(const UITypeID type) const { return type == TUI3DObjectListViewer || type == TUIWidget || type == TUIObject; }
const char *Viewer::GetTypeName() const { return TypeName; }
UIBaseObject *Viewer::Clone() const { return new CuiWidget3dObjectListViewer; }
UIStyle *Viewer::GetStyle() const { return nullptr; }

void Viewer::Destroy()
{
    setPaused(true);
    UIWidget::Destroy();
}

void Viewer::SetVisible(bool visible)
{
    UIWidget::SetVisible(visible);
    setPaused(!IsVisible());
    if (!visible)
        clearOverrideCache();
}

void Viewer::SetSize(const UISize &size)
{
    UIWidget::SetSize(size);
    setViewDirty(true);
}

bool Viewer::CanSelect() const
{
    return UIWidget::CanSelect() && IsSelectable();                    // && attribute 0x80000
}

void Viewer::OnSizeChanged(const UISize &newSize, const UISize &oldSize)
{
    UIWidget::OnSizeChanged(newSize, oldSize);
    setFlag(F_RecomputeCamera, true);
    setViewDirty(true);
}

void Viewer::MyObjectDataSourceCallback::onObjectAdded(Object *object) { m_viewer->addObject(object); }
void Viewer::MyObjectDataSourceCallback::onObjectRemoved(Object *object) { m_viewer->removeObject(object); }

// ------------------------------------------------------------------------------------------------------------------------------------ objects

void Viewer::addObject(Object *object)
{
    Entry entry;
    entry.object = object;
    entry.renderObject = object;
    m_entries->push_back(entry);
    m_renderList->addObject(object);
    setCameraDirty(true);
    setViewDirty(true);
    if ((m_flags & F_AlterObjects) && object && object->isInitialized())
    {
        if (object->alter(1.0f) != AlterResult::cms_kill)
            object->conclude();
    }
    if (dynamic_cast<CreatureObject *>(object))                         // __RTDynamicCast
        ++m_creatureCount;
    updateLastNameLabel();
    updatePitchLimit();
}

void Viewer::removeObject(Object *object)
{
    std::vector<Entry>::iterator i = m_entries->begin();
    for (; i != m_entries->end(); ++i)
        if (i->object.getPointer() == object)
            break;
    if (i == m_entries->end())
        Warning("Removing an object that does not exist in the m_objectMap");
    else
    {
        m_renderList->removeObject(i->renderObject.getPointer());
        m_entries->erase(i);
        setCameraDirty(true);
        setViewDirty(true);
    }
    if (dynamic_cast<CreatureObject *>(object))
        --m_creatureCount;
    updateLastNameLabel();
    updatePitchLimit();
}

// the lights stay in the render list (removed, the list cleared, added again)
void Viewer::clearObjects()
{
    m_entries->clear();
    m_renderList->removeObject(m_keyLight);
    m_renderList->removeObject(m_fillLight);
    m_renderList->removeObject(m_ambientLight);
    m_renderList->removeAll(false);
    m_renderList->addObject(m_keyLight);
    m_renderList->addObject(m_fillLight);
    m_renderList->addObject(m_ambientLight);
    setCameraDirty(true);
    setViewDirty(true);
    m_creatureCount = 0;
    updateLastNameLabel();
}

Object *Viewer::getLastObject() const
{
    if (m_entries->empty())
        return nullptr;
    return m_entries->back().object.getPointer();
}

Object *Viewer::getLastRenderObject() const
{
    Object *const last = getLastObject();
    if (!last)
        return nullptr;
    for (std::vector<Entry>::const_iterator i = m_entries->begin(); i != m_entries->end(); ++i)
        if (i->object.getPointer() == last)
            return i->renderObject.getPointer();
    Warning("get Last RenderObject does not exist in the m_objectMap");
    return nullptr;
}

void Viewer::setObjectDataSource(UIBaseObject *dataSource)
{
    if (!m_objectDataSource && dataSource)
        m_objectDataSource = new CuiObjectDataSource;
    if (m_objectDataSource)
        m_objectDataSource->setDataSource(dataSource, m_callback);
}

void Viewer::setSingleObject(Object *object)
{
    clearObjects();
    if (object)
        addObject(object);
}

// ------------------------------------------------------------------------------------------------------------------------------------ setters

void Viewer::setPaused(bool paused)
{
    if (paused == ((m_flags & F_Paused) != 0))
        return;
    setFlag(F_Paused, paused);
    UIClock &clock = UIClock::gUIClock();
    if (paused)
        clock.StopListening(this);                                     // the UINotification base
    else
        clock.ListenPerFrame(this);
}

void Viewer::setCameraCompensateScale(bool b)
{
    setFlag(F_CompensateScale, b);
    setViewDirty(true);
    setCameraDirty(true);
}

void Viewer::setCameraFitBone(bool b)
{
    setFlag(F_FitBone, b);
    setViewDirty(true);
}

void Viewer::setCameraLookAtCenter(bool b)
{
    setFlag(F_LookAtCenter, b);
    setCameraDirty(true);
    setViewDirty(true);
}

void Viewer::setScaleMaxOverride(float scale)
{
    m_scaleMaxOverride = scale;
    setViewDirty(true);
    setCameraDirty(true);
}

void Viewer::setDrawName(bool b)
{
    setFlag(F_DrawName, b);
    updateLastNameLabel();
}

void Viewer::setCameraAutoZoom(bool b)
{
    setFlag(F_AutoZoom, b);
    setViewDirty(true);
}

void Viewer::setCameraZoomInWhileTurn(bool b)
{
    setFlag(F_ZoomInWhileTurn, b);
    setViewDirty(true);
}

void Viewer::setCameraTexture(Texture *texture)
{
    m_camera->setTexture(texture);
}

void Viewer::forceUpdate()
{
    Notify(nullptr, nullptr, static_cast<Code>(0));                    // the UINotification slot 0 with (0, 0, 0)
}

CuiWidget3dLabel *Viewer::getOrCreateLabel(int origin)
{
    if (!m_labels[origin])
        m_labels[origin] = new CuiWidget3dLabel;
    return m_labels[origin];
}

void Viewer::setTextStyle(int origin, UITextStyle *style)
{
    if (style)
        getOrCreateLabel(origin);
    if (m_labels[origin])
        m_labels[origin]->setStyle(style);
}

void Viewer::setLabelText(int origin, const UIString &text, const UIColor &color)
{
    if (!text.empty())
        getOrCreateLabel(origin);
    if (m_labels[origin])
        m_labels[origin]->setText(text, color);
}

void Viewer::setTextFadeOut(int origin, bool fadeOut)
{
    if (m_labels[origin])
        m_labels[origin]->setFading(fadeOut);
}

// the bottom label shows the name of the last object (the attackable colour when its condition has bit 0x20); otherwise it is emptied and the label
// time restarts
void Viewer::updateLastNameLabel()
{
    if (m_flags & F_DrawName)
    {
        Object *const last = getLastObject();
        if (last)
        {
            ClientObject *const clientObject = last->asClientObject();
            if (clientObject)
            {
                TangibleObject *const tangible = clientObject->asTangibleObject();
                const UIColor &color = (tangible && tangible->hasCondition(0x20)) ? services().attackableNameColor : services().normalNameColor;
                setLabelText(TO_bottom, clientObject->getLocalizedName(), color);
                return;
            }
        }
    }
    setLabelText(TO_bottom, emptyString(), UIColor::white);
    m_labelTime = elapsedTime();
}

void Viewer::setRStyleOverlay(UIRectangleStyle *style)
{
    if (style == m_rStyleOverlay)
        return;
    if (style)
        style->Attach(this);
    if (m_rStyleOverlay)
        m_rStyleOverlay->Detach(this);
    m_rStyleOverlay = style;
}

void Viewer::setOverrideTexture(const std::string &shaderTemplateName, bool on)
{
    clearOverrideCache();
    if (m_overrideShaderTemplate)
    {
        m_overrideShaderTemplate->release();
        m_overrideShaderTemplate = nullptr;
    }
    setFlag(F_OverrideShader, on);
    if (on && !shaderTemplateName.empty())
        m_overrideShaderTemplate = ShaderTemplateList::fetch(shaderTemplateName.c_str());
}

// the inlined LightColor / LightColor2 stores: diffuse = specular = the colour, specular scale 0.5
void Viewer::refreshLightProperty(Light *light, const VectorArgb &color)
{
    light->setDiffuseColor(color);
    light->setSpecularColor(color);
    light->setSpecularIntensity(0.5f);
}

void Viewer::addPointText(const Vector &position, const UIString &text, const UIColor &color, float backgroundOpacity)
{
    if (!m_pointTexts)
        m_pointTexts = new std::vector<PointText *>;
    PointText *const pointText = new PointText;
    pointText->position = position;
    pointText->text = text;
    pointText->color = color;
    pointText->backgroundOpacity = backgroundOpacity;
    m_pointTexts->push_back(pointText);                                // when full
}

// frees an entry's string, the vector
void Viewer::clearPointTexts()
{
    if (!m_pointTexts)
        return;
    for (size_t i = 0; i < m_pointTexts->size(); ++i)
        delete (*m_pointTexts)[i];
    delete m_pointTexts;
    m_pointTexts = nullptr;
}

// ------------------------------------------------------------------------------------------------------------------------------------ input

bool Viewer::ProcessMessage(const UIMessage &msg)
{
    if (UIWidget::ProcessMessage(msg))
        return true;
    const X87::Rounder q;
    switch (msg.Type)
    {
    case UIMessage::MiddleMouseDown:
        setFlag(F_DebugDrag, true);
        m_lastMouseX = msg.MouseCoords.x;
        m_lastMouseY = msg.MouseCoords.y;
        return true;

    case UIMessage::MiddleMouseUp:
        setFlag(F_DebugDrag, false);
        return false;

    case UIMessage::LeftMouseDown:
        if ((m_flags & F_DragNeedsControl) && !msg.Modifiers.LeftControl && !msg.Modifiers.RightControl)
            return false;
        if (debugFlags().debugControls || (m_flags & F_DragYawOk) || (m_flags & F_DragPitchOk))
        {
            setFlag(F_MouseDown, true);
            m_lastMouseX = msg.MouseCoords.x;
            m_lastMouseY = msg.MouseCoords.y;
            return true;
        }
        return false;

    case UIMessage::LeftMouseUp:
        if (m_flags & F_MouseDown)
        {
            if (10u < static_cast<unsigned>(UIClock::gUIClock().GetTime() - static_cast<unsigned>(m_lastMouseTime)))
                setRotateSpeed(0.0f);
            setFlag(F_MouseDown, false);
        }
        return false;

    case UIMessage::MouseMove:
        if (debugFlags().debugControls && (m_flags & F_DebugDrag))
        {
            const int dx = msg.MouseCoords.x - m_lastMouseX;
            const int dy = msg.MouseCoords.y - m_lastMouseY;
            setCameraYaw(F(q(q(static_cast<double>(dx) * static_cast<double>(0.008f)) + m_yaw)), true);
            m_pitch = F(q(q(static_cast<double>(dy) * static_cast<double>(0.005f)) + m_pitch));
            m_lastMouseX = msg.MouseCoords.x;
            m_lastMouseY = msg.MouseCoords.y;
            m_pitch = CuiWidget3d::wrapAngle(m_pitch);
            if (debugFlags().printCamera)
            {
                Report::setFlags(3);
                Report::printf("Yaw: %5.2f, Pitch: %5.2f\n", static_cast<double>(m_yaw), static_cast<double>(m_pitch));
            }
            setViewDirty(true);
            return true;
        }
        if (m_flags & F_MouseDown)
        {
            const float dx = static_cast<float>(msg.MouseCoords.x - m_lastMouseX);
            const float dy = static_cast<float>(msg.MouseCoords.y - m_lastMouseY);
            const float frameTime = Clock::frameTime();
            if ((m_flags & F_DragYawOk) && dx != 0.0f)
            {
                const double d = q(static_cast<double>(0.01f) * dx);
                const float stored = F(d);
                setRotateSpeed(frameTime != 0.0f ? F(q(d / frameTime)) : stored);
                m_yaw = F(q(static_cast<double>(stored) + m_yaw));
                m_yaw = CuiWidget3d::wrapAngle(m_yaw);
                m_targetYaw = m_yaw;
            }
            if ((m_flags & F_DragPitchOk) && dy != 0.0f)
            {
                m_pitch = F(q(q(static_cast<double>(0.005f) * dy) + m_pitch));
                float pitch = (m_pitch < m_dragPitchMax) ? m_pitch : m_dragPitchMax;
                pitch = (pitch < m_pitchLimit) ? m_pitchLimit : pitch;
                m_pitch = pitch;
                m_targetPitch = pitch;
            }
            m_lastMouseX = msg.MouseCoords.x;
            m_lastMouseY = msg.MouseCoords.y;
            m_lastMouseTime = static_cast<int>(UIClock::gUIClock().GetTime());
            return true;
        }
        break;

    default:
        break;
    }
    return ProcessUserMessage(msg);
}

// ------------------------------------------------------------------------------------------------------------------------------------ the per-frame update

// the parent walk: every widget up to the root draws (visible or force-visible) and every parent is a widget
bool Viewer::isVisibleInParents() const
{
    const UIWidget *widget = this;
    for (;;)
    {
        const UIBaseObject *const parent = widget->GetParent();
        if (!parent)
            return true;
        if (!widget->WillDraw())
            return false;
        if (!parent->IsA(TUIWidget))
            return false;
        widget = static_cast<const UIWidget *>(parent);
    }
}

void Viewer::Notify(UINotificationServer *, UIBaseObject *, Code)
{
    if (!isVisibleInParents())
        return;
    const X87::Rounder q;

    // dead objects leave the render list and the entries
    m_renderList->removeDeadObjects();
    for (std::vector<Entry>::iterator i = m_entries->begin(); i != m_entries->end();)
    {
        Object *const renderObject = i->renderObject.getPointer();
        if (!renderObject)
        {
            i = m_entries->erase(i);
            continue;
        }
        if (renderObject->getAppearance())
            renderObject->getAppearance()->setRenderedThisFrame();
        ++i;
    }

    float frameTime = Clock::frameTime();
    if (m_flags & F_AlterObjects)
    {
        m_renderList->prepareToAlter();
        m_renderList->alter(frameTime);
        m_renderList->conclude();
    }
    for (int i = 0; i < 3; ++i)
        if (m_labels[i])
            m_labels[i]->update(frameTime);

    bool yawChanged = false;
    bool changed = false;
    if (!(m_flags & F_MouseDown) && m_rotateSpeed != 0.0f)
    {
        if (5.0f < std::fabs(m_rotateSpeed))
            setRotateSpeed(F(q(static_cast<double>(m_rotateSpeed) * static_cast<double>(0.9f))));
        m_yaw = F(q(q(static_cast<double>(frameTime) * m_rotateSpeed) + m_yaw));
        m_yaw = CuiWidget3d::wrapAngle(m_yaw);
        m_targetYaw = m_yaw;
        yawChanged = true;
        changed = true;
    }

    if (!(m_flags & F_ForceTarget) && (m_flags & F_AnimateCamera))
    {
        frameTime = Clock::frameTime();
        const double kSnap = static_cast<double>(0.001f);
        if (m_yaw != m_targetYaw)
        {
            const bool up = m_targetYaw > m_yaw;
            m_yaw = F(q(q(q(CuiWidget3d::angleDifferenceX87(m_targetYaw, m_yaw) * static_cast<double>(2.0f)) * frameTime) + m_yaw));
            if (up)
                m_yaw = (m_targetYaw < m_yaw) ? m_targetYaw : m_yaw;
            else
                m_yaw = (m_yaw < m_targetYaw) ? m_targetYaw : m_yaw;
            if (q(m_targetYaw - kSnap) < m_yaw && q(kSnap + m_targetYaw) > m_yaw)
                m_yaw = m_targetYaw;
            yawChanged = true;
            changed = true;
        }
        if (m_distance != m_targetDistance)
        {
            if ((m_flags & F_ZoomInWhileTurn) || !yawChanged || m_distance < m_targetDistance)
            {
                const bool up = m_targetDistance > m_distance;
                m_distance = F(q(q(q(q(static_cast<double>(m_targetDistance) - m_distance) * m_distanceSpeed) * frameTime) + m_distance));
                if (up)
                    m_distance = (m_targetDistance < m_distance) ? m_targetDistance : m_distance;
                else
                    m_distance = (m_distance < m_targetDistance) ? m_targetDistance : m_distance;
                if (q(m_targetDistance - kSnap) < m_distance && q(kSnap + m_targetDistance) > m_distance)
                    m_distance = m_targetDistance;
            }
            changed = true;
        }
        if (!(m_lookAtTarget.x == m_lookAt.x) || !(m_lookAtTarget.y == m_lookAt.y) || !(m_lookAtTarget.z == m_lookAt.z))
        {
            const float step = F(q(static_cast<double>(2.0f) * frameTime));
            const double factor = (step < 1.0f) ? step : 1.0f;
            m_lookAt.x = F(q(q(q(static_cast<double>(m_lookAtTarget.x) - m_lookAt.x) * factor) + m_lookAt.x));
            m_lookAt.y = F(q(q(q(static_cast<double>(m_lookAtTarget.y) - m_lookAt.y) * factor) + m_lookAt.y));
            m_lookAt.z = F(q(q(q(static_cast<double>(m_lookAtTarget.z) - m_lookAt.z) * factor) + m_lookAt.z));
            const double dx = q(static_cast<double>(m_lookAtTarget.x) - m_lookAt.x);
            const double dy = q(static_cast<double>(m_lookAtTarget.y) - m_lookAt.y);
            const double dz = q(static_cast<double>(m_lookAtTarget.z) - m_lookAt.z);
            const double squared = q(q(q(dz * dz) + q(dy * dy)) + q(dx * dx));
            const double kEpsilon = static_cast<double>(0.00001f);
            if (-kEpsilon < squared && squared < kEpsilon)
                m_lookAt = m_lookAtTarget;
            changed = true;
        }
    }
    else
    {
        if (!(m_yaw == m_targetYaw) || !(m_distance == m_targetDistance) || !(m_lookAt.x == m_lookAtTarget.x) || !(m_lookAt.y == m_lookAtTarget.y) ||
            !(m_lookAt.z == m_lookAtTarget.z))
            changed = true;
        m_yaw = m_targetYaw;
        m_distance = m_targetDistance;
        m_lookAt = m_lookAtTarget;
    }

    if (!(m_yaw == m_lastYaw) || !(m_pitch == m_lastPitch))
    {
        m_lastYaw = m_yaw;
        m_lastPitch = m_pitch;
        m_lastDistance = m_distance;
        setViewDirty(true);
    }
    if (changed)
        updateClipPlanes();
    if (q(static_cast<double>(m_labelTime) + static_cast<double>(4.0f)) < elapsedTime())
        updateLastNameLabel();
}

// ------------------------------------------------------------------------------------------------------------------------------------ rendering

void Viewer::Render(UICanvas &canvas) const
{
    Viewer *const self = const_cast<Viewer *>(this);
    if (!m_renderObjectEffects)
        Appearance::enableRenderEffects(false);
    self->renderScene(canvas);
    restoreViewport();
    if (!m_renderObjectEffects)
        Appearance::enableRenderEffects(true);
}

void Viewer::restoreViewport() const
{
    Graphics::setViewport(0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight(), 0.0f, 1.0f);
}

// the part of the scene that places the camera, a function of its own here so that a test can run the camera work of one frame without a device: the fit when the view
// is dirty, the camera at the look-at point, m_distance behind it, turned by the look angles through the FitRect centre
void Viewer::positionCamera()
{
    if (m_flags & F_ViewDirty)
        updateCamera();
    updateCameraTransform(false);
    m_camera->move_p(CameraMath::rotateL2P_4361f0(m_camera->getTransform_o2p(), Vector(0.0f, 0.0f, -m_distance)));
    if (m_mouseYaw != 0.0f)
        m_camera->yaw_o(m_mouseYaw);
    if (m_mousePitch != 0.0f)
        m_camera->pitch_o(m_mousePitch);
}

void Viewer::renderScene(UICanvas &canvas)
{
    RenderDefault(canvas);
    CuiLayerRenderer::flush();
    const X87::Rounder q;

    const UIPoint canvasTranslation = canvas.GetTranslation();
    int translationX = canvasTranslation.x;
    int translationY = canvasTranslation.y;
    const int height = GetHeight();
    const int width = GetWidth();
    const float halfWidth = static_cast<float>(width / 2);
    const float halfHeight = static_cast<float>(height / 2);
    bool draw = true;
    if (canvas.IsDeforming())
    {
        setFlag(F_RecomputeCamera, true);
        UIFloatPoint centre;
        centre.y = F(q(static_cast<double>(translationY) + halfHeight));
        centre.x = F(q(static_cast<double>(static_cast<float>(translationX)) + halfWidth));
        UIFloatPoint deformed;
        deformed.x = 0.0f;
        deformed.y = 0.0f;
        canvas.Deform(&centre, &deformed, 1);
        UIFloatPoint scale;
        scale.x = 0.0f;
        scale.y = 0.0f;
        canvas.GetDeformScale(scale);
        m_deformScale[0] = scale.x;
        m_deformScale[2] = 1.0f;
        m_deformScale[1] = scale.y;
        translationY = UIFtol(q(static_cast<double>(deformed.y) - halfHeight));
        translationX = UIFtol(q(static_cast<double>(deformed.x) - halfWidth));
        draw = m_deformScale[0] > 0.5f && m_deformScale[1] > 0.5f;
    }
    else
    {
        m_deformScale[0] = Vector::xyz111.x;
        m_deformScale[1] = Vector::xyz111.y;
        m_deformScale[2] = Vector::xyz111.z;
    }

    // the widget rectangle (UIPoint::zero + size), clipped by the canvas clip, moved by the translation and clipped by the render target
    m_renderRect = UIRect(0, 0, width, height);
    const UIRect &clip = canvas.GetClipRaw();
    if (!UIUtils::ClipRect(m_renderRect, clip.left - canvasTranslation.x, clip.top - canvasTranslation.y, clip.right - canvasTranslation.x,
                           clip.bottom - canvasTranslation.y))
        return;
    m_renderRect.left += translationX;
    m_renderRect.right += translationX;
    m_renderRect.top += translationY;
    m_renderRect.bottom += translationY;
    // improvement ([ClientImprovements] uiScale, UiScale.h): the widget's rectangle is in interface pixels, the viewport wants window pixels; from here on
    // m_renderRect is in window pixels (100 %: the same rectangle)
    if (UiScale::isActive())
        UiScale::edgeToPixels(m_renderRect.left, m_renderRect.top, m_renderRect.right, m_renderRect.bottom);
    if (!UIUtils::ClipRect(m_renderRect, 0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight()))
        return;
    const int renderWidth = m_renderRect.right - m_renderRect.left;
    const int renderHeight = m_renderRect.bottom - m_renderRect.top;
    if (renderWidth != m_renderWidth || renderHeight != m_renderHeight)
    {
        setFlag(F_RecomputeCamera, true);
        m_renderWidth = renderWidth;
        m_renderHeight = renderHeight;
    }
    if (canvas.IsDeforming())
    {
        int offsetX = UIFtol(q(q(1.0 - m_deformScale[0]) * halfWidth));
        if (offsetX < 1)
            offsetX = 1;
        else if (offsetX > renderWidth - 1)
            offsetX = renderWidth - 1;
        int offsetY = UIFtol(q(q(1.0 - m_deformScale[1]) * halfHeight));
        if (offsetY < 1)
            offsetY = 1;
        else if (offsetY > renderHeight - 1)
            offsetY = renderHeight - 1;
        m_camera->setViewport(m_renderRect.left + offsetX, m_renderRect.top + offsetY, renderWidth - offsetX, renderHeight - offsetY);
    }
    else
        m_camera->setViewport(m_renderRect.left, m_renderRect.top, renderWidth, renderHeight);
    float fieldOfView = m_fieldOfView;
    if (renderWidth < renderHeight)
        fieldOfView = F(q(q(static_cast<double>(renderWidth) / static_cast<double>(renderHeight)) * fieldOfView));
    m_camera->setHorizontalFieldOfView(fieldOfView);

    positionCamera();

    m_keyLight->resetRotate_o2p();                                     // rotationChanged
    m_fillLight->resetRotate_o2p();
    if (m_flags & F_LightLockToCamera)
    {
        m_keyLight->setTransform_o2p(m_camera->getTransform_o2p());    // the 12 floats + positionAndRotationChanged(false, old position)
        m_fillLight->setTransform_o2p(m_camera->getTransform_o2p());
    }
    if (m_lightYaw != 0.0f)
        m_keyLight->yaw_o(m_lightYaw);
    if (m_lightPitch != 0.0f)
        m_keyLight->pitch_o(m_lightPitch);
    if (m_lightYaw2 != 0.0f)
        m_fillLight->yaw_o(m_lightYaw2);
    if (m_lightPitch2 != 0.0f)
        m_fillLight->pitch_o(m_lightPitch2);

    Graphics::clearViewport(false, 0, true, 1.0f, true, 0);
    const GlFillMode fillMode = Graphics::getFillMode();
    if (m_flags & F_Wireframe)
        Graphics::setFillMode(static_cast<GlFillMode>(0));
    const bool shadows = ShadowManager::getEnabled();
    ShadowManager::setEnabled((m_flags & F_Shadows) != 0);
    const float detailLevelBias = DetailAppearance::getDetailLevelBias();
    const float skeletalDetailLevelBias = SkeletalAppearance2::getDetailLevelBias();
    float bias = m_cameraLodBias;
    if (!(m_flags & F_LodBiasOverride))
        bias = F(q(static_cast<double>(bias) * detailLevelBias));
    DetailAppearance::setDetailLevelBias(bias);
    SkeletalAppearance2::setDetailLevelBias(bias);
    bool maximumDetailEnabled = false;
    int maximumDetailLevel = 0;
    SkeletalAppearance2::getMaximumDesiredDetailLevel(maximumDetailEnabled, maximumDetailLevel);
    SkeletalAppearance2::setMaximumDesiredDetailLevel(true, m_maxDetailLevel);
    const bool uiContext = SkeletalAppearance2::getUiContextEnabled();
    SkeletalAppearance2::setUiContextEnabled(sceneActive());
    if (m_creatureCount == 0)
        OwnerProxyShader::setEnabled(false);

    // a ship's cockpit frame (child "ShipCockpitFrame") is hidden while the ship is drawn in the widget
    Object *cockpit = nullptr;
    bool cockpitActive = true;
    for (int i = 0; i < m_renderList->getNumberOfObjects(); ++i)
    {
        Object *const object = m_renderList->getObject(i);
        if (!object)
            continue;
        ClientObject *const clientObject = object->asClientObject();
        if (!clientObject || !clientObject->asShipObject())
            continue;
        for (int c = 0; c < object->getNumberOfChildObjects(); ++c)
        {
            Object *const child = object->getChildObject(c);
            if (child && child->getDebugName() && std::strcmp(child->getDebugName(), "ShipCockpitFrame") == 0)
            {
                cockpit = child;
                cockpitActive = child->isActive();
                child->setActive(false);
                break;
            }
        }
    }

    if (m_overrideShaderTemplate)
    {
        if (!(m_flags & F_OverrideShaderTexture) && draw)
            m_camera->renderScene();
        s_overrideShaderTemplate = m_overrideShaderTemplate;
        ShaderPrimitiveSorter::setPrepareToViewOverrideFunction(&overridePrepareToView);
    }
    const bool fadingText = FadingTextAppearance::isEnabled();
    FadingTextAppearance::setEnabled(false);
    if (draw)
        m_camera->renderScene();
    if (cockpit)
        cockpit->setActive(cockpitActive);
    FadingTextAppearance::setEnabled(fadingText);
    if (m_overrideShaderTemplate)
    {
        s_overrideShaderTemplate = nullptr;
        ShaderPrimitiveSorter::setPrepareToViewOverrideFunction(nullptr);
    }
    OwnerProxyShader::setEnabled(true);
    SkeletalAppearance2::setUiContextEnabled(uiContext);
    ShadowManager::setEnabled(shadows);
    DetailAppearance::setDetailLevelBias(detailLevelBias);
    SkeletalAppearance2::setDetailLevelBias(skeletalDetailLevelBias);
    SkeletalAppearance2::setMaximumDesiredDetailLevel(maximumDetailEnabled, maximumDetailLevel);
    if (m_flags & F_Wireframe)
        Graphics::setFillMode(fillMode);

    const UISize size = GetSize();
    for (int i = 0; i < 3; ++i)
        if (m_labels[i])
            m_labels[i]->render(size, canvas, i);
    renderPointTexts(canvas);
    renderOverlay(canvas);
    if (debugFlags().drawExtents || debugFlags().drawFitRect)
        renderDebug();
}

// the point text block: a centred UIText (margin 4, text style of height 4, background opacity of the entry) at every projected point
void Viewer::renderPointTexts(UICanvas &canvas)
{
    if (!m_pointTexts)
        return;
    const X87::Rounder q;
    for (size_t i = 0; i < m_pointTexts->size(); ++i)
    {
        const PointText *const pointText = (*m_pointTexts)[i];
        if (!pointText)
            continue;
        const Vector inCamera = m_camera->getTransform_o2w().rotateTranslate_p2l(pointText->position);
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (!m_camera->projectInCameraSpace(inCamera, &x, &y, &z, false))
            continue;
        x = F(q(static_cast<double>(x) - static_cast<double>(m_renderRect.left)));
        y = F(q(static_cast<double>(y) - static_cast<double>(m_renderRect.top)));
        x = UiScale::toInterface(x);                                   // improvement uiScale: window pixels -> the canvas's interface pixels (100 %: x)
        y = UiScale::toInterface(y);
        const int textY = UIFtol(y);
        const int textX = UIFtol(x);
        UITextStyle *style = nullptr;
        if (services().getTextStyle)
            style = services().getTextStyle(4);                        // CuiTextManager::getTextStyle
        else
            CuiWidget3d::reportUnimplemented("CuiWidget3dObjectListViewer: CuiTextManager::getTextStyle - Services::getTextStyle not set");
        UIText *const text = new UIText;                               // a stack UIText in the original
        text->Attach(nullptr);
        text->SetTextColor(pointText->color);
        text->SetBackgroundOpacity(pointText->backgroundOpacity);
        text->SetMargin(UIRect(4, 4, 4, 4));
        text->SetTextStyle(style);
        text->SetLocalText(pointText->text);
        text->SetAlignment(1);
        text->SizeToContent();
        const int left = textX - text->GetWidth() / 2;
        canvas.PushState();
        canvas.SetOpacity(canvas.GetOpacity());                        // the inlined alpha derivation
        canvas.Translate(left, textY);
        text->Render(canvas);
        canvas.PopState();
        text->Detach(nullptr);
    }
}

// the RStyleOverlay block: the canvas colour modulated by the overlay colour, the opacity multiplied, the style drawn over the scroll extent
void Viewer::renderOverlay(UICanvas &canvas)
{
    if (!m_rStyleOverlay)
        return;
    const UIColor savedColor = canvas.GetColor();
    const float savedOpacity = canvas.GetOpacity();
    canvas.ModifyColor(m_rStyleOverlayColor);
    canvas.ModifyOpacity(m_rStyleOverlayOpacity);
    UISize size(0, 0);
    GetScrollExtent(size);
    m_rStyleOverlay->Render(UIManager::gUIManager().GetAnimationState(), canvas, size);
    canvas.SetColor(savedColor);
    canvas.SetOpacity(savedOpacity);
}

// the debug drawing (DebugFlags "CuiWidget3dObjectListViewer": the world axes and every object extent; "...FitRect": the FitRect in white)
void Viewer::renderDebug()
{
    const X87::Rounder q;
    CuiLayerRenderer::flush();
    Graphics::setStaticShader(ShaderTemplateList::get3dVertexColorZStaticShader(), 0);
    if (debugFlags().drawExtents)
    {
        Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
        Graphics::drawLine(Vector::zero, Vector::unitX, VectorArgb::solidRed);
        Graphics::drawLine(Vector::zero, Vector::unitY, VectorArgb::solidGreen);
        Graphics::drawLine(Vector::zero, Vector::unitZ, VectorArgb::solidBlue);
        for (int i = 0; i < m_renderList->getNumberOfObjects(); ++i)
        {
            Object *const object = m_renderList->getObject(i);
            if (object && object->getAppearance())
            {
                BoxExtent extent;
                computeObjectExtent(object, extent, true);
            }
        }
    }
    if (debugFlags().drawFitRect)
    {
        const float width = F(q(static_cast<double>(static_cast<float>((m_fitRect.right - m_fitRect.left) * GetWidth())) * static_cast<double>(0.01f)));
        const float height = F(q(static_cast<double>(static_cast<float>((m_fitRect.bottom - m_fitRect.top) * GetHeight())) * static_cast<double>(0.01f)));
        const float left = F(q(static_cast<double>(static_cast<float>(GetWidth() * m_fitRect.left)) * static_cast<double>(0.01f)));
        const float top = F(q(static_cast<double>(static_cast<float>(GetHeight() * m_fitRect.top)) * static_cast<double>(0.01f)));
        const UIPoint world = GetWorldLocation();
        const float x = F(q(static_cast<double>(static_cast<float>(world.x)) + left));
        const float y = F(q(static_cast<double>(static_cast<float>(world.y)) + top));
        Graphics::drawRectangle(x, y, F(q(static_cast<double>(x) + width)), F(q(static_cast<double>(y) + height)), VectorArgb::solidWhite);
    }
}
