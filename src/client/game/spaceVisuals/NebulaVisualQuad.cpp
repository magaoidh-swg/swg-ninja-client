// NebulaVisualQuad.cpp -- see NebulaVisualQuad.h.
#include "NebulaVisualQuad.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;
}

// the table (4 styles x 8 floats), the values of the original's executable image
const float NebulaVisualQuad::ms_cornerUvsForStyle[NebulaVisualQuad::cms_numberOfStyles][8] =
{
    {/*NW*/ 0.0f, 0.0f, /*SW*/ 0.0f, 0.5f, /*SE*/ 0.5f, 0.5f, /*NE*/ 0.5f, 0.0f},
    {/*NW*/ 0.5f, 0.0f, /*SW*/ 0.5f, 0.5f, /*SE*/ 1.0f, 0.5f, /*NE*/ 1.0f, 0.0f},
    {/*NW*/ 0.5f, 0.5f, /*SW*/ 0.5f, 1.0f, /*SE*/ 1.0f, 1.0f, /*NE*/ 1.0f, 0.5f},
    {/*NW*/ 0.0f, 0.5f, /*SW*/ 0.0f, 1.0f, /*SE*/ 0.5f, 1.0f, /*NE*/ 0.5f, 0.5f},
};

void NebulaVisualQuad::install()
{
    s_memoryBlockManager = new MemoryBlockManager("NebulaVisualQuad memoryBlockManager", true, sizeof(NebulaVisualQuad), 0, 0, 0);
    ExitChain::add(&NebulaVisualQuad::remove, "NebulaVisualQuad::remove");
}

void NebulaVisualQuad::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

void *NebulaVisualQuad::operator new(size_t)
{
    return s_memoryBlockManager->allocate(false);
}

void *NebulaVisualQuad::operator new(size_t, void *place)
{
    return place;
}

void NebulaVisualQuad::operator delete(void *pointer)
{
    if (pointer)
        s_memoryBlockManager->free(pointer);
}

void NebulaVisualQuad::operator delete(void *, void *)
{
}

// the Sphere constructor was inlined (WarningStrictFatal on a negative radius); the transform is the identity, every render value is cleared
NebulaVisualQuad::NebulaVisualQuad(const Vector &center, float radius, const VectorArgb *colors, int style, const Vector &rotation, bool isOriented) :
    m_sphere(center, radius),
    m_rotation(rotation),
    m_flags(isOriented ? static_cast<uint8_t>(F_oriented) : static_cast<uint8_t>(0)),
    m_style(style),
    m_sort(0.0f),
    m_renderThisFrame(false),
    m_renderTransform(Transform::identity),
    m_renderAlpha(0.0f),
    m_renderShowFront(false)
{
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    m_vertexColors[0] = colors[0];
    m_vertexColors[1] = colors[1];
    m_vertexColors[2] = colors[2];
    m_vertexColors[3] = colors[3];
}

NebulaVisualQuad::~NebulaVisualQuad()
{
}
