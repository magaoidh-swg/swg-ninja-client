// DoorInfo.h -- the description of one door: what Portal::createDoor reads out of the door style table (or fabricates for a portal without a door style) and
// hands to the DoorObject constructor.
//
#ifndef SWG_SHARED_OBJECT_DOORINFO_H
#define SWG_SHARED_OBJECT_DOORINFO_H

#include "Vector.h"

#include <string>

class IndexedTriangleList;

struct DoorInfo
{
    DoorInfo()
        : frameAppearance(nullptr), doorAppearance(nullptr), doorAppearance2(nullptr), doorFlip2(false), delta(), openTime(1.0f), closeTime(1.0f), spring(1.0f),
          smoothness(0.0f), triggerRadius(1.0f), forceField(false), openBeginEffect(nullptr), openEndEffect(nullptr), closeBeginEffect(nullptr), closeEndEffect(nullptr),
          portalGeometry(nullptr), alwaysOpen(false)
    {
    }

    const std::string *frameAppearance;     // [0]
    const std::string *doorAppearance;      // [1]
    const std::string *doorAppearance2;     // [2]
    bool doorFlip2;                         // [3]
    Vector delta;                           // [4..6]
    float openTime;                         // [7]
    float closeTime;                        // [8]
    float spring;                           // [9]
    float smoothness;                       // [10]
    float triggerRadius;                    // [0xb]
    bool forceField;                        // [0xc]
    const std::string *openBeginEffect;     // [0xd]
    const std::string *openEndEffect;       // [0xe]
    const std::string *closeBeginEffect;    // [0xf]
    const std::string *closeEndEffect;      // [0x10]
    const IndexedTriangleList *portalGeometry;   // [0x11]
    bool alwaysOpen;                        // [0x12]
};

#endif
