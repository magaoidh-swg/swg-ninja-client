// TrailAppearance.h -- a camera facing, fading quad stretched between the position of an Object when the trail started and its current position (muzzle flashes, bolt trails).
//
//
// RTTI "TrailAppearance::LocalShaderPrimitive" vtable (20 slots): 0 deleting dtor  2 alter  3 prepareToView
//   (get3dVertexColorAStaticShader)  4 getPosition_w  5 getDepthSquaredSortKey  6 getVertexBufferSortKey  7 prepareToDraw
//   8 draw (triangle fan)  19 getSphere (recomputes the sphere from the start / end positions, returns it).  Pool "TrailAppearance::LocalShaderPrimitive
//   memoryBlockManager", element 0x78.
// LocalShaderPrimitive layout (0x78): +4 owner  +8 ConstWatcher<Object>  +0x10 width  +0x14 colour (VectorArgb)  +0x24 sphere  +0x34 DynamicVertexBuffer  +0x54 start position
// +0x60 end position  +0x6c kill time (1.0)  +0x70 elapsed  +0x74 bool dead.  Vertex format flags 9.
#ifndef SWG_CLIENT_OBJECTSPECIAL_TRAILAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_TRAILAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Sphere.h"
#include "Vector.h"
#include "Watcher.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;

class TrailAppearance : public Appearance
{
public:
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

        LocalShaderPrimitive(const TrailAppearance &owner, const Object *followObject, float width, const VectorArgb &color);
        virtual ~LocalShaderPrimitive();

        virtual float alter(float time);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;
        virtual const Sphere &getSphere() const;

        bool isAlive() const { return !m_dead; }
        float getWidth() const { return m_width; }
        const Vector &getStartPosition() const { return m_startPosition_w; }
        const Vector &getEndPosition() const { return m_endPosition_w; }
        float getKillTime() const { return m_killTime; }
        float getKillTimeElapsed() const { return m_killTimeElapsed; }

        // the four vertices (triangle fan) between lock and unlock: camera position given
        void writeVertices(VertexBufferWriteIterator &v, const Vector &cameraPosition) const;
        // the length used by prepareToDraw: sqrt(end.magnitudeBetweenSquared(start))
        float computeLength() const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const TrailAppearance  &m_owner;            // +4
        ConstWatcher<Object>    m_followObject;     // +8
        float                   m_width;            // +0x10
        VectorArgb              m_color;            // +0x14
        mutable Sphere          m_sphere;           // +0x24
        mutable DynamicVertexBuffer m_vertexBuffer; // +0x34
        Vector                  m_startPosition_w;  // +0x54
        Vector                  m_endPosition_w;    // +0x60
        float                   m_killTime;         // +0x6c
        float                   m_killTimeElapsed;  // +0x70
        bool                    m_dead;             // +0x74
    };

    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    TrailAppearance(const Object *followObject, float width, const VectorArgb &color);
    virtual ~TrailAppearance();

    virtual const Sphere *getSphere() const;
    virtual float alter(float time);
    virtual void render() const;
    virtual bool isAlive() const;

    LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    void updateDpvsTestModel();

    TrailAppearance();
    TrailAppearance(const TrailAppearance &);
    TrailAppearance &operator=(const TrailAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(TrailAppearance) == 0x5c, "TrailAppearance is 0x5c bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(sizeof(TrailAppearance::LocalShaderPrimitive) == 0x78, "TrailAppearance::LocalShaderPrimitive is 0x78 bytes");

#endif
