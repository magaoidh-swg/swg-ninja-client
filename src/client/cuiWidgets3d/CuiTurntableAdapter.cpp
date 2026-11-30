#include "CuiTurntableAdapter.h"
#include "CuiWidget3dObjectListViewer.h"
#include "CuiWidget3dCommon.h"
#include "Clock.h"
#include "CuiSoundManager.h"
#include "Light.h"
#include "Object.h"
#include "UIClock.h"
#include "X87Precision.h"
#include <algorithm>
#include <cmath>

namespace
{
    CuiTurntableAdapter::TimeProvider s_timeProvider = &Clock::timeMs;
    const float pi = 3.1415927f;
    const float twoPi = 6.2831855f;
    const float halfPi = 1.5707964f;
}

void CuiTurntableAdapter::setTimeProviderForTesting(TimeProvider p) { s_timeProvider = p ? p : &Clock::timeMs; }

CuiTurntableAdapter::CuiTurntableAdapter(CuiWidget3dObjectListViewer &viewer)
: m_viewer(&viewer), m_isTurning(false), m_baseObjectRotation(pi), m_autoRotateObjects(true),
  m_currentIndex(0), m_previousAngle(0), m_spotLight(new Light(Light::T_point, VectorArgb(1, 1, 1, 1))),
  m_lastTime(0), m_arrangementRadius(0), m_appearanceRadius(0), m_spacingModifier(1), m_turnToFace(true)
{
    viewer.Attach(nullptr);
    m_spotLight->setAttenuation(0, 0.5f, 1);
    m_spotLight->setRange(100);
    viewer.addObject(m_spotLight);
}

CuiTurntableAdapter::~CuiTurntableAdapter()
{
    UIClock::gUIClock().StopListening(this);
    m_viewer->removeObject(m_spotLight);
    delete m_spotLight;
    m_viewer->Detach(nullptr);
}

void CuiTurntableAdapter::getObjectVector(std::vector<Object *> &objects) const
{
    const int count = m_viewer->getNumberOfObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const object = m_viewer->getObject(i);
        if (object && object->getAppearance())
            objects.push_back(object);
    }
}

void CuiTurntableAdapter::updateObjectRotations()
{
    std::vector<Object *> objects;
    getObjectVector(objects);
    for (Object *object : objects)
    {
        object->resetRotate_o2p();
        object->yaw_o(m_viewer->getCameraYaw() + m_baseObjectRotation);
    }
}

void CuiTurntableAdapter::arrange()
{
    m_angles.clear();
    std::vector<Object *> objects;
    getObjectVector(objects);
    if (objects.empty())
        return;
    m_angles.reserve(objects.size());
    m_appearanceRadius = 0;
    for (Object *object : objects)
    {
        const float radius = object->getAppearanceSphereRadius();
        m_appearanceRadius = radius <= m_appearanceRadius ? m_appearanceRadius : radius;
    }
    const X87::Rounder q;
    float theta = twoPi / static_cast<float>(objects.size());
    if (objects.size() == 1)
        m_arrangementRadius = 0;
    else if (objects.size() == 2)
    {
        m_arrangementRadius = m_appearanceRadius;
        theta = 2.1991148f;
    }
    else
        m_arrangementRadius = static_cast<float>(q(q(static_cast<double>(m_spacingModifier) * m_appearanceRadius) / std::sin(static_cast<double>(theta))));
    m_spotLight->setRange(m_arrangementRadius * 3.0f);
    m_spotLight->setAttenuation(0, 0.5f, m_appearanceRadius == 0 ? 1.0f : 0.5f / m_appearanceRadius);
    float alpha = 0;
    for (Object *object : objects)
    {
        const double angle = q(-(q(static_cast<double>(pi) * 0.5) + alpha));
        const float angleStored = static_cast<float>(angle);
        object->setPosition_p(Vector(static_cast<float>(q(std::cos(angle) * m_arrangementRadius)), 0,
                                     static_cast<float>(q(std::sin(static_cast<double>(angleStored)) * m_arrangementRadius))));
        m_angles.push_back(CuiWidget3d::wrapAngle(alpha));
        alpha += theta;
    }
    if (m_autoRotateObjects)
        updateObjectRotations();
    m_viewer->setViewDirty(true);
    m_viewer->recomputeZoom();
    m_viewer->forceUpdate();
}

void CuiTurntableAdapter::turnTo(int index, bool sound)
{
    if (m_currentIndex == index)
        return;
    if (sound)
        CuiSoundManager::play("select_rotate");
    m_currentIndex = index;
    m_previousAngle = m_viewer->getCameraYaw();
    m_lastTime = static_cast<uint32_t>(s_timeProvider());
    m_isTurning = true;
    UIClock::gUIClock().ListenPerFrame(this);
}

void CuiTurntableAdapter::setBaseObjectRotation(float radians)
{
    if (m_baseObjectRotation != radians)
    {
        m_baseObjectRotation = radians;
        if (m_autoRotateObjects)
            updateObjectRotations();
    }
}

void CuiTurntableAdapter::setAutoRotateObjects(bool enabled)
{
    m_autoRotateObjects = enabled;
    if (enabled)
        updateObjectRotations();
}

Object *CuiTurntableAdapter::getCurrentObject()
{
    if (m_currentIndex < 0)
        return nullptr;
    std::vector<Object *> objects;
    getObjectVector(objects);
    return static_cast<size_t>(m_currentIndex) < objects.size() ? objects[m_currentIndex] : nullptr;
}

void CuiTurntableAdapter::Notify(UINotificationServer *, UIBaseObject *, Code)
{
    if (!m_isTurning)
        return;
    if (m_currentIndex < 0 || static_cast<size_t>(m_currentIndex) >= m_angles.size())
    {
        m_currentIndex = -1;
        m_isTurning = false;
        return;
    }
    const uint32_t now = static_cast<uint32_t>(s_timeProvider());
    if (now == m_lastTime)
        return;
    const uint32_t elapsed = now - m_lastTime;
    m_lastTime = now;
    const float target = m_angles[m_currentIndex];
    const float current = CuiWidget3d::wrapAngle(m_viewer->getCameraYaw());
    const float step = (std::min)(1.0f, static_cast<float>(elapsed) * 0.005f);
    const X87::Rounder q;
    float next = CuiWidget3d::wrapAngle(static_cast<float>(q(q(CuiWidget3d::angleDifferenceX87(target, current) * step) + current)));
    const double diff = CuiWidget3d::angleDifferenceX87(next, target);
    if (-static_cast<double>(0.001f) < diff && diff < static_cast<double>(0.001f))
    {
        next = target;
        m_isTurning = false;
        UIClock::gUIClock().StopListening(this);
    }
    m_viewer->setCameraYaw(next, true);
    if (!(m_viewer->getFlags() & CuiWidget3dObjectListViewer::F_LightLockToCamera))
        m_viewer->setLightYaw(next + halfPi);
    const float angle = -(next + halfPi);
    const double radius = q(static_cast<double>(m_arrangementRadius) + m_appearanceRadius);
    m_spotLight->setPosition_p(Vector(static_cast<float>(q(std::cos(static_cast<double>(angle)) * radius)),
                                      static_cast<float>(q(q(static_cast<double>(m_appearanceRadius) + m_appearanceRadius) + static_cast<double>(0.1f))),
                                      static_cast<float>(q(std::sin(static_cast<double>(angle)) * radius))));
    if (m_turnToFace)
        updateObjectRotations();
}
