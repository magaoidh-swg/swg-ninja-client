// SimpleAppearance.h -- the very simple appearance of clientGraphics: it only draws the one ShaderPrimitive that is attached to it.  The base class of PortalBarrierAppearance and
// ForceFieldAppearance.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_SIMPLEAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_SIMPLEAPPEARANCE_H

#include "Appearance.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ShaderPrimitive;

class SimpleAppearance : public Appearance
{
public:
    SimpleAppearance();
    virtual ~SimpleAppearance();

    virtual float alter(float time);
    virtual void render() const;

    // slots 45 .. 47.  The two getPrimitive overloads are emitted const first by the compiler (the same order as ShaderPrimitive's overload pairs)
    virtual void attachPrimitive(ShaderPrimitive *primitive);
    virtual ShaderPrimitive *getPrimitive();
    virtual const ShaderPrimitive *getPrimitive() const;

protected:
    virtual DPVS::Object *getDpvsObject() const = 0;                            // slot 44 (pure)

private:
    SimpleAppearance(const SimpleAppearance &);
    SimpleAppearance &operator=(const SimpleAppearance &);

    ShaderPrimitive *m_primitive;                                               // +0x54
};

SWG_ORIGINAL_LAYOUT(sizeof(SimpleAppearance) == 0x58, "SimpleAppearance is 0x58 bytes");

#endif
