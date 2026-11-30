// RibbonTrailAppearance.h -- a fading ribbon that follows the world position of an Object (weapon / projectile trails): the sampled positions, a camera facing width and a
// colour whose alpha falls off along the ribbon.
//
// RTTI "RibbonTrailAppearance::LocalShaderPrimitive" vtable (20 slots): 0 deleting dtor  2 alter  3 prepareToView
//   (get3dVertexColorAZStaticShader)  4 getPosition_w  5 getDepthSquaredSortKey  6 getVertexBufferSortKey  7 prepareToDraw
//   8 draw (triangle strip)  19 getSphere.  Pool "RibbonTrailAppearance::LocalShaderPrimitive memoryBlockManager", element 0x70.
//   Members: ctor, shouldRender (more than one sample), isAlive (!dead), kill.
// LocalShaderPrimitive layout (0x70): +4 owner  +8 ConstWatcher<Object> (vptr, target)  +0x10 width  +0x14 colour (VectorArgb)  +0x24 sphere (zero, radius 4)  +0x34
// DynamicVertexBuffer  +0x54 start position (world position of the followed object at construction)  +0x60 kill time  +0x64 elapsed kill time  +0x68 bool kill  +0x69 bool dead
// +0x6c PointList *.  The sample lists (vectors of {position, age}, 0x10 bytes per sample) are recycled through a static stack of vectors
// (the ExitChain frees them).  Vertex format flags 9 (position, colour0).
// The retail kill timer is an inline {expire 1.0, time} pair and the strip alpha is (i / (n-1)) * (0.5 * fade).
#ifndef SWG_CLIENT_OBJECTSPECIAL_RIBBONTRAILAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_RIBBONTRAILAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Sphere.h"
#include "Vector.h"
#include "Watcher.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;

class RibbonTrailAppearance : public Appearance
{
public:
    struct Sample
    {
        Vector position;
        float  age;          // counts down from 1.0; the sample is dropped below zero
    };
    typedef std::vector<Sample> PointList;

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
        static PointList *createPointList();
        static void destroyPointList(PointList *pointList);
        static int getPooledPointListCount();

        LocalShaderPrimitive(const RibbonTrailAppearance &owner, const Object *followObject, float width, const VectorArgb &color);
        virtual ~LocalShaderPrimitive();

        virtual float alter(float time);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;
        virtual const Sphere &getSphere() const;

        bool shouldRender() const;
        bool isAlive() const;
        void kill();

        const PointList &getPointList() const { return *m_pointList; }
        PointList &getPointList() { return *m_pointList; }
        const Vector &getStartPosition() const { return m_startPosition_w; }
        bool isKilled() const { return m_kill; }
        float getKillTime() const { return m_killTime; }
        float getKillTimeElapsed() const { return m_killTimeElapsed; }

        // the body of prepareToDraw between lock and unlock (two vertices per sample) and the camera position it reads
        void writeVertices(VertexBufferWriteIterator &v, const Vector &cameraPosition) const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const RibbonTrailAppearance &m_owner;       // +4
        ConstWatcher<Object>    m_followObject;     // +8
        float                   m_width;            // +0x10
        VectorArgb              m_color;            // +0x14
        Sphere                  m_sphere;           // +0x24
        mutable DynamicVertexBuffer m_vertexBuffer; // +0x34
        Vector                  m_startPosition_w;  // +0x54
        float                   m_killTime;         // +0x60
        float                   m_killTimeElapsed;  // +0x64
        bool                    m_kill;             // +0x68
        bool                    m_dead;             // +0x69
        PointList              *m_pointList;        // +0x6c
    };

    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    RibbonTrailAppearance(const Object *followObject, float width, const VectorArgb &color);
    virtual ~RibbonTrailAppearance();

    virtual const Sphere *getSphere() const;
    virtual float alter(float time);
    virtual void render() const;
    virtual bool isAlive() const;
    void kill();

    LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    void updateDpvsTestModel();

    RibbonTrailAppearance();
    RibbonTrailAppearance(const RibbonTrailAppearance &);
    RibbonTrailAppearance &operator=(const RibbonTrailAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(RibbonTrailAppearance) == 0x5c, "RibbonTrailAppearance is 0x5c bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(sizeof(RibbonTrailAppearance::LocalShaderPrimitive) == 0x70, "RibbonTrailAppearance::LocalShaderPrimitive is 0x70 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(RibbonTrailAppearance::Sample) == 0x10, "a ribbon trail sample is 0x10 bytes");

#endif
