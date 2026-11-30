// SimpleAppearance.cpp -- see SimpleAppearance.h.
#include "SimpleAppearance.h"

#include "clientGraphics/ShaderPrimitive.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

namespace
{
    const float cms_alterNextFrame = 0.0f;
}

SimpleAppearance::SimpleAppearance() : Appearance(nullptr), m_primitive(nullptr) {}

// The attached primitive is deleted through its virtual destructor, then the Appearance destructor runs.
SimpleAppearance::~SimpleAppearance()
{
    delete m_primitive;
    m_primitive = nullptr;
}

float SimpleAppearance::alter(float time)
{
    if (m_primitive)
        return m_primitive->alter(time);                                        // vtable slot 2
    return cms_alterNextFrame;
}

void SimpleAppearance::render() const
{
    if (m_primitive)
        ShaderPrimitiveSorter::add(*m_primitive);
}

// a different primitive replaces (and deletes) the attached one
void SimpleAppearance::attachPrimitive(ShaderPrimitive *primitive)
{
    if (primitive != m_primitive)
    {
        delete m_primitive;
        m_primitive = primitive;
    }
}

ShaderPrimitive *SimpleAppearance::getPrimitive() { return m_primitive; }
const ShaderPrimitive *SimpleAppearance::getPrimitive() const { return m_primitive; }
