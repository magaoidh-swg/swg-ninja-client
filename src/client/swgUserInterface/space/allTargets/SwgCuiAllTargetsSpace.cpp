// SwgCuiAllTargetsSpace.cpp -- see SwgCuiAllTargetsSpace.h.
#include "SwgCuiAllTargetsSpace.h"

#include "Appearance.h"
#include "CachedNetworkId.h"
#include "Camera.h"
#include "ClientShipTargeting.h"
#include "ClientWaypointObject.h"
#include "Colors.h"
#include "CreatureObject.h"
#include "CuiGameColorManager.h"
#include "CuiIoWin.h"
#include "CuiLayerRenderer.h"
#include "CuiManager.h"
#include "CuiPreferences.h"
#include "CuiUtils.h"
#include "DebugFlags.h"
#include "Game.h"
#include "Graphics.h"
#include "MissileManager.h"
#include "PlayerShipController.h"
#include "ShaderTemplateList.h"
#include "ShipObject.h"
#include "ShipObjectAttachments.h"
#include "SpaceAllTargetsMath.h"
#include "SpaceControlMessages.h"
#include "SpaceHudHost.h"
#include "Sphere.h"
#include "SwgCuiHudSpace.h"
#include "Transceiver.h"
#include "Transform.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"
#include "UITypes.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace SwgCuiAllTargetsSpaceNamespace
{
    // ---- the statics of the original ------------------------------------------------------------------------------------------------------------------
    float s_convergenceDistance = 0.0f;                         // .bss: 0 until the first frame
    Vector s_smoothedLeadPosition_o(0.0f, 0.0f, 0.0f);          // the lead position in the look-at target's space
    int32_t s_lastCursor[2] = { 0, 0 };
    float s_virtualJoystickOpacity = 1.0f;
    const std::string s_muzzleHardpointName("muzzle");
    bool s_drawMissileTargetAcquisition = false;
    bool s_useTargetLeadSmoothing = true;
    bool s_flagsRegistered = false;
    char s_distanceText[64] = { 0 };

    const float cs_damageDirectionSeconds = 3.3f;
    const float cs_damageDirectionMaximumSeconds = 15.0f;

    SwgCuiAllTargetsSpace::CircleRecord s_lastCircle = { 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f };

    void drawCircle(int x, int y, int radius, const VectorArgb &color)                      // Graphics::drawCircle
    {
        Graphics::drawCircle(x, y, radius, color);
        ++s_lastCircle.count;
        s_lastCircle.x = x;
        s_lastCircle.y = y;
        s_lastCircle.radius = radius;
        s_lastCircle.a = color.a;
        s_lastCircle.r = color.r;
        s_lastCircle.g = color.g;
        s_lastCircle.b = color.b;
    }

    // Camera::projectInCameraSpace of a world point (on the camera's transform, then with no z and the side test on)
    bool projectWorld(const Camera &camera, const Vector &position_w, float &x, float &y)
    {
        return camera.projectInCameraSpace(camera.getTransform_o2w().rotateTranslate_p2l(position_w), &x, &y, nullptr, true);
    }

    UIPoint screenCenterOffset()                                                             // CuiIoWin::getScreenCenterOffset
    {
        UIPoint offset(0, 0);
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
            ioWin->getScreenCenterOffset(offset);
        return offset;
    }

    UIPoint screenCenter()                                                                   // CuiIoWin::getScreenCenter
    {
        UIPoint center(0, 0);
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
            ioWin->getScreenCenter(center);
        return center;
    }

    // the object the creature looks at (CreatureObject +0x598, CachedNetworkId::getObject)
    Object *lookAtObject(const CreatureObject &creature) { return creature.getLookAtTarget().getObject(); }
}

using namespace SwgCuiAllTargetsSpaceNamespace;

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// DamageDirection
// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAllTargetsSpace::DamageDirection::DamageDirection(float seconds, UIPage *arrow, const Vector &position)
: timer(seconds),
  page(arrow),
  position_w(position)
{
    if (page)
        page->Attach(nullptr);                                                  // vtable +0x10
}

SwgCuiAllTargetsSpace::DamageDirection::~DamageDirection()
{
    if (page)
    {
        page->Detach(nullptr);                                                  // vtable +0x14
        page = nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwgCuiAllTargetsSpace
// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAllTargetsSpace::SwgCuiAllTargetsSpace(UIPage &page)
: SwgCuiAllTargets("SwgCuiAllTargetsSpace", page),
  m_callback(new MessageDispatch::Callback),
  m_damageDirections(new DamageDirectionMap),
  m_damageDirectionPool(new std::deque<UIPage *>),
  m_damageDirectionArrow(nullptr),
  m_virtualJoystick(nullptr),
  m_virtualJoystickImages(new std::vector<UIImage *>),
  m_virtualJoystickSnap(true),
  m_spaceDeltaTime(0.0f),
  m_targetLeadIndicator(nullptr),
  m_waypointIndicator(nullptr),
  m_containerPage(new UIPage),
  m_waypointIndicators(),
  m_turretTargetArrows(),
  m_sampleArrow(nullptr)
{
    // the page the waypoint indicators and the turret arrows live in: as large as the screen's page, below every other child each frame
    m_containerPage->SetName("ContainerPage");
    getPage().AddChild(m_containerPage);                                        // vtable +0x40
    m_containerPage->Attach(nullptr);
    m_containerPage->SetSize(getPage().GetSize());                              // vtable +0x78 with the page's +0x34

    if (!s_flagsRegistered)
    {
        s_flagsRegistered = true;
        DebugFlags::registerFlag(s_drawMissileTargetAcquisition, "SwgClientUserInterface", "drawMissileTargetAcquisition");
        DebugFlags::registerFlag(s_useTargetLeadSmoothing, "SwgClientUserInterface", "useTargetLeadSmoothing");
    }

    getCodeDataObject(TUIPage, m_damageDirectionArrow, "DamageDirectionArrow", false);
    m_damageDirectionArrow->SetRotation(0.0f);                                  // +0x4c
    m_damageDirectionArrow->Pack();                                             // vtable +0xec
    m_damageDirectionArrow->Center();
    m_damageDirectionArrow->SetVisible(false);

    getCodeDataObject(TUIImage, m_virtualJoystick, "virtualJoystick", false);   // TUIImage is type 0x16; Fatal when missing
    m_virtualJoystick->SetVisible(false);
    createVirtualJoystickImages();

    UIImage *leadIndicator = nullptr;
    getCodeDataObject(TUIImage, leadIndicator, "targetLeadIndicator", false);
    m_targetLeadIndicator = leadIndicator;
    m_targetLeadIndicator->SetVisible(false);

    getCodeDataObject(TUIPage, m_waypointIndicator, "waypointIndicator", false);
    m_waypointIndicator->SetVisible(false);

    getCodeDataObject(TUIPage, m_sampleArrow, "sampleArrow", false);
    m_sampleArrow->SetVisible(false);
    m_sampleArrow->Center();
}

SwgCuiAllTargetsSpace::~SwgCuiAllTargetsSpace()
{
    m_containerPage->Detach(nullptr);
    m_containerPage = nullptr;
    for (size_t i = 0; i < m_waypointIndicators.size(); ++i)
        if (m_waypointIndicators[i])
            m_waypointIndicators[i]->Detach(nullptr);
    for (size_t i = 0; i < m_turretTargetArrows.size(); ++i)
        if (m_turretTargetArrows[i])
            m_turretTargetArrows[i]->Detach(nullptr);

    for (DamageDirectionMap::iterator it = m_damageDirections->begin(); it != m_damageDirections->end(); ++it)
        delete it->second;
    m_damageDirections->clear();
    while (!m_damageDirectionPool->empty())
    {
        UIPage *const arrow = m_damageDirectionPool->back();
        getPage().RemoveChild(arrow);                                           // vtable +0x44 on the page
        arrow->Detach(nullptr);
        m_damageDirectionPool->pop_back();
    }

    delete m_callback;
    m_callback = nullptr;
    delete m_damageDirections;
    m_damageDirections = nullptr;
    delete m_damageDirectionPool;
    m_damageDirectionPool = nullptr;
    m_damageDirectionArrow = nullptr;

    clearVirtualJoystickImages();
    delete m_virtualJoystickImages;
    m_virtualJoystickImages = nullptr;
    m_virtualJoystick = nullptr;
    m_targetLeadIndicator = nullptr;
}

// ---- vtable slot 4 -----------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAllTargetsSpace::update(float deltaTimeSecs)
{
    m_spaceDeltaTime = deltaTimeSecs;
    if (m_damageDirections)
    {
        // the arrow of the attacker the player looks at stays hidden; every arrow loses the frame time and goes back to the pool when it ran out
        NetworkId lookAtId = NetworkId::cms_invalid;
        if (CreatureObject *const player = Game::getPlayerCreature())
            if (Object *const lookAt = lookAtObject(*player))
                lookAtId = lookAt->getNetworkId();
        for (DamageDirectionMap::iterator it = m_damageDirections->begin(); it != m_damageDirections->end();)
        {
            DamageDirection *const entry = it->second;
            entry->timer = entry->timer + -deltaTimeSecs;
            entry->page->SetVisible(!(it->first == lookAtId));
            if (0.0f <= entry->timer)
            {
                ++it;
                continue;
            }
            entry->page->SetVisible(false);
            m_damageDirectionPool->push_back(entry->page);
            delete entry;                                                       // operator delete
            it = m_damageDirections->erase(it);
        }
    }

    if (Object *const cameraObject = Game::getCamera())
    {
        Camera &camera = *static_cast<Camera *>(cameraObject);
        updateReticleAndScreenCenter(camera);
        updateDamageDirections(camera);
        if (Game::isSpace())
        {
            updateWaypointIndicators(camera);
            updateTurretTargets(camera);
        }
    }
    getPage().MoveChild(m_containerPage, UIBaseObject::Bottom);                 // vtable +100 with 3
    SwgCuiAllTargets::update(deltaTimeSecs);
}

// ---- vtable slot 13 ----------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiAllTargetsSpace::worldToScreen(float cameraSpace[3], const CombatHud::CameraFrame &, bool)
{
    // the camera object the caller projects with is the current camera of the scene (SwgCuiAllTargets::updateTargets: GroundScene)
    const Camera *const camera = static_cast<const Camera *>(Game::getCamera());
    if (!camera)
        return false;
    const Volume &volume = camera->getFrustumVolume();                          // +0x170
    std::vector<SpaceAllTargetsMath::ClipPlane> planes(static_cast<size_t>(volume.getNumberOfPlanes()));
    for (int i = 0; i < volume.getNumberOfPlanes(); ++i)
    {
        const Plane &plane = volume.getPlane(i);
        planes[static_cast<size_t>(i)].a = plane.getNormal().x;
        planes[static_cast<size_t>(i)].b = plane.getNormal().y;
        planes[static_cast<size_t>(i)].c = plane.getNormal().z;
        planes[static_cast<size_t>(i)].d = plane.getD();
    }
    return SpaceAllTargetsMath::pullInsideFarPlaneAndTest(cameraSpace, camera->getFarPlane(), planes.empty() ? nullptr : &planes[0],    // +0xfc
                                                          static_cast<int>(planes.size()));
}

void SwgCuiAllTargetsSpace::updateReticleAndScreenCenter(Camera &camera)
{
    bool hideLeadIndicator = true;                                              // [ebp-0x15]
    bool hideVirtualJoystick = true;                                            // [ebp-0x8c]
    CuiIoWin *const ioWin = CuiManager::getIoWin();

    CreatureObject *const player = Game::getPlayerCreature();
    const int seat = player ? player->getSeatType() : 0;
    const int weaponIndex = (seat < 4 || 11 < seat) ? -1 : seat - 4;            // a gunner station
    ShipObject *const ship = player && (seat == 1 || weaponIndex != -1) ? ShipObject::getContainingShip(*player) : nullptr;
    if (!ship)
    {
        if (ioWin)
            ioWin->resetScreenCenter();
    }
    else
    {
        const X87::Rounder q;
        // ---- where the guns point: the muzzle point and its forward vector, the range of the weapons --------------------------------------------------
        const Transform &shipTransform = ship->getTransform_o2w();
        Vector forward = shipTransform.getLocalFrameK_p();                      // [ebp-0x7c]
        Transform gun = shipTransform;                                          // [ebp-0xd4]
        float maximumDistance = 128.0f;                                         // [ebp-0x28]
        if (weaponIndex != -1)
        {
            ShipObjectAttachments::TransformList hardpoints;
            if (ship->getShipObjectAttachments().findAttachmentHardpoints_o(weaponIndex + 12, s_muzzleHardpointName, shipTransform, hardpoints))
            {
                if (hardpoints.empty())
                    forward = shipTransform.getLocalFrameK_p();
                else
                {
                    gun.multiply(gun, hardpoints.front());
                    forward = gun.getLocalFrameK_p();
                }
            }
            const float range = ship->getWeaponRange(weaponIndex);
            maximumDistance = 128.0f < range ? range : 128.0f;
        }
        else
        {
            const Vector &muzzle_p = ship->getShipObjectAttachments().getAverageProjectileMuzzlePosition_p();
            // the muzzle in the world: ((m01 * y + m02 * z) + m00 * x) + m03 per row, written into the copy's translation
            const float (&m)[3][4] = shipTransform.matrix;
            gun.matrix[0][3] = static_cast<float>(q(q.dot3(m[0][1], muzzle_p.y, m[0][2], muzzle_p.z, m[0][0], muzzle_p.x) + static_cast<double>(m[0][3])));
            gun.matrix[1][3] = static_cast<float>(q(q.dot3(m[1][1], muzzle_p.y, m[1][2], muzzle_p.z, m[1][0], muzzle_p.x) + static_cast<double>(m[1][3])));
            gun.matrix[2][3] = static_cast<float>(q(q.dot3(m[2][1], muzzle_p.y, m[2][2], muzzle_p.z, m[2][0], muzzle_p.x) + static_cast<double>(m[2][3])));
            const float range = ship->getShipObjectAttachments().getAverageProjectileRange();
            maximumDistance = 128.0f < range ? range : 128.0f;
        }
        float minimumDistance = 32.0f;                                          // [ebp-0x2c]
        if (const Appearance *const appearance = ship->getAppearance())         // +0x28
            if (const Sphere *const sphere = appearance->getSphere())           // vtable +8 (the original reads +0xc of the answer without a test)
                minimumDistance = static_cast<float>(q(static_cast<double>(sphere->getRadius()) + 32.0));

        // ---- the gun convergence distance: towards the lead position of the look-at target, else towards the maximum ---------------------------------
        Object *const lookAt = player ? lookAtObject(*player) : nullptr;        // [ebp-0x60]
        Vector lead(0.0f, 0.0f, 0.0f);
        const bool haveLead = lookAt && ship->getTargetLeadPosition_w(lead, *lookAt);
        double leadDistance = 0.0;
        if (haveLead)
        {
            const Vector shipPosition(shipTransform.matrix[0][3], shipTransform.matrix[1][3], shipTransform.matrix[2][3]);
            const float ax = static_cast<float>(std::fabs(q(static_cast<double>(lead.x) - shipPosition.x)));
            const float ay = static_cast<float>(std::fabs(q(static_cast<double>(lead.y) - shipPosition.y)));
            const float az = static_cast<float>(std::fabs(q(static_cast<double>(lead.z) - shipPosition.z)));
            leadDistance = SpaceAllTargetsMath::octagonalDistance(ax, ay, az);
        }
        const SpaceAllTargetsMath::ConvergenceResult convergence = SpaceAllTargetsMath::convergenceStep(s_convergenceDistance, haveLead, leadDistance, minimumDistance,
                                                                                                         maximumDistance, m_spaceDeltaTime);
        s_convergenceDistance = convergence.distance;
        const bool leadOutOfRange = convergence.outOfRange;                     // [ebp-0xd]

        // ---- the reticle: the convergence point on the screen is the new screen centre -----------------------------------------------------------------
        const float muzzle[3] = { gun.matrix[0][3], gun.matrix[1][3], gun.matrix[2][3] };
        const float forwardArray[3] = { forward.x, forward.y, forward.z };
        float reticle[3];
        SpaceAllTargetsMath::reticlePoint(muzzle, forwardArray, s_convergenceDistance, reticle);
        const int height = Graphics::getCurrentRenderTargetHeight();
        const int width = Graphics::getCurrentRenderTargetWidth();
        UIPoint center(width / 2, height / 2);                                  // [ebp-0x70]
        bool showReticle = false;
        if (!Game::isFreeCameraActive())
        {
            float x = 0.0f;
            float y = 0.0f;
            if (projectWorld(camera, Vector(reticle[0], reticle[1], reticle[2]), x, y))
            {
                const int screenX = SpaceAllTargetsMath::roundToInt(x);
                const int screenY = SpaceAllTargetsMath::roundToInt(y);
                const int halfDeadZone = CuiIoWin::getDeadZoneSizeUsable() / 2;
                const int maximumX = width - halfDeadZone;
                const int maximumY = height - halfDeadZone;
                center.x = maximumX < screenX ? maximumX : screenX;
                center.y = maximumY < screenY ? maximumY : screenY;
                showReticle = true;
            }
        }
        SwgCuiHudSpace::setShowReticle(showReticle);
        UIPoint offset(0, 0);
        if (ioWin)
        {
            ioWin->setScreenCenter(center, true);
            ioWin->getScreenCenterOffset(offset);                               // [ebp-0x5c]
        }

        // ---- the virtual joystick trail (mouse flight without the pointer, in the cockpit view) ---------------------------------------------------------
        if (!CuiManager::getPointerToggledOn() && !Game::isViewFirstPerson())
        {
            PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(ship->getController());     // the controller is +0x2c
            if (controller && controller->isVirtualJoystickActive())
            {
                UIPoint cursor(0, 0);
                if (ioWin)
                    ioWin->getCursorLocation(cursor);
                const int32_t dx = static_cast<int32_t>(static_cast<uint32_t>(s_lastCursor[0]) - static_cast<uint32_t>(cursor.x));
                const int32_t dy = static_cast<int32_t>(static_cast<uint32_t>(s_lastCursor[1]) - static_cast<uint32_t>(cursor.y));
                // UIPoint::Magnitude: x * x + y * y in 32 bit integers, fsqrt
                const double movement = std::sqrt(static_cast<double>(static_cast<int32_t>(static_cast<uint32_t>(dx) * static_cast<uint32_t>(dx) +
                                                                                          static_cast<uint32_t>(dy) * static_cast<uint32_t>(dy))));
                bool remember = false;
                s_virtualJoystickOpacity = SpaceAllTargetsMath::joystickAlpha(s_virtualJoystickOpacity, movement, m_spaceDeltaTime, remember);
                if (remember)
                {
                    s_lastCursor[0] = cursor.x;
                    s_lastCursor[1] = cursor.y;
                }
                placeVirtualJoystick(UIPoint(cursor.x - offset.x, cursor.y - offset.y), UIPoint(center.x - offset.x, center.y - offset.y));
                hideVirtualJoystick = false;
            }
        }

        // ---- the lead indicator: the lead position, smoothed in the target's space -----------------------------------------------------------------------
        if (lookAt && m_targetLeadIndicator && !leadOutOfRange)
        {
            const Transform &targetTransform = lookAt->getTransform_o2w();
            const Vector leadLocal = targetTransform.rotateTranslate_p2l(lead);
            if (s_useTargetLeadSmoothing)
            {
                const float factor = SpaceAllTargetsMath::clampedFactor(m_spaceDeltaTime);
                s_smoothedLeadPosition_o.x = SpaceAllTargetsMath::approach(s_smoothedLeadPosition_o.x, leadLocal.x, factor);
                s_smoothedLeadPosition_o.y = SpaceAllTargetsMath::approach(s_smoothedLeadPosition_o.y, leadLocal.y, factor);
                s_smoothedLeadPosition_o.z = SpaceAllTargetsMath::approach(s_smoothedLeadPosition_o.z, leadLocal.z, factor);
            }
            else
                s_smoothedLeadPosition_o = leadLocal;
            const Vector smoothed_w = targetTransform.rotateTranslate_l2p(s_smoothedLeadPosition_o);
            float x = 0.0f;
            float y = 0.0f;
            if (projectWorld(camera, smoothed_w, x, y))
            {
                const UIPoint location(SpaceAllTargetsMath::roundToInt(x) - offset.x, SpaceAllTargetsMath::roundToInt(y) - offset.y);
                m_targetLeadIndicator->SetLocation(location, true);
                hideLeadIndicator = false;
            }
        }
    }

    setVirtualJoystickHidden(hideVirtualJoystick);
    if (m_targetLeadIndicator)
        m_targetLeadIndicator->SetVisible(!hideLeadIndicator);                  // vtable +0xb4
}

void SwgCuiAllTargetsSpace::updateDamageDirections(Camera &camera)
{
    if (!m_damageDirections)
        return;
    for (DamageDirectionMap::iterator it = m_damageDirections->begin(); it != m_damageDirections->end(); ++it)
    {
        DamageDirection *const entry = it->second;
        Vector local = camera.getTransform_o2w().rotateTranslate_p2l(entry->position_w);   // open coded: (dz * m2k + dy * m1k) + dx * m0k
        if (local.normalize())
            entry->page->SetRotation(SpaceAllTargetsMath::turns(local.x, local.y));
        entry->page->SetVisible(true);
    }
}

void SwgCuiAllTargetsSpace::updateWaypointIndicators(Camera &camera)
{
    const ShipObject *const ship = ShipObject::getPlayerContainingShip();
    if (!ship)
        return;
    std::vector<ClientWaypointObject *> waypoints;
    ClientWaypointObject::getActiveWaypointSlots(waypoints);                    // every slot, a dead watcher is a null slot
    const size_t count = waypoints.size();
    if (m_waypointIndicators.size() < count)
        m_waypointIndicators.resize(count, nullptr);
    else if (count < m_waypointIndicators.size())
    {
        for (size_t i = count; i < m_waypointIndicators.size(); ++i)
        {
            // (the original dereferences the slot without a test; a slot is only null while its waypoint was dead, which the guard keeps from crashing)
            if (UIPage *const indicator = m_waypointIndicators[i])
            {
                m_containerPage->RemoveChild(indicator);                       // vtable +0x44
                indicator->Detach(nullptr);
            }
        }
        m_waypointIndicators.resize(count);
    }

    const X87::Rounder q;
    for (size_t i = 0; i < count; ++i)
    {
        ClientWaypointObject *const waypoint = waypoints[i];
        if (!waypoint)
            continue;
        const ClientWaypointObject *const worldObject = waypoint->getWorldObject();          // +0x394
        if (!m_waypointIndicators[i])
        {
            UIPage *const indicator = static_cast<UIPage *>(m_waypointIndicator->DuplicateObject());     // vtable +0x6c
            m_waypointIndicators[i] = indicator;
            indicator->Attach(nullptr);
            m_containerPage->AddChild(indicator);                               // vtable +0x40
            indicator->Link();                                                  // vtable +0x68
            indicator->SetName("waypointIndicator");
            indicator->Center();
            indicator->SetVisible(false);
        }
        UIPage *const indicator = m_waypointIndicators[i];
        if (!worldObject)
        {
            indicator->SetVisible(false);
            continue;
        }
        const Vector &position = waypoint->getLocation();
        const Vector local = camera.getTransform_o2w().rotateTranslate_p2l(position);
        float cameraSpace[3] = { local.x, local.y, local.z };
        const bool inView = worldToScreen(cameraSpace, CombatHud::CameraFrame(), worldObject->getAppearance() != nullptr);     // vtable +0x34 (third argument: +0x28)
        if (!inView)
            indicator->SetVisible(false);
        else
        {
            float x = 0.0f;
            float y = 0.0f;
            if (camera.projectInCameraSpace(Vector(cameraSpace[0], cameraSpace[1], cameraSpace[2]), &x, &y, nullptr, true))  // on the pulled-in point
            {
                const UIPoint offset = screenCenterOffset();
                const int screenY = SpaceAllTargetsMath::ftol(y);              // __ftol, no rounding here
                const int screenX = SpaceAllTargetsMath::ftol(x);
                indicator->SetLocation(UIPoint(screenX - offset.x, screenY - offset.y), true);
                // the distance from the ship (its position in the parent, +0x5c / +0x6c / +0x7c): z stored, y and x in the registers
                const Vector shipPosition = ship->getPosition_p();
                const float dz = static_cast<float>(q(static_cast<double>(shipPosition.z) - position.z));
                const double dy = q(static_cast<double>(shipPosition.y) - position.y);
                const double dx = q(static_cast<double>(shipPosition.x) - position.x);
                const X87::Ext sum = q.e(q(q(q(dx * dx) + q(dy * dy)) + q(static_cast<double>(dz) * dz)));
                const int distance = SpaceAllTargetsMath::ftol(q.sqrt(sum).v);
                if (50 < distance)
                {
                    std::snprintf(s_distanceText, 63, "%dm", distance);         // _snprintf, "%dm"
                    UIBaseObject *const text = indicator->GetChild("textDistance");    // vtable +0x4c
                    // the original calls on any non-null child without a type test; the IsA guard only differs for a page whose textDistance is not a text
                    if (text && text->IsA(TUIText))
                        static_cast<UIText *>(text)->SetLocalText(UIUnicode::narrowToWide(s_distanceText));
                    const VectorArgb color = waypoint->getColorArgb();
                    const CuiUtils::VectorArgb argb = { color.a, color.r, color.g, color.b };
                    indicator->SetColor(CuiUtils::convertColor(argb), false);
                    indicator->SetVisible(true);
                }
                else
                    indicator->SetVisible(false);
            }
        }
        indicator->SetEnabled(inView);
    }
}

void SwgCuiAllTargetsSpace::updateTurretTargets(Camera &camera)
{
    ShipObject *const ship = ShipObject::getPlayerPilotedShip();
    if (!ship)
        return;
    std::vector<CreatureObject *> passengers;
    ship->findAllPassengers(passengers);
    const CreatureObject *const player = Game::getPlayerCreature();
    const CachedNetworkId playerLookAt = player ? player->getLookAtTarget() : CachedNetworkId();
    std::vector<Object *> targets;
    for (size_t i = 0; i < passengers.size(); ++i)
    {
        CreatureObject *const passenger = passengers[i];
        const int seat = passenger->getSeatType();
        if (seat == 0 || seat < 4 || 11 < seat)
            continue;
        Object *const target = lookAtObject(*passenger);
        if (target && target != playerLookAt.getObject())
            targets.push_back(target);
    }

    const size_t count = targets.size();
    if (m_turretTargetArrows.size() < count)
        m_turretTargetArrows.resize(count, nullptr);
    else if (count < m_turretTargetArrows.size())
    {
        for (size_t i = count; i < m_turretTargetArrows.size(); ++i)
        {
            if (UIPage *const arrow = m_turretTargetArrows[i])
            {
                m_containerPage->RemoveChild(arrow);
                arrow->Detach(nullptr);
            }
        }
        m_turretTargetArrows.resize(count);
    }

    const X87::Rounder q;
    for (size_t i = 0; i < count; ++i)
    {
        Object *const target = targets[i];
        if (!target)
            continue;
        if (!m_turretTargetArrows[i])
        {
            UIPage *const arrow = static_cast<UIPage *>(m_sampleArrow->DuplicateObject());     // vtable +0x6c
            m_turretTargetArrows[i] = arrow;
            arrow->SetColor(CuiGameColorManager::getColorForType(CuiGameColorManager::T_turretTarget), false);
            arrow->SetSize(UISize(arrow->GetSize().y, arrow->GetSize().y));    // vtable +0x78: square, the height
            arrow->Attach(nullptr);
            m_containerPage->AddChild(arrow);
            arrow->Link();
            arrow->SetName("turretTarget");
            arrow->Center();
            arrow->SetVisible(true);
        }
        UIPage *const arrow = m_turretTargetArrows[i];
        // the target in camera space, open coded: z and y sum x first, x sums y first
        const Transform &cameraTransform = camera.getTransform_o2w();
        const Transform &targetTransform = target->getTransform_o2w();
        const float dz = static_cast<float>(q(static_cast<double>(targetTransform.matrix[2][3]) - cameraTransform.matrix[2][3]));
        const float dy = static_cast<float>(q(static_cast<double>(targetTransform.matrix[1][3]) - cameraTransform.matrix[1][3]));
        const float dx = static_cast<float>(q(static_cast<double>(targetTransform.matrix[0][3]) - cameraTransform.matrix[0][3]));
        const float (&m)[3][4] = cameraTransform.matrix;
        const Vector local(static_cast<float>(q.dot3(dy, m[1][0], dz, m[2][0], dx, m[0][0])),
                           static_cast<float>(q.dot3(dx, m[0][1], dy, m[1][1], dz, m[2][1])),
                           static_cast<float>(q.dot3(dx, m[0][2], dy, m[1][2], dz, m[2][2])));
        float x = 0.0f;
        float y = 0.0f;
        bool offScreen = !camera.projectInCameraSpace(local, &x, &y, nullptr, true);
        if (offScreen)
        {
            Vector direction = local;
            offScreen = direction.normalize();
            if (offScreen)
                arrow->SetRotation(SpaceAllTargetsMath::turns(direction.x, direction.y));
        }
        arrow->SetEnabled(offScreen);
    }
}

// ---- vtable slot 12 ----------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAllTargetsSpace::updateTargets()
{
    SwgCuiAllTargets::updateTargets();
    Object *const cameraObject = Game::getCamera();
    if (!cameraObject)
        return;
    const Camera &camera = *static_cast<const Camera *>(cameraObject);

    // ---- the missile target acquisition circle (debug flag): the acquisition cone at the distance of the target, as a circle around the screen centre ------
    CreatureObject *const player = Game::getPlayerCreature();
    ShipObject *const ship = player ? ShipObject::getContainingShip(*player) : nullptr;
    if (ship && s_drawMissileTargetAcquisition)
    {
        const int missileType = ship->getCurrentMissileTypeId();
        Object *const target = missileType != -1 && ship->hasMissiles() ? lookAtObject(*player) : nullptr;
        if (target && target != ship && target->getAppearance() && target->getAppearance()->getRenderedThisFrame())
        {
            const X87::Rounder q;
            const float angle = static_cast<float>(q(q(static_cast<double>(MissileManager::getTargetAcquisitionAngle(missileType)) * static_cast<double>(3.14159274101257324f)) *
                                                     static_cast<double>(0.0055555557f)));          // * pi * (1 / 180)
            const UIPoint center = screenCenter();
            Transform frame = ship->getTransform_o2w();                         // [ebp-0x60]
            const float k[3] = { frame.matrix[0][2], frame.matrix[1][2], frame.matrix[2][2] };
            const Transform &cameraTransform = camera.getTransform_o2w();
            const Transform &targetTransform = target->getTransform_o2w();
            const float ax = static_cast<float>(std::fabs(q(static_cast<double>(targetTransform.matrix[0][3]) - cameraTransform.matrix[0][3])));
            const float ay = static_cast<float>(std::fabs(q(static_cast<double>(targetTransform.matrix[1][3]) - cameraTransform.matrix[1][3])));
            const float az = static_cast<float>(std::fabs(q(static_cast<double>(targetTransform.matrix[2][3]) - cameraTransform.matrix[2][3])));
            double distance = SpaceAllTargetsMath::octagonalDistance(ax, ay, az);
            if (distance < 32.0)
                distance = 32.0;
            else if (distance > 128.0)
                distance = 128.0;
            // the point at that distance along the ship's forward vector, back in the ship's space (x keeps its register sum, z is stored)
            const Transform &live = ship->getTransform_o2w();
            const double px = q(static_cast<double>(live.matrix[0][3]) + q(static_cast<double>(k[0]) * distance));
            const double py = q(static_cast<double>(frame.matrix[1][3]) + static_cast<double>(static_cast<float>(q(static_cast<double>(k[1]) * distance))));
            const float pz = static_cast<float>(q(static_cast<double>(frame.matrix[2][3]) + static_cast<double>(static_cast<float>(q(static_cast<double>(k[2]) * distance)))));
            const float lx = static_cast<float>(q(px - frame.matrix[0][3]));
            const double ly = q(py - frame.matrix[1][3]);
            const double lz = q(static_cast<double>(pz) - frame.matrix[2][3]);
            const float (&f)[3][4] = frame.matrix;
            const float localX = static_cast<float>(q.dot3(f[2][0], lz, f[1][0], ly, f[0][0], lx));
            const float localY = static_cast<float>(q.dot3(f[2][1], lz, f[1][1], ly, f[0][1], lx));
            const float localZ = static_cast<float>(q.dot3(f[2][2], lz, f[1][2], ly, f[0][2], lx));
            // turned by half the cone either way about the ship's up axis (Transform::yaw_l), back into the world
            Vector edge[2];
            const float yaws[2] = { static_cast<float>(q(static_cast<double>(angle) * 0.5)), -angle };
            for (int side = 0; side < 2; ++side)
            {
                frame.yaw_l(yaws[side]);
                edge[side] = Vector(static_cast<float>(q(q.dot3(f[0][2], localZ, f[0][1], localY, localX, f[0][0]) + static_cast<double>(f[0][3]))),
                                    static_cast<float>(q(q.dot3(f[1][2], localZ, f[1][1], localY, f[1][0], localX) + static_cast<double>(f[1][3]))),
                                    static_cast<float>(q(q.dot3(f[2][2], localZ, f[2][1], localY, f[2][0], localX) + static_cast<double>(f[2][3]))));
            }
            float ax0 = 0.0f, ay0 = 0.0f, ax1 = 0.0f, ay1 = 0.0f;
            CuiLayerRenderer::flush();
            if (projectWorld(camera, edge[0], ax0, ay0) && projectWorld(camera, edge[1], ax1, ay1))
            {
                const int signedRadius = SpaceAllTargetsMath::ftol(q(q(static_cast<double>(ay0) - ay1) * 0.5));
                const int radius = signedRadius < 0 ? static_cast<int>(0u - static_cast<uint32_t>(signedRadius)) : signedRadius;   // cdq; xor; sub
                Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorAStaticShader(), 0);
                if (ship->hasMissileTargetAcquisition())                        // locked -- two green circles
                {
                    drawCircle(center.x, center.y, radius, VectorArgb::solidGreen);
                    drawCircle(center.x, center.y, radius - 8, VectorArgb::solidGreen);
                }
                else if (ship->isMissileTargetAcquiring())                      // acquiring -- yellow
                    drawCircle(center.x, center.y, radius, VectorArgb::solidYellow);
                else
                    drawCircle(center.x, center.y, radius, VectorArgb::solidRed);
            }
        }
    }

    // ---- the variable targeting reticle (option): a circle of the on-screen reticle radius around the screen centre ----------------------------------------
    if (CuiPreferences::getRenderVariableTargetingReticle())
    {
        CuiLayerRenderer::flush();
        const UIPoint center = screenCenter();
        const int radius = ClientShipTargeting::getOnScreenVariableReticleRadius();
        Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorAStaticShader(), 0);
        drawCircle(center.x, center.y, radius, VectorArgb(0.25f, 1.0f, 0.0f, 8.0f));
    }
}

// The original executable has no reference to this function.
void SwgCuiAllTargetsSpace::onShipDamage(const ShipDamageMessage &message)
{
    if (!m_damageDirections)
        return;
    const NetworkId &attacker = message.attacker;
    DamageDirectionMap::iterator found = m_damageDirections->find(attacker);
    if (found != m_damageDirections->end())
    {
        DamageDirection *const entry = found->second;
        entry->timer = entry->timer + cs_damageDirectionSeconds;
        if (entry->timer > cs_damageDirectionMaximumSeconds)
            entry->timer = cs_damageDirectionMaximumSeconds;
        return;
    }
    UIPage *const arrow = getDamageDirectionArrow();
    if (!arrow)
        return;
    found = m_damageDirections->find(attacker);
    if (found != m_damageDirections->end() && found->second)
    {
        delete found->second;
        found->second = nullptr;
    }
    // the position: the three raw values after the id
    float position[3];
    for (int i = 0; i < 3; ++i)
    {
        const uint32_t raw = message.values[i];
        std::memcpy(&position[i], &raw, sizeof(float));
    }
    DamageDirection *const entry = new DamageDirection(cs_damageDirectionSeconds, arrow, Vector(position[0], position[1], position[2]));
    (*m_damageDirections)[attacker] = entry;
}

// ---- helpers -------------------------------------------------------------------------------------------------------------------------------------------
UIPage *SwgCuiAllTargetsSpace::getDamageDirectionArrow()
{
    if (!m_damageDirectionArrow)
        return nullptr;
    UIPage *arrow = nullptr;
    if (m_damageDirectionPool->empty())
    {
        arrow = static_cast<UIPage *>(m_damageDirectionArrow->DuplicateObject());     // vtable +0x6c
        arrow->Attach(nullptr);
        getPage().AddChild(arrow);
        arrow->SetName("waypoint_space_damage");
        arrow->Link();
        arrow->Center();
    }
    else
    {
        arrow = m_damageDirectionPool->back();
        m_damageDirectionPool->pop_back();
    }
    arrow->SetVisible(true);
    arrow->SetEnabled(true);
    return arrow;
}

void SwgCuiAllTargetsSpace::createVirtualJoystickImages()
{
    for (unsigned int i = 0; i < 4; ++i)
    {
        char name[128];
        std::snprintf(name, sizeof(name), "ui_simjoystick_0%d", i);             // sprintf
        UIImage *const image = static_cast<UIImage *>(m_virtualJoystick->DuplicateObject());
        image->SetSourceResource(UIUnicode::narrowToWide(name));
        image->SetName("virtualJoystickImage");
        image->Attach(nullptr);
        image->SetVisible(true);
        getPage().AddChild(image);
        image->Center();
        m_virtualJoystickImages->push_back(image);
    }
}

void SwgCuiAllTargetsSpace::clearVirtualJoystickImages()
{
    for (size_t i = 0; i < m_virtualJoystickImages->size(); ++i)
    {
        UIImage *const image = (*m_virtualJoystickImages)[i];
        getPage().RemoveChild(image);
        image->Detach(nullptr);
    }
    m_virtualJoystickImages->clear();
}

void SwgCuiAllTargetsSpace::setVirtualJoystickHidden(bool hidden)
{
    std::vector<UIImage *> &images = *m_virtualJoystickImages;
    for (size_t i = 0; i < images.size(); ++i)
    {
        UIImage *const image = images[i];
        if (!image)
            continue;
        // the first image decides whether the trail snaps to the cursor next frame: when its visibility is about to change
        if (i == 0)
            m_virtualJoystickSnap = image->IsVisible() == hidden;               // +0x7c bit 0
        image->SetVisible(!hidden);
    }
}

void SwgCuiAllTargetsSpace::placeVirtualJoystick(const UIPoint &cursor, const UIPoint &center)
{
    std::vector<UIImage *> &images = *m_virtualJoystickImages;
    std::vector<SpaceAllTargetsMath::JoystickImage> input(images.size());
    for (size_t i = 0; i < images.size(); ++i)
    {
        input[i].present = images[i] != nullptr;
        if (images[i])
        {
            input[i].x = images[i]->GetLocation().x;                            // +0x2c
            input[i].y = images[i]->GetLocation().y;                            // +0x30
            input[i].width = images[i]->GetSize().x;                            // +0x34
            input[i].height = images[i]->GetSize().y;                           // +0x38
        }
    }
    const int32_t cursorPoint[2] = { cursor.x, cursor.y };
    const int32_t centerPoint[2] = { center.x, center.y };
    std::vector<int32_t> locations;
    SpaceAllTargetsMath::placeVirtualJoystick(input, cursorPoint, centerPoint, m_spaceDeltaTime, m_virtualJoystickSnap, locations);
    for (size_t i = 0; i < images.size(); ++i)
    {
        UIImage *const image = images[i];
        if (!image)
            continue;
        image->SetLocation(UIPoint(locations[i * 2], locations[i * 2 + 1]), false);
        image->SetVisible(true);
        image->SetOpacity(s_virtualJoystickOpacity);                           // +0x1c
    }
    m_virtualJoystickSnap = false;
}

// ---- statics / inspection ----------------------------------------------------------------------------------------------------------------------------
float SwgCuiAllTargetsSpace::getConvergenceDistance() { return s_convergenceDistance; }
void SwgCuiAllTargetsSpace::setConvergenceDistanceForTesting(float distance) { s_convergenceDistance = distance; }
const Vector &SwgCuiAllTargetsSpace::getSmoothedLeadPosition() { return s_smoothedLeadPosition_o; }
float SwgCuiAllTargetsSpace::getVirtualJoystickOpacity() { return s_virtualJoystickOpacity; }
bool SwgCuiAllTargetsSpace::getDrawMissileTargetAcquisition() { return s_drawMissileTargetAcquisition; }
void SwgCuiAllTargetsSpace::setDrawMissileTargetAcquisition(bool draw) { s_drawMissileTargetAcquisition = draw; }
bool SwgCuiAllTargetsSpace::getUseTargetLeadSmoothing() { return s_useTargetLeadSmoothing; }
void SwgCuiAllTargetsSpace::setUseTargetLeadSmoothing(bool use) { s_useTargetLeadSmoothing = use; }
const SwgCuiAllTargetsSpace::CircleRecord &SwgCuiAllTargetsSpace::getLastCircle() { return s_lastCircle; }
void SwgCuiAllTargetsSpace::clearLastCircle() { s_lastCircle = CircleRecord(); }

void SwgCuiAllTargetsSpace::registerHudMediator()
{
    SpaceHud::registerHudMediator("SwgCuiAllTargetsSpace", [](UIPage &page) -> CuiMediator * { return new SwgCuiAllTargetsSpace(page); });     // operator new(0x124)
}

void SwgCuiAllTargetsSpace::unregisterHudMediator() { SpaceHud::unregisterHudMediator("SwgCuiAllTargetsSpace"); }
