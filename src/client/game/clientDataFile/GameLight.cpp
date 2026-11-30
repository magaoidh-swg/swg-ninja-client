// see GameLight.h
// GameLight.cpp -- GameLight.  Floating point follows the x87 operation order of the original;
// every intermediate that stays on the x87 stack is modelled in double (the PC_53 convention).
#include "GameLight.h"

#include "ClientDataFileMath.h"
#include "Iff.h"
#include "Random.h"
#include "Tag.h"
#include "Vector.h"

#include <cmath>
#include <cstddef>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    bool s_night = false;
    const float kRandomScale = 4.656613e-10f;

    // every random float of GameLight::alter: fild random(); then either "* 4.656613e-10" (the colour fraction) or
    // "(high - low) * r * 4.656613e-10 + low" (the timer expiry and the range)
    double randomFraction()
    {
        return static_cast<double>(Random::random()) * static_cast<double>(kRandomScale);
    }
    float randomBetween(float low, float high)
    {
        const double r = static_cast<double>(Random::random());
        return static_cast<float>(((r * (static_cast<double>(high) - static_cast<double>(low))) * static_cast<double>(kRandomScale)) + static_cast<double>(low));
    }
}

void GameLight::verifyLayout()
{
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_minColor) == OffsetMinColor, "minColor");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_maxColor) == OffsetMaxColor, "maxColor");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_minRange) == OffsetMinRange, "minRange");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_maxRange) == OffsetMaxRange, "maxRange");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_minTime) == OffsetMinTime, "minTime");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_maxTime) == OffsetMaxTime, "maxTime");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_timerExpireTime) == OffsetTimerExpireTime, "timer expire");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_timerTime) == OffsetTimerTime, "timer time");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_flicker) == OffsetFlicker, "flicker");
    SWG_ORIGINAL_LAYOUT(offsetof(GameLight, m_dayNightAware) == OffsetDayNightAware, "dayNightAware");
}

void GameLight::setNight(bool night)
{
    s_night = night;
}

bool GameLight::getNight()
{
    return s_night;
}

GameLight::GameLight()
: Light(T_point, VectorArgb::solidBlack),
  m_minColor(1.0f, 0.0f, 0.0f, 0.0f),
  m_maxColor(1.0f, 0.0f, 0.0f, 0.0f),
  m_minRange(0.0f),
  m_maxRange(0.0f),
  m_minTime(0.0f),
  m_maxTime(0.0f),
  m_timerExpireTime(0.0f),
  m_timerTime(0.0f),
  m_flicker(false),
  m_dayNightAware(false)
{
    for (int i = 0; i < 6; ++i)
        m_reserved162[i] = 0;
}

GameLight::~GameLight()
{
}

float GameLight::alter(float elapsedTime)
{
    if (m_dayNightAware)
    {
        if (s_night)
        {
            if (!isActive())
                setActive(true);
        }
        else if (isActive())
            setActive(false);
    }

    if (m_flicker && m_maxTime != 0.0f)
    {
        // Timer::updateZero adds the elapsed time to the timer and compares the sum with the expire time.
        // The sum is stored to the float member, but the compare uses the UNROUNDED sum still on the x87 stack, and an unordered compare (NaN) sets C0
        // and does not expire: expired exactly when sum >= expireTime.
        const double timerSum = static_cast<double>(elapsedTime) + static_cast<double>(m_timerTime);
        m_timerTime = static_cast<float>(timerSum);
        if (timerSum >= static_cast<double>(m_timerExpireTime))
        {
            m_timerTime = 0.0f;

            // new diffuse colour: (max - min) * fraction + min per channel, a first, then r, g, b; the difference is not rounded to float
            const double fraction = randomFraction();
            const float a = static_cast<float>((static_cast<double>(m_maxColor.a) - static_cast<double>(m_minColor.a)) * fraction + static_cast<double>(m_minColor.a));
            const float r = static_cast<float>((static_cast<double>(m_maxColor.r) - static_cast<double>(m_minColor.r)) * fraction + static_cast<double>(m_minColor.r));
            const float g = static_cast<float>((static_cast<double>(m_maxColor.g) - static_cast<double>(m_minColor.g)) * fraction + static_cast<double>(m_minColor.g));
            const float b = static_cast<float>((static_cast<double>(m_maxColor.b) - static_cast<double>(m_minColor.b)) * fraction + static_cast<double>(m_minColor.b));
            Light::setDiffuseColor(VectorArgb(a, r, g, b));

            // next expiry, then the new range
            m_timerTime = 0.0f;
            m_timerExpireTime = randomBetween(m_minTime, m_maxTime);
            Light::setRange(randomBetween(m_minRange, m_maxRange));
        }
    }

    Object::alter(elapsedTime);
    return 0.0f;                                // AlterResult::cms_alterNextFrame
}

Light *GameLight::createLight(Iff &iff)
{
    Light *light = nullptr;

    switch (iff.getCurrentName())
    {
    case TAG(A,M,B,N):
    {
        iff.enterChunk(TAG(A,M,B,N));
        const float r = iff.read_float();
        const float g = iff.read_float();
        const float b = iff.read_float();
        const VectorArgb argb(1.0f, r, g, b);
        light = new Light(Light::T_ambient, argb);
        light->setDebugName("ambient");
        iff.exitChunk();
        break;
    }

    case TAG(P,A,R,A):
    {
        iff.enterChunk(TAG(P,A,R,A));
        const float r = iff.read_float();
        const float g = iff.read_float();
        const float b = iff.read_float();
        const VectorArgb argb(1.0f, r, g, b);
        const float yaw = ClientDataFileMath::degreesToRadians(iff.read_float());
        const float pitch = ClientDataFileMath::degreesToRadians(iff.read_float());
        light = new Light(Light::T_parallel, argb);
        light->setDebugName("parallel");
        light->yaw_o(yaw);                                  // rotationChanged, only when != 0
        light->pitch_o(pitch);
        iff.exitChunk();
        break;
    }

    case TAG(P,O,I,N):
    {
        iff.enterChunk(TAG(P,O,I,N));
        const float r = iff.read_float();
        const float g = iff.read_float();
        const float b = iff.read_float();
        const VectorArgb argb(1.0f, r, g, b);
        const float x = iff.read_float();
        const float y = iff.read_float();
        const float z = iff.read_float();
        const float pointRange = iff.read_float();
        GameLight *const gameLight = new GameLight();
        gameLight->setDebugName("point");
        gameLight->move_o(Vector(x, y, z));
        gameLight->setDiffuseColor(argb);
        gameLight->setRange(pointRange);
        light = gameLight;
        iff.exitChunk();
        break;
    }

    case TAG(F,L,I,C):
    {
        iff.enterChunk(TAG(F,L,I,C));
        const float minr = iff.read_float();
        const float ming = iff.read_float();
        const float minb = iff.read_float();
        const VectorArgb flickerMinArgb(1.0f, minr, ming, minb);
        const float maxr = iff.read_float();
        const float maxg = iff.read_float();
        const float maxb = iff.read_float();
        const VectorArgb flickerMaxArgb(1.0f, maxr, maxg, maxb);
        const float x = iff.read_float();
        const float y = iff.read_float();
        const float z = iff.read_float();
        const float flickerMinRange = iff.read_float();
        const float flickerMaxRange = iff.read_float();
        const float flickerMinTime = iff.read_float();
        const float flickerMaxTime = iff.read_float();
        iff.exitChunk();

        GameLight *const gameLight = new GameLight();
        gameLight->setDebugName("point flicker");
        gameLight->move_o(Vector(x, y, z));
        gameLight->setFlicker(true);
        gameLight->setFlickerRange(flickerMinRange, flickerMaxRange);
        gameLight->setColor(flickerMinArgb, flickerMaxArgb);
        gameLight->setTime(flickerMinTime, flickerMaxTime);
        light = gameLight;
        break;
    }

    default:
        // the release build formats the tag into a local buffer for a DEBUG_FATAL that is compiled out and returns NULL without consuming the chunk
        break;
    }

    return light;
}
