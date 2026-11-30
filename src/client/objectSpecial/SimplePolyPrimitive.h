// SimplePolyPrimitive.h -- a very simple ShaderPrimitive: one solid colour, alpha blended, DOUBLE SIDED polygon (a triangle fan whose vertex list continues backwards so that the
// back of the polygon is drawn as well), in the "3d vertex colour alpha / culling off" static shader.  It reads its transform from the Appearance that owns it.  The base class of
// DynamicColorPolyPrimitive.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_SIMPLEPOLYPRIMITIVE_H
#define SWG_CLIENT_OBJECTSPECIAL_SIMPLEPOLYPRIMITIVE_H

#include "Colors.h"
#include "Vector.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <cstdint>
#include <vector>

class Appearance;
class HardwareVertexBuffer;
class Shader;

class SimplePolyPrimitive : public ShaderPrimitive
{
public:
    typedef std::vector<Vector> VertexList;

    SimplePolyPrimitive(const Appearance &owner, const VertexList &verts, const VectorArgb &color);
    virtual ~SimplePolyPrimitive();

    virtual float alter(float time);
    virtual const StaticShader &prepareToView() const;
    virtual const Vector getPosition_w() const;
    virtual float getDepthSquaredSortKey() const;
    virtual int getVertexBufferSortKey() const;
    virtual void prepareToDraw() const;
    virtual void draw() const;

    // the number of vertices of the double sided fan of a polygon of `count` vertices (count, then count - 2 back down to 1)
    static int getFanVertexCount(int count) { return count * 2 - 2; }

    const VertexList &getVertices() const { return m_verts; }
    const Shader *getShader() const { return m_shader; }
    HardwareVertexBuffer *getVertexBuffer() const { return m_vertexBuffer; }

protected:
    virtual HardwareVertexBuffer *createVertexBuffer() const;                   // slot 19 (a StaticVertexBuffer filled with the polygon and its reverse)
    virtual void setVertexBuffer(HardwareVertexBuffer *vertexBuffer);           // slot 20 (the old buffer is deleted)
    virtual const Shader *createShader() const;                                 // slot 21 (the "3d vertex colour A C" static shader, one more user)
    virtual void setShader(const Shader *shader);                               // slot 22 (the old shader is released)

    // the format of both buffers: position | color0
    static uint32_t getVertexFormatFlags();

    const Appearance     &m_owner;          // +4
    const Shader         *m_shader;         // +8
    HardwareVertexBuffer *m_vertexBuffer;   // +0xc
    VertexList            m_verts;          // +0x10
    VectorArgb            m_color;          // +0x1c

private:
    SimplePolyPrimitive(const SimplePolyPrimitive &);
    SimplePolyPrimitive &operator=(const SimplePolyPrimitive &);
};

#endif
