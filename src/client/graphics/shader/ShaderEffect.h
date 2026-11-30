// ShaderEffect.h -- ShaderEffect (FORM EFCT): picks the first supported ShaderImplementation among its alternatives.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SHADEREFFECT_H
#define SWG_CLIENT_GRAPHICS_SHADER_SHADEREFFECT_H

#include "CrcStrings.h"

#include <cstddef>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../ClientGraphics/EngineObjectLayout.h"      // the fields the graphics plugin reads, per architecture

class Iff;
class ShaderImplementation;

class ShaderEffect
{
public:
    ShaderEffect(const CrcString &fileName, Iff &iff);
    ~ShaderEffect();

    const CrcString &getCrcString() const { return m_name; }
    const char *getName() const { return m_name.getString(); }
    void fetch() const;
    void release() const;
    bool containsPrecalculatedVertexLighting() const { return m_containsPrecalculatedVertexLighting; }
    int  getShaderImplementationSortKey() const { return static_cast<int>(reinterpret_cast<intptr_t>(m_implementation)); }   // path
    const ShaderImplementation *getActiveShaderImplementation() const { return m_implementation; }

    mutable int                  m_users;                   // +0x00
    PersistentCrcString          m_name;                    // +0x04
    const ShaderImplementation  *m_implementation;          // +0x14
    bool                         m_containsPrecalculatedVertexLighting;   // +0x18

private:
    void load(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void loadImplementations(Iff &iff, int numberOfImplementations);
    ShaderEffect(const ShaderEffect &);
    ShaderEffect &operator=(const ShaderEffect &);
};

SWG_ORIGINAL_LAYOUT(sizeof(ShaderEffect) == 0x1c, "ShaderEffect is 0x1c bytes (allocates 0x1c)");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderEffect, m_implementation) == 0x14 && offsetof(ShaderEffect, m_containsPrecalculatedVertexLighting) == 0x18, "ShaderEffect layout");
// the field the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
SWG_PORTABLE_LAYOUT(offsetof(ShaderEffect, m_implementation) == EngineObjectLayout::ShaderEffect::implementation, "ShaderEffect: the implementation the plugin reads");

#endif
