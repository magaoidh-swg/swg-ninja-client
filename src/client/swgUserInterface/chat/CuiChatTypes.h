// CuiChatTypes.h -- the small data types the chat library shares: the received spatial chat record and the host object handle.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATTYPES_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATTYPES_H

#include "Unicode.h"

#include <cstdint>

namespace CuiChat
{
    // An opaque handle to a game object (a ClientObject in the executable).  The host decides what it points at; the chat code only passes it back.
    typedef const void *ObjectHandle;
}

struct MessageQueueSpatialChat
{
    enum Flags
    {
        F_isPrivate = 0x01,
        F_skipSource = 0x04,
        F_shipPilot = 0x20,
        F_shipOperations = 0x40,
        F_shipGunner = 0x80,
        F_ship = F_shipPilot | F_shipOperations | F_shipGunner
    };

    MessageQueueSpatialChat() : sourceId(0), targetId(0), volume(0), chatType(0), mood(0), flags(0), language(0) {}

    Unicode::String text;          // +04
    int64_t sourceId;              // +10
    int64_t targetId;              // +18
    uint16_t volume;               // +20
    uint16_t chatType;             // +22
    uint16_t mood;                 // +24
    uint8_t flags;                 // +26
    uint8_t language;              // +27
    Unicode::String outOfBand;     // +28
    Unicode::String sourceName;    // +34
};

#endif
