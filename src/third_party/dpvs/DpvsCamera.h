// dpvs.dll: ImpCamera and the construction of its visibility query state
// DpvsCamera.h
#ifndef SWG_THIRD_PARTY_DPVS_DPVSCAMERA_H
#define SWG_THIRD_PARTY_DPVS_DPVSCAMERA_H

#include "DpvsObjects.h"

namespace dpvs
{
    struct ImpCamera
    {
        const CameraVtable *vtable;        // +0x000
        u32 frustum[7];                    // +0x004: the application's frustum
        float viewport[4];                 // +0x020: copy of +0x054
        ImpCamera *previous;               // +0x030: the list of every camera
        ImpCamera *next;                   // +0x034
        float adjusted[7];                 // +0x038: the frustum with the pixel centre applied (left, right, top, bottom, near, far, type)
        float viewportPixels[4];           // +0x054: 0, width, 0, height
        float planes[8][4];                // +0x064: the clip planes (the 8th, +0x0d4: the plane of the portal a query camera looks through)
        u32 f0e4[0x20];                    // +0x0e4 .. +0x163
        float pixelCenter[2];              // +0x164
        u32 planeCount;                    // +0x16c: 7, or 8 with the portal plane (0 from the constructor)
        Matrix3x4 cameraToCell;            // +0x170
        Matrix3x4 cellToCamera;            // +0x1a0
        Matrix4x4f combined;               // +0x1d0: projection * cellToCamera
        Matrix4x4f inverseCombined;        // +0x210
        Matrix4x4f projection;             // +0x250
        Matrix4x4f jittered;               // +0x290: the projection moved by the pixel centre
        i32 id;                            // +0x2d0
        u32 objectStamp;                   // +0x2d4: the stamp of the objects taken for this camera's query
        PublicObject *cell;                // +0x2d8 (public)
        ImpCamera *self;                   // +0x2dc
        PublicObject *handle;              // +0x2e0 (the public camera)
        CameraQuery *query;                // +0x2e4
        u8 flags;                          // +0x2e8: 2 owns the query, 4 parameters set, 0x10 orthographic
        u8 pad2e9[3];
    };
    SWG_ORIGINAL_LAYOUT(sizeof(ImpCamera) == 0x2ec, "ImpCamera 0x2ec");
    DPVS_ORIGINAL_SIZE(ImpCamera, 0x2ec);
    SWG_ORIGINAL_LAYOUT(offsetof(ImpCamera, pixelCenter) == 0x164 && offsetof(ImpCamera, combined) == 0x1d0 && offsetof(ImpCamera, query) == 0x2e4, "ImpCamera fields");

    // the camera's visibility query state: DpvsQuery.h

    // the coverage buffer and the occluder state the query creates for its parameters (DpvsCoverage.cpp)
    void *createCoverageBuffer(i32 width, i32 height, float aspectX, float aspectY);   // allocate(0x67c)
    void destroyCoverageBuffer(void *buffer);                                          // release
    void *createOccluderState(void *coverage);                                         // allocate(0x10bc)
    void destroyOccluderState(void *state);                                            // release
    void setCoverageThreshold(void *coverage, u32 value);                              // coverage +0x65c
}

#endif
