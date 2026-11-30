// CockpitCameraDampener.cpp -- see CockpitCameraDampener.h.
#include "CockpitCameraDampener.h"

#include "SpaceControlExternals.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }
    float F(double v) { return static_cast<float>(v); }

    double clamp01d(double v)
    {
        if (0.0 <= v)
            return 1.0 < v ? 1.0 : v;
        return 0.0;
    }
}

CockpitCameraDampener::CockpitCameraDampener()
    : m_currentTransform(),
      m_timeWindow(SpaceControlExternals::preferences().spaceCameraElasticity),
      m_dampen(false),
      m_lastUpdatePosition(Vector::zero),
      m_currentSpeed(0.0f)
{
}

Vector CockpitCameraDampener::lerp(const Vector &a, const Vector &b, float t)
{
    return Vector(F(r(r(r(static_cast<double>(b.x) - a.x) * t) + a.x)), F(r(r(r(static_cast<double>(b.y) - a.y) * t) + a.y)), F(r(r(r(static_cast<double>(b.z) - a.z) * t) + a.z)));
}

Transform CockpitCameraDampener::update(const Transform &transform, float elapsedTime)
{
    return updateWithElasticity(transform, elapsedTime, SpaceControlExternals::preferences().spaceCameraElasticity);
}

Transform CockpitCameraDampener::updateWithElasticity(const Transform &transform, float elapsedTime, float elasticity)
{
    const float (*const m)[4] = transform.getMatrix();
    const Vector newPosition(m[0][3], m[1][3], m[2][3]);
    const Vector difference0(F(r(static_cast<double>(newPosition.x) - m_lastUpdatePosition.x)), F(r(static_cast<double>(newPosition.y) - m_lastUpdatePosition.y)),
                             F(r(static_cast<double>(newPosition.z) - m_lastUpdatePosition.z)));
    // the speed: ((y*y + z*z) + x*x) under the root, over the elapsed time
    const double ySquared = r(static_cast<double>(difference0.y) * difference0.y);
    const double zSquared = r(static_cast<double>(difference0.z) * difference0.z);
    const double xSquared = r(static_cast<double>(difference0.x) * difference0.x);
    // the square root is rounded to the control word's precision before the division
    const float newSpeed = F(r(r(std::sqrt(r(r(ySquared + zSquared) + xSquared))) / elapsedTime));

    // the preference slider eases in: the window approaches the desired one at one second per second
    const float desiredTimeWindow = elasticity;
    const float desiredMaxDistance = F(r(50.0 * static_cast<double>(desiredTimeWindow)));
    if (desiredTimeWindow < m_timeWindow)
    {
        double v = r(static_cast<double>(m_timeWindow) - elapsedTime);
        if (v < desiredTimeWindow)
            v = desiredTimeWindow;
        else if (v > m_timeWindow)
            v = m_timeWindow;
        m_timeWindow = F(v);
    }
    else if (desiredTimeWindow > m_timeWindow)
    {
        double v = r(static_cast<double>(elapsedTime) + m_timeWindow);
        if (v < m_timeWindow)
            v = m_timeWindow;
        else if (v > desiredTimeWindow)
            v = desiredTimeWindow;
        m_timeWindow = F(v);
    }

    if (!m_dampen || !(0.01f <= m_timeWindow))   // 0.01: a window below it switches the dampening off
    {
        m_currentTransform = transform;
        m_currentSpeed = newSpeed;
    }
    else
    {
        // the translation time stays in the x87 register: it is never stored, only the rotation time is
        const double timeTranslation = clamp01d(r(static_cast<double>(elapsedTime) / m_timeWindow));
        const float timeRotation = F(clamp01d(r(timeTranslation + timeTranslation)));
        m_currentSpeed = F(r(r(r(static_cast<double>(newSpeed) - m_currentSpeed) * timeTranslation) + m_currentSpeed));

        float (*const cm)[4] = m_currentTransform.getMatrix();
        const Vector previousPosition(cm[0][3], cm[1][3], cm[2][3]);
        Vector offsetDirection(F(r(static_cast<double>(previousPosition.x) - newPosition.x)), F(r(static_cast<double>(previousPosition.y) - newPosition.y)),
                               F(r(static_cast<double>(previousPosition.z) - newPosition.z)));
        Vector position;
        if (offsetDirection.normalize())
        {
            const Vector scaled(F(r(static_cast<double>(offsetDirection.x) * m_currentSpeed)), F(r(static_cast<double>(offsetDirection.y) * m_currentSpeed)),
                                F(r(static_cast<double>(offsetDirection.z) * m_currentSpeed)));
            const Vector damped(F(r(static_cast<double>(scaled.x) * 0.2f)), F(r(static_cast<double>(scaled.y) * 0.2f)), F(r(static_cast<double>(scaled.z) * 0.2f)));
            position = Vector(F(r(static_cast<double>(damped.x) + newPosition.x)), F(r(static_cast<double>(damped.y) + newPosition.y)), F(r(static_cast<double>(damped.z) + newPosition.z)));
        }
        else
            position = newPosition;
        cm[0][3] = position.x;
        cm[1][3] = position.y;
        cm[2][3] = position.z;

        // the trailing distance is limited to the elasticity times 50 m
        Vector difference(F(r(static_cast<double>(newPosition.x) - position.x)), F(r(static_cast<double>(newPosition.y) - position.y)), F(r(static_cast<double>(newPosition.z) - position.z)));
        const double dz = r(static_cast<double>(difference.z) * difference.z);
        const double dy = r(static_cast<double>(difference.y) * difference.y);
        const double dx = r(static_cast<double>(difference.x) * difference.x);
        const float overrun = F(r(r(r(dz + dy) + dx) - r(static_cast<double>(desiredMaxDistance) * desiredMaxDistance)));
        if (overrun > 0.0f)
        {
            difference.normalize();
            const double root = r(std::sqrt(static_cast<double>(overrun)));
            const Vector scaled(F(r(static_cast<double>(difference.x) * root)), F(r(static_cast<double>(difference.y) * root)), F(r(static_cast<double>(difference.z) * root)));
            const Vector halved(F(r(static_cast<double>(scaled.x) * 0.5f)), F(r(static_cast<double>(scaled.y) * 0.5f)), F(r(static_cast<double>(scaled.z) * 0.5f)));
            cm[0][3] = F(r(static_cast<double>(halved.x) + cm[0][3]));
            cm[1][3] = F(r(static_cast<double>(halved.y) + cm[1][3]));
            cm[2][3] = F(r(static_cast<double>(halved.z) + cm[2][3]));
        }

        // the orientation eases in twice as fast
        const Vector newJ(m[0][1], m[1][1], m[2][1]);
        const Vector previousJ(cm[0][1], cm[1][1], cm[2][1]);
        const Vector newK(m[0][2], m[1][2], m[2][2]);
        const Vector previousK(cm[0][2], cm[1][2], cm[2][2]);
        Vector finalJ = lerp(previousJ, newJ, timeRotation);
        Vector finalK = lerp(previousK, newK, timeRotation);
        if (finalJ.normalize() && finalK.normalize())
        {
            m_currentTransform.setLocalFrameKJ_p(finalK, finalJ);
            m_currentTransform.reorthonormalize();
        }
    }

    m_lastUpdatePosition = newPosition;
    return m_currentTransform;
}
