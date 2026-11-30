// ClientGlobalWaterManager2 mesh core
// GlobalWaterMesh.h
//
#ifndef SWG_CLIENT_WATER_GLOBALWATERMESH_H
#define SWG_CLIENT_WATER_GLOBALWATERMESH_H

#include "Rectangle2d.h"
#include "Vector.h"
#include "Volume.h"
#include "VertexBufferDescriptor.h"

#include <cstdint>
#include <vector>

namespace GlobalWaterMesh
{
    enum Quadrant { Z_QUADRANT = 1, X_QUADRANT = 2, NZ_QUADRANT = 4, NX_QUADRANT = 8, ALL_QUADRANTS = 15 };

    // indices of the triangle strip between two vertex rows (index offsets are added)
    void tesselateStrip(std::vector<int> &indices, int count1, const Vector *verts1, int offset1, int count2, const Vector *verts2, int offset2);

    // appends the vertices / indices of the requested quadrants.  `referencePosition` only contributes x and z (quantised to 1.5 m).
    void tesselate(std::vector<Vector> &vertexArray, std::vector<int> &indexArray, float height, const Vector &referencePosition, float fieldOfView,
                   float farPlane, float resolution, unsigned quadrants);

    // fixed function vertices (position, normal, texture set 0) + 16 bit indices.  `time` is the primitive's double clock (+0x48).
    void fillFfp(const std::vector<Vector> &vertexArray, const std::vector<int> &indexArray, const VertexBufferDescriptor &descriptor, uint8_t *vertexData,
                 uint16_t *indexData, const Vector &normal, float shaderSize, double time, float heightDelta, const Rectangle2d &clipRegion);

    // vertex shader path (positions + indices only)
    void fillVs(const std::vector<Vector> &vertexArray, const std::vector<int> &indexArray, const VertexBufferDescriptor &descriptor, uint8_t *vertexData,
                uint16_t *indexData);

    struct CameraView
    {
        float          positionX, positionZ;    // translation of the camera's world transform (+0x0c, +0x2c)
        float          farPlane;                // camera +0xfc
        const Vector  *frustumVertices_w;       // camera +0x178, 8 vertices
        const Volume  *frustum_w;               // camera +0x1d8
    };

    unsigned getPotentiallyVisibleQuadrants(const CameraView &camera, float height, float heightDelta);

    // the original reads the world frustum of the current camera
    bool isPotentiallyVisible(const Volume &frustum_w, bool usesClipRegion, const Rectangle2d &clipRegion, float height, float heightDelta);

    // POS_QUANTIZE (prologue): 1.5 * floor(x * (1 / 1.5) + 0.5), rounded like the x87 sequence
    float posQuantize(float value);
}

#endif
