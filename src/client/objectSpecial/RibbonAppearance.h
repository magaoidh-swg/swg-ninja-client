// RibbonAppearance.h -- a closed or open strip of camera independent quads built from a point list (debug / selection outlines, effects).
//
// RTTI "RibbonAppearance::LocalShaderPrimitive" (base ShaderPrimitive) vtable (20 slots): 0 deleting dtor  3 prepareToView
//   (get3dVertexColorAZStaticShader -> StaticShader::prepareToView)  4 getPosition_w  5 getDepthSquaredSortKey  6 getVertexBufferSortKey
//   (m_vertexBuffer.getSortKey)  7 prepareToDraw  8 draw (cull none, triangle strip)  19 getSphere.
//   Pool "RibbonAppearance::LocalShaderPrimitive memoryBlockManager", element 0x5c.
//   Members: ctor(owner, pointList, width, color, closed), getPointList, setPointList (sphere from the point cloud), shouldRender.
// LocalShaderPrimitive layout: +4 owner  +8 point list (three pointers)  +0x14 width  +0x18 color (VectorArgb)  +0x28 closed  +0x2c sphere  +0x3c DynamicVertexBuffer (0x20).
// The vertex format is position + color0 (flags 9).
#ifndef SWG_CLIENT_OBJECTSPECIAL_RIBBONAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_RIBBONAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Sphere.h"
#include "Vector.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class RibbonAppearance : public Appearance
{
public:
    typedef std::vector<Vector> PointList;

    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static void install();
        static void remove();
        static void *operator new(size_t size);
        static void *operator new(size_t size, void *place);
        static void operator delete(void *pointer);
        static void operator delete(void *pointer, void *place);

        static VertexBufferFormat getVertexBufferFormat();

        LocalShaderPrimitive(const RibbonAppearance &owner, const PointList &pointList, float width, const VectorArgb &color, bool closed);
        virtual ~LocalShaderPrimitive();

        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;
        virtual const Sphere &getSphere() const;

        const PointList &getPointList() const { return m_pointList; }
        void setPointList(const PointList &pointList);
        bool shouldRender() const { return !m_pointList.empty(); }

        // the vertices prepareToDraw() writes (the body between lock and unlock): (pointList.size() + closed) * 2 vertices
        void writeVertices(VertexBufferWriteIterator &v) const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const RibbonAppearance &m_owner;            // +4
        PointList               m_pointList;        // +8
        float                   m_width;            // +0x14
        VectorArgb              m_color;            // +0x18
        bool                    m_closed;           // +0x28
        Sphere                  m_sphere;           // +0x2c
        mutable DynamicVertexBuffer m_vertexBuffer; // +0x3c
    };

    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    RibbonAppearance(const PointList &pointList, float width, const VectorArgb &color, bool closed = true);
    virtual ~RibbonAppearance();

    virtual const Sphere *getSphere() const;                                        // slot 2: lsp->getSphere, the address of the sphere
    virtual void render() const;

    const PointList &getPointList() const;
    void setPointList(const PointList &pointList);

    LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    void updateDpvsTestModel();

    RibbonAppearance();
    RibbonAppearance(const RibbonAppearance &);
    RibbonAppearance &operator=(const RibbonAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(RibbonAppearance) == 0x5c, "RibbonAppearance is 0x5c bytes (MemoryBlockManager element size)");
// the point list is a std::vector: its size is the retail one only without the checked iterators of a Debug build
#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL == 0
SWG_ORIGINAL_LAYOUT(sizeof(RibbonAppearance::LocalShaderPrimitive) == 0x5c, "RibbonAppearance::LocalShaderPrimitive is 0x5c bytes");
#endif

#endif
