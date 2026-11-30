// CelestialObject.cpp -- see CelestialObject.h.
#include "CelestialObject.h"

#include "Appearance.h"
#include "EnvironmentExternals.h"
#include "EnvironmentMath.h"
#include "ExitChain.h"
#include "MathCommon.h"

#include <cmath>

namespace
{
    bool s_disableCollide = true;                               // static initial value 1
    CelestialObject::CollideFunction s_collideFunction = nullptr;
    uint16_t s_collideFlags = 0;
    CelestialObject::NotificationFunction s_notificationFunction = nullptr;
}

// the DebugFlags registration itself is a debug facility that is not reconstructed
void CelestialObject::install()
{
    ExitChain::add(&CelestialObject::remove, "CelestialObject::remove");
}

void CelestialObject::remove() {}

void CelestialObject::setCollideFunction(CollideFunction collideFunction, uint16_t flags)
{
    s_collideFunction = collideFunction;
    s_collideFlags = flags;
}

void CelestialObject::setNotificationFunction(NotificationFunction notificationFunction)
{
    s_notificationFunction = notificationFunction;
}

void CelestialObject::setDisableCollide(bool disable) { s_disableCollide = disable; }
bool CelestialObject::getDisableCollide() { return s_disableCollide; }

CelestialObject::CelestialObject(const char *shaderTemplateName, float size, const char *glowShaderTemplateName, float glowSize, bool space) :
    Object(),
    m_space(space),
    m_celestialAppearance(nullptr),
    m_alpha(space ? 1.0f : 0.0f),
    m_glowObject(nullptr),
    m_glowCelestialAppearance(nullptr),
    m_glowAlpha(0.0f)
{
    if (shaderTemplateName && *shaderTemplateName && 0.0f < size)
    {
        m_celestialAppearance = EnvironmentExternals::hooks().createCelestialAppearance(size, size, 0.0f, shaderTemplateName, VectorArgb::solidWhite);
        setAppearance(m_celestialAppearance);
    }

    if (glowShaderTemplateName && *glowShaderTemplateName && 0.0f < glowSize)
    {
        m_glowObject = new Object();
        m_glowCelestialAppearance = EnvironmentExternals::hooks().createCelestialAppearance(glowSize, glowSize, 0.0f, glowShaderTemplateName, VectorArgb::solidWhite);
        m_glowObject->setAppearance(m_glowCelestialAppearance);
        if (s_notificationFunction)
            s_notificationFunction(*m_glowObject);
        EnvironmentExternals::hooks().addObjectNotifications(*m_glowObject);
        if (!m_space)
            m_glowObject->attachToObject_p(this, true);
        else
        {
            m_glowObject->attachToObject_p(this, false);
            m_glowObject->addToWorld();                                                                                                                 // vtable +8
        }
    }
}

CelestialObject::~CelestialObject()
{
    m_celestialAppearance = nullptr;
    if (m_glowObject)
    {
        delete m_glowObject;
        m_glowObject = nullptr;
        m_glowCelestialAppearance = nullptr;
    }
}

void CelestialObject::setActive(bool active)
{
    Object::setActive(active);
    if (!m_glowObject)
        return;
    if (isActive() && !m_glowObject->isActive())
        m_glowObject->setActive(true);
    else if (!isActive() && m_glowObject->isActive())
        m_glowObject->setActive(false);
}

void CelestialObject::setAlpha(float alpha)
{
    m_alpha = alpha;
    if (m_celestialAppearance)
        m_celestialAppearance->setAlpha(true, alpha, true, alpha);
    if (m_glowCelestialAppearance)
    {
        const float glow = alpha * m_glowAlpha;
        m_glowCelestialAppearance->setAlpha(true, glow, true, glow);
    }
}

void CelestialObject::setColor(const VectorArgb &color)
{
    if (m_celestialAppearance)
        EnvironmentExternals::hooks().setCelestialAppearanceColor(m_celestialAppearance, color);
    if (m_glowCelestialAppearance)
        EnvironmentExternals::hooks().setCelestialAppearanceColor(m_glowCelestialAppearance, color);
}

void CelestialObject::update(float elapsedTime, const Object &camera, float cameraFarPlane)
{
    if (!m_glowObject || !m_glowObject->isActive())
        return;

    float desiredAlpha = 0.0f;
    const Vector k = getObjectFrameK_w();                                           // this: columns +8, +0x18, +0x28
    if (!m_space)
    {
        const Vector cameraK = camera.getObjectFrameK_w();
        const float nx = -k.x, ny = -k.y, nz = -k.z;
        const float dot = (cameraK.z * nz + cameraK.y * ny) + cameraK.x * nx;        // fmul/faddp order
        const double angle = EnvironmentMath::retailAcos(dot);                       // 24 bit control word, extended result; EnvironmentMath.h
        const float limit = SharedMath::PI_OVER_2;
        if (angle < static_cast<double>(limit))
            desiredAlpha = 1.0f - static_cast<float>(angle / static_cast<double>(limit));
    }
    else
        desiredAlpha = 1.0f;

    if (m_space || (!s_disableCollide && s_collideFunction))
    {
        const Vector start = camera.getPosition_w();
        const float far = cameraFarPlane;
        const float ex = (-k.x * far) + start.x;
        const float ey = (-k.y * far) + start.y;
        const float ez = (-k.z * far) + start.z;
        // the collide function is only called when it exists (the space variant of the original falls through to it unchecked); the start
        // cell is the camera's parent cell (Object::getParentCell on the camera, pushed as the first argument)
        if (s_collideFunction && s_collideFunction(camera.getParentCell(), start, Vector(ex, ey, ez), s_collideFlags))
            desiredAlpha = 0.0f;
    }

    if (desiredAlpha <= m_glowAlpha)
    {
        if (desiredAlpha < m_glowAlpha)
        {
            m_glowAlpha = m_glowAlpha - (elapsedTime + elapsedTime);
            if (m_glowAlpha < desiredAlpha)
                m_glowAlpha = desiredAlpha;
        }
    }
    else
    {
        m_glowAlpha = (elapsedTime + elapsedTime) + m_glowAlpha;
        if (desiredAlpha < m_glowAlpha)
            m_glowAlpha = desiredAlpha;
    }
    setAlpha(m_alpha);
}
