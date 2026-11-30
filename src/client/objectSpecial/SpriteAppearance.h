// SpriteAppearance.h -- a camera facing textured quad (glows, flares, markers): one shader, a centre / radius sphere, an optional pulsing alpha.
//
// RTTI "SpriteAppearance::LocalShaderPrimitive" vtable (19 slots): 0 deleting dtor  2 alter  3 prepareToView
//   (shader->prepareToView)  4 getPosition_w  5 getDepthSquaredSortKey  6 getVertexBufferSortKey  7 prepareToDraw  8 draw
//   (triangle fan).  Layout (0x60): +4 owner  +8 DynamicVertexBuffer  +0x28 sphere  +0x38 width  +0x3c height  +0x40 Shader *  +0x44 VectorArgb colour
//   +0x54 timer expire time  +0x58 timer time  +0x5c bool forward  +0x5d bool pulse.  Vertex format flags 0x110d (position, normal, colour0, one 2D texture set).
// The vertices are transformed into the space of the current camera with the camera's own transform, and the pulse timer is inlined.
#ifndef SWG_CLIENT_OBJECTSPECIAL_SPRITEAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_SPRITEAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Sphere.h"
#include "Vector.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Shader;
class SpriteAppearanceTemplate;

class SpriteAppearance : public Appearance
{
public:
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static VertexBufferFormat getVertexBufferFormat();

        LocalShaderPrimitive(const SpriteAppearance &owner, const Vector &center, float radius, Shader *shader, const VectorArgb &color);
        virtual ~LocalShaderPrimitive();

        virtual float alter(float time);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;

        const Sphere &getSphere() const { return m_sphere; }
        Shader *getShader() const { return m_shader; }
        const VectorArgb &getColor() const { return m_color; }
        VectorArgb &getColor() { return m_color; }
        void setColor(const VectorArgb &color) { m_color = color; }
        void setAlpha(float alpha) { m_color.a = alpha; }
        void setRadius(float radius) { m_width = radius; m_height = radius; }
        void setPulse(bool pulse) { m_pulse = pulse; }
        float getWidth() const { return m_width; }
        float getHeight() const { return m_height; }
        float getTimerExpireTime() const { return m_expireTime; }
        float getTimerTime() const { return m_time; }
        bool getForward() const { return m_forward; }
        bool getPulse() const { return m_pulse; }

        // the vertices prepareToDraw() writes between lock and unlock, in the space of the current camera (position of the sprite centre in camera space `cameraPosition`)
        void writeVertices(VertexBufferWriteIterator &v, const Vector &cameraPosition) const;
        // the sprite centre in camera space (scaled by the appearance scale, transformed by the owner, then into the frame of the current camera)
        Vector computeCameraSpacePosition() const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const SpriteAppearance &m_owner;            // +4
        mutable DynamicVertexBuffer m_vertexBuffer; // +8
        Sphere                  m_sphere;           // +0x28
        float                   m_width;            // +0x38
        float                   m_height;           // +0x3c
        Shader                 *m_shader;           // +0x40
        VectorArgb              m_color;            // +0x44
        float                   m_expireTime;       // +0x54
        float                   m_time;             // +0x58
        bool                    m_forward;          // +0x5c
        bool                    m_pulse;            // +0x5d
    };

    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    SpriteAppearance(const SpriteAppearanceTemplate *spriteAppearanceTemplate, const Vector &center, float radius, Shader *shader, const VectorArgb &color);
    virtual ~SpriteAppearance();

    virtual const Sphere *getSphere() const;
    virtual AxialBox getTangibleExtent() const;
    virtual float alter(float time);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void render() const;

    Shader *getShader() const;
    void setPulse(bool pulse);
    void setColor(const VectorArgb &color);
    void setRadius(float radius);

    LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    SpriteAppearance();
    SpriteAppearance(const SpriteAppearance &);
    SpriteAppearance &operator=(const SpriteAppearance &);

    DPVS::Object         *m_dpvsObject;             // +0x54
    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(SpriteAppearance) == 0x5c, "SpriteAppearance is 0x5c bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(sizeof(SpriteAppearance::LocalShaderPrimitive) == 0x60, "SpriteAppearance::LocalShaderPrimitive is 0x60 bytes (operator new)");

#endif
