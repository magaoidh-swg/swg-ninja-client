// BeamAppearance.h -- a camera facing, axis aligned textured strip (light sabre blades, laser bolts): one quad along the local Z axis, rolled around Z towards the camera.
//
//
// RTTI "BeamAppearance::LocalShaderPrimitive" vtable (19 slots): 0 deleting dtor  2 alter (shader->alter)  3 prepareToView
//   (shader->prepareToView)  4 getPosition_w  5 getDepthSquaredSortKey  6 getVertexBufferSortKey  7 prepareToDraw
//   8 draw (triangle fan, then the left edge as a line list 0,1)  9 setCustomizationData  10 addCustomizationVariables.
//   ctor: sphere centre (0, 0, length/2), radius sqrt(w*w + (length/2)^2), colour packed.
// LocalShaderPrimitive layout (0x48): +4 owner  +8 Shader *  +0xc DynamicVertexBuffer  +0x2c length  +0x30 width  +0x34 sphere  +0x44 PackedArgb colour.  Vertex format flags 0x1109
// position, colour0, one 2D texture coordinate set.
#ifndef SWG_CLIENT_OBJECTSPECIAL_BEAMAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_BEAMAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Sphere.h"
#include "Transform.h"
#include "Vector.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Shader;

class BeamAppearance : public Appearance
{
public:
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static VertexBufferFormat getVertexBufferFormat();

        LocalShaderPrimitive(const BeamAppearance &owner, float length, float width, Shader *shader, const VectorArgb &color);
        virtual ~LocalShaderPrimitive();

        virtual float alter(float time);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;
        virtual void setCustomizationData(CustomizationData *customizationData);
        virtual void addCustomizationVariables(CustomizationData &customizationData) const;

        const Sphere &getSphere() const { return m_sphere; }                        // the appearance returns its address
        float getLength() const { return m_length; }
        float getWidth() const { return m_width; }
        void setLength(float length) { m_length = length; }
        void setWidth(float width) { m_width = width; }
        void setAlphaByte(uint8_t alpha);
        const PackedArgb &getColor() const { return m_color; }
        const Shader *getShader() const { return m_shader; }

        // the transform handed to Graphics and the four vertices of prepareToDraw (the body between lock and unlock)
        Transform computeRolledTransform() const;
        void writeVertices(VertexBufferWriteIterator &v) const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const BeamAppearance &m_owner;              // +4
        Shader               *m_shader;             // +8
        mutable DynamicVertexBuffer m_vertexBuffer; // +0xc
        float                 m_length;             // +0x2c
        float                 m_width;              // +0x30
        Sphere                m_sphere;             // +0x34
        PackedArgb            m_color;              // +0x44
    };

    static void install();
    static void remove();
    static bool isInstalled();                                                      // the memory block manager exists
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    BeamAppearance(float length, float width, Shader *shader, const VectorArgb &color = VectorArgb::solidWhite);
    virtual ~BeamAppearance();

    virtual const Sphere *getSphere() const;
    virtual float alter(float time);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void setCustomizationData(CustomizationData *customizationData);
    virtual void addCustomizationVariables(CustomizationData &customizationData) const;
    virtual void render() const;

    void setLength(float length);
    void setWidth(float width);

    LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    void updateDpvsTestModel();

    BeamAppearance();
    BeamAppearance(const BeamAppearance &);
    BeamAppearance &operator=(const BeamAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(BeamAppearance) == 0x5c, "BeamAppearance is 0x5c bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(sizeof(BeamAppearance::LocalShaderPrimitive) == 0x48, "BeamAppearance::LocalShaderPrimitive is 0x48 bytes (operator new)");

#endif
