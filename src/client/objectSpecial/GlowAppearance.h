// GlowAppearance.h -- the camera facing glow (lens flare) of a light source: one billboard quad drawn with one of two shaders (the one chosen by whether the camera looks at
// the front or the back of the glow), sized by the angle, and faded in and out by a line of sight test against the world.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_GLOWAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_GLOWAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Sphere.h"
#include "Vector.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Shader;
class ShaderTemplate;

class GlowAppearance : public Appearance
{
public:
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        LocalShaderPrimitive(const GlowAppearance &owner, float sizeEdge, float sizeBehind, float sizeFront, Shader *shaderBehind, Shader *shaderFront, const VectorArgb &color);
        virtual ~LocalShaderPrimitive();

        virtual float alter(float time);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;

        const Sphere &getSphere() const { return m_sphere; }
        float getSize() const { return m_size; }
        const Shader *getShaderInUse() const { return m_shaderInUse; }

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const GlowAppearance &m_owner;                  // +4
        Shader               *m_shaderBehind;           // +8  (used while the camera is behind the glow: the transformed camera z <= 0)
        Shader               *m_shaderFront;            // +0xc (used while the camera is in front of it)
        mutable Shader       *m_shaderInUse;            // +0x10
        mutable DynamicVertexBuffer m_vertexBuffer;     // +0x14
        mutable float         m_size;                   // +0x34
        float                 m_sizeEdge;               // +0x38 (the camera at the edge of the glow: z = 0)
        float                 m_sizeBehind;             // +0x3c (straight behind it: z = -1)
        float                 m_sizeFront;              // +0x40 (straight in front of it: z = +1)
        Sphere                m_sphere;                 // +0x44
        PackedArgb            m_color;                  // +0x54
    };

    // the two templates are the glow seen from behind / from the front; the shaders are fetched and released again once the primitive holds its own references
    GlowAppearance(const ShaderTemplate *shaderTemplateBehind, const ShaderTemplate *shaderTemplateFront, const VectorArgb &color, float sizeEdge, float sizeBehind, float sizeFront);
    virtual ~GlowAppearance();

    virtual const Sphere *getSphere() const;
    virtual float alter(float time);
    virtual void render() const;

    float getFade() const { return m_fade; }
    void resetFade() { m_fade = 0.0f; }
    bool isBlocked() const { return m_blocked; }
    float getVisibilityTestInterval() const { return m_visibilityTestInterval; }
    float getVisibilityTimer() const { return m_visibilityTimer; }
    LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

    // advances the visibility timer; when the interval has passed and the glow was rendered last frame and the camera is in front of it, a line of sight test sets
    // `blocked`; then the fade moves towards 0 (blocked, 4 per second) or 1 (visible, 8 per second)
    void updateVisibility(float time);
    // the test of updateVisibility, replaceable for tests (default: logs UNIMPLEMENTED and reports a clear line of sight; the game setup installs the ClientWorld::collide test)
    typedef bool (*LineOfSightFunction)(const Object &camera, const Vector &cameraPosition_w, const Vector &glowPosition_w);
    static void setLineOfSightFunction(LineOfSightFunction function);
    static LineOfSightFunction getLineOfSightFunction();   // reconstruction addition (tests)

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    GlowAppearance();
    GlowAppearance(const GlowAppearance &);
    GlowAppearance &operator=(const GlowAppearance &);

    void createExtentAndDpvsObject();

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
    bool                  m_blocked;                // +0x5c
    float                 m_fade;                   // +0x60
    float                 m_visibilityTestInterval; // +0x64
    float                 m_visibilityTimer;        // +0x68
};

SWG_ORIGINAL_LAYOUT(sizeof(GlowAppearance) == 0x6c, "GlowAppearance is 0x6c bytes");
SWG_ORIGINAL_LAYOUT(sizeof(GlowAppearance::LocalShaderPrimitive) == 0x58, "GlowAppearance::LocalShaderPrimitive is 0x58 bytes (operator new 0x58)");

#endif
