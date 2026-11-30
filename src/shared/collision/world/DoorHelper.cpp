// DoorHelper.cpp -- see DoorHelper.h.
#include "DoorHelper.h"

#include "World.h"

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }
}

DoorHelper::DoorHelper(const DoorInfo &info)
    : m_pos(0.0f), m_openTime(info.openTime), m_closeTime(info.closeTime), m_hitFrame(-100), m_opening(false), m_open(false), m_event(DHE_invalid)
{
}

// the door opens when something hit it within a frame of now
void DoorHelper::update()
{
    const int framesSinceHit = World::getFrameNumber() - m_hitFrame;
    m_opening = (framesSinceHit > -2 && framesSinceHit < 2);
}

// move by (1 / open time) or (1 / close time) per second, work out which event the movement crossed and clamp
void DoorHelper::alter(float time)
{
    const float startPos = m_pos;
    if (!m_opening)
        m_pos = f(d(m_pos) - (1.0 / d(m_closeTime)) * time);
    else
        m_pos = f((1.0 / d(m_openTime)) * time + d(m_pos));
    const float endPos = m_pos;

    if (startPos == 0.0f && endPos > 0.0f)
        m_event = DHE_openBegin;
    else if (startPos < 1.0f && endPos >= 1.0f)
        m_event = DHE_openEnd;
    else if (startPos == 1.0f && endPos < 1.0f)
        m_event = DHE_closeBegin;
    else if (startPos > 0.0f && endPos <= 0.0f)
        m_event = DHE_closeEnd;
    else
        m_event = DHE_invalid;

    if (m_pos > 1.0f)
    {
        m_pos = 1.0f;
        return;
    }
    if (m_pos < 0.0f)
    {
        m_open = false;
        m_pos = 0.0f;
    }
}

void DoorHelper::hit()
{
    m_open = true;
    m_hitFrame = World::getFrameNumber();
}
