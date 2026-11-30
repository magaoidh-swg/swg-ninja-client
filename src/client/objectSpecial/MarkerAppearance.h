// MarkerAppearance.h -- a camera facing quad drawn on top of the appearance of the parent object, with an animated sub-texture sheet (target markers).
//
// RTTI "MarkerAppearance::LocalShaderPrimitive" vtable (19 slots): 0 deleting dtor  2 alter  3 prepareToView  4 getPosition_w
//   5 getDepthSquaredSortKey  6 getVertexBufferSortKey  7 prepareToDraw  8 draw (triangle fan).
// LocalShaderPrimitive layout (0x68): +4 owner  +8 template  +0xc DynamicVertexBuffer  +0x2c sphere  +0x3c width  +0x40 height  +0x44 Shader *  +0x48 VectorArgb colour (white)
// +0x58 textures per second  +0x5c start index  +0x60 stop index + 1  +0x64 current texture index.  Vertex format flags 0x110d.
#ifndef SWG_CLIENT_OBJECTSPECIAL_MARKERAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_MARKERAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Sphere.h"
#include "Vector.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MarkerAppearanceTemplate;
class Shader;

class MarkerAppearance : public Appearance
{
public:
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static VertexBufferFormat getVertexBufferFormat();

        LocalShaderPrimitive(const MarkerAppearance &owner, const MarkerAppearanceTemplate &appearanceTemplate);
        virtual ~LocalShaderPrimitive();

        virtual float alter(float time);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;

        const Sphere &getSphere() const { return m_sphere; }                        // address returned by the appearance
        void setAlpha(float alpha) { m_color.a = alpha; }
        const Appearance *getTargetAppearance() const;
        float getCurrentTextureIndex() const { return m_currentTextureIndex; }
        float getTexturesPerSecond() const { return m_texturesPerSecond; }
        float getTextureStartIndex() const { return m_textureStartIndex; }
        float getTextureStopIndexPlusOne() const { return m_textureStopIndexPlusOne; }
        float getWidth() const { return m_width; }
        float getHeight() const { return m_height; }
        const VectorArgb &getColor() const { return m_color; }

        // the vertices between lock and unlock and the camera space position / zoom they need
        Vector computeCameraSpacePosition(const Sphere *&targetSphere) const;
        void writeVertices(VertexBufferWriteIterator &v, const Vector &position, float radius) const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const MarkerAppearance         &m_owner;                    // +4
        const MarkerAppearanceTemplate &m_appearanceTemplate;       // +8
        mutable DynamicVertexBuffer     m_vertexBuffer;             // +0xc
        Sphere                          m_sphere;                   // +0x2c
        float                           m_width;                    // +0x3c
        float                           m_height;                   // +0x40
        const Shader                   *m_shader;                   // +0x44
        VectorArgb                      m_color;                    // +0x48
        float                           m_texturesPerSecond;        // +0x58
        float                           m_textureStartIndex;        // +0x5c
        float                           m_textureStopIndexPlusOne;  // +0x60
        float                           m_currentTextureIndex;      // +0x64
    };

    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    explicit MarkerAppearance(const MarkerAppearanceTemplate &appearanceTemplate);
    virtual ~MarkerAppearance();

    virtual const Sphere *getSphere() const;
    virtual float alter(float time);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void render() const;

    LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    MarkerAppearance();
    MarkerAppearance(const MarkerAppearance &);
    MarkerAppearance &operator=(const MarkerAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(MarkerAppearance) == 0x5c, "MarkerAppearance is 0x5c bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(sizeof(MarkerAppearance::LocalShaderPrimitive) == 0x68, "MarkerAppearance::LocalShaderPrimitive is 0x68 bytes (operator new)");

#endif
