// MouseCursor.cpp -- see MouseCursor.h.
#include "MouseCursor.h"

#include "IoEvent.h"
#include "clientGraphics/Graphics.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdlib>

namespace
{
    int s_speed = 0;
    int s_threshold1 = 0;
    int s_threshold2 = 0;
    int s_globalX = 0;
    int s_globalY = 0;

    std::function<void(int &, int &)> s_frameBufferSize;
    std::function<void(int, int)> s_systemCursorSink;

    void frameBufferSize(int &width, int &height)
    {
        if (s_frameBufferSize)
        {
            s_frameBufferSize(width, height);
            return;
        }
        width = Graphics::getFrameBufferMaxWidth();
        height = Graphics::getFrameBufferMaxHeight();
    }

    int clampTo(int value, int size)                              // 0 <= value <= size - 1
    {
        if (value < 0)
            return 0;
        return value <= size - 1 ? value : size - 1;
    }
}

void MouseCursor::setAccelerationFromSystem()                     // the SPI_GETMOUSE read
{
    int values[3] = { 0, 0, 0 };
    if (SystemParametersInfoA(SPI_GETMOUSE, 0, values, 0))        // the setter is only called when the read succeeds
        setAcceleration(values[2], values[0], values[1]);
}

void MouseCursor::setAcceleration(int speed, int threshold1, int threshold2)
{
    // and eax, 0FFh: only the low byte of the acceleration counts (it is never negative), then it clamps to 2
    const int lowByte = speed & 0xff;
    s_speed = lowByte > 2 ? 2 : lowByte;
    s_threshold1 = threshold1;
    s_threshold2 = threshold2;
}

int MouseCursor::accelerate(int value)
{
    const int magnitude = std::abs(value);
    if (s_speed > 1 && s_threshold2 < magnitude)
        return value * 4;
    if (s_speed > 0 && magnitude > s_threshold1)
        return value * 2;
    return value;
}

void MouseCursor::setFrameBufferSizeSource(const std::function<void(int &, int &)> &source)
{
    s_frameBufferSize = source;
}

void MouseCursor::setSystemCursorSink(const std::function<void(int, int)> &sink)
{
    s_systemCursorSink = sink;
}

MouseCursor::MouseCursor(int mouseNumber, Style style)
    : m_style(style), m_mouseNumber(mouseNumber), m_localX(0), m_localY(0), m_x(style == S_system ? &s_globalX : &m_localX),
      m_y(style == S_system ? &s_globalY : &m_localY)
{
    if (m_style == S_absolute)
        center();
}

MouseCursor::~MouseCursor() {}

void MouseCursor::processEvent(const IoEvent *event)
{
    int width = 0, height = 0;
    if (m_style == S_system)
    {
        if (event->type == IOET_SetSystemMouseCursorPosition)
        {
            frameBufferSize(width, height);
            *m_x = clampTo(event->arg1, width);
            *m_y = clampTo(event->arg2, height);
        }
        return;
    }
    if (event->type == IOET_Prepare)
    {
        if (m_style == S_relative)
        {
            *m_x = 0;
            *m_y = 0;
        }
        return;
    }
    if (event->type == IOET_MouseMove && event->arg1 == m_mouseNumber)
    {
        if (event->arg2 == IOMT_TranslateX)
        {
            *m_x += accelerate(static_cast<int>(event->arg3));
            if (m_style == S_absolute)
            {
                frameBufferSize(width, height);
                *m_x = clampTo(*m_x, width);
            }
        }
        if (event->arg2 == IOMT_TranslateY)
        {
            *m_y += accelerate(static_cast<int>(event->arg3));
            if (m_style == S_absolute)
            {
                frameBufferSize(width, height);
                *m_y = clampTo(*m_y, height);
            }
        }
    }
}

void MouseCursor::gotoXY(int x, int y)
{
    int width = 0, height = 0;
    if (m_style == S_system)
    {
        frameBufferSize(width, height);
        *m_x = clampTo(x, width);
        *m_y = clampTo(y, height);
        if (s_systemCursorSink)
            s_systemCursorSink(x, y);
        else
            Graphics::setSystemMouseCursorPosition(x, y);
    }
    else if (m_style == S_absolute)
    {
        frameBufferSize(width, height);
        *m_x = clampTo(x, width);
        *m_y = clampTo(y, height);
    }
}

void MouseCursor::center()
{
    int width = 0, height = 0;
    frameBufferSize(width, height);
    gotoXY(width / 2, height / 2);
}
