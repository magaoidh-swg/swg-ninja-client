// DynamicColorPolyPrimitive.h -- SimplePolyPrimitive whose colour can change every frame: its vertex buffer is a DynamicVertexBuffer that is rewritten (positions and the current
// colour) before every draw.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_DYNAMICCOLORPOLYPRIMITIVE_H
#define SWG_CLIENT_OBJECTSPECIAL_DYNAMICCOLORPOLYPRIMITIVE_H

#include "SimplePolyPrimitive.h"

class DynamicColorPolyPrimitive : public SimplePolyPrimitive
{
public:
    DynamicColorPolyPrimitive(const Appearance &owner, const VertexList &verts, const VectorArgb &color);
    virtual ~DynamicColorPolyPrimitive();

    virtual void prepareToDraw() const;

    virtual void setColor(VectorArgb color);                                    // slot 23 (the colour is passed by value: 16 bytes on the stack, ret 0x10)
    virtual VectorArgb getColor() const;

protected:
    virtual HardwareVertexBuffer *createVertexBuffer() const;

private:
    DynamicColorPolyPrimitive(const DynamicColorPolyPrimitive &);
    DynamicColorPolyPrimitive &operator=(const DynamicColorPolyPrimitive &);
};

#endif
