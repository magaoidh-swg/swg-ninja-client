// MouseCursor.h -- the position of the mouse the CuiIoWin tracks: a system cursor (follows the IOET_SetSystemMouseCursorPosition events of the window, one position
// shared by every system cursor) or a cursor that integrates relative IOET_MouseMove events.
#ifndef SWG_CLIENT_USERINTERFACE_MOUSECURSOR_H
#define SWG_CLIENT_USERINTERFACE_MOUSECURSOR_H

#include <functional>

struct IoEvent;

class MouseCursor
{
public:
    enum Style { S_system, S_absolute, S_relative };

    // the SPI_GETMOUSE read inside (threshold 1, threshold 2, acceleration); the setter is called only when the read succeeds
    static void setAccelerationFromSystem();
    // the low byte of the acceleration clamped to 2 ->, the thresholds
    static void setAcceleration(int speed, int threshold1, int threshold2);
    // acceleration 1 doubles a movement above threshold 1, acceleration 2 quadruples one above threshold 2
    static int accelerate(int value);
    // the frame buffer size the positions are clamped to; the default is Graphics::getFrameBufferMaxWidth / Height
    static void setFrameBufferSizeSource(const std::function<void(int &width, int &height)> &source);
    // moves the system cursor (Graphics::setSystemMouseCursorPosition); tests replace it
    static void setSystemCursorSink(const std::function<void(int x, int y)> &sink);

    explicit MouseCursor(int mouseNumber, Style style = S_system);
    ~MouseCursor();

    void processEvent(const IoEvent *event);
    void gotoXY(int x, int y);
    void center();
    int getX() const { return *m_x; }
    int getY() const { return *m_y; }

private:
    MouseCursor(const MouseCursor &);
    MouseCursor &operator=(const MouseCursor &);

    Style m_style;
    int m_mouseNumber;
    int m_localX;
    int m_localY;
    int *m_x;
    int *m_y;
};

#endif
