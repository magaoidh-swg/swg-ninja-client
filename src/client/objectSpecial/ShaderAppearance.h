// ShaderAppearance.h -- an appearance that draws one flat quad (width x height, in the xy plane of the owner, facing -z) with an arbitrary shader: tangent space vertices
// (normal -z, colour in both colour slots) and a DOT3 texture coordinate set when the shader has one.
//
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_SHADERAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_SHADERAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Vector.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Shader;

class ShaderAppearance : public Appearance
{
public:
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        explicit LocalShaderPrimitive(const ShaderAppearance &owner);
        virtual ~LocalShaderPrimitive();

        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const ShaderAppearance &m_owner;   // +4
    };

    // takes over the reference to the shader (released by the destructor)
    ShaderAppearance(float width, float height, Shader *shader, const VectorArgb &color, float textureScale);
    virtual ~ShaderAppearance();

    virtual const Sphere *getSphere() const;
    virtual float alter(float time);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void render() const;

    void setColor(const VectorArgb &color);
    const VectorArgb &getColor() const { return m_color; }
    float getWidth() const { return m_width; }
    float getHeight() const { return m_height; }
    float getTextureScale() const { return m_textureScale; }
    Shader *getShader() const { return m_shader; }
    LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    ShaderAppearance();
    ShaderAppearance(const ShaderAppearance &);
    ShaderAppearance &operator=(const ShaderAppearance &);

    int                   m_unused54;                // +0x54
    Shader               *m_shader;                  // +0x58
    VectorArgb            m_color;                   // +0x5c
    float                 m_width;                   // +0x6c
    float                 m_height;                  // +0x70
    float                 m_textureScale;            // +0x74
    LocalShaderPrimitive *m_localShaderPrimitive;    // +0x78
    DPVS::Object         *m_dpvsObject;              // +0x7c
};

SWG_ORIGINAL_LAYOUT(sizeof(ShaderAppearance) == 0x80, "ShaderAppearance is 0x80 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderAppearance::LocalShaderPrimitive) == 8, "ShaderAppearance::LocalShaderPrimitive is 8 bytes (operator new 8)");

#endif
