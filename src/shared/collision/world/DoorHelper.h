// DoorHelper.h -- DoorInfo (the description of a door) and DoorHelper (the open / close timer of one leaf of a door).
//
#ifndef SWG_SHARED_COLLISION_WORLD_DOORHELPER_H
#define SWG_SHARED_COLLISION_WORLD_DOORHELPER_H

#include "DoorInfo.h"
#include "Vector.h"

#include <string>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// DoorInfo (the description of a door, built by Portal::createDoor) is in DoorInfo.h of sharedObject

class DoorHelper
{
public:
    enum Event
    {
        DHE_openBegin = 0,
        DHE_openEnd = 1,
        DHE_closeBegin = 2,
        DHE_closeEnd = 3,
        DHE_invalid = -1
    };

    explicit DoorHelper(const DoorInfo &info);
    void update();                               // the frame based opening decision
    void alter(float time);
    void hit();
    float getPos() const { return m_pos; }
    bool isOpen() const { return m_open; }
    bool isClosed() const { return !m_open; }
    bool isOpening() const { return m_open && m_opening && m_pos < 1.0f; }
    bool isClosing() const { return m_open && !m_opening && m_pos > 0.0f; }
    Event getEvent() const { return static_cast<Event>(m_event); }

private:
    float m_pos;        // +0
    float m_openTime;   // +4
    float m_closeTime;  // +8
    int m_hitFrame;     // +0xc
    bool m_opening;     // +0x10
    bool m_open;        // +0x11
    int m_event;        // +0x14
};

SWG_ORIGINAL_LAYOUT(sizeof(DoorHelper) == 0x18, "DoorHelper is 0x18 bytes");

#endif
