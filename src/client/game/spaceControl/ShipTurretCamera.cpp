// ShipTurretCamera.cpp -- see ShipTurretCamera.h.
#include "ShipTurretCamera.h"

#include "ShipObject.h"   // first: ShipBitArray.h needs std::numeric_limits<>::max() before windows.h defines the max macro

#include "AlterResult.h"
#include "Appearance.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "CrcStrings.h"
#include "CreatureObject.h"
#include "MessageQueue.h"
#include "PlayerShipTurretController.h"
#include "ShipObjectAttachments.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }
    float F(double v) { return static_cast<float>(v); }

    const float PI = 3.14159274101257f;
    const float PI_OVER_2 = 1.57079637050629f;
    const char *const cs_cameraHardpointName = "turretcamera1";
}

ShipTurretCamera::ShipTurretCamera()
    : GameCamera(),
      m_queue(0),
      m_target(),
      m_turretTarget(),
      m_cameraTransform(),
      m_dustObject(0),
      m_zoomSettingList(new std::vector<float>),
      m_zoomSetting(0),
      m_zoom(0.0f),
      m_currentZoom(0.0f)
{
    for (int i = 0; i < 20; ++i)
        m_zoomSettingList->push_back(F(r(static_cast<double>(i) * 10.0)));
}

ShipTurretCamera::~ShipTurretCamera()
{
    m_queue = 0;
    m_dustObject = 0;
    delete m_zoomSettingList;
}

void ShipTurretCamera::setTarget(Object *object)
{
    m_target = object;
}

Object *ShipTurretCamera::findTurretMuzzleObject(Object *target, Transform &cameraTransform)
{
    if (!target)
        return 0;
    ClientObject *const clientObject = target->asClientObject();
    CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : 0;
    if (!creature)
        return 0;
    const int weaponIndex = PlayerShipTurretController::getWeaponIndexForGunnerStation(creature->getSeatType());
    ShipObject *const ship = ShipObject::getContainingShip(*creature);
    if (!ship)
        return 0;
    Transform identity;
    Object *const turret = ship->getShipObjectAttachments().getFirstAttachedObjectForWeapon(weaponIndex, identity);
    if (!turret)
        return 0;
    Object &muzzle = ShipObject::getShipTurretMuzzle(*turret);
    muzzle.getAppearance()->findHardpoint(ConstCharCrcString(cs_cameraHardpointName), cameraTransform);   // vtable +0x38
    return &muzzle;
}

void ShipTurretCamera::setActive(bool active)
{
    if (active)
        m_turretTarget = findTurretMuzzleObject(const_cast<Object *>(m_target.getPointer()), m_cameraTransform);
    GameCamera::setActive(active);
}

void ShipTurretCamera::setDustEnabled(bool dustEnabled)
{
    if (!dustEnabled)
    {
        if (m_dustObject)
        {
            SpaceControlExternals::hooks().destroyDust(m_dustObject);
            m_dustObject = 0;
        }
    }
    else if (!m_dustObject)
    {
        if (Object *const target = const_cast<Object *>(m_turretTarget.getPointer()))
            m_dustObject = SpaceControlExternals::hooks().createDust(*this, *target);
    }
}

float ShipTurretCamera::alter(float elapsedTime)
{
    using namespace SpaceControllerMessage;
    if (!isActive())
    {
        setDustEnabled(false);
        return 0.0f;
    }
    if (!m_turretTarget.getPointer())
    {
        m_turretTarget = findTurretMuzzleObject(const_cast<Object *>(m_target.getPointer()), m_cameraTransform);
        if (!m_turretTarget.getPointer())
        {
            setDustEnabled(false);
            return 0.0f;
        }
    }
    setDustEnabled(true);

    // sit on the turret camera hardpoint
    const Object *const turretObject = m_turretTarget.getPointer();
    setParentCell(turretObject->getParentCell());   // vtable +0x34
    CellProperty::setPortalTransitionsEnabled(false);
    {
        const Transform turretTransform_p = turretObject->getTransform_o2c();
        Transform transform_p;
        transform_p.multiply(turretTransform_p, m_cameraTransform);
        setTransform_o2p(transform_p);
    }
    CellProperty::setPortalTransitionsEnabled(true);

    // the zoom steps
    const int messageCount = m_queue ? m_queue->getNumberOfMessages() : 0;
    for (int i = 0; i < messageCount; ++i)
    {
        int message = 0;
        float value = 0.0f;
        m_queue->getMessage(i, &message, &value);
        if ((message == CM_cameraZoom || message == 0xa7) && m_zoomSettingList)   // CM_mouseWheel
        {
            if (value <= 0.0f)
                m_zoomSetting = std::min(m_zoomSetting + 1, static_cast<int>(m_zoomSettingList->size()) - 1);
            else
                m_zoomSetting = std::max(m_zoomSetting - 1, 0);
        }
    }
    if (m_zoomSettingList)
    {
        const float setting = (*m_zoomSettingList)[static_cast<size_t>(m_zoomSetting)];
        const float maximum = m_zoomSettingList->back();
        m_zoom = (0.0f <= setting) ? (setting <= maximum ? setting : maximum) : 0.0f;
    }
    m_currentZoom = F(r(r((static_cast<double>(m_zoom) - m_currentZoom) * 0.1f) + m_currentZoom));

    // one meter up, looking slightly down, then back by the zoom
    move_o(Vector::unitY);
    const float pitchDown = F(r(static_cast<double>(PI_OVER_2) * 0.125));
    if (pitchDown != 0.0f)
        pitch_o(pitchDown);

    const float zoom = m_zoom;
    const Vector cameraZ_p(F(r(static_cast<double>(Vector::negativeUnitZ.x) * zoom)), F(r(static_cast<double>(Vector::negativeUnitZ.y) * zoom)),
                           F(r(static_cast<double>(Vector::negativeUnitZ.z) * zoom)));
    const Vector start_w = getTransform_o2w().getPosition_p();
    const Vector rotated = getTransform_o2w().rotate_l2p(cameraZ_p);
    const Vector end_w(F(r(static_cast<double>(start_w.x) + rotated.x)), F(r(static_cast<double>(start_w.y) + rotated.y)), F(r(static_cast<double>(start_w.z) + rotated.z)));
    Vector hitPoint;
    if (SpaceControlExternals::hooks().collideCamera(getParentCell(), start_w, end_w, hitPoint))   // ClientWorld::collide, flags 0xcd
    {
        // pull the camera in front of the obstacle.  Evaluation order: |start - end|^2 is Vector::magnitudeBetweenSquared
        // ((dz*dz + dy*dy) + dx*dx of start - end), both square roots are rounded to the control word's precision, the lerped y and z are stored as floats,
        // the lerped x stays in the register.
        const double sdx = static_cast<double>(start_w.x) - end_w.x;   // differences of two floats: exact in a double, rounded below
        const double sdy = static_cast<double>(start_w.y) - end_w.y;
        const double sdz = static_cast<double>(start_w.z) - end_w.z;
        const double lengthSquared = r(r(r(r(sdz) * r(sdz)) + r(r(sdy) * r(sdy))) + r(r(sdx) * r(sdx)));
        const float inverseLength = F(r(1.0 / r(std::sqrt(lengthSquared))));
        const double hdx = r(static_cast<double>(start_w.x) - hitPoint.x);
        const double hdy = r(static_cast<double>(start_w.y) - hitPoint.y);
        const double hdz = r(static_cast<double>(start_w.z) - hitPoint.z);
        const double hitLength = r(std::sqrt(r(r(r(hdz * hdz) + r(hdy * hdy)) + r(hdx * hdx))));
        double t = r(r(hitLength * inverseLength) - r(static_cast<double>(inverseLength) * 0.25f));
        t = (0.0 <= t) ? (1.0 < t ? 1.0 : t) : 0.0;
        const double lerpX = r(r(r(static_cast<double>(end_w.x) - start_w.x) * t) + start_w.x);
        const float lerpY = F(r(r(r(static_cast<double>(end_w.y) - start_w.y) * t) + start_w.y));
        const float lerpZ = F(r(r(r(static_cast<double>(end_w.z) - start_w.z) * t) + start_w.z));
        const double dx = r(lerpX - start_w.x);
        const double dy = r(static_cast<double>(lerpY) - start_w.y);
        const double dz = r(static_cast<double>(lerpZ) - start_w.z);
        m_currentZoom = F(r(std::sqrt(r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx)))));
    }
    move_o(Vector(F(r(static_cast<double>(Vector::negativeUnitZ.x) * m_currentZoom)), F(r(static_cast<double>(Vector::negativeUnitZ.y) * m_currentZoom)),
                  F(r(static_cast<double>(Vector::negativeUnitZ.z) * m_currentZoom))));

    float alterResult = GameCamera::alter(elapsedTime);
    AlterResult::incorporateAlterResult(alterResult, 0.0f);
    return alterResult;
}
