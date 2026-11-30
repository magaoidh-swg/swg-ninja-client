// ShadowBlobManager.h -- the simple (blob) shadows: the list of shadow blob objects whose region of influence is currently entered, the per appearance gathering of blob
// triangles (Appearance::renderShadowBlob -> addVertex) and the ShaderPrimitive that draws them in the BLOB phase.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_SHADOWBLOBMANAGER_H
#define SWG_CLIENT_OBJECTSPECIAL_SHADOWBLOBMANAGER_H

#include "Transform.h"
#include "Vector.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Appearance;
class ShadowBlobObject;
class Shader;

namespace ShadowBlobManagerNamespace
{
    struct Vertex
    {
        Vector position;
        float  u;
        float  v;
    };
    typedef std::vector<Vertex> VertexList;

    class ShadowBlobShaderPrimitive : public ShaderPrimitive
    {
    public:
        static void install();
        static void remove();
        static void update(float elapsedTime);
        static void *operator new(size_t size);
        static void *operator new(size_t size, void *place);
        static void operator delete(void *pointer);
        static void operator delete(void *pointer, void *place);

        explicit ShadowBlobShaderPrimitive(const Transform &transform);
        virtual ~ShadowBlobShaderPrimitive();

        int getNumberOfVertices() const;
        void addVertex(const Vector &position, float u, float v);

        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;

        const Transform &getTransform() const { return m_transform; }
        const VertexList &getVertexList() const { return *m_vertexList; }

    private:
        ShadowBlobShaderPrimitive();
        ShadowBlobShaderPrimitive(const ShadowBlobShaderPrimitive &);
        ShadowBlobShaderPrimitive &operator=(const ShadowBlobShaderPrimitive &);

        Transform   m_transform;     // +4
        VertexList *m_vertexList;    // +0x34
    };

    VertexList *createVertexList();
    void destroyVertexList(VertexList *vertexList);
    int getPooledVertexListCount();
}

SWG_PORTABLE_LAYOUT(sizeof(ShadowBlobManagerNamespace::Vertex) == 0x14, "a shadow blob vertex is 0x14 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShadowBlobManagerNamespace::ShadowBlobShaderPrimitive) == 0x38, "ShadowBlobShaderPrimitive is 0x38 bytes (pool)");

class ShadowBlobManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static bool getEnabled();
    static void setEnabled(bool enabled);

    static void enableShadowBlobObject(const ShadowBlobObject &shadowBlobObject);
    static void disableShadowBlobObject(const ShadowBlobObject &shadowBlobObject);

    static void renderShadowBlobs(const Appearance &appearance);
    static void addVertex(const Vector &position, float u, float v);
    static void update(float elapsedTime);

    // test support (no original counterpart): cumulative since the process start
    struct DrawStatistics
    {
        int primitivesSubmitted;   // renderShadowBlobs calls that put a primitive with vertices into the sorter
        int verticesSubmitted;
        int primitivesDrawn;       // ShadowBlobShaderPrimitive::draw
        int lastObjectCount;       // the number of entered blob objects at the last renderShadowBlobs call
    };
    static const DrawStatistics &getDrawStatistics();
    static int getNumberOfShadowBlobObjects();
    static bool getRenderShadowBlobGeometry();

private:
    ShadowBlobManager();
};

#endif
