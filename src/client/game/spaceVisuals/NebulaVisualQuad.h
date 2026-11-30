// NebulaVisualQuad.h -- one camera facing or world oriented quad of a nebula.
//
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_NEBULAVISUALQUAD_H
#define SWG_CLIENT_GAME_SPACEVISUALS_NEBULAVISUALQUAD_H

#include "Colors.h"
#include "Sphere.h"
#include "Transform.h"
#include "Vector.h"

#include <cstddef>
#include <cstdint>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class NebulaVisualQuad
{
public:
    static const int cms_numberOfStyles = 4;
    // the four UV quadrants of the 2x2 nebula texture: NW / SW / SE / NE corner pairs per style (table, 0x20 bytes per style)
    static const float ms_cornerUvsForStyle[cms_numberOfStyles][8];

    enum Flag
    {
        F_oriented = 0x01
    };

    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    NebulaVisualQuad(const Vector &center, float radius, const VectorArgb *colors, int style, const Vector &rotation, bool isOriented);
    ~NebulaVisualQuad();

    const Sphere &getSphere() const { return m_sphere; }
    const Vector &getRotation() const { return m_rotation; }
    bool isOriented() const { return (m_flags & F_oriented) != 0; }
    const VectorArgb *getVertexColors() const { return m_vertexColors; }
    int getStyle() const { return m_style; }
    const float *getCornerUvsForStyle() const { return ms_cornerUvsForStyle[m_style]; }

    void setSort(float sort) const { m_sort = sort; }
    float getSort() const { return m_sort; }
    bool operator<(const NebulaVisualQuad &rhs) const { return m_sort < rhs.m_sort; }

    bool getRenderThisFrame() const { return m_renderThisFrame; }
    void setRenderThisFrame(bool renderThisFrame) const { m_renderThisFrame = renderThisFrame; }
    const Transform &getRenderTransform() const { return m_renderTransform; }
    void setRenderTransform(const Transform &renderTransform) const { m_renderTransform = renderTransform; }
    float getRenderAlpha() const { return m_renderAlpha; }
    void setRenderAlpha(float renderAlpha) const { m_renderAlpha = renderAlpha; }
    bool getRenderShowFront() const { return m_renderShowFront; }
    void setRenderShowFront(bool renderShowFront) const { m_renderShowFront = renderShowFront; }

private:
    NebulaVisualQuad();
    NebulaVisualQuad(const NebulaVisualQuad &);
    NebulaVisualQuad &operator=(const NebulaVisualQuad &);

    Sphere m_sphere;                       // +0
    Vector m_rotation;                     // +0x10
    uint8_t m_flags;                       // +0x1c
    VectorArgb m_vertexColors[4];          // +0x20
    int m_style;                           // +0x60
    mutable float m_sort;                  // +0x64
    mutable bool m_renderThisFrame;        // +0x68
    mutable Transform m_renderTransform;   // +0x6c
    mutable float m_renderAlpha;           // +0x9c
    mutable bool m_renderShowFront;        // +0xa0
};

SWG_PORTABLE_LAYOUT(sizeof(Transform) == 0x30, "Transform is 12 floats");
SWG_ORIGINAL_LAYOUT(sizeof(NebulaVisualQuad) == 0xa4, "NebulaVisualQuad is 0xa4 bytes (MemoryBlockManager element size)");

#endif
